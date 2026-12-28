#include "Kombat/Leaving.h"

#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double EDGE = 15;           // metres from the edge
constexpr double HOME = 40;           // metres from his own end of the field at which a beaten enemy is out of it
constexpr double OWN_SHARE = 1.0 / 3; // of the battlefield's length, along which its sides lead home too

bool isOwnPerson(const Unit& unit) { return unit.side == 0 && isFighting(unit) && !unit.isAllied && !kindOf(unit).air; }

} // namespace

bool isRaid(const Battle& battle) { return battle.plan && std::ranges::any_of(battle.plan->forces[1], &PlannedUnit::isTarget); }

bool isTargetHit(const Battle& battle) { return isRaid(battle) && std::ranges::none_of(battle.units, &Unit::isTarget); }

void destroyByHand(Battle& battle, Outcome& outcome) {
    const auto hasNear = [&](Point at, int side, double within) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isSoldier(unit) && isFighting(unit) && !isPinned(unit) && gap(unit, at) < within; });
    };
    const auto target = std::ranges::find_if(battle.units, [&](const Unit& unit) {
        const bool isEmpty = unit.isTarget && !unit.seats.empty() && !isManned(unit, Station::Drive) && !isManned(unit, Station::Gun);
        return isEmpty && hasNear(unit, 0, battle.goal.r) && !hasNear(unit, 1, OVERRUN_WITHIN);
    });
    if (target == battle.units.end()) return;
    Action action;
    destroy(battle, *target, action);
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

bool mayLeave(const Battle& battle) { return isTargetHit(battle) || (battle.plan && battle.plan->leaveFrom > 0 && battle.turn >= battle.plan->leaveFrom); }

bool isWayOut(const Battle& battle, Point at) {
    const Area area = areaOf(battle);
    const bool isAtOwnEnd = at.z > area.bottom - (area.bottom - area.top) * OWN_SHARE;
    return area.bottom - at.z < EDGE || (isAtOwnEnd && std::min(at.x - area.left, area.right - at.x) < EDGE);
}

void letOut(Battle& battle) {
    if (!mayLeave(battle)) return;
    for (Casualty& casualty : battle.casualties) casualty.isSafe |= casualty.severity != Severity::Deadly && isWayOut(battle, casualty);
    const auto isLeaving = [&](const Unit& unit) { return isOwnPerson(unit) && isWayOut(battle, unit) && !isFlying(battle, unit) && (!unit.isTaken || whyNoDriving(unit) == Refusal::Allowed); };
    const auto isLedOut = [&](const Unit& unit) {
        const Unit* guard = unit.hasGivenUp ? guardOf(battle, unit) : nullptr;
        return guard && isLeaving(*guard);
    };
    std::vector<const Unit*> leaving;
    for (const Unit& unit : battle.units) {
        if (isLeaving(unit) || isLedOut(unit)) leaving.push_back(&unit);
    }
    for (const Unit* unit : leaving) {
        const Casualty* casualty = findCasualty(battle, unit->carrying);
        if (casualty) remember(battle, Shared::BroughtIn, unit->uid.value_or(0), casualty->uid);
        transfer(battle.units, *unit, battle.away);
    }
}

void letBeatenGo(Battle& battle) {
    if (!isHitOpen(battle) || !hasBroken(battle)) return;
    std::vector<const Unit*> leaving;
    for (const Unit& unit : battle.units) {
        if (unit.side == 1 && unit.id != battle.shooter && isFighting(unit) && !kindOf(unit).air && unit.z - areaOf(battle).top < HOME) leaving.push_back(&unit);
    }
    std::list<Unit> gone;
    for (const Unit* unit : leaving) transfer(battle.units, *unit, gone);
}

bool haveLeft(const Battle& battle) { return !battle.away.empty() && std::ranges::none_of(battle.units, isOwnPerson); }

} // namespace kombat
