#include "Kombat/CollectionPoints.h"

#include "Rules.h"

#include <iterator>

namespace kombat {
namespace {

constexpr double APART = 30;        // metres between two points
constexpr int BLEEDING_AGAIN = 3;   // rounds that somebody lasts once his point is lost

bool isLeader(const Unit& unit) { return unit.kind == KindId::UaLeader; }
/** One of the player's own people. */
bool isOurs(const Unit& unit) { return unit.uid && !unit.isAllied; }

bool hasNear(const Battle& battle, Point at, int side, double within) {
    return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && !kindOf(unit).air && gap(unit, at) < within; });
}

} // namespace

Refusal whyNoCollectionPoint(const Battle& battle, const Unit& unit) {
    if (!isOurs(unit)) return Refusal::NotNow;
    const bool hasMedic = std::ranges::any_of(battle.units, [](const Unit& other) { return isOurs(other) && isMedic(other); });
    if (!isMedic(unit) && !(isLeader(unit) && !hasMedic)) return Refusal::NeedsMedic;
    if (unit.carrying) return Refusal::HandsFull;
    if (!canPay(unit, costOf(unit, Deed::Establish))) return Refusal::NotEnoughTime;
    if (std::ranges::any_of(battle.collectionPoints, [&](const CollectionPoint& point) { return gap(point, unit) < APART; })) return Refusal::PointCloseBy;
    const bool isThreatened = std::ranges::any_of(battle.units, [&](const Unit& foe) { return foe.side != unit.side && !kindOf(foe).air && gap(foe, unit) < OVERRUN_WITHIN && seen(battle, unit.side, foe); });
    return isThreatened ? Refusal::EnemyTooClose : Refusal::Allowed;
}

std::optional<Outcome> doEstablish(Battle& battle, Unit& unit) {
    if (battle.over || !isActive(battle, unit) || whyNoCollectionPoint(battle, unit) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Establish{unit.id});
    pay(unit, costOf(unit, Deed::Establish));
    battle.collectionPoints.push_back({unit, false});
    Action action;
    action.events.push_back(event::Established{unit.id, unit});
    for (Casualty& casualty : battle.casualties) {
        if (!casualty.carrier) takeIn(battle, casualty, action, unit.id);
    }
    return Outcome{std::move(action.events)};
}

bool takeIn(const Battle& battle, Casualty& casualty, Action& action, int by) {
    if (casualty.isSafe || casualty.isCollected || casualty.severity == Severity::Deadly) return false;
    const auto isHere = [&](const CollectionPoint& point) { return gap(point, casualty) < COLLECTED_WITHIN; };
    const auto point = std::ranges::find_if(battle.collectionPoints, isHere);
    if (point == battle.collectionPoints.end()) return false;
    casualty.isStable = true;
    (point->isRear ? casualty.isSafe : casualty.isCollected) = true;
    tell(action, point->isRear ? event::Aid::Safe : event::Aid::Collected, casualty, by);
    return true;
}

void holdPoints(Battle& battle, Outcome& outcome) {
    std::erase_if(battle.collectionPoints, [&](const CollectionPoint& point) {
        if (point.isRear || !hasNear(battle, point, 1, OVERRUN_WITHIN) || hasNear(battle, point, 0, OVERRUN_WITHIN)) return false;
        outcome.events.push_back(event::Overrun{point});
        for (Casualty& casualty : battle.casualties) {
            if (!casualty.isCollected || gap(casualty, point) >= COLLECTED_WITHIN) continue;
            casualty.isCollected = casualty.isStable = false;
            casualty.rounds = BLEEDING_AGAIN;
        }
        return true;
    });
    Action action;
    for (Casualty& casualty : battle.casualties) {
        if (!casualty.carrier) takeIn(battle, casualty, action, 0); // somebody who went down right beside one
    }
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

} // namespace kombat
