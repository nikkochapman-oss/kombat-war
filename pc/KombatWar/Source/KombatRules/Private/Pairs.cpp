#include "Kombat/Pairs.h"

#include "Rules.h"

namespace kombat {
namespace {

using district::Tie;

constexpr double BESIDE = 15;          // metres
constexpr double WITH_FRIEND = 1.3, WITH_OTHER = .8;        // factor on the pressure that he forgets before his turn
constexpr double SOONER = .5, LATER = 1.5;                  // factor on the metres that an enemy gets before he reacts
constexpr double IN_THE_WAY = 60;      // metres from which an enemy is a danger to somebody who cannot defend himself

bool knows(const std::vector<int>& people, const Unit& other) { return other.uid && std::ranges::find(people, *other.uid) != people.end(); }

/** Whose doing it is when this unit fires: a drone's is its pilot's. */
const Unit& authorOf(const Battle& battle, const Unit& unit) {
    const Unit* pilot = pilotOf(battle, unit);
    return pilot ? *pilot : unit;
}

bool isHelpless(const Unit& unit) { return isPinned(unit) || unit.carrying || !unit.prisoners.empty(); }

} // namespace

Tie tieTo(const Unit& unit, const Unit& other) { return knows(unit.friends, other) ? Tie::Trusts : knows(unit.grudges, other) ? Tie::DoesNotGetOn : Tie::None; }

Tie companyOf(const Battle& battle, const Unit& unit) {
    if (!isSoldier(unit)) return Tie::None;
    const auto isBeside = [&](Tie tie) {
        return std::ranges::any_of(battle.units, [&](const Unit& other) { return other.id != unit.id && other.side == unit.side && isSoldier(other) && isFighting(other) && tieTo(unit, other) == tie && gap(unit, other) <= BESIDE; });
    };
    const bool hasFriend = isBeside(Tie::Trusts);
    if (hasFriend == isBeside(Tie::DoesNotGetOn)) return Tie::None;
    return hasFriend ? Tie::Trusts : Tie::DoesNotGetOn;
}

Effects comfortFor(const Battle& battle, const Unit& unit) {
    const Tie company = companyOf(battle, unit);
    return {.recovery = company == Tie::Trusts ? WITH_FRIEND : company == Tie::DoesNotGetOn ? WITH_OTHER : 1};
}

double delayFor(const Battle& battle, const Unit& unit) {
    const Tie company = companyOf(battle, unit);
    return company == Tie::Trusts ? SOONER : company == Tie::DoesNotGetOn ? LATER : 1;
}

// ── What they have been through ──

void remember(Battle& battle, Shared::What what, int by, int to) {
    const Shared shared{what, by, to};
    if (by && to && by != to && std::ranges::find(battle.shared, shared) == battle.shared.end()) battle.shared.push_back(shared);
}

void rememberCover(Battle& battle, const Unit& unit, const Unit& foe) {
    const Unit& author = authorOf(battle, unit);
    if (!isOurs(author) || kindOf(foe).air) return;
    for (const Unit& other : battle.units) {
        if (isOurs(other) && isSoldier(other) && isHelpless(other) && gap(foe, other) <= IN_THE_WAY) remember(battle, Shared::Covered, *author.uid, *other.uid);
    }
}

void rememberScares(Battle& battle, const Unit& unit, const Action& action, std::size_t since) {
    const Unit& author = authorOf(battle, unit);
    if (!isOurs(author)) return;
    for (std::size_t i = since; i < action.events.size(); i++) {
        const event::Blast* blast = std::get_if<event::Blast>(&action.events[i]);
        if (!blast) continue;
        for (const std::list<Unit>* units : {&std::as_const(battle).units, &action.gone}) {
            for (const Unit& other : *units) {
                if (isOurs(other) && isSoldier(other) && gap(blast->at, other) < blast->rings.severe) remember(battle, Shared::NearlyHit, *author.uid, *other.uid);
            }
        }
    }
}

} // namespace kombat
