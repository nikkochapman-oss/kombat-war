#include <numeric>

#include "Rules.h"

namespace kombat {
namespace {

// How far a wound, or somebody else's job, takes a regular from doing it properly.
constexpr double LIGHTLY_HURT = .35, SERIOUSLY_HURT = .8, WRONG_SEAT = .35, UNTRAINED = .7;
constexpr double WORST_ON_DUTY = .9;
constexpr double WITHOUT_SIGHTS = .45; // share of its aim that a vehicle keeps when they are smashed
constexpr double SHAKY_AIM = .55; // share of its aim that a weapon loses at worst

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

bool isAt(const Unit& unit, std::size_t job) { return unit.seats[job] < unit.wounds.size() && unit.wounds[unit.seats[job]] != Wound::Dead; }

/** How much whoever sits there gets wrong. Experience keeps people going, and has taught them each other's jobs. */
double troubleIn(const Unit& unit, std::size_t job) {
    if (!isAt(unit, job)) return 1;
    const std::size_t man = unit.seats[job];
    const double hurt = unit.wounds[man] == Wound::Serious ? SERIOUSLY_HURT : unit.wounds[man] == Wound::Light ? LIGHTLY_HURT : 0;
    const bool isOwnJob = stationNamed(kindOf(unit).jobs[man]) == stationNamed(kindOf(unit).jobs[job]);
    const double strange = unit.isTaken ? (knowsJob(unit, job) ? 0 : UNTRAINED) : isOwnJob ? 0 : WRONG_SEAT;
    return std::min(WORST_ON_DUTY, (hurt + strange) * rankAt(unit.skill).shock);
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

NewCrew fillCrew(std::uint32_t& dice, Faction faction, const UnitKind& kind, std::set<std::string>& taken, std::vector<std::string> crew, std::optional<Trait> trait) {
    const std::size_t size = kind.jobs.size();
    if (crew.size() > size) crew.resize(size);
    if (const Hero* hero = heroFor(faction, kind.id); hero && crew.empty() && taken.emplace(hero->name).second) {
        crew.emplace_back(hero->name);
        trait = hero->trait;
    }
    while (crew.size() < size) crew.push_back(newName(dice, faction, taken));
    if (!trait) {
        const std::vector<Trait> traits = traitsFor(kind);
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
        if (!unit.crew.empty() || kindOf(unit).jobs.empty() || unit.isParked || unit.isTaken) continue;
        auto [crew, trait] = fillCrew(dice, battle.sides[static_cast<std::size_t>(unit.side)], kindOf(unit), taken);
        unit.crew = std::move(crew);
        if (!isSoldier(unit)) unit.trait = trait; // a soldier has traits of his own
    }
}

// ── What they are good for ──

double moveOf(const Unit& unit) {
    const bool isFlown = kindOf(unit).drones.has_value(); // what makes drones fly further does not make their pilots walk faster
    return math::round(kindOf(unit).move * (unit.trait == Trait::Legs ? 1 + LEGS_BONUS : 1) * (isFlown ? 1 : unit.boost.move) * paceOf(unit));
}

double handsOf(const Unit& unit) { return rankAt(unit.skill).aim * unit.boost.aim + (unit.trait == Trait::Aim ? AIM_BONUS : 0) - (unit.relief ? RELIEF_AIM : 0); }


Station stationNamed(std::string_view job) {
    if (job == "Gunner") return Station::Gun;
    if (job == "Loader") return Station::Load;
    return job == "Driver" ? Station::Drive : Station::Command;
}

double troubleAt(const Unit& unit, Station station) {
    double least = 1;
    bool hasJob = false;
    for (std::size_t job = 0; job < unit.seats.size(); job++) {
        if (stationNamed(kindOf(unit).jobs[job]) != station) continue;
        hasJob = true;
        least = std::min(least, troubleIn(unit, job));
    }
    return hasJob ? least : 0;
}

bool isManned(const Unit& unit, Station station) { return troubleAt(unit, station) < 1; }
bool isUnmanned(const Unit& unit) { return !unit.seats.empty() && !isManned(unit, Station::Drive) && !isManned(unit, Station::Gun); }

Station stationOf(const Unit& unit, const Weapon& weapon) {
    const bool isCommanders = weapon.id == WeaponId::Hmg || weapon.clouds > 0;
    return isCommanders && stationNamed(kindOf(unit).jobs[0]) == Station::Command ? Station::Command : Station::Gun;
}

double steadinessOf(const Unit& unit, const Weapon& weapon) {
    if (unit.seats.empty()) return 1;
    return (1 - SHAKY_AIM * troubleAt(unit, stationOf(unit, weapon))) * (unit.faults[Fault::Sights] ? WITHOUT_SIGHTS : 1);
}

// ── Seats ──

void takeSeats(Unit& unit, std::size_t people) {
    const std::size_t jobs = kindOf(unit).jobs.size();
    unit.wounds.assign(jobs, Wound::None);
    for (std::size_t man = people; man < jobs; man++) unit.wounds[man] = Wound::Dead;
    unit.seats.resize(jobs);
    std::iota(unit.seats.begin(), unit.seats.end(), std::size_t{0});
}

Refusal whyNoSwap(const Unit& unit, std::size_t from, std::size_t to) {
    if (from == to || std::max(from, to) >= unit.seats.size() || (!isAt(unit, from) && !isAt(unit, to))) return Refusal::NoSuchSeat;
    return unit.main ? Refusal::Allowed : Refusal::ActionUsed;
}

std::optional<Outcome> doSwap(Battle& battle, Unit& unit, std::size_t from, std::size_t to) {
    if (battle.over || !isActive(battle, unit) || whyNoSwap(unit, from, to) != Refusal::Allowed) return std::nullopt;
    std::swap(unit.seats[from], unit.seats[to]);
    unit.main = unit.bonus = false;
    unit.left = 0;
    battle.orders.push_back(order::Swap{unit.id, from, to});
    return Outcome{{event::Swapped{unit.id}}};
}

// ── Getting hurt inside ──

namespace {

Wound rollWound(Battle& battle, bool isHeavy) {
    const double roll = random(battle.rng);
    const auto [light, serious] = isHeavy ? std::pair{.3, .65} : std::pair{.55, .85};
    return roll < light ? Wound::Light : roll < serious ? Wound::Serious : Wound::Dead;
}

void hurtCrewman(Battle& battle, Unit& unit, std::size_t man, Wound fresh, Action& action) {
    Wound& wound = unit.wounds[man];
    wound = wound == Wound::Light && fresh == Wound::Light ? Wound::Serious : std::max(wound, fresh);
    action.events.push_back(event::CrewHit{unit.id, man, man < unit.crew.size() ? unit.crew[man] : "", kindOf(unit).jobs[man], wound == Wound::Dead, wound == Wound::Serious});
    if (wound != Wound::Dead) return;
    remember(battle, unit, man);
    if (man == 0) unit.trait.reset();
}

/** Poor troops run when one of them is badly hit. */
bool panics(Battle& battle, const Unit& unit) {
    const double chance = rankAt(unit.skill).panic;
    return chance > 0 && random(battle.rng) < chance;
}

/** The crew and the squad inside leave a vehicle that still works. It stays behind, and nobody uses it again. */
void flee(Battle& battle, Unit& unit, Action& action) {
    action.events.push_back(event::Abandoned{unit.id, unit.kind, unit.side, unit});
    battle.wrecks.push_back({unit, unit.kind, unit.face});
    while (!unit.riders.empty()) {
        Unit& squad = unit.riders.front();
        placeSquad(*battle.map, squad, unit, squad.face, Shape::Cover);
        action.events.push_back(event::Bailed{squad.id, squad.side, unit, alive(squad)});
        transfer(unit.riders, squad, battle.units);
    }
    transfer(battle.units, unit, action.gone);
}

} // namespace

void hurtInside(Battle& battle, Unit& unit, Plate plate, bool isHeavy, Action& action) {
    if (unit.isTaken) return hurtAboard(battle, unit, plate, action);
    std::vector<std::size_t> crew, squad;
    for (std::size_t man = 0; man < unit.wounds.size(); man++) {
        if (unit.wounds[man] != Wound::Dead) crew.push_back(man);
    }
    Unit* riders = unit.riders.empty() || plate == Plate::Front ? nullptr : &unit.riders.front(); // the crew sits in front
    if (riders) {
        for (std::size_t man = 0; man < riders->men.size(); man++) {
            if (riders->men[man].hp > 0) squad.push_back(man);
        }
    }
    if (crew.empty()) return;
    const auto who = static_cast<std::size_t>(random(battle.rng) * static_cast<double>(crew.size() + squad.size()));
    const Wound fresh = rollWound(battle, isHeavy);
    if (who >= crew.size()) {
        wound(battle, *riders, fresh == Wound::Light ? 35 : fresh == Wound::Serious ? 70 : 100, action, squad[who - crew.size()]);
        if (!alive(*riders)) transfer(unit.riders, *riders, action.gone);
        return;
    }
    hurtCrewman(battle, unit, crew[who], fresh, action);
    const bool isAnyoneLeft = std::ranges::any_of(unit.wounds, [](Wound other) { return other != Wound::Dead; });
    if (!isAnyoneLeft) destroy(battle, unit, action);
    else if (fresh != Wound::Light) startPanic(battle, unit, action);
}

void startPanic(Battle& battle, Unit& unit, Action& action) {
    if (!unit.isParked && !unit.isTaken && panics(battle, unit)) flee(battle, unit, action);
}

void killInside(Battle& battle, Unit& unit, double share, Action& action) {
    if (unit.isTaken) return tearAboard(battle, unit, share, action);
    for (std::size_t man = 0; man < unit.wounds.size(); man++) {
        if (unit.wounds[man] == Wound::Dead || random(battle.rng) >= share) continue;
        unit.wounds[man] = Wound::Dead;
        remember(battle, unit, man);
        if (man == 0) unit.trait.reset();
    }
    for (Unit& squad : unit.riders) {
        for (std::size_t man = 0; man < squad.men.size(); man++) {
            if (squad.men[man].hp > 0 && random(battle.rng) < share) fall(battle, squad, man);
        }
    }
}

// ── Keeping their heads ──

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
        if (man < unit.wounds.size() && unit.wounds[man] == Wound::Dead) continue; // was lost before
        const bool isOut = unit.trait == Trait::Out || random(battle.rng) < CREW_ESCAPE;
        (isOut ? result.out : result.lost).push_back(unit.crew[man]);
        if (isOut && man == 0) leaderIsOut = true;
        if (!isOut) remember(battle, unit, man);
    }
    if (!result.out.empty()) battle.escaped.push_back({unit.side, unit.uid, result.out, leaderIsOut ? unit.trait : std::nullopt});
    action.events.push_back(std::move(result));
}

} // namespace kombat
