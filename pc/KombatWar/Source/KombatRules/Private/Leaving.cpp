#include "Kombat/Leaving.h"

#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double EDGE = 15;           // metres from the edge
constexpr double AT_HAND = 12;        // metres from its middle at which a charge can be laid on a big gun
constexpr double OWN_SHARE = 1.0 / 3; // of the battlefield's length, along which its sides lead home too

bool isOwnPerson(const Unit& unit) { return unit.side == 0 && !unit.isAllied && !kindOf(unit).air; }

} // namespace

bool isRaid(const Battle& battle) { return battle.plan && std::ranges::any_of(battle.plan->forces[1], &PlannedUnit::isTarget); }

bool isTargetHit(const Battle& battle) { return isRaid(battle) && std::ranges::none_of(battle.units, &Unit::isTarget); }

void destroyByHand(Battle& battle, Outcome& outcome) {
    const auto hasNear = [&](Point at, int side, double within) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isSoldier(unit) && !isPinned(unit) && gap(unit, at) < within; });
    };
    const auto target = std::ranges::find_if(battle.units, [&](const Unit& unit) {
        const bool isEmpty = unit.isTarget && !unit.seats.empty() && !isManned(unit, Station::Drive) && !isManned(unit, Station::Gun);
        return isEmpty && hasNear(unit, 0, AT_HAND) && !hasNear(unit, 1, OVERRUN_WITHIN);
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
    for (auto unit = battle.units.begin(); unit != battle.units.end();) {
        const Unit& leaving = *unit++;
        if (isOwnPerson(leaving) && isWayOut(battle, leaving) && !isFlying(battle, leaving)) transfer(battle.units, leaving, battle.away);
    }
}

bool haveLeft(const Battle& battle) { return !battle.away.empty() && std::ranges::none_of(battle.units, isOwnPerson); }

} // namespace kombat
