#include "Rules.h"

namespace kombat {
namespace {

std::string_view pickFrom(std::uint32_t& dice, std::span<const std::string_view> list) { return list[static_cast<std::size_t>(random(dice) * static_cast<double>(list.size()))]; }

/** A name that is not in `taken` yet, and is from now on. */
std::string newName(std::uint32_t& dice, Faction faction, std::set<std::string>& taken) {
    const NameLists& names = namesOf(faction);
    for (;;) {
        std::string name(pickFrom(dice, names.first));
        name += ' ';
        name += pickFrom(dice, names.last);
        if (taken.insert(name).second) return name;
    }
}

/** Traits that are of any use to a kind of unit. */
std::vector<Trait> traitsFor(const UnitKind& kind) {
    const bool isArmed = !(kind.drones ? kindOf(kind.drones->kind) : kind).weapons.empty();
    std::vector<Trait> traits = {Trait::Eyes, Trait::Legs, Trait::Calm};
    if (isArmed) traits.push_back(Trait::Aim);
    if (!kind.inf) traits.push_back(Trait::Out);
    return traits;
}

const Hero* heroFor(Faction faction, KindId kind) {
    const auto hero = std::ranges::find_if(heroes(), [&](const Hero& other) { return other.faction == faction && other.kind == kind; });
    return hero == heroes().end() ? nullptr : &*hero;
}

void remember(Battle& battle, const Unit& unit, std::size_t man) {
    if (man < unit.crew.size()) battle.fallen.push_back({unit.side, unit.kind, unit.crew[man], kindOf(unit).jobs[man]});
}

} // namespace

const Hero* heroOf(std::string_view name) {
    const auto hero = std::ranges::find(heroes(), name, &Hero::name);
    return hero == heroes().end() ? nullptr : &*hero;
}

const Hero& hunter() { return *heroFor(Faction::RU, KindId::T90); }

// ── Putting a crew together ──

NewCrew fillCrew(std::uint32_t& dice, Faction faction, KindId kind, std::set<std::string>& taken, std::vector<std::string> crew, std::optional<Trait> trait) {
    const std::size_t size = kindOf(kind).jobs.size();
    if (crew.size() > size) crew.resize(size);
    if (const Hero* hero = heroFor(faction, kind); hero && crew.empty() && taken.emplace(hero->name).second) {
        crew.emplace_back(hero->name);
        trait = hero->trait;
    }
    while (crew.size() < size) crew.push_back(newName(dice, faction, taken));
    if (!trait) {
        const std::vector<Trait> traits = traitsFor(kindOf(kind));
        trait = traits[static_cast<std::size_t>(random(dice) * static_cast<double>(traits.size()))];
    }
    return {std::move(crew), trait};
}

void nameCrews(Battle& battle) {
    std::uint32_t dice = battle.seed ^ 0x5EED; // dice of their own, so that a name never changes the course of a battle
    std::set<std::string> taken;
    if (battle.plan) taken.insert(battle.plan->absent.begin(), battle.plan->absent.end());
    for (const Unit& unit : battle.units) taken.insert(unit.crew.begin(), unit.crew.end());
    for (const Fallen& dead : battle.fallen) taken.insert(dead.name);
    for (const Escaped& crew : battle.escaped) taken.insert(crew.crew.begin(), crew.crew.end());
    for (Unit& unit : battle.units) {
        if (!unit.crew.empty() || kindOf(unit).jobs.empty()) continue;
        auto [crew, trait] = fillCrew(dice, battle.sides[static_cast<std::size_t>(unit.side)], unit.kind, taken);
        unit.crew = std::move(crew);
        unit.trait = trait;
    }
}

// ── What they are good for ──

double moveOf(const Unit& unit) {
    const bool isFlown = kindOf(unit).drones.has_value(); // what makes drones fly further does not make their pilots walk faster
    return math::round(kindOf(unit).move * (unit.trait == Trait::Legs ? 1 + LEGS_BONUS : 1) * (isFlown ? 1 : unit.boost.move));
}

double handsOf(const Unit& unit) { return rankAt(unit.skill).aim * unit.boost.aim + (unit.trait == Trait::Aim ? AIM_BONUS : 0) - (unit.relief ? RELIEF_AIM : 0); }

bool losesHeart(const Unit& unit) {
    const auto up = static_cast<std::size_t>(alive(unit));
    return unit.skill < REGULAR && !unit.men.empty() && !kindOf(unit).team && up * 2 <= unit.men.size();
}

// ── Losing them ──

/** With the leader goes what he was good at; in a small team somebody has to take his place. */
void fall(Battle& battle, Unit& unit, std::size_t man) {
    unit.men[man].hp = 0;
    remember(battle, unit, man);
    if (man != 0) return;
    const auto loseLeader = [&](Unit& loser) {
        loser.trait.reset();
        if (kindOf(unit).team) loser.relief = true;
    };
    loseLeader(unit);
    if (Unit* drone = droneOf(battle, unit)) loseLeader(*drone);
}

void abandon(Battle& battle, const Unit& unit, Action& action) {
    if (unit.crew.empty()) return;
    event::Crew result{unit, unit.side, {}, {}};
    bool leaderIsOut = false;
    for (std::size_t man = 0; man < unit.crew.size(); man++) {
        const bool isOut = unit.trait == Trait::Out || random(battle.rng) < CREW_ESCAPE;
        (isOut ? result.out : result.lost).push_back(unit.crew[man]);
        if (isOut && man == 0) leaderIsOut = true;
        if (!isOut) remember(battle, unit, man);
    }
    if (!result.out.empty()) battle.escaped.push_back({unit.side, unit.uid, result.out, leaderIsOut ? unit.trait : std::nullopt});
    action.events.push_back(std::move(result));
}

} // namespace kombat
