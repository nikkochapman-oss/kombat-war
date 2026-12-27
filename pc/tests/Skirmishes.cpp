// How hard are the test missions? The computer plays them for both sides, many times.
//   kombat-missions [battles of each mission = 40] [only this mission: hold, assault, raid, contact]
//
// One more row shows what it costs to break off: the group holds the square and leaves in round LEAVES_EARLY, under attack.
//
// The player's people fight by the same ways as the enemy, and look after each other. They do not think ahead, use the
// ground less cleverly than a person, and never let an attack run into their fire on purpose, so the share of victories
// is a lower bound for a careful player. A battle is stuck when it is not over after MOST_ROUNDS.
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string_view>

#include "Kombat/Battle.h"
#include "Kombat/Leaving.h"
#include "Kombat/TestBattle.h"
#include "Maps.h"

using namespace kombat;

namespace {

constexpr int MOST_ROUNDS = 40;
constexpr int LEAVES_EARLY = 5;

struct Tally {
    int fought = 0, won = 0, stuck = 0, withLoss = 0; // withLoss: somebody is dead, crippled or missing
    double rounds = 0, light = 0, serious = 0, crippled = 0, dead = 0, missing = 0, beaten = 0, met = 0, orders = 0;
};

/** Plays the player's side as a careful person might. */
class Stand {
public:
    Stand(Battle& played, TestMission mission) : battle(played) {
        battle.plan->bands.push_back(bandFor(mission));
        for (Unit& unit : battle.units) {
            if (isOwn(unit)) unit.band = static_cast<int>(battle.plan->bands.size());
        }
        if (mission == TestMission::Assault) applyOrder(battle, order::Call{{Call::Push, battle.goal}});
    }

    void beginTurn() {
        if (isGoing()) {
            battle.plan->bands.back() = {Way::Withdraw, {isRaid(battle) ? Point{650, 800} : Point{500, 882}}};
            recallDrones();
        }
        if (battle.plan->bands.back().way == Way::Defend) layAmbush();
        for (std::size_t i = 0; i < battle.casualties.size(); i++) help(battle.casualties[i].id);
    }

private:
    /** Out of a raid as soon as it is done. From elsewhere only in the row that measures leaving. */
    bool isGoing() const { return isTargetHit(battle) || (battle.plan->leaveFrom == LEAVES_EARLY && mayLeave(battle)); }

    static Band bandFor(TestMission mission) {
        switch (mission) {
            case TestMission::Assault: return {Way::Assault, {}};
            case TestMission::Raid: return {Way::Assault, {{630, 677}}};
            case TestMission::Hold: return {Way::Defend, {{500, 745}}};
            case TestMission::FirstContact: break;
        }
        return {Way::Defend, {}};
    }

    /** The one with the missiles watches the road, as long as nobody is in sight. */
    void layAmbush() {
        for (Unit& unit : battle.units) {
            if (isOwn(unit) && unit.ammo[WeaponId::Nlaw]) applyOrder(battle, order::Sector{unit.id, WeaponId::Nlaw, {495, 640}});
        }
    }

    void recallDrones() {
        std::vector<int> drones;
        for (const Unit& unit : battle.units) {
            if (unit.side == 0 && unit.pilot) drones.push_back(unit.id);
        }
        for (const int id : drones) applyOrder(battle, order::Recall{id});
    }

    static bool isOwn(const Unit& unit) { return unit.uid && unit.side == 0 && !unit.isAllied; }

    /** Whoever is nearest goes and stops the bleeding. On the way out, he carries him. */
    void help(int id) {
        const Casualty& casualty = *findCasualty(battle, id);
        const bool isCarriedHome = isGoing() && !casualty.carrier && !isWayOut(battle, casualty);
        if (casualty.severity == Severity::Deadly || casualty.isSafe || (casualty.isStable && !isCarriedHome)) return;
        const Unit* helper = nullptr;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit) && !unit.carrying && unit.left > gap(unit, casualty) && (!helper || gap(unit, casualty) < gap(*helper, casualty))) helper = &unit;
        }
        if (!helper) return;
        const int who = helper->id;
        const auto give = [&](const Order& order) { return findUnit(battle, who) && applyOrder(battle, order); };
        if (gap(*helper, casualty) > 4) give(order::Move{who, {casualty.x + 2, casualty.z}});
        if (!casualty.isStable) give(order::Treat{who, id});
        if (isCarriedHome) give(order::Lift{who, id});
    }

    Battle& battle;
};

void count(const Battle& battle, TestMission mission, Tally& row) {
    row.fought++;
    row.won += battle.over && battle.over->winner == 0;
    row.stuck += !battle.over;
    row.rounds += battle.turn;
    row.orders += static_cast<double>(battle.orders.size());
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

Tally play(TestMission mission, bool leavesEarly, int battles) {
    Tally row;
    for (int seed = 1; seed <= battles; seed++) {
        Battle battle = newTestBattle(mapOf(MapId::Village), mission, static_cast<std::uint32_t>(seed));
        if (leavesEarly) battle.plan->leaveFrom = LEAVES_EARLY;
        Stand player(battle, mission);
        Commander commander;
        player.beginTurn();
        while (!battle.over && battle.turn <= MOST_ROUNDS) {
            if (commander.step(battle)) continue;
            applyOrder(battle, order::End{});
            if (!battle.over && battle.side == 0) player.beginTurn();
        }
        count(battle, mission, row);
    }
    return row;
}

void print(std::string_view name, const Tally& row) {
    const double n = row.fought;
    std::printf("%-9.*s won %3.0f%% of %d, %d stuck   %4.1f rounds, %4.0f orders   beat %4.1f of %4.1f   each battle: %.2f light, %.2f serious, %.2f crippled, %.2f dead, %.2f missing   somebody lost in %3.0f%%\n",
        static_cast<int>(name.size()), name.data(), 100 * row.won / n, row.fought, row.stuck, row.rounds / n, row.orders / n, row.beaten / n, row.met / n, row.light / n, row.serious / n, row.crippled / n, row.dead / n, row.missing / n, 100 * row.withLoss / n);
}

} // namespace

int main(int count, char** arguments) {
    const int battles = count > 1 ? std::atoi(arguments[1]) : 40;
    const std::optional<TestMission> only = count > 2 ? fromKey<TestMission>(arguments[2]) : std::nullopt;
    mapOf(MapId::Village); // loaded before the threads start
    std::vector<std::pair<std::string_view, std::future<Tally>>> rows;
    const auto add = [&](std::string_view name, TestMission mission, bool leavesEarly) { rows.emplace_back(name, std::async(std::launch::async, play, mission, leavesEarly, battles)); };
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const auto mission = static_cast<TestMission>(i);
        if (!only || only == mission) add(keyOf(mission), mission, false);
    }
    if (!only) add("break off", TestMission::Hold, true);
    for (auto& [name, row] : rows) print(name, row.get());
    return 0;
}
