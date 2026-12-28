#include "PaperBattle.h"

#include <algorithm>

#include "District/Internals.h"

using namespace kombat;
using namespace kombat::district;

namespace {

using enum OperationKind;

constexpr int A_SOLDIER = 24;                      // what one of our regulars is worth, against 10 for one of the enemy's
constexpr int ALLY_STORMS = 25, ALLY_HOLDS = 5;    // a soldier of brigade beside us
constexpr int VEHICLE = 140;                       // that came along
constexpr int VEHICLE_COMES = 40;                  // what each of his counts more when we hold a place
constexpr int IS_READY_FOR_US = 120;               // percent of the enemy's strength when he has learned what we like to do
constexpr int STORMING = 215, HOLDING = 170;       // percent: so much stronger he has to be, or we, for an even fight
constexpr int MOST_ROCKETS = 2, MOST_DRONES = 4;   // used in one battle
constexpr std::size_t FULL_TEAM = 6;

/**
 * How the operations go that the computer has fought (kombat-battles, thousands of them), in percent. `chance`: of a rested full
 * team in one that is not about ground. There it hardly matters how many the enemy has behind his few guards. Snatch and break
 * out have no battle yet, so theirs are guesses after the raid.
 */
struct Course {
    int chance = 0;
    int hurtWon = 0, hurtLost = 0;                 // of our people
    int beatenWon = 0, beatenLost = 0;             // of the soldiers who came
    int unseen = 0, brokenOff = 0;                 // when we do not win
};
constexpr EnumArray<OperationKind, Course> COURSES = {{{
    {0, 33, 83, 41, 23, 0, 54}, {0, 26, 92, 65, 37, 0, 30}, {85, 17, 63, 9, 12, 82, 51}, {80, 17, 63, 9, 12, 82, 51}, {98, 3, 21, 2, 14, 94, 14}, {70, 32, 87, 5, 5, 60, 55}, {65, 30, 70, 10, 12, 30, 45}, {94, 6, 19, 5, 9, 80, 7}}}};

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
    for (const Person& person : order.people) might += (A_SOLDIER + 5 * skillFor(person.xp)) * (70 + person.morale * 60 / 100) / 100 * (110 - person.tiredness / 2) / 100;
    might = might * (100 + order.people.front().leadership / 3) / 100;
    if (order.stores[Supply::Ammunition] == 0) might = percentOf(80, might);
    might += std::min(rocketsIn(order.stores), MOST_ROCKETS) * 6;
    if (std::ranges::find(order.people, Speciality::Drones, &Person::speciality) != order.people.end()) might += std::min(dronesIn(order.stores), MOST_DRONES) * (isFlyingWeather(order.weather) ? 5 : 1);
    if (order.fireSupport) might += order.fireSupport->calls * (order.fireSupport->guns == Guns::Artillery ? 20 : 8);
    if (order.vehicle) might += VEHICLE;
    might = percentOf(100 + teamworkIn(order), might);
    return might + order.allies * (order.kind == Hold ? ALLY_HOLDS : ALLY_STORMS);
}

int theirMight(const BattleOrder& order) {
    Force enemy = whoComes(order);
    if (order.kind == Assault) enemy.dug = order.enemy.dug;
    enemy.hasGuns = false; // they do not reach into a battle yet
    const int might = percentOf(order.kind == Hold ? HOLDING : STORMING, mightOf(enemy) + (order.kind == Hold ? enemy.vehicles * VEHICLE_COMES : 0));
    return std::max(1, order.isExpected ? percentOf(IS_READY_FOR_US, might) : might);
}

