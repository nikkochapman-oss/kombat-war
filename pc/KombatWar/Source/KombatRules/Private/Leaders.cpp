#include "Kombat/Leaders.h"

#include <ranges>

#include "Kombat/Weather.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double NEAR_LEADER = 30;                            // metres within which he is heard and seen
constexpr double BY_RADIO = .5;                               // share of his grip that the radio carries
constexpr double ORDINARY = .4, BY_RANK = .12, BY_TRAIT = .1; // authority of a regular, and what adds to it
constexpr double TRUE_LEADER = .8, OUTSTANDING = .9;          // authority from which those beside him cannot bear to lose him
constexpr std::ptrdiff_t MOST_RUN = 2;                        // people off the leash at the same time. The others hold each other back
constexpr double OBEYED = .5;                                 // authority that is enough to call somebody back for good
constexpr double IN_HAND = .5;                                // grip under which people behave

double earshotIn(const Battle& battle) { return NEAR_LEADER * detailsOf(battle.conditions.weather).hearing; }

/** Beside each other, or both with a radio that no jammer drowns. */
bool canHear(const Battle& battle, const Unit& leader, const Unit& unit) {
    return gap(leader, unit) <= earshotIn(battle) || (isOnRadio(battle, leader) && isOnRadio(battle, unit));
}

bool isUnder(const Unit& leader, const Unit& unit) {
    return leader.leads && isFighting(leader) && isSoldier(unit) && leader.id != unit.id && leader.side == unit.side && leader.isAllied == unit.isAllied;
}

Guidance guidanceFrom(const Battle& battle, const Unit& leader, const Unit& unit) {
    const bool isNear = gap(leader, unit) <= earshotIn(battle);
    Guidance guidance{leader.id, isNear, authorityOf(leader), {}};
    for (const SoldierTrait trait : traitsIn(leader.traits)) {
        const Leading& leading = detailsOf(trait).leading;
        guidance.grip += leading.grip;
        guidance.help = guidance.help * (isNear ? leading.near : leading.byRadio);
    }
    guidance.grip = std::clamp(guidance.grip * (isNear ? 1 : BY_RADIO) * ownFactor(unit, &Effects::listens), 0.0, 1.0);
    return guidance;
}

std::ptrdiff_t placeInOrder(const Battle& battle, const Unit& unit) { return std::ranges::find(battle.order, unit.id, &Entry::id) - battle.order.begin(); }

} // namespace

double authorityOf(const Unit& unit) {
    if (!unit.leads) return 0;
    const std::vector<SoldierTrait> traits = traitsIn(unit.traits);
    const auto helpful = std::ranges::count_if(traits, [](SoldierTrait trait) { return detailsOf(trait).leading.isLeading; });
    return std::clamp(ORDINARY + BY_RANK * unit.skill + BY_TRAIT * static_cast<double>(helpful), 0.0, 1.0);
}

bool isInHand(const Unit& unit) { return unit.guidance.grip >= IN_HAND; }

void guide(Battle& battle) {
    if (battle.rules != RuleSet::Pc) return;
    for (Unit& unit : battle.units) {
        if (!isSoldier(unit)) continue;
        Guidance best;
        for (const Unit& leader : battle.units) {
            if (!isUnder(leader, unit) || !canHear(battle, leader, unit)) continue;
            const Guidance guidance = guidanceFrom(battle, leader, unit);
            if (!best.leader || guidance.grip > best.grip) best = guidance;
        }
        unit.guidance = best;
        unit.guidance.help = best.help * comfortFor(battle, unit);
        settle(unit); // some walk faster with him beside them
    }
}

// ── Off the leash ──

bool isOffTheLeash(const Unit& unit) { return unit.wild > 0; }

namespace {

/** Turns for which losing him makes somebody run wild, or 0. */
int turnsWithout(const Battle& battle, const Unit& fallen, const Unit& unit) {
    const double authority = authorityOf(fallen);
    const bool sawItsLeaderFall = isUnder(fallen, unit) && !has(unit, SoldierTrait::LoneWolf) && gap(fallen, unit) <= NEAR_LEADER;
    if (sawItsLeaderFall && authority >= TRUE_LEADER) return authority >= OUTSTANDING ? 4 : 3;
    return isCloseTo(unit, fallen) && canHear(battle, fallen, unit) ? 2 : 0;
}

/** Other leaders keep their heads, and whoever has a friend on his shoulders, a prisoner or a drone in the air stays with that. */
bool couldRun(const Battle& battle, const Unit& fallen, const Unit& unit) {
    return unit.id != fallen.id && isOurs(unit) && isSoldier(unit) && isFighting(unit) && !unit.leads && !unit.carrying && unit.prisoners.empty() && !isOffTheLeash(unit) && !isFlying(battle, unit);
}

} // namespace

bool isCloseTo(const Unit& unit, const Unit& other) { return other.uid && std::ranges::find(unit.friends, *other.uid) != unit.friends.end(); }

void lose(Battle& battle, const Unit& fallen, Action& action) {
    if (!isOurs(fallen)) return;
    std::vector<Unit*> stricken;
    for (Unit& unit : battle.units) {
        if (couldRun(battle, fallen, unit) && turnsWithout(battle, fallen, unit) > 0) stricken.push_back(&unit);
    }
    std::ranges::stable_sort(stricken, {}, [&](const Unit* unit) { return std::pair(!isCloseTo(*unit, fallen), gap(*unit, fallen)); });
    const std::ptrdiff_t room = MOST_RUN - std::ranges::count_if(battle.units, isOffTheLeash);
    for (Unit* unit : stricken | std::views::take(std::max<std::ptrdiff_t>(room, 0))) {
        unit->wild = turnsWithout(battle, fallen, *unit);
        unit->pressure = 0;
        unit->sector.reset();
        action.events.push_back(event::OffTheLeash{unit->id, unit->wild});
    }
}

Refusal whyNoCallingBack(const Battle& battle, const Unit& leader, const Unit& soldier) {
    if (!isUnder(leader, soldier) || !isOffTheLeash(soldier)) return Refusal::NotNow;
    if (!canHear(battle, leader, soldier)) return Refusal::TooFarAway;
    if (leader.points < leader.allotted) return Refusal::NeedsWholeTurn;
    return placeInOrder(battle, leader) < placeInOrder(battle, soldier) ? Refusal::Allowed : Refusal::ActsTooLate;
}

std::optional<Outcome> doCallBack(Battle& battle, Unit& leader, Unit& soldier) {
    if (battle.over || !isActive(battle, leader) || whyNoCallingBack(battle, leader, soldier) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::CallBack{leader.id, soldier.id});
    pay(leader, leader.points);
    if (authorityOf(leader) >= OBEYED) {
        soldier.wild = 0;
    } else {
        soldier.wild = (soldier.wild + 1) / 2;
        pay(soldier, soldier.points);
    }
    return Outcome{{event::CalledBack{soldier.id, leader.id, soldier.wild}}};
}

} // namespace kombat
