#include "RealBattle.h"

#include "Kombat/District/Places.h"
#include "Maps.h"
#include "Rules.h"

using namespace kombat;
using namespace kombat::district;

namespace {

constexpr double ROAD_AHEAD = 100; // metres from the place, where his vehicles come
constexpr double LOOKS_FROM = 115; // metres
constexpr double LYING_EYE = .5;

/** The place nearest to them from which the goal can be seen, also by somebody who lies down. */
Point lookout(const Battle& battle) {
    const Reach reach = flood(battle, battle.units.front(), MW + MH);
    std::optional<int> best;
    for (int cell = 0; cell < reach.cost.CELLS; cell++) {
        const bool canSee = reach.cost[cell] < NO_WAY && gap(cellCentre(cell), battle.goal) < LOOKS_FROM && clear(battle, cellCentre(cell), LYING_EYE, battle.goal, 1);
        if (canSee && (!best || reach.cost[cell] < reach.cost[*best])) best = cell;
    }
    return best ? cellCentre(*best) : Point(battle.goal);
}

} // namespace

Task taskFor(const Battle& battle, const BattleOrder& order) {
    const Point start = battle.units.front(), goal = battle.goal;
    Task task{{Way::Assault, {goal}}, {}, {start.x, battle.plan->area->bottom - 8}, true};
    switch (order.kind) {
        case OperationKind::Hold:
            task.band = {Way::Defend, {goal}};
            task.road = {goal.x, goal.z - ROAD_AHEAD};
            break;
        case OperationKind::Assault: task.call = Call{Call::Push, goal}; break;
        case OperationKind::Reconnaissance: task.band.places = {lookout(battle)}; break;
        default: break;
    }
    return task;
}

Battle fightItOut(const BattleOrder& order, Player player, int lastRound) {
    Battle battle = battleFor(mapOf(placeOf(order.place).map), order);
    play(battle, taskFor(battle, order), player, lastRound);
    return battle;
}
