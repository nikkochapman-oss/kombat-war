#include "Commanding.h"

namespace kombat {
namespace {

constexpr double RECKLESS = .12, CAREFUL = .9; // weight of the danger to the worst soldiers and to the best
constexpr double SOLDIER_PRIZE = .6;           // a soldier alone does not hold a village

/** Must this side take the goal now, whatever it costs? */
bool isPressing(const Battle& battle, int side) {
    const Goal& goal = battle.goal;
    const auto enemy = static_cast<std::size_t>(1 - side);
    return (goal.win[enemy] > 0 && battle.hold[enemy] >= goal.win[enemy] - 2) || (battle.turn > goal.limit - 9 && goal.holder != side);
}

} // namespace

Point destination(const Battle& battle, const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    const Goal& goal = battle.goal;
    const double forward = unit.side ? 1 : -1; // side 0 starts at the bottom and attacks up the map
    if (unit.isAllied && battle.call && !kind.air) return battle.call->at;
    if (unit.guards) return *unit.guards;
    if (unit.kind == KindId::Lancet) { // hunts howitzers, as the real one does
        const auto gun = std::ranges::find_if(battle.units, [&](const Unit& other) { return other.side != unit.side && isGun(kindOf(other)) && other.loud; });
        if (gun != battle.units.end()) return {gun->x, gun->z - forward * 150};
    }
    if (kind.high) return {goal.x, goal.z - forward * kind.post};
    if (kind.air) return {goal.x + (unit.x < 500 ? -150 : 150), goal.z - forward * 60};
    const bool hasFlownAll = kind.drones && unit.drones == 0;
    if (kind.post > 0 && !hasFlownAll) return {std::clamp(unit.x, goal.x - 120, goal.x + 120), goal.z - forward * kind.post};
    return isGun(kind) ? Point{500, unit.side ? 100.0 : 1300.0} : Point(goal);
}

Wish wishFor(const Situation& now, const Unit& unit) {
    const Battle& battle = now.battle;
    const UnitKind& kind = kindOf(unit);
    const bool isUrgent = isPressing(battle, unit.side);
    const bool isHeldByFriend = std::ranges::any_of(battle.units, [&](const Unit& other) {
        return &other != &unit && other.side == unit.side && !kindOf(other).air && gap(other, battle.goal) < battle.goal.r;
    });
    // Vehicles wait short of the goal until someone has found the enemy.
    const bool isWary = !kind.air && !kind.inf && !isGun(kind) && battle.turn < 4 && onTheGround(now.foes).empty();
    double fear = isUrgent ? .35 : .6;
    if (isSoldier(unit)) fear = unit.skill <= CONSCRIPT ? RECKLESS : unit.skill >= SEASONED ? CAREFUL : fear; // conscripts are sent straight on
    const double pull = isSoldier(unit) ? SOLDIER_PRIZE : 1;
    return {destination(battle, unit), (isHeldByFriend ? 1.0 : 3.0) * (isUrgent ? 2 : 1) * (unit.guards ? 0 : pull), fear, isWary && !unit.guards};
}

} // namespace kombat
