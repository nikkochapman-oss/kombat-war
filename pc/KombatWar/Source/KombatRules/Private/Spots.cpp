#include <utility>

#include "Commanding.h"

namespace kombat {
namespace {

constexpr double KEPT_BACK = 6;                // points that a careful soldier has left after walking

/** Places along the trenches within reach, since random picks often miss something so narrow. */
void addTrenchSpots(const Map& map, const Unit& unit, std::vector<Point>& spots) {
    for (const std::vector<Point>& line : map.trenches) {
        for (std::size_t i = 1; i < line.size(); i++) {
            const Point a = line[i - 1], b = line[i];
            for (const double t : {.05, .35, .65, .95}) {
                const Point spot = {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t};
                if (gap(spot, unit) < unit.left) spots.push_back(spot);
            }
        }
    }
}

/** Places for a single soldier behind walls and other solid things within reach. */
void addCoverSpots(const Map& map, const Unit& unit, std::vector<Point>& spots) {
    constexpr std::size_t MOST = 40;
    std::vector<Point> near;
    for (const std::vector<WallPost>& wall : map.shelter.wallPosts) {
        if (gap(wall[0], unit) > unit.left + 40) continue;
        for (std::size_t i = 0; i < wall.size(); i += 2) {
            if (gap(wall[i], unit) < unit.left) near.push_back(wall[i]);
        }
    }
    const std::size_t step = near.size() / MOST + 1;
    for (std::size_t i = 0; i < near.size(); i += step) spots.push_back(near[i]);
}

/** Places with a shot at the side or rear of an enemy vehicle. */
void addFlanks(const std::vector<const Unit*>& foes, std::vector<Point>& spots) {
    for (const Unit* foe : foes) {
        if (kindOf(*foe).inf || kindOf(*foe).air) continue;
        for (const double angle : {1.6, -1.6, 2.7}) {
            for (const double r : {110, 220}) spots.push_back({foe->x + math::sin(foe->face + angle) * r, foe->z - math::cos(foe->face + angle) * r});
        }
    }
}

/** A spiral of places all round, with extra ones that suit the unit. */
std::vector<Point> candidates(const Situation& now, const Unit& unit) {
    constexpr int COUNT = 56;
    const UnitKind& kind = kindOf(unit);
    const double radius = unit.left * (kind.air ? 1 : kind.drive == Drive::Wheel ? 1.8 : 1.35); // roads take a unit further than its metres
    std::vector<Point> spots;
    for (int i = 0; i < COUNT; i++) {
        const double angle = i * 2.4 + (unit.side ? math::HALF_TURN : 0), r = std::sqrt((i + 1.0) / COUNT) * radius;
        spots.push_back({unit.x + math::cos(angle) * r, unit.z + math::sin(angle) * r});
    }
    if (kind.inf) addTrenchSpots(*now.battle.map, unit, spots);
    if (isSoldier(unit)) addCoverSpots(*now.battle.map, unit, spots);
    else if (!kind.air && !isGun(kind)) addFlanks(now.foes, spots);
    for (Point& spot : spots) spot = {std::clamp(spot.x, 8.0, MW - 8), std::clamp(spot.z, 8.0, MH - 8)};
    return spots;
}

/** Cover from the nearest enemy, or from the enemy's side of the map as long as nobody is in sight. */
double shelterAt(const Situation& now, const Unit& unit) {
    const Unit* nearest = nullptr;
    for (const Unit* foe : now.foes) {
        if (!kindOf(*foe).air && (!nearest || gap(*foe, unit) < gap(*nearest, unit))) nearest = foe;
    }
    return coverFrom(now.battle, unit, nearest ? Point(*nearest) : Point{unit.x, unit.side ? unit.z + 200 : unit.z - 200});
}

/** How good is it to be where the unit stands now? */
double rateSpot(const Situation& now, const Unit& unit, const Wish& wish, bool mayFire) {
    const Battle& battle = now.battle;
    const UnitKind& kind = kindOf(unit);
    double value = -std::max(wish.standOff, gap(unit, wish.goal)) / wish.stride;
    const bool canTakeGoal = !kind.air && kind.post == 0 && !isGun(kind) && wish.standOff == 0;
    if (canTakeGoal && gap(unit, battle.goal) < battle.goal.r) value += wish.prize;
    if (isSoldier(unit)) value += shelterAt(now, unit) * 1.5;
    else if (kind.inf) value += coverOf(*battle.map, unit) * 2;
    else if (hides(*battle.map, unit) > 0) value += .3;
    if (usesPoints(unit) && unit.skill >= REGULAR && unit.points >= KEPT_BACK) value += .3; // time to look around, which conscripts are not given
    if (mayFire) {
        const std::optional<Shot> main = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt, bonus = unit.bonus ? bestShot(now, unit, WeaponSlot::Bonus) : std::nullopt;
        value += (main ? main->value * 1.3 : 0) + (bonus ? bonus->value : 0);
    }
    if (wish.stealth > 0) value -= wish.stealth * eyesOn(now, unit);
    return value - std::min(dangerTo(now, unit), 1.3) * worthOf(unit) * wish.fear;
}

/** How well somebody can be noticed halfway to a place. */
double exposureOnWay(const Situation& now, Unit& unit, const Reach& reach, Point at) {
    int cell = cellAt(at);
    while (reach.cost[cell] > reach.cost[cellAt(at)] / 2 && reach.from[cell] >= 0) cell = reach.from[cell];
    const Point start = std::exchange(static_cast<Point&>(unit), cellCentre(cell));
    const double exposure = eyesOn(now, unit);
    static_cast<Point&>(unit) = start;
    return exposure;
}

/** Stands a unit somewhere else for a moment, and puts it back when it goes out of scope. */
class Tryout {
public:
    Tryout(const Situation& now, Unit& tried, Point at, double cost)
        : unit(tried), start(tried), face(tried.face), left(tried.left), points(tried.points), moved(tried.moved), men(tried.men) {
        const bool isSquad = !unit.men.empty();
        unit.x = at.x;
        unit.z = at.z;
        unit.moved = true; // some weapons need the time or a halt
        if (!kindOf(unit).air) spendMetres(unit, cost);
        unit.face = math::atan2(at.x - start.x, start.z - at.z);
        if (isSquad) placeSquad(*now.battle.map, unit, at, guardFace(now.battle, unit, at, &now.known), unit.shape);
    }
    ~Tryout() {
        unit.x = start.x;
        unit.z = start.z;
        unit.face = face;
        unit.left = left;
        unit.points = points;
        unit.moved = moved;
        unit.men = men;
    }
    Tryout(const Tryout&) = delete;
    Tryout& operator=(const Tryout&) = delete;

private:
    Unit& unit;
    Point start;
    double face, left, points;
    bool moved;
    std::vector<Soldier> men;
};

} // namespace

std::optional<Point> pickSpot(const Situation& now, Unit& unit, const Reach& reach) {
    const Wish wish = wishFor(now, unit);
    const bool isStill = isGun(kindOf(unit));
    const bool weighsShots = !wish.isQuiet && wish.opensWithin == 0; // whoever lets the enemy come does not go to meet him
    double bestValue = rateSpot(now, unit, wish, weighsShots && (!isStill || !unit.moved)) + .1;
    std::optional<Point> best;
    for (const Point at : candidates(now, unit)) {
        const double cost = reach.cost[cellAt(at)];
        if (cost > unit.left || !isInArea(now.battle, at) || crowded(now.battle, unit, at)) continue;
        const double risk = wish.stealth > 0 ? wish.stealth * exposureOnWay(now, unit, reach, at) : 0;
        const Tryout tryout(now, unit, at, cost);
        const double value = rateSpot(now, unit, wish, weighsShots && !isStill) - risk;
        if (value <= bestValue) continue;
        bestValue = value;
        best = at;
    }
    return best;
}

std::optional<Point> wayRound(const Situation& now, const Unit& unit, const Wish& wish) {
    const bool isFree = isSoldier(unit) && now.wishes.contains(unit.id) && wish.stealth == 0 && dangerTo(now, unit) == 0;
    if (!isFree || gap(unit, wish.goal) < std::max(FAR_OFF, wish.standOff)) return std::nullopt;
    const Reach reach = flood(now.battle, unit, MW + MH);
    int cell = cellAt(wish.goal);
    if (reach.cost[cell] >= NO_WAY) return std::nullopt;
    while (reach.cost[cell] > unit.left || crowded(now.battle, unit, cellCentre(cell)) || !isInArea(now.battle, cellCentre(cell))) {
        cell = reach.from[cell];
        if (cell < 0) return std::nullopt;
    }
    return cell == cellAt(unit) ? std::nullopt : std::optional(cellCentre(cell));
}

} // namespace kombat
