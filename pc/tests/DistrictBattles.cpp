// How do the operations of the campaign go when they are fought, and does the paper battle come near that?
//   kombat-battles [battles of each row = 40] [only this kind: hold, assault, raid ...]
//
// Six ordinary people of the first weeks against a weak, a usual and a strong place, each time at another place and in another
// phase of the war. The computer leads both sides, see Players.h: a careful person does better. "paper" is the same operation
// in PaperBattle.cpp. A battle is stuck when it is not over after MOST_ROUNDS. The first morning of the war is not among them.
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string_view>

#include "District/Internals.h"
#include "Maps.h"
#include "PaperBattle.h"
#include "RealBattle.h"

using namespace kombat;
using namespace kombat::district;

namespace {

using enum OperationKind;

constexpr int MOST_ROUNDS = 60;
constexpr std::string_view STRENGTHS[] = {"weak", "usual", "strong"};

struct Tally {
    int fought = 0, won = 0, withdrawn = 0, stuck = 0, unseen = 0;
    double rounds = 0, light = 0, serious = 0, crippled = 0, dead = 0, missing = 0, people = 0, soldiers = 0, soldiersLost = 0, crates = 0, rockets = 0, drones = 0;
};

Force forceOf(std::uint32_t& rng, std::size_t strength, Phase phase) {
    constexpr int SOLDIERS[] = {7, 11, 17}, SKILLS[] = {CONSCRIPT, RESERVIST, REGULAR}, DUG[] = {0, 45, 100};
    Force force{.soldiers = SOLDIERS[strength] + between(rng, -1, 1), .skill = SKILLS[strength] + between(rng, 0, 1), .dug = DUG[strength]};
    if (strength > 0) (phase == Phase::Armour ? force.vehicles : force.drones) = static_cast<int>(strength);
    force.hasGuns = strength == 2;
    return force;
}

/** People as the campaign has them after a few days. */
BattleOrder orderFor(OperationKind kind, std::size_t strength, std::uint32_t seed) {
    static const Campaign campaign = *newCampaign(7, {School::Manoeuvre, {TraitName::MapReader}, {}});
    std::uint32_t rng = seed * 7919u;
    BattleOrder order;
    order.kind = kind;
    order.phase = static_cast<Phase>(seed % 3);
    do order.place = pick(rng, allPlaces());
    while (isSource(order.place));
    order.seed = seed;
    for (const int id : membersOf(campaign.picture, 0)) {
        order.people.push_back(personOf(campaign.picture, id));
        order.people.back().xp = 2 + static_cast<int>(order.people.size()) % 4;
        order.people.back().tiredness = 25;
    }
    order.stores = campaign.picture.stores;
    if (kind == Hold) order.allies = 8, order.works = Works::Trench;
    order.enemy = forceOf(rng, strength, order.phase);
    if (kind == Hold) order.enemy.dug = 0;
    if (kind == Rescue) order.enemy.soldiers = (order.enemy.soldiers + 1) / 2;
    order.enemyWorks = worksOf(order.enemy.dug);
    order.isTargetThere = kind == KillOrCapture;
    order.isNight = happens(rng, 30);
    return order;
}

void count(const BattleOrder& order, const BattleResult& result, Tally& tally) {
    tally.fought++;
    tally.won += result.isWon;
    tally.withdrawn += result.isWithdrawn;
    tally.unseen += result.wasUnseen;
    tally.people += static_cast<double>(order.people.size());
    for (const Fared& fared : result.people) {
        tally.light += fared.fate == Fate::LightWound;
        tally.serious += fared.fate == Fate::SeriousWound;
        tally.crippled += fared.fate == Fate::Crippled;
        tally.dead += fared.fate == Fate::Dead;
        tally.missing += fared.fate == Fate::Missing;
    }
    tally.soldiers += order.enemy.soldiers;
    tally.soldiersLost += result.soldiersLost;
    tally.crates += result.used[Supply::Ammunition];
    tally.rockets += result.used[Supply::Rpg7] + result.used[Supply::M72] + result.used[Supply::Javelin];
    tally.drones += result.used[Supply::HomeMadeFpv] + result.used[Supply::RadioFpv] + result.used[Supply::FibreFpv];
}

Tally measure(OperationKind kind, std::size_t strength, int battles, bool isOnPaper) {
    Tally tally;
    for (int seed = 1; seed <= battles; seed++) {
        const BattleOrder order = orderFor(kind, strength, static_cast<std::uint32_t>(seed));
        if (isOnPaper) {
            count(order, fightOnPaper(order), tally);
            continue;
        }
        const Battle battle = fightItOut(order, Player::Able, MOST_ROUNDS);
        tally.rounds += battle.turn;
        if (battle.over) count(order, resultOf(battle, order), tally);
        else {
            tally.fought++;
            tally.stuck++;
            std::printf("    stuck: %s, seed %d, at %s\n", keyOf(kind).data(), seed, keyOf(order.place).data());
        }
    }
    return tally;
}

void print(std::string_view kind, std::string_view strength, std::string_view how, const Tally& tally) {
    const double n = tally.fought, people = tally.people / 100;
    std::printf("%-14s %-6s %-5s won %3.0f%%, broken off %3.0f%%, stuck %d, %4.1f rounds, unseen %3.0f%%   of our people: light %4.1f%%, serious %4.1f%%, crippled %4.1f%%, dead %4.1f%%, missing %4.1f%%   his soldiers lost %3.0f%%   used: %.1f crates, %.1f rockets, %.1f drones\n",
        std::string(kind).c_str(), std::string(strength).c_str(), std::string(how).c_str(), 100 * tally.won / n, 100 * tally.withdrawn / n, tally.stuck, tally.rounds / n, 100 * tally.unseen / n, tally.light / people, tally.serious / people, tally.crippled / people, tally.dead / people,
        tally.missing / people, 100 * tally.soldiersLost / tally.soldiers, tally.crates / n, tally.rockets / n, tally.drones / n);
}

} // namespace

int main(int number, char** arguments) {
    const int battles = number > 1 ? std::atoi(arguments[1]) : 40;
    const std::optional<OperationKind> only = number > 2 ? fromKey<OperationKind>(arguments[2]) : std::nullopt;
    for (std::size_t i = 0; i < COUNT_OF<MapId>; i++) mapOf(static_cast<MapId>(i)); // loaded before the threads start
    for (std::size_t i = 0; i < COUNT_OF<OperationKind>; i++) {
        const auto kind = static_cast<OperationKind>(i);
        if (!canBeFought(kind) || (only && only != kind)) continue;
        std::vector<std::future<Tally>> rows;
        for (std::size_t strength = 0; strength < std::size(STRENGTHS); strength++) rows.push_back(std::async(std::launch::async, measure, kind, strength, battles, false));
        for (std::size_t strength = 0; strength < std::size(STRENGTHS); strength++) {
            print(keyOf(kind), STRENGTHS[strength], "real", rows[strength].get());
            print("", "", "paper", measure(kind, strength, battles, true));
        }
    }
    return 0;
}
