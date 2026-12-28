// The only thing in the game that is decided beforehand: in the first mission a burst hits one man, from a window that nobody
// has checked. It is no death sentence. He can be reached and saved like anybody else who is down, and whoever has fired is an
// enemy like any other from then on.
#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double CHECKED_WITHIN = 25; // metres from a window within which somebody of ours would have noticed
constexpr double STARTLED = 30;       // metres round the man who is hit

/** The first window that nobody of ours is near and from which he can be seen, or else the last one. */
const PlannedUnit& windowOn(const Battle& battle, const Unit& victim) {
    const std::vector<PlannedUnit>& windows = battle.plan->scriptedHit->windows;
    const auto window = std::ranges::find_if(windows, [&](const PlannedUnit& shooter) {
        const Point at = flip(shooter);
        const bool isChecked = std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == 0 && !kindOf(unit).air && gap(unit, at) < CHECKED_WITHIN; });
        return !isChecked && clear(battle, at, MAN_HEIGHT, victim, bodyOf(victim));
    });
    return window == windows.end() ? windows.back() : *window;
}

} // namespace

bool isHitOpen(const Battle& battle) {
    if (!battle.plan || !battle.plan->scriptedHit) return false;
    const auto& [round, uid, windows] = *battle.plan->scriptedHit;
    const Unit* shooter = findUnit(battle, battle.shooter);
    const auto victim = std::ranges::find(battle.casualties, uid, &Casualty::uid);
    return battle.turn < round || (shooter && isFighting(*shooter)) || (victim != battle.casualties.end() && isBleeding(*victim));
}

void strikeAsWritten(Battle& battle, Outcome& outcome) {
    if (!battle.plan || !battle.plan->scriptedHit || battle.plan->scriptedHit->round != battle.turn) return;
    const auto victim = std::ranges::find_if(battle.units, [&](const Unit& unit) { return isOurs(unit) && unit.uid == battle.plan->scriptedHit->uid; });
    if (victim == battle.units.end()) return; // something else has come first, and nobody takes his place
    Unit& shooter = addPlanned(battle, 1, windowOn(battle, *victim));
    battle.shooter = shooter.id;
    shooter.posture = Posture::Crouch;
    shooter.face = shooter.aim = directionTo(shooter, *victim);
    shooter.loud = true;
    shooter.snap = false; // this was his burst, so there is one turn in which to reach the man
    nameCrews(battle);
    Action action;
    action.events.push_back(event::HitAsWritten{victim->id, shooter.id, shooter, *victim});
    note(battle, *victim, &ServiceRecord::wounds);
    const Point at = *victim, from = shooter;
    goDown(battle, *victim, Severity::Serious, action);
    duck(battle, 0, at, from, STARTLED, action);
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

} // namespace kombat
