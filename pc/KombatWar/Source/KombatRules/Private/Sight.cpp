#include <limits>

#include "Kombat/Drones.h"
#include "Kombat/Weather.h"
#include "Rules.h"

namespace kombat {
namespace {

bool smokeBlocks(std::span<const Smoke> smokes, Point a, Point b, double lowerEnd) {
    if (smokes.empty() || lowerEnd >= SMOKE_HEIGHT || (a.x == b.x && a.z == b.z)) return false;
    return std::ranges::any_of(smokes, [&](const Smoke& cloud) { return segD(cloud, a, b) < cloud.r * SMOKE_DENSE; });
}

/** Distance within which a man at this place is found. */
double manHides(const Field& field, const Unit& unit, Point at, bool fromAir, double keenness) {
    if (unit.loud) return std::numeric_limits<double>::infinity();
    const std::optional<Work> work = field.works.empty() ? std::nullopt : workAt(field, at);
    if (work && work->kind == WorkKind::Dugout) return MAN_IN_DUGOUT.by(fromAir) * keenness;
    const Ground under = work && work->kind == WorkKind::Trench ? Ground::Trench : field.map.kindAt(at);
    if (under != Ground::Woods && under != Ground::Trench) return std::numeric_limits<double>::infinity();
    return (under == Ground::Woods ? MAN_IN_WOODS : MAN_IN_TRENCH).by(fromAir) * keenness;
}

/** Factor on the distance at which somebody finds who keeps low or hides. */
double keennessOf(const Field& field, const Unit& observer) { return isSoldier(observer) ? traitFactor(observer, &Effects::nose) : pictureKeenness(field, observer); }

/** How much less people hear in this weather of somebody in a wood or a trench. In the open they see him. */
double earOf(const Field& field, const Unit& observer) { return isSoldier(observer) ? detailsOf(field.conditions.weather).hearing : 1; }

} // namespace

double bodyHeight(const UnitKind& kind) { return kind.high ? 60 : kind.air ? 20 : kind.inf ? 1.3 : 2; }

// The height lookup repeats Map::ground() in place because this is the busiest loop in the game.
bool clear(const Field& field, Point a, double eyeHeight, Point b, double targetHeight) {
    const Map& map = field.map;
    const double dx = b.x - a.x, dz = b.z - a.z, distance = math::hypot(dx, dz), steps = std::max(1.0, std::ceil(distance / SIGHT_STEP));
    const double startY = map.surface(a) + eyeHeight, endY = map.surface(b) + targetHeight;
    if (smokeBlocks(field.smokes, a, b, std::min(startY, endY)) || isWalledOff(field, a, b)) return false;
    double leaves = 0;
    for (double step = 1; step < steps; step++) {
        const double t = step / steps, gx = (a.x + dx * t) / CELL, gz = (a.z + dz * t) / CELL, y = startY + (endY - startY) * t;
        const int i = std::clamp(static_cast<int>(gx), 0, GX - 1), j = std::clamp(static_cast<int>(gz), 0, GZ - 1), cell = j * GX + i;
        const double u = gx - i, v = gz - j;
        const auto top = static_cast<std::size_t>(j * (GX + 1) + i), bottom = top + GX + 1;
        const double land = (map.high[top] * (1 - u) + map.high[top + 1] * u) * (1 - v) + (map.high[bottom] * (1 - u) + map.high[bottom + 1] * u) * v;
        if (y < land - .3) return false;
        const Ground kind = map.kinds[cell];
        if (kind == Ground::House && y < land + map.tall[cell]) return false;
        if (kind == Ground::Woods && y < land + TREE_HEIGHT) {
            leaves += distance / steps;
            if (leaves > LEAVES_LIMIT) return false;
        }
    }
    return true;
}

double hides(const Map& map, const Unit& unit, bool fromAir) {
    const UnitKind& kind = kindOf(unit);
    const Ground under = map.kindAt(unit);
    if (kind.air || unit.loud) return 0;
    if (under == Ground::Woods) return (kind.inf ? MAN_IN_WOODS : VEHICLE_IN_WOODS).by(fromAir);
    return under == Ground::Trench && kind.inf ? MAN_IN_TRENCH.by(fromAir) : 0;
}

bool spotsFrom(const Field& field, const Unit& observer, Point from, const Unit& target) {
    const UnitKind &kind = kindOf(observer), &targetKind = kindOf(target);
    const double sight = viewOf(field, observer) * showsAt(target);
    const double range = !targetKind.air ? sight : kind.radar > 0 ? kind.radar : sight * SMALL_IN_SKY;
    if (gap(target, from) > range + (target.men.empty() ? 0 : SQUAD_REACH)) return false;
    const bool isThere = from.x == observer.x && from.z == observer.z;
    const Eyes eyes = isThere ? eyesOf(observer, target) : Eyes{from};
    const auto isFound = [&](Point spot, double limit, double height) {
        return std::ranges::any_of(eyes, [&](Point eye) { return gap(eye, spot) <= limit && clear(field, eye, eyeOf(observer), spot, height); });
    };
    const double keenness = keennessOf(field, observer), hidden = keenness * earOf(field, observer);
    if (target.men.empty()) {
        const double within = hides(field.map, target, kind.air) * hidden;
        return isFound(target, within > 0 ? std::min(range, within) : range, bodyHeight(targetKind));
    }
    if (kind.air && isSoldier(target)) return isFound(target, std::min(range, shownWithin(field, observer, target, target)), bodyOf(target));
    const double low = foundWithin(target) > 0 ? foundWithin(target) * keenness : std::numeric_limits<double>::infinity();
    // A squad is found as soon as one of its men is.
    return std::ranges::any_of(target.men, [&](const Soldier& man) {
        const Point spot = spotOf(target, man);
        return man.hp > 0 && isFound(spot, std::min(range, std::min(manHides(field, target, spot, kind.air, hidden), low)), bodyOf(target));
    });
}

bool seen(const Battle& battle, int side, const Unit& target) {
    return target.side == side || std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isFighting(unit) && spotsFrom(battle, unit, unit, target); });
}

bool sees(const Battle& battle, int side, const Unit& target, const Known* known) {
    return known ? target.side == side || known->contains(target.id) : seen(battle, side, target);
}

std::vector<const Unit*> spottersOf(const Battle& battle, int side, const Unit& target) {
    std::vector<const Unit*> spotters;
    for (const Unit& unit : battle.units) {
        if (&unit != &target && unit.side == side && isFighting(unit) && spotsFrom(battle, unit, unit, target)) spotters.push_back(&unit);
    }
    std::ranges::stable_sort(spotters, {}, [&](const Unit* unit) { return gap(*unit, target); });
    return spotters;
}

Known knownEnemies(const Battle& battle, int side) {
    Known known;
    for (const Unit& other : battle.units) {
        if (other.side != side && isFighting(other) && seen(battle, side, other)) known.insert(other.id);
    }
    return known;
}

bool findsNewEnemy(const Battle& battle, int side, const Known& known) {
    return std::ranges::any_of(battle.units, [&](const Unit& other) { return other.side != side && isFighting(other) && !known.contains(other.id) && seen(battle, side, other); });
}

} // namespace kombat
