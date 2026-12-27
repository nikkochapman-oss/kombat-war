#include "Kombat/Drones.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double JAMMER_REACH = 70;   // metres
constexpr double FALLS = .5;          // chance that a radio drone which hovers in there comes down before its pilot has it back
constexpr double LAST_MOMENT = 25;    // metres from a drone's target within which somebody with a shotgun still gets a shot at it
constexpr double DOWNS = .3;          // chance of such a shot, for a regular

/** The shotgun with which somebody could fire at once, or null. */
const Weapon* readyShotgun(const Unit& unit) {
    const Weapon* gun = isSoldier(unit) ? weaponOf(unit, WeaponId::Shotgun) : nullptr;
    const bool isBusy = !isFighting(unit) || isPinned(unit) || isFrozen(unit) || unit.carrying != 0;
    return gun && !isBusy && hasRounds(unit, *gun) ? gun : nullptr;
}

} // namespace

bool isJammed(const Battle& battle, Point at) {
    return std::ranges::any_of(battle.units, [&](const Unit& unit) { return (unit.isJamming || unit.fitted[Upgrade::Jammer]) && gap(unit, at) < JAMMER_REACH; });
}

Refusal whyNoJamming(const Unit& unit, bool on) {
    if (!isSoldier(unit) || !unit.gear[Item::Jammer] || unit.isJamming == on) return Refusal::NotNow;
    return canPay(unit, costOf(unit, Deed::Jam)) ? Refusal::Allowed : Refusal::NotEnoughTime;
}

bool losesControl(Battle& battle, Unit& drone, Action& action) {
    if (kindOf(drone).link != Link::Radio || !isJammed(battle, drone) || random(battle.rng) >= FALLS) return false;
    destroy(battle, drone, action, true);
    return true;
}

std::optional<Outcome> doJam(Battle& battle, Unit& unit, bool on) {
    if (battle.over || !isActive(battle, unit) || whyNoJamming(unit, on) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Jam{unit.id, on});
    pay(unit, costOf(unit, Deed::Jam));
    unit.isJamming = on;
    Action action;
    action.events.push_back(event::Jamming{unit.id, on});
    std::vector<int> hovering;
    for (const Unit& other : battle.units) {
        if (on && kindOf(other).air && gap(other, unit) < JAMMER_REACH) hovering.push_back(other.id);
    }
    for (const int id : hovering) losesControl(battle, *findUnit(battle, id), action);
    guide(battle); // who still hears his leader
    return Outcome{std::move(action.events)};
}

bool fendOff(Battle& battle, const Unit& drone, Point target, Action& action) {
    for (Unit& unit : battle.units) {
        const Weapon* gun = unit.side != drone.side && gap(unit, target) < LAST_MOMENT ? readyShotgun(unit) : nullptr;
        if (!gun) continue;
        spendRound(battle, unit, *gun);
        const bool isDown = random(battle.rng) < DOWNS * handsOf(unit) * nerveOf(unit);
        event::Shot shot;
        shot.unit = unit.id;
        shot.kind = unit.kind;
        shot.weapon = gun->id;
        shot.icon = gun->icon;
        shot.from = unit;
        shot.at = drone;
        shot.hit = isDown;
        shot.reaction = shot.atDrone = true;
        action.events.push_back(shot);
        if (!isDown) continue;
        noteKill(battle, unit, drone);
        return true;
    }
    return false;
}

} // namespace kombat
