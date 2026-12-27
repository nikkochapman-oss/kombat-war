#include "PaperBattle.h"

#include <algorithm>

#include "District/Internals.h"

using namespace kombat;
using namespace kombat::district;

namespace {

using enum OperationKind;

constexpr int PLAYER_IS_CLEVER = 24;               // what a soldier led by a player is worth, against 10 for one of the enemy's
constexpr int IS_READY_FOR_US = 120;                // percent of the enemy's strength when he has learned what we like to do
constexpr int MOST_ROCKETS = 3, MOST_DRONES = 4;   // used in one battle

/** Share of the enemy's strength that has to be beaten for each kind of operation, in percent. */
constexpr EnumArray<OperationKind, int> IN_THE_WAY = {{{100, 85, 60, 50, 25, 55, 80, 80}}};

int rocketsIn(const Stores& stores) { return stores[Supply::Rpg7] + stores[Supply::M72] + stores[Supply::Javelin]; }
int dronesIn(const Stores& stores) { return stores[Supply::HomeMadeFpv] + stores[Supply::RadioFpv] + stores[Supply::FibreFpv]; }

/** What a team that has learned to work together is worth in this battle, in percent. */
int teamworkIn(const BattleOrder& order) {
    const auto are = [&](TeamTrait trait) { return std::ranges::find(order.teamTraits, trait) != order.teamTraits.end(); };
    return (are(TeamTrait::OwnsTheNight) && order.isNight ? 15 : 0) + (are(TeamTrait::Ghosts) && !isBig(order.kind) ? 10 : 0) + (are(TeamTrait::BridgeHolders) && order.kind == Hold ? 10 : 0) + (are(TeamTrait::DroneHunters) && order.enemy.drones ? 5 : 0)
        - (are(TeamTrait::WornThin) ? 10 : 0);
}

int ourMight(const BattleOrder& order) {
    int might = 0;
    for (const Person& person : order.people) might += (PLAYER_IS_CLEVER + 5 * skillFor(person.xp)) * (70 + person.morale * 60 / 100) / 100 * (110 - person.tiredness / 2) / 100;
    might = might * (100 + order.people.front().leadership / 3) / 100;
    if (order.stores[Supply::Ammunition] == 0) might = percentOf(60, might);
    might += std::min(rocketsIn(order.stores), MOST_ROCKETS) * 6;
    might += std::min(dronesIn(order.stores), MOST_DRONES) * (isFlyingWeather(order.weather) ? 10 : 3);
    if (order.stores[Supply::Mortar60] && order.stores[Supply::Mortar60Rounds]) might += 10;
    if (order.fireSupport) might += order.fireSupport->calls * (order.fireSupport->guns == Guns::Artillery ? 20 : 8);
    if (order.vehicle) might += 30;
    might = percentOf(100 + teamworkIn(order), might);
    return (might + order.allies * 8) * (10 + static_cast<int>(order.works)) / 10;
}

int theirMight(const BattleOrder& order) {
    Force enemy = order.enemy;
    if (!isFlyingWeather(order.weather)) enemy.drones /= 2;
    int might = percentOf(IN_THE_WAY[order.kind], mightOf(enemy));
    if (order.kind != Hold && (order.isNight || order.weather == Weather::Fog)) might = percentOf(85, might);
    if (order.isExpected) might = percentOf(IS_READY_FOR_US, might);
    return std::max(might, 1);
}

Fate rollFate(std::uint32_t& rng) {
    constexpr int WEIGHTS[] = {50, 32, 7, 11};
    return static_cast<Fate>(pickByWeight(rng, WEIGHTS) + 1);
}

/** What happened to our people. The more dangerous it was, in percent, the more of them are on the list. */
std::vector<Fared> casualtiesOf(const BattleOrder& order, std::uint32_t& rng, int danger, bool isWon) {
    std::vector<Fared> casualties;
    for (const Person& person : order.people) {
        if (!happens(rng, danger)) continue;
        Fared fared{.id = person.id, .fate = rollFate(rng)};
        const int friendId = pick(rng, order.people).id;
        if (fared.fate == Fate::SeriousWound && !isWon && happens(rng, 20)) fared = {.id = person.id, .fate = Fate::Missing, .isAlive = happens(rng, 60)};
        else if (fared.fate == Fate::SeriousWound && friendId != person.id) fared.savedBy = friendId;
        casualties.push_back(fared);
    }
    return casualties;
}

/** Takes from the first that there is. */
void use(Stores& used, const Stores& stores, std::initializer_list<Supply> items, int number) {
    for (const Supply item : items) {
        const int taken = std::min(number, stores[item]);
        used[item] += taken;
        number -= taken;
    }
}

Prisoner somebody(std::uint32_t& rng) { return {static_cast<PrisonerRank>(between(rng, 0, 2)), static_cast<PrisonerRole>(between(rng, 0, 2)), static_cast<PrisonerNature>(between(rng, 0, 3))}; }

} // namespace