/** Of doing what the operation is for, in percent. */
int chanceOf(const BattleOrder& order) {
    if (isBig(order.kind)) {
        const int ours = ourMight(order), theirs = theirMight(order);
        return 100 * ours * ours / (ours * ours + theirs * theirs);
    }
    int tired = 0;
    for (const Person& person : order.people) tired += person.tiredness;
    tired /= static_cast<int>(order.people.size());
    const int team = static_cast<int>(std::min(order.people.size(), FULL_TEAM) + FULL_TEAM) * 100 / static_cast<int>(2 * FULL_TEAM);
    const int chance = COURSES[order.kind].chance + teamworkIn(order) / 2 - (order.isExpected ? 10 : 0);
    return percentOf(100 - tired / 5, order.kind == Reconnaissance ? chance : percentOf(team, chance));
}

/** Whoever goes down in a battle that is lost seldom gets home. After a small operation, which leaves nobody of ours on the field, some stay behind even if it went well. */
Fate rollFate(std::uint32_t& rng, OperationKind kind, bool isWon) {
    constexpr std::array<int, 5> WON_THE_GROUND = {20, 41, 8, 31, 0}, DONE_AND_GONE = {16, 17, 3, 44, 20}, LOST = {2, 5, 1, 54, 38};
    return static_cast<Fate>(pickByWeight(rng, !isWon ? LOST : isBig(kind) ? WON_THE_GROUND : DONE_AND_GONE) + 1);
}

/** What happened to our people. The more dangerous it was, in percent, the more of them are on the list. */
std::vector<Fared> casualtiesOf(const BattleOrder& order, std::uint32_t& rng, int danger, bool isWon) {
    std::vector<Fared> casualties;
    for (const Person& person : order.people) {
        if (!happens(rng, danger)) continue;
        Fared fared{.id = person.id, .fate = rollFate(rng, order.kind, isWon)};
        const int friendId = pick(rng, order.people).id;
        if (fared.fate == Fate::Missing) fared.isAlive = happens(rng, 60);
        else if (fared.fate == Fate::Dead) fared.isBroughtOut = isWon;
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
    const Course& course = COURSES[order.kind];
    const int chance = chanceOf(order);
    const bool isBeaten = happens(rng, chance);
    const int danger = isBeaten ? within(3, course.hurtWon * (isBig(order.kind) ? 170 - chance : 100) / 100, 60) : course.hurtLost;
    result.isWon = isBeaten && (order.kind != KillOrCapture || order.isTargetThere);
    if (!isBeaten) {
        const bool doesAsTold = order.order == HoldOrder::ThenLeave && happens(rng, 60);
        result.isWithdrawn = doesAsTold || happens(rng, course.brokenOff);
        result.done = doesAsTold ? 100 : between(rng, 0, 90);
    }
    result.wasUnseen = happens(rng, isBeaten ? course.unseen : course.unseen * 2 / 3);
    result.people = casualtiesOf(order, rng, danger, isBeaten);
    for (const Sought& sought : order.sought) {
        if (result.isWon) result.people.push_back({.id = sought.id, .fate = sought.isAlive ? Fate::SeriousWound : Fate::Dead});
    }

    const int beaten = isBeaten ? course.beatenWon : course.beatenLost;
    for (int i = 0; i < whoComes(order).soldiers; i++) result.soldiersLost += happens(rng, beaten);
    result.vehiclesLost = isBeaten && isBig(order.kind) ? order.enemy.vehicles : 0;
    result.dronesLost = isBeaten && isBig(order.kind) ? order.enemy.drones : 0;
    result.alliesLost = percentOf(order.kind == Hold ? 15 : isBeaten ? 30 : 87, order.allies);
    use(result.used, order.stores, {Supply::Ammunition}, isBig(order.kind) || !isBeaten ? between(rng, 1, 2) : between(rng, 0, 1));
    use(result.used, order.stores, {Supply::M72, Supply::Rpg7, Supply::Javelin}, between(rng, 0, isBig(order.kind) ? MOST_ROCKETS : 1));
    use(result.used, order.stores, {Supply::HomeMadeFpv, Supply::RadioFpv, Supply::FibreFpv}, between(rng, 0, MOST_DRONES));
    if (order.kind == Hold) use(result.used, order.stores, {Supply::Mortar60Rounds}, 3);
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
