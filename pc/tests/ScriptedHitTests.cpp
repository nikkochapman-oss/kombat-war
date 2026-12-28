#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** Four of ours and an enemy far away. The third is hit when round 2 begins. */
Battle firstMorning(std::uint32_t seed) {
    Plan plan;
    plan.goal.limit = 20;
    for (int uid = 1; uid <= 4; uid++) {
        PlannedUnit unit = planned({480.0 + 10 * uid, 1200}, uid == 4 ? KindId::UaMedic : KindId::UaRifle);
        unit.veteran = PlannedUnit::Veteran{uid, 100, {"Somebody"}, std::nullopt, 0};
        plan.forces[0].push_back(unit);
    }
    plan.forces[1] = {planned({500, 1300}, KindId::RuRifle)};
    plan.sideBySide = true;
    plan.scriptedHit = ScriptedHit{2, 3, {520, 1150}};
    return newBattle(mapOf(MapId::River), Faction::UA, seed, plan);
}

/** Ends turns until this round has begun. */
std::vector<Event> playTo(Battle& battle, int round) {
    std::vector<Event> events;
    while (!battle.over && battle.turn < round) {
        const std::optional<Outcome> outcome = applyOrder(battle, order::End{});
        events = outcome->events;
    }
    return events;
}

} // namespace

TEST("the plan's hit comes when its round begins, tells the view first, and wounds him the same way every time") {
    for (std::uint32_t seed = 1; seed <= 20; seed++) {
        Battle battle = firstMorning(seed);
        CHECK(battle.casualties.empty() && fateOf(battle, 3) == Fate::Unhurt);
        const std::vector<Event> events = playTo(battle, 2);
        CHECK(battle.casualties.size() == 1 && battle.casualties[0].uid == 3 && battle.casualties[0].severity == Severity::Serious && battle.casualties[0].rounds == 4 && !battle.casualties[0].isStable);
        const auto isHit = [](const Event& event) { return std::holds_alternative<event::HitAsWritten>(event); };
        const auto hit = std::ranges::find_if(events, isHit), down = std::ranges::find_if(events, [](const Event& event) { return std::holds_alternative<event::Down>(event); });
        CHECK(hit != events.end() && down > hit && std::get<event::HitAsWritten>(*hit).from.z == 1150 && std::ranges::count_if(events, isHit) == 1);
        CHECK(battle.side == 0 && !battle.over); // and now it is the player's turn
    }
}

TEST("it rolls no dice") {
    Battle battle = firstMorning(1);
    battle.turn = 2;
    const std::uint32_t before = battle.rng;
    Outcome outcome;
    strikeAsWritten(battle, outcome);
    CHECK(!outcome.events.empty() && battle.rng == before);
}

TEST("he can be saved, and nobody else is ever hit that way") {
    Battle battle = firstMorning(1);
    playTo(battle, 2);
    const Unit& medic = *findPerson(battle, 4);
    CHECK(applyOrder(battle, order::Move{medic.id, {medic.x - 8, medic.z}, {}}) && applyOrder(battle, order::Treat{medic.id, battle.casualties[0].id}));
    playTo(battle, 9);
    CHECK(battle.casualties.size() == 1 && battle.casualties[0].severity == Severity::Serious && fateOf(battle, 1) == Fate::Unhurt && fateOf(battle, 2) == Fate::Unhurt);
}

TEST("if he is down already, nobody takes his place") {
    Battle battle = firstMorning(1);
    Action action;
    goDown(battle, *std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.uid == 3; }), Severity::Crippling, action);
    playTo(battle, 3);
    CHECK(battle.casualties.size() == 1 && battle.casualties[0].severity == Severity::Crippling);
}

TEST("nor if he has left the field or sits in a vehicle") {
    for (const bool isAway : {true, false}) {
        Battle battle = firstMorning(1);
        const Unit& victim = *findPerson(battle, 3);
        transfer(battle.units, victim, isAway ? battle.away : battle.units.front().riders);
        battle.turn = 2;
        Outcome outcome;
        strikeAsWritten(battle, outcome);
        CHECK(outcome.events.empty() && battle.casualties.empty() && fateOf(battle, 3) == Fate::Unhurt);
    }
}
