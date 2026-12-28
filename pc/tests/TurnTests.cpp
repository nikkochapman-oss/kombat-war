#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

void endRound(Battle& battle) {
    for (const int turn = battle.turn; battle.turn == turn && !battle.over;) applyOrder(battle, order::End{});
}

} // namespace

TEST("the dice are the published mulberry32 sequence") {
    std::uint32_t rng = 1;
    for (const double expected : {2693262067.0, 11749833.0, 2265367787.0}) CHECK(random(rng) * 4294967296 == expected);
}

TEST("the score of a unit is the sum of its reasons") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {0, KindId::Bohdana, at.x, 1390}, {1, KindId::T90, at.x + 200, at.z}});
    const Entry tank = readiness(battle, unitAt(battle, 0)), gun = readiness(battle, unitAt(battle, 1));
    int sum = 0;
    for (const Reason& reason : tank.why) sum += reason.points;
    CHECK(tank.score == sum);
    CHECK(std::ranges::find(tank.why, Reason::EyesOn, &Reason::cause) != tank.why.end());
    CHECK(std::ranges::find(gun.why, Reason::SharedSpot, &Reason::cause) != gun.why.end());
    CHECK(describe(Reason{Reason::Surprised, -4}) == "Surprised −4" && describe(Reason{Reason::Launched, 0}) == "Launched");
}

TEST("a unit is refreshed when its own group starts, not before") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::RuSquad, at.x + 200, at.z}});
    Unit &tank = unitAt(battle, 0), &squad = unitAt(battle, 1);
    for (Unit& unit : battle.units) {
        unit.left = 0;
        unit.main = false;
        unit.loud = true;
    }
    CHECK(applyOrder(battle, order::End{})->events.empty());
    CHECK(battle.side == 1 && squad.main && !squad.loud && squad.left == kindOf(squad).move);
    CHECK(!tank.main && tank.loud && tank.left == 0);
    CHECK(applyOrder(battle, order::End{})->events.size() == 1 && battle.turn == 2 && battle.at == 0);
}

TEST("holding the goal alone wins; sharing it does not count") {
    const Point goal = mapOf(MapId::River)->goal;
    Battle battle = scene({{0, KindId::T64, goal.x, goal.z + 20}, {1, KindId::T90, 500, 60}});
    Unit& enemy = unitAt(battle, 1);
    endRound(battle);
    CHECK(battle.hold[0] == 1);
    enemy.x = goal.x;
    enemy.z = goal.z - 20;
    endRound(battle);
    CHECK(battle.hold[0] == 1 && battle.hold[1] == 0);
    enemy.x = 500;
    enemy.z = 60;
    while (!battle.over) endRound(battle);
    CHECK(battle.over->winner == 0 && battle.over->why == Ending::Goal && battle.hold[0] == GOAL_WIN);
}

TEST("losing every ground unit loses the battle, drones or not; time runs out after the last round") {
    Battle drones = scene({{0, KindId::Fpv, 500, 1300}, {1, KindId::T90, 500, 60}});
    checkVictory(drones);
    CHECK(drones.over && drones.over->winner == 1 && drones.over->why == Ending::Wiped);
    Battle slow = scene({{0, KindId::T64, 500, 1300}, {1, KindId::T90, 500, 60}});
    unitAt(slow, 1).hp = 40;
    while (!slow.over) endRound(slow);
    CHECK(slow.over->winner == 0 && slow.over->why == Ending::Time && slow.turn == ROUND_LIMIT + 1);
    CHECK(!applyOrder(slow, order::End{}));
}

TEST("a wave is still to come until its round begins, or until the player's turn of that round is over where one side acts after the other") {
    CHECK(stillToCome(scene({})) == 0);
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, 1);
    const std::size_t first = battle.plan->waves[0].units.size();
    std::size_t all = 0;
    for (const Wave& wave : battle.plan->waves) all += wave.units.size();
    Battle mixed = battle;
    mixed.plan->sideBySide = false; // there a wave comes on as its round begins
    CHECK(battle.plan->waves[0].round == battle.turn && battle.side == 0 && all > first);
    CHECK(stillToCome(battle) == all && stillToCome(mixed) == all - first);
    applyOrder(battle, order::End{});
    CHECK(battle.side == 1 && stillToCome(battle) == all - first);
}

TEST("a copy of a battle in the middle plays on exactly the same") {
    Battle battle = newBattle(mapOf(MapId::Mine), Faction::RU, 99, BattleSize::Skirmish);
    for (int i = 0; i < 40 && !battle.over; i++) {
        if (!Commander().step(battle)) applyOrder(battle, order::End{});
    }
    Battle copy = battle;
    playOut(battle);
    playOut(copy);
    CHECK(textOf(copy) == textOf(battle));
}
