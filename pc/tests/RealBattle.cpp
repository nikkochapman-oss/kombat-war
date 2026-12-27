#include "RealBattle.h"

#include "Kombat/District/Places.h"
#include "Maps.h"

using namespace kombat;
using namespace kombat::district;

namespace {

constexpr double LOOKS_FROM = 100; // metres short of the place

Point towards(Point from, Point to, double short_of) {
    const double share = std::max(0.0, 1 - short_of / std::max(1.0, gap(from, to)));
    return {from.x + (to.x - from.x) * share, from.z + (to.z - from.z) * share};
}

} // namespace

Task taskFor(const Battle& battle, const BattleOrder& order) {
    const Point start = battle.units.front(), goal = battle.goal;
    Task task{{Way::Assault, {goal}}, {}, {start.x, battle.plan->area->bottom - 8}, true};
    switch (order.kind) {
        case OperationKind::Hold: task.band = {Way::Defend, {goal}}; break;
        case OperationKind::Assault: task.call = Call{Call::Push, goal}; break;
        case OperationKind::Reconnaissance: task.band.places = {towards(start, goal, LOOKS_FROM)}; break;
        default: break;
    }
    return task;
}

Battle fightItOut(const BattleOrder& order, Player player, int lastRound) {
    Battle battle = battleFor(mapOf(placeOf(order.place).map), order);
    play(battle, taskFor(battle, order), player, lastRound);
    return battle;
}
