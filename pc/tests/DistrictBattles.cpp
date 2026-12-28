// How do the operations of the campaign go when they are fought, and does the paper battle come near that?
//   kombat-battles [battles of each row = 40] [only this kind: hold, assault, raid ...]
//
// The orders come from whole campaigns, so people, stores and enemies are what a player really has. The computer leads both
// sides, see Players.h: a careful person does better. "paper" is the same operation in PaperBattle.cpp. Weak, usual and strong
// are what a report would call the place, and strong includes massed. A battle is stuck when it is not over after MOST_ROUNDS.
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string_view>

#include "District/Internals.h"
#include "DistrictPlayers.h"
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

/** The orders of real campaigns, sorted by what they are for and by how strong the enemy is there. */
class Collection {
public:
    explicit Collection(std::size_t number) : wanted(number) {
        constexpr std::uint32_t MOST_CAMPAIGNS = 500; // some things hardly ever happen
        for (std::uint32_t seed = 1; seed <= MOST_CAMPAIGNS && !isFull(); seed++) {
            for (const Campaigner player : {Campaigner::Careful, Campaigner::Greedy, Campaigner::Raider}) follow(player, seed);
        }
    }
    const std::vector<BattleOrder>& of(OperationKind kind, std::size_t strength) const { return orders[kind][strength]; }

private:
    void follow(Campaigner player, std::uint32_t seed) {
        Campaign campaign = beginAs(player, seed);
        std::uint32_t rng = seed;
        const auto fight = [&](const BattleOrder& order) {
            std::vector<BattleOrder>& row = orders[order.kind][std::min(static_cast<std::size_t>(strengthOf(order.enemy)), std::size(STRENGTHS) - 1)];
            if (row.size() < wanted) row.push_back(order);
            return fightOnPaper(order);
        };
        while (!campaign.epilogue && playDay(campaign, player, rng, fight)) {}
    }
    bool isFull() const {
        return std::ranges::all_of(KEYS<OperationKind>, [&](std::string_view key) {
            const OperationKind kind = *fromKey<OperationKind>(key);
            return !canBeFought(kind) || std::ranges::all_of(orders[kind], [&](const auto& row) { return row.size() >= wanted; });
        });
    }

    std::size_t wanted;
    EnumArray<OperationKind, std::array<std::vector<BattleOrder>, 3>> orders;
};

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

Tally paperTally(const std::vector<BattleOrder>& orders) {
    Tally tally;
    for (const BattleOrder& order : orders) count(order, fightOnPaper(order), tally);
    return tally;
}

Tally realTally(const std::vector<BattleOrder>& orders) {
    Tally tally;
    for (const BattleOrder& order : orders) {
        const Battle battle = fightItOut(order, Player::Able, MOST_ROUNDS);
        tally.rounds += battle.turn;
        if (battle.over) {
            count(order, resultOf(battle, order), tally);
            continue;
        }
        tally.fought++;
        tally.stuck++;
        std::printf("    stuck: %s at %s, dice %u\n", std::string(keyOf(order.kind)).c_str(), std::string(keyOf(order.place)).c_str(), order.seed);
    }
    return tally;
}

void print(std::string_view kind, std::string_view strength, std::string_view how, const Tally& tally) {
    const double n = tally.fought, people = tally.people / 100;
    std::printf("%-14s %-6s %-5s won %3.0f%% of %d, broken off %3.0f%%, stuck %d, %4.1f rounds, unseen %3.0f%%   of our people: light %4.1f%%, serious %4.1f%%, crippled %4.1f%%, dead %4.1f%%, missing %4.1f%%   his soldiers lost %3.0f%%   used: %.1f crates, %.1f rockets, %.1f drones\n",
        std::string(kind).c_str(), std::string(strength).c_str(), std::string(how).c_str(), 100 * tally.won / n, tally.fought, 100 * tally.withdrawn / n, tally.stuck, tally.rounds / n, 100 * tally.unseen / n, tally.light / people, tally.serious / people, tally.crippled / people, tally.dead / people,
        tally.missing / people, 100 * tally.soldiersLost / tally.soldiers, tally.crates / n, tally.rockets / n, tally.drones / n);
}

} // namespace

int main(int number, char** arguments) {
    const int battles = number > 1 ? std::atoi(arguments[1]) : 40;
    const std::optional<OperationKind> only = number > 2 ? fromKey<OperationKind>(arguments[2]) : std::nullopt;
    for (std::size_t i = 0; i < COUNT_OF<MapId>; i++) mapOf(static_cast<MapId>(i)); // loaded before the threads start
    const Collection collection(static_cast<std::size_t>(battles));
    for (const std::string_view key : KEYS<OperationKind>) {
        const OperationKind kind = *fromKey<OperationKind>(key);
        if (!canBeFought(kind) || (only && only != kind)) continue;
        std::vector<std::future<Tally>> rows;
        for (std::size_t strength = 0; strength < std::size(STRENGTHS); strength++) rows.push_back(std::async(std::launch::async, realTally, std::cref(collection.of(kind, strength))));
        for (std::size_t strength = 0; strength < std::size(STRENGTHS); strength++) {
            print(key, STRENGTHS[strength], "real", rows[strength].get());
            print("", "", "paper", paperTally(collection.of(kind, strength)));
        }
    }
    return 0;
}
