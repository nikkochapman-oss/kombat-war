// A new battle already has everyone in place and the first group ready, so it can be fought as it is. The set-up phase is
// optional and is made of orders like any other, so it is saved and replayed with the battle: Setup opens it, Place puts a
// unit somewhere in the starting area, Form, Board and Unload work as in battle but cost nothing, and Begin ends it.
//
// Each side starts in the last eighth of its end of the map. Some maps also have a covered place on the wing, further
// forward, where a few ground units may start: Map::flank, given for side 0 and turned halfway round for side 1.
#include "Rules.h"

namespace kombat {
namespace {

double rowOf(const UnitKind& kind) { return kind.air || kind.drones ? ROWS.drones : kind.inf ? ROWS.inf : isGun(kind) ? ROWS.gun : ROWS.vehicle; }

/** A free starting place near the middle of a row, at least START_SPACING from those already taken. */
Point freeStart(const Map& map, const UnitKind& kind, const std::vector<Start>& taken) {
    const double row = rowOf(kind);
    const auto isFree = [&](Point at) {
        const Ground under = map.kindAt(at);
        return (kind.air || under == Ground::Field || under == Ground::Road) && std::ranges::all_of(taken, [&](Point other) { return gap(other, at) >= START_SPACING; });
    };
    for (int back = 0; back < 60; back += 20) {
        for (int aside = 0; aside < 420; aside += 20) {
            for (const double x : {502.5 - aside, 502.5 + aside}) {
                const Point at = {x, std::min(row + back, 1377.5)};
                if (isFree(at)) return at;
            }
        }
    }
    return {502.5, row}; // no map is that crowded: the tests make sure of it
}

} // namespace

void put(Battle& battle, Unit& unit, Point at) {
    const double face = guardFace(battle, unit, at);
    if (!unit.men.empty()) return placeSquad(*battle.map, unit, at, face, unit.shape);
    unit.x = at.x;
    unit.z = at.z;
    unit.face = face;
}

bool isGun(const UnitKind& kind) {
    return std::ranges::any_of(kind.weapons, [](const Weapon& weapon) { return weapon.still && weapon.arc; });
}

// ── Where a side may start ──

std::vector<Start> lineUp(const Map& map, std::span<const KindId> kinds) {
    std::vector<Start> starts;
    for (const KindId kind : kinds) starts.push_back({freeStart(map, kindOf(kind), starts), kind});
    return starts;
}

std::vector<Start> digIn(const Map& map, Point centre, std::span<const KindId> kinds) {
    std::vector<Start> starts;
    for (const KindId kind : kinds) {
        const Grid<float>& tolls = tollsFor(map, kindOf(kind));
        const auto isFree = [&](Point at) {
            const bool canStand = isPoint(at) && tolls[cellAt(at)] != 0 && map.kindAt(at) != Ground::Water;
            return canStand && std::ranges::all_of(starts, [&](Point other) { return gap(flip(other), at) >= START_SPACING; });
        };
        Point found = centre;
        for (int step = 0; step < 400; step++) { // a spiral, a place every few metres
            const double angle = step * 2.4, away = 6 * std::sqrt(static_cast<double>(step));
            const Point at = {centre.x + math::sin(angle) * away, centre.z + math::cos(angle) * away};
            if (!isFree(at)) continue;
            found = at;
            break;
        }
        starts.push_back({flip(found), kind});
    }
    return starts;
}

std::optional<Place> flankOf(const Map& map, int side) {
    if (!map.flank || side == 0) return map.flank;
    return Place{flip(*map.flank), map.flank->r, map.flank->name};
}

bool isHome(int side, Point at) {
    const double depth = side ? at.z : MH - at.z;
    return depth >= MAP_MARGIN && depth <= HOME_DEPTH && at.x >= MAP_MARGIN && at.x <= MW - MAP_MARGIN;
}

bool isOnFlank(const Map& map, int side, Point at) {
    const std::optional<Place> flank = flankOf(map, side);
    return flank && gap(*flank, at) <= flank->r && !isHome(side, at);
}

int flankers(const Battle& battle, int side) {
    return static_cast<int>(std::ranges::count_if(battle.units, [&](const Unit& unit) { return unit.side == side && isOnFlank(*battle.map, side, unit); }));
}

Refusal whyNoPlace(const Battle& battle, const Unit& unit, Point at) {
    if (!isPoint(at)) return Refusal::OffTheMap;
    const Map& map = *battle.map;
    const UnitKind& kind = kindOf(unit);
    if (isOnFlank(map, unit.side, at)) {
        if (kind.air || isGun(kind)) return Refusal::CannotFlank;
        const int others = flankers(battle, unit.side) - (isOnFlank(map, unit.side, unit) ? 1 : 0);
        if (others >= FLANK_ROOM) return Refusal::FlankFull;
    } else if (!isHome(unit.side, at)) {
        return Refusal::OutsideStartingArea;
    }
    if (tollsFor(map, kind)[cellAt(at)] == 0 || (map.kindAt(at) == Ground::Water && !kind.air)) return Refusal::NoRoom;
    return crowded(battle, unit, at) ? Refusal::TooCloseToUnit : Refusal::Allowed;
}

std::optional<Point> nearestPlace(const Battle& battle, const Unit& unit, Point at) {
    for (int away = 0; away <= PLACE_SEARCH; away += 5) {
        const double directions = away ? std::max(8.0, math::round(away * .8)) : 1;
        for (double i = 0; i < directions; i++) {
            const double angle = i / directions * math::HALF_TURN * 2;
            const Point spot = {at.x + math::sin(angle) * away, at.z - math::cos(angle) * away};
            if (whyNoPlace(battle, unit, spot) == Refusal::Allowed) return spot;
        }
    }
    return std::nullopt;
}

void sendFlankers(Battle& battle, int side) {
    const std::optional<Place> flank = flankOf(*battle.map, side);
    if (!flank || random(battle.rng) >= FLANK_CHANCE) return;
    int sent = 0;
    for (Unit& unit : battle.units) {
        if (unit.side != side || unit.men.empty() || kindOf(unit).team || sent++ >= FLANK_ROOM) continue;
        if (const std::optional<Point> spot = nearestPlace(battle, unit, *flank)) put(battle, unit, *spot);
    }
}

// ── The set-up phase ──

bool canOrder(const Battle& battle, const Unit& unit) { return battle.setup ? unit.side == 0 : isActive(battle, unit); }

/** Open the set-up phase of a battle that has just been made. Nobody has a turn while it lasts. */
std::optional<Outcome> doSetup(Battle& battle) {
    if (battle.over || battle.setup || !battle.orders.empty()) return std::nullopt;
    battle.orders.push_back(order::Setup{});
    battle.setup = true;
    battle.side = 0;
    battle.order.clear();
    battle.at = 0;
    return Outcome{};
}

std::optional<Outcome> doPlace(Battle& battle, Unit& unit, Point at) {
    if (battle.over || !battle.setup || !canOrder(battle, unit) || whyNoPlace(battle, unit, at) != Refusal::Allowed) return std::nullopt;
    put(battle, unit, at);
    battle.orders.push_back(order::Place{unit.id, at});
    return Outcome{};
}

/** End the set-up phase: the first round begins. */
std::optional<Outcome> doBegin(Battle& battle) {
    if (battle.over || !battle.setup) return std::nullopt;
    battle.orders.push_back(order::Begin{});
    battle.setup = false;
    rollOrder(battle);
    startGroup(battle);
    return Outcome{};
}

} // namespace kombat
