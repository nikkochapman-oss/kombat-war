// How hard are the test missions? The computer plays them for both sides, many times.
//   kombat-missions [battles of each mission = 40] [only this mission: hold, assault, raid, contact, drones]
//
// The player's side is led in several ways, see Players.h. The able player does not think ahead and uses the ground less
// cleverly than a person, so his share of victories is a lower bound. The passive and the clumsy one show whether the start of
// a mission is fair: in the first round the passive one should lose nobody, and the clumsy one no more than one.
// "leaving" holds the square and goes in round LEAVES_EARLY, under attack. A battle is stuck when it is not over after MOST_ROUNDS.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string_view>

#include "Maps.h"
#include "Players.h"

using namespace kombat;

namespace {

constexpr int MOST_ROUNDS = 40;
constexpr int LEAVES_EARLY = 5;

struct Tally {
    int fought = 0, won = 0, stuck = 0, withLoss = 0; // withLoss: somebody is dead, crippled or missing
    double rounds = 0, light = 0, serious = 0, crippled = 0, dead = 0, missing = 0, beaten = 0, met = 0;
    double struck = 0;   // people of the group hit by drones
    std::array<double, 6> fallen{}; // of the group, by the end of each of the first rounds
};

void count(const Battle& battle, TestMission mission, Tally& row) {
    row.fought++;
    row.won += battle.over && battle.over->winner == 0;
    row.stuck += !battle.over;
    row.rounds += battle.turn;
    int lost = 0;
    for (std::size_t i = 1; i <= testGroup(mission).size(); i++) {
        const Fate fate = fateOf(battle, static_cast<int>(i));
        row.light += fate == Fate::LightWound;
        row.serious += fate == Fate::SeriousWound;
        row.crippled += fate == Fate::Crippled;
        row.dead += fate == Fate::Dead;
        row.missing += fate == Fate::Missing;
        lost += fate == Fate::Crippled || fate == Fate::Dead || fate == Fate::Missing;
    }
    row.withLoss += lost > 0;
    std::size_t sent = battle.plan->forces[1].size();
    for (const Wave& wave : battle.plan->waves) sent += wave.round <= battle.turn ? wave.units.size() : 0;
    const auto left = std::ranges::count_if(battle.units, [](const Unit& unit) { return unit.side == 1 && !kindOf(unit.kind).air; });
    row.met += static_cast<double>(sent);
    row.beaten += static_cast<double>(sent) - static_cast<double>(left);
}

Tally measure(TestMission mission, Player player, int battles) {
    Tally row;
    for (int seed = 1; seed <= battles; seed++) {
        Battle battle = newTestBattle(mapOf(MapId::Village), mission, static_cast<std::uint32_t>(seed));
        if (player == Player::Leaving) battle.plan->leaveFrom = LEAVES_EARLY;
        int struck = 0;
        const std::vector<int> fallen = play(battle, mission, player, MOST_ROUNDS, &struck);
        row.struck += struck;
        for (std::size_t round = 0; round < row.fallen.size(); round++) row.fallen[round] += fallen[std::min(round, fallen.size() - 1)];
        count(battle, mission, row);
    }
    return row;
}

void print(std::string_view mission, std::string_view player, const Tally& row) {
    const double n = row.fought;
    std::printf("%-8.*s %-8.*s won %3.0f%% of %d, %d stuck   %4.1f rounds   beat %4.1f of %4.1f   each battle: %.2f light, %.2f serious, %.2f crippled, %.2f dead, %.2f missing   somebody lost in %3.0f%%   fallen by round:",
        static_cast<int>(mission.size()), mission.data(), static_cast<int>(player.size()), player.data(), 100 * row.won / n, row.fought, row.stuck, row.rounds / n, row.beaten / n, row.met / n, row.light / n, row.serious / n, row.crippled / n, row.dead / n, row.missing / n, 100 * row.withLoss / n);
    for (const double fallen : row.fallen) std::printf(" %.1f", fallen / n);
    if (row.struck > 0) std::printf("   hit by a drone: one every %.1f rounds", row.rounds / row.struck);
    std::printf("\n");
}

} // namespace

int main(int count, char** arguments) {
    const int battles = count > 1 ? std::atoi(arguments[1]) : 40;
    const std::optional<TestMission> only = count > 2 ? fromKey<TestMission>(arguments[2]) : std::nullopt;
    mapOf(MapId::Village); // loaded before the threads start
    struct Row {
        TestMission mission{};
        std::string_view player;
        std::future<Tally> tally;
    };
    std::vector<Row> rows;
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const auto mission = static_cast<TestMission>(i);
        if (only && only != mission) continue;
        const auto add = [&](std::string_view name, Player player) { rows.push_back({mission, name, std::async(std::launch::async, measure, mission, player, battles)}); };
        add("able", Player::Able);
        if (mission == TestMission::Hold) add("leaving", Player::Leaving);
        if (mission == TestMission::Drones) add("wary", Player::Wary);
        if (mission == TestMission::Assault) add("late", Player::Late);
        add("passive", Player::Passive);
        add("clumsy", Player::Clumsy);
    }
    for (Row& row : rows) print(keyOf(row.mission), row.player, row.tally.get());
    return 0;
}
