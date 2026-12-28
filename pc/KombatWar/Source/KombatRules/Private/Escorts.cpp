// People who are moved by others: casualties, and enemies who have given up. Nobody gets further than one of his helpers can take
// him in a turn, so that a chain of people does not bring him across the map. A vehicle may still take him on once, as somebody on
// his own feet can walk to it and then ride.
#include "Rules.h"

namespace kombat {
namespace {

/** Calls this for everybody whom the unit carries, looks after or has inside. */
template <typename F> void forCompany(Battle& battle, Unit& unit, F visit) {
    for (Casualty& casualty : battle.casualties) {
        if (casualty.carrier == unit.id) visit(casualty.escort);
    }
    for (const int id : unit.prisoners) {
        if (Unit* prisoner = findUnit(battle, id)) visit(prisoner->escort);
    }
    for (Unit& rider : unit.riders) {
        if (rider.hasGivenUp) visit(rider.escort);
    }
}

} // namespace

void noteEscort(Battle& battle, Unit& unit) {
    forCompany(battle, unit, [&](Escort& escort) { escort = {battle.turn, unit.id, !isSoldier(unit)}; });
}

void waitForCompany(Battle& battle, Unit& unit) {
    unit.waits = false;
    forCompany(battle, unit, [&](const Escort& escort) { unit.waits |= escort.round == battle.turn && escort.by != unit.id && (isSoldier(unit) || escort.wasRide); });
    settle(unit);
}

} // namespace kombat
