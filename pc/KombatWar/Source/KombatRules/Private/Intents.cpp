#include "Commanding.h"

namespace kombat {
namespace {

constexpr double SOLDIER_PRIZE = .6;           // a soldier alone does not hold a village

/** Must this side take the goal now, whatever it costs? */
bool isPressing(const Battle& battle, int side) {
    const Goal& goal = battle.goal;
    const auto enemy = static_cast<std::size_t>(1 - side);
    return (goal.win[enemy] > 0 && battle.hold[enemy] >= goal.win[enemy] - 2) || (battle.turn > goal.limit - 9 && goal.holder != side);
}

/** The place a unit is drawn towards. */
Point destination(const Battle& battle, const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    const Goal& goal = battle.goal;
    const double forward = unit.side ? 1 : -1; // side 0 starts at the bottom and attacks up the map
    if (unit.guards) return *unit.guards;
    if (unit.kind == KindId::Lancet) { // hunts howitzers, as the real one does
        const auto hasBeenHeard = [&](const Unit& gun) { return gun.loud && (battle.rules == RuleSet::Phone || !gun.moved); }; // a gun cannot move and then fire, so this one has left the place
        const auto gun = std::ranges::find_if(battle.units, [&](const Unit& other) { return other.side != unit.side && isGun(kindOf(other)) && hasBeenHeard(other); });
        if (gun != battle.units.end()) return {gun->x, gun->z - forward * 150};
    }
    if (kind.high) return {goal.x, goal.z - forward * kind.post};
    if (kind.air) {
        const double beside = battle.rules == RuleSet::Phone ? 150 : 30; // the cheap cameras of the PC version show little from further away
        return {goal.x + (unit.x < 500 ? -beside : beside), goal.z - forward * 60};
    }
    const bool hasFlownAll = kind.drones && unit.drones == 0;
    if (kind.post > 0 && !hasFlownAll) return {std::clamp(unit.x, goal.x - 120, goal.x + 120), goal.z - forward * kind.post};
    return isGun(kind) ? Point{500, unit.side ? 100.0 : 1300.0} : Point(goal);
}

} // namespace

Wish ownWish(const Situation& now, const Unit& unit) {
    const Battle& battle = now.battle;
    const UnitKind& kind = kindOf(unit);
    const bool isUrgent = isPressing(battle, unit.side);
    const bool isHeldByFriend = std::ranges::any_of(battle.units, [&](const Unit& other) {
        return &other != &unit && other.side == unit.side && !kindOf(other).air && gap(other, battle.goal) < battle.goal.r;
    });
    // Vehicles wait short of the goal until someone has found the enemy, unless the player has called them.
    const bool isCalled = unit.isAllied && battle.call;
    const bool isWary = !isCalled && !kind.air && !kind.inf && !isGun(kind) && battle.turn < 4 && onTheGround(now.foes).empty();
    double fear = isUrgent ? .35 : .6;
    if (isSoldier(unit)) fear = unit.skill <= CONSCRIPT ? RECKLESS : unit.skill >= SEASONED ? CAREFUL : fear; // conscripts are sent straight on
    const double pull = isSoldier(unit) ? SOLDIER_PRIZE : 1;
    Wish wish;
    wish.goal = destination(battle, unit);
    wish.prize = (isHeldByFriend ? 1.0 : 3.0) * (isUrgent ? 2 : 1) * (unit.guards ? 0 : pull);
    wish.fear = fear;
    wish.standOff = isWary && !unit.guards ? 240 : 0;
    wish.stride = unit.guards ? 40 : isSoldier(unit) ? 60 : kind.inf ? 130 : 170;
    return wish;
}

Wish wishFor(const Situation& now, const Unit& unit) {
    const auto told = now.wishes.find(unit.id);
    return told == now.wishes.end() ? ownWish(now, unit) : told->second;
}

} // namespace kombat
