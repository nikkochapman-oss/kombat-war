// The only thing in the game that is decided beforehand: in the first mission a burst hits one man, from a window that nobody
// has checked. It is no death sentence. He can be reached and saved like anybody else who is down.
#include <iterator>

#include "Rules.h"

namespace kombat {

void strikeAsWritten(Battle& battle, Outcome& outcome) {
    if (!battle.plan || !battle.plan->scriptedHit || battle.plan->scriptedHit->round != battle.turn) return;
    const auto [round, uid, from] = *battle.plan->scriptedHit;
    const auto victim = std::ranges::find_if(battle.units, [&, who = uid](const Unit& unit) { return isOurs(unit) && unit.uid == who; });
    if (victim == battle.units.end()) return; // something else has come first, and nobody takes his place
    Action action;
    action.events.push_back(event::HitAsWritten{victim->id, from, *victim});
    note(battle, *victim, &ServiceRecord::wounds);
    goDown(battle, *victim, Severity::Serious, action);
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

} // namespace kombat
