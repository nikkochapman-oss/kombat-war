#include "Kombat/Leaders.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double NEAR_LEADER = 30;                            // metres within which he is heard and seen
constexpr double BY_RADIO = .5;                               // share of his grip that the radio carries
constexpr double ORDINARY = .4, BY_RANK = .12, BY_TRAIT = .1; // authority of a regular, and what adds to it
constexpr double REALLY_GOOD = .7, OUTSTANDING = .85;         // authority from which his people cannot bear to lose him
constexpr double OBEYED = .5;                                 // authority that is enough to call somebody back for good
constexpr double IN_HAND = .5;                                // grip under which people behave

/** Beside each other, or both with a radio. */
bool canHear(const Unit& leader, const Unit& unit) { return gap(leader, unit) <= NEAR_LEADER || (leader.gear[Item::Radio] && unit.gear[Item::Radio]); }

bool isUnder(const Unit& leader, const Unit& unit) {
    return leader.leads && isFighting(leader) && isSoldier(unit) && leader.id != unit.id && leader.side == unit.side && leader.isAllied == unit.isAllied;
}

Guidance guidanceFrom(const Unit& leader, const Unit& unit) {
    const bool isNear = gap(leader, unit) <= NEAR_LEADER;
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
            if (!isUnder(leader, unit) || !canHear(leader, unit)) continue;
            const Guidance guidance = guidanceFrom(leader, unit);
            if (!best.leader || guidance.grip > best.grip) best = guidance;
        }
        unit.guidance = best;
        settle(unit); // some walk faster with him beside them
    }
}

// ── Off the leash ──

bool isOffTheLeash(const Unit& unit) { return unit.wild > 0; }

void loseLeader(Battle& battle, const Unit& leader, Action& action) {
    const double authority = authorityOf(leader);
    if (!isOurs(leader) || authority < REALLY_GOOD) return;
    for (Unit& unit : battle.units) {
        const bool wasHis = isUnder(leader, unit) && !unit.leads && !has(unit, SoldierTrait::LoneWolf);
        if (!wasHis || unit.carrying || isFlying(battle, unit)) continue; // whoever has a friend on his shoulders or a drone in the air stays with that
        unit.wild = authority >= OUTSTANDING ? 4 : 3;
        unit.pressure = 0;
        unit.sector.reset();
        action.events.push_back(event::OffTheLeash{unit.id, unit.wild});
    }
}

Refusal whyNoCallingBack(const Battle& battle, const Unit& leader, const Unit& soldier) {
    if (!isUnder(leader, soldier) || !isOffTheLeash(soldier)) return Refusal::NotNow;
    if (!canHear(leader, soldier)) return Refusal::TooFarAway;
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
