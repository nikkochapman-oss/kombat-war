#include "Kombat/Leaving.h"

#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double EDGE = 15;           // metres from the edge
constexpr double HOME = 40;           // metres from his own end of the field at which a beaten enemy is out of it
constexpr double OWN_SHARE = 1.0 / 3; // of the battlefield's length, along which its sides lead home too
constexpr double LOOKS_FROM = 130;    // metres from which somebody can tell what is there
constexpr double GOOD_CAMERA = .5;    // see UnitKind::camera: a quadcopter with zoom, and not the cheap one of an attack drone
constexpr int LONG_LOOK = 2;          // rounds
constexpr double AT_HIS_SIDE = 8;     // metres

bool isOwnPerson(const Unit& unit) { return unit.side == 0 && isFighting(unit) && !unit.isAllied && !kindOf(unit).air; }

} // namespace

bool isRaid(const Battle& battle) { return battle.plan && std::ranges::any_of(battle.plan->forces[1], &PlannedUnit::isTarget); }

bool isErrandDone(const Battle& battle) { return battle.plan && battle.plan->errand && battle.errandRounds >= (battle.plan->errand == Errand::Look ? LONG_LOOK : 1); }

bool isSought(const Battle& battle, const Casualty& casualty) { return battle.plan && std::ranges::find(battle.plan->sought, casualty.uid, &Casualty::uid) != battle.plan->sought.end(); }

void runErrand(Battle& battle) {
    if (!battle.plan || !battle.plan->errand) return;
    const Errand errand = *battle.plan->errand;
    const auto isThere = [&](const Unit& unit) {
        if (errand == Errand::Look) {
            const bool canTell = unit.pilot ? kindOf(unit).camera >= GOOD_CAMERA : isOwnPerson(unit) && !isFlying(battle, unit);
            return canTell && unit.side == 0 && gap(unit, battle.goal) < LOOKS_FROM && clear(battle, unit, eyeOf(unit), battle.goal, 1);
        }
        const auto isWithHim = [&](const Casualty& casualty) { return isSought(battle, casualty) && gap(unit, casualty) < AT_HIS_SIDE; };
        return isOwnPerson(unit) && (errand == Errand::Search ? gap(unit, battle.goal) < battle.goal.r : std::ranges::any_of(battle.casualties, isWithHim));
    };
    if (std::ranges::any_of(battle.units, isThere)) battle.errandRounds++;
}

void noticeIntruders(Battle& battle) {
    if (battle.isNoticed || !battle.plan || !battle.plan->sideBySide || isTargetHit(battle)) return;
    if (std::ranges::any_of(battle.service, [](const ServiceRecord& record) { return record.shots || record.droneKills || record.firesCalled; })) return;
    battle.isNoticed = std::ranges::any_of(battle.units, [&](const Unit& unit) { return isOwnPerson(unit) && seen(battle, 1, unit); });
}

bool isTargetHit(const Battle& battle) {
    return isRaid(battle) && std::ranges::none_of(battle.units, [&](const Unit& unit) { return unit.isTarget && !guardOf(battle, unit) && !isHeld(battle, unit); });
}

void destroyByHand(Battle& battle, Outcome& outcome) {
    const auto hasNear = [&](Point at, int side, double within) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isSoldier(unit) && isFighting(unit) && !isPinned(unit) && gap(unit, at) < within; });
    };
    const auto target = std::ranges::find_if(battle.units, [&](const Unit& unit) {
        return unit.isTarget && isUnmanned(unit) && hasNear(unit, 0, battle.goal.r) && !hasNear(unit, 1, OVERRUN_WITHIN);
    });
    if (target == battle.units.end()) return;
    Action action;
    destroy(battle, *target, action);
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

bool hasTask(const Battle& battle) { return isRaid(battle) || (battle.plan && battle.plan->errand); }

bool isTaskDone(const Battle& battle) { return isTargetHit(battle) || isErrandDone(battle); }

bool mayLeave(const Battle& battle) { return isTaskDone(battle) || (battle.plan && battle.plan->leaveFrom > 0 && battle.turn >= battle.plan->leaveFrom); }

bool canGetOut(const Battle& battle) { return mayLeave(battle) || battle.isBrokenOff; }

bool isWayOut(const Battle& battle, Point at) {
    const Area area = areaOf(battle);
    const bool isAtOwnEnd = at.z > area.bottom - (area.bottom - area.top) * OWN_SHARE;
    return area.bottom - at.z < EDGE || (isAtOwnEnd && std::min(at.x - area.left, area.right - at.x) < EDGE);
}

void letOut(Battle& battle) {
    if (!canGetOut(battle)) return;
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
        for (const Casualty& casualty : battle.casualties) {
            if (casualty.carrier == unit->id) noteRescue(battle, *unit, casualty);
        }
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