BattleResult fightOnPaper(const BattleOrder& order) {
    std::uint32_t rng = order.seed;
    BattleResult result;
    const int ours = ourMight(order), theirs = theirMight(order);
    const bool isBeaten = happens(rng, 100 * ours * ours / (ours * ours + theirs * theirs));
    const int danger = within(5, 38 * theirs / ours, 70) + (isBeaten ? 0 : 10);
    result.isWon = isBeaten && (order.kind != KillOrCapture || order.isTargetThere);
    if (!isBeaten) {
        const bool doesAsTold = order.order == HoldOrder::ThenLeave && happens(rng, 60);
        result.isWithdrawn = doesAsTold || happens(rng, 50);
        result.done = doesAsTold ? 100 : between(rng, 0, 90);
    }
    result.wasUnseen = !isBig(order.kind) && isBeaten && happens(rng, order.isNight ? 60 : 35);
    result.people = casualtiesOf(order, rng, danger, isBeaten);
    if (order.sought && result.isWon) result.people.push_back({.id = *order.sought, .fate = order.isSoughtAlive ? Fate::SeriousWound : Fate::Dead});

    const int hit = percentOf(isBeaten ? between(rng, 50, 90) : between(rng, 15, 45), order.enemy.soldiers);
    result.soldiersLost = isBig(order.kind) ? hit : hit / 3;
    result.vehiclesLost = isBeaten && isBig(order.kind) ? order.enemy.vehicles : 0;
    result.dronesLost = isBeaten && isBig(order.kind) ? order.enemy.drones : 0;
    result.alliesLost = percentOf(danger, order.allies) / 2;
    use(result.used, order.stores, {Supply::Ammunition}, 2);
    use(result.used, order.stores, {Supply::M72, Supply::Rpg7, Supply::Javelin}, between(rng, 0, MOST_ROCKETS));
    use(result.used, order.stores, {Supply::HomeMadeFpv, Supply::RadioFpv, Supply::FibreFpv}, between(rng, 1, MOST_DRONES));
    use(result.used, order.stores, {Supply::Mortar60Rounds}, 3);
    if (order.vehicle && !happens(rng, danger)) result.vehicleCondition = std::max(0, order.vehicle->condition - between(rng, 5, 30));
    if (result.vehiclesLost && happens(rng, 15)) result.taken.push_back({0, KindId::Btr, between(rng, 20, 70)});

    const int prisoners = !result.isWon ? 0 : order.kind == Snatch ? 1 : isBig(order.kind) ? between(rng, 0, 2) : 0;
    for (int i = 0; i < prisoners; i++) result.prisoners.push_back(somebody(rng));
    if (order.kind == KillOrCapture && result.isWon) {
        result.target = happens(rng, 50) ? TargetFate::Captured : TargetFate::Killed;
        if (result.target == TargetFate::Captured) result.prisoners.push_back({PrisonerRank::Officer, PrisonerRole::Staff, static_cast<PrisonerNature>(between(rng, 0, 3))});
    }
    if (order.reporter) result.isReporterHurt = happens(rng, danger * static_cast<int>(*order.reporter) / 3);
    if (order.neighbour) result.calls.push_back({happens(rng, 60), happens(rng, 60), happens(rng, 50)});
    return result;
}
