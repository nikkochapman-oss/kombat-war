// What brings a drone or a guided shell to its target, and what comes in between. An attack has two steps in the PC version: first
// it has to get there, and then it has to hit. In real life most attack drones are lost in the first one.
#include "Rules.h"

namespace kombat {
namespace {

constexpr double JAMMER_REACH = 70, JAMMED = .35;
constexpr double CAUGHT = 250, LEAST_THREAD = .4; // metres of wood in which a fibre would surely tear, and the share that gets through all the same
constexpr double SLIPS_BY = .5;       // how much less the guns round its target matter to a drone that a legend flies
constexpr double UNLIT = .06;          // share of its aim that is left to a shell that looks for a laser and finds none
constexpr double LASER_CAMERA = .5;   // the least picture through which somebody can hold a laser on a target

/** Metres of wood under the straight line between two points. */
double woodBetween(const Map& map, Point a, Point b) {
    const double length = gap(a, b), steps = std::max(1.0, std::ceil(length / CELL));
    int trees = 0;
    for (double step = .5; step < steps; step++) trees += map.kindAt({a.x + (b.x - a.x) * step / steps, a.z + (b.z - a.z) * step / steps}) == Ground::Woods;
    return length * trees / steps;
}

bool isJammed(const Battle& battle, Point at) {
    return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.fitted[Upgrade::Jammer] && gap(unit, at) < JAMMER_REACH; });
}

/** What the link between a drone and its pilot leaves of its chance: a jammer, no matter whose, cuts off radio, and a fibre catches in trees. */
double linkAt(const Battle& battle, const Unit& drone, Point target) {
    const Link link = kindOf(drone).link;
    if (link == Link::Radio) return isJammed(battle, target) ? JAMMED : 1;
    if (link == Link::None) return 1;
    const Unit* pilot = pilotOf(battle, drone);
    return std::max(LEAST_THREAD, 1 - woodBetween(*battle.map, pilot ? *pilot : drone, target) / CAUGHT);
}

/** Is this one of the machine guns that shoot at a drone diving on `target`? */
bool screens(const Unit& other, int attackingSide, Point target) {
    if (other.side == attackingSide || !isFighting(other) || kindOf(other).air || gap(other, target) >= MG_SCREEN_RANGE) return false;
    return std::ranges::any_of(kindOf(other).weapons, [](const Weapon& weapon) { return weapon.icon == WeaponIcon::Mg; });
}

/** Does somebody hold a laser on this place? It takes a good camera in the air, or eyes on the ground. */
bool isLit(const Battle& battle, const Unit& gun, Point at) {
    return std::ranges::any_of(battle.units, [&](const Unit& unit) {
        const UnitKind& kind = kindOf(unit);
        const bool canLight = unit.side == gun.side && unit.id != gun.id && isFighting(unit) && (!kind.air || kind.camera >= LASER_CAMERA);
        return canLight && gap(unit, at) <= sightOf(unit) && clear(battle, unit, eyeOf(unit), at, 1);
    });
}

} // namespace

bool guardsAir(const Unit& other, int attackingSide, Point target) {
    if (other.side == attackingSide || !isFighting(other) || gap(other, target) >= AIR_GUARD_RANGE) return false;
    return std::ranges::any_of(kindOf(other).weapons, [&](const Weapon& weapon) { return weapon.antiAir && (!weapon.ammo || other.ammo[weapon.id]); });
}

double pastGuns(const Battle& battle, const Unit& drone, Point target, double chance) {
    const double feared = has(drone, SoldierTrait::SticksLegend) ? SLIPS_BY : 1;
    for (const Unit& other : battle.units) {
        if (guardsAir(other, drone.side, target)) chance *= std::lerp(1, AIR_GUARD, feared);
        else if (screens(other, drone.side, target)) chance *= std::lerp(1, MG_SCREEN, feared);
    }
    return chance;
}

double arrivalOf(const Battle& battle, const Unit& drone, Point target) {
    const double lostByItself = std::min(1.0, (1 - kindOf(drone).arrives) / rankAt(drone.skill).aim); // a good pilot loses fewer
    return (1 - lostByItself) * linkAt(battle, drone, target) * pastGuns(battle, drone, target);
}

double trustIn(const Battle& battle, const Unit& gun, const Weapon& weapon, Point target) {
    if (weapon.homing == Homing::Satellite) return battle.plan ? battle.plan->satelliteTrust : 1;
    if (weapon.homing == Homing::Laser) return isLit(battle, gun, target) ? 1 : UNLIT;
    return 1;
}

} // namespace kombat
