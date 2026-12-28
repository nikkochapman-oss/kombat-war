// When an enemy has had enough. He looks round after the player's people have had their turn, and what counts is what has
// happened to him: how many of his group are left, whether the first of them still leads, whether he is hurt, has nothing left to
// fire, is alone, pinned, or has us on two sides. Poor troops need fewer reasons than good ones. The player's own people never do it.
#include <iterator>

#include "Kombat/Kit.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double AT_HAND = 80;         // metres within which somebody of ours has to stand before his eyes
constexpr double COMPANY = 30;         // metres to a comrade who gives him heart
constexpr double BROKEN = .5;          // share of a group whose loss breaks it
constexpr double BOTH_SIDES = 1.75;    // radians between two of ours, as he sees them, from which there is no way out
constexpr std::array<int, 6> REASONS = {2, 2, 3, 4, 5, 6}; // that he needs, by rank from conscripts to the elite
constexpr double CHANCE = .4, FOR_EACH_MORE = .2;

double bearing(Point from, Point to) { return math::atan2(to.x - from.x, from.z - to.z); }

/** Has he nothing left to fire from a distance? */
bool isOutOfAmmo(const Unit& unit) {
    const std::vector<const Weapon*> weapons = weaponsOf(unit);
    return std::ranges::none_of(weapons, [&](const Weapon* weapon) { return smallArmOf(*weapon) && (unit.loaded[weapon->id] > 0 || unit.ammo[weapon->id] > 0); });
}

/** Those who have him in front of them. */
std::vector<const Unit*> captorsOf(const Battle& battle, const Unit& unit) {
    std::vector<const Unit*> captors;
    for (const Unit& other : battle.units) {
        if (other.side != unit.side && isSoldier(other) && isFighting(other) && !isPinned(other) && gap(other, unit) <= AT_HAND && spotsFrom(battle, other, other, unit)) captors.push_back(&other);
    }
    return captors;
}

bool isBetween(const Unit& unit, const std::vector<const Unit*>& captors) {
    return std::ranges::any_of(captors, [&](const Unit* one) {
        return std::ranges::any_of(captors, [&](const Unit* other) { return std::abs(std::remainder(bearing(unit, *one) - bearing(unit, *other), 2 * math::HALF_TURN)) >= BOTH_SIDES; });
    });
}

/** How many of his group came, and how many of them still fight. */
struct Group {
    int came = 0, left = 0;
    bool isLed = false;
};
Group groupOf(const Battle& battle, const Unit& unit) {
    Group group;
    const auto enter = [&](const std::vector<PlannedUnit>& units) {
        group.came += static_cast<int>(std::ranges::count_if(units, [&](const PlannedUnit& planned) { return planned.band == unit.band; }));
    };
    enter(battle.plan->forces[1]);
    for (const Wave& wave : battle.plan->waves) {
        if (wave.round <= battle.turn) enter(wave.units);
    }
    for (const Unit& other : battle.units) {
        if (other.side != unit.side || other.band != unit.band || !isFighting(other) || kindOf(other).air) continue;
        group.left++;
        group.isLed |= other.id == unit.follows;
    }
    return group;
}

bool hasCompany(const Battle& battle, const Unit& unit) {
    return std::ranges::any_of(battle.units, [&](const Unit& other) { return other.id != unit.id && other.side == unit.side && isFighting(other) && !kindOf(other).air && gap(other, unit) <= COMPANY; });
}

/** Chance that he puts his hands up now. */
double despairOf(const Battle& battle, const Unit& unit) {
    const std::vector<const Unit*> captors = captorsOf(battle, unit);
    if (captors.empty()) return 0;
    const Group group = groupOf(battle, unit);
    const int reasons = (group.left <= group.came * (1 - BROKEN)) + !group.isLed + unit.isHurt + isOutOfAmmo(unit) + !hasCompany(battle, unit) + isPinned(unit) + isBetween(unit, captors);
    const int more = reasons - REASONS.at(static_cast<std::size_t>(unit.skill - CONSCRIPT));
    return more < 0 ? 0 : std::min(1.0, CHANCE + FOR_EACH_MORE * more);
}

} // namespace

void loseHope(Battle& battle, Outcome& outcome) {
    if (battle.rules != RuleSet::Pc || !battle.plan) return;
    std::vector<int> ids;
    for (const Unit& unit : battle.units) {
        if (unit.side == 1 && isSoldier(unit) && isFighting(unit)) ids.push_back(unit.id);
    }
    Action action;
    for (const int id : ids) { // one after the other, since each of them is one comrade less for the next
        Unit& unit = *findUnit(battle, id);
        const double despair = despairOf(battle, unit);
        if (despair > 0 && random(battle.rng) < despair) giveUp(battle, unit, action);
        if (battle.over) break;
    }
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

} // namespace kombat
