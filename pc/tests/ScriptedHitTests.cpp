#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** An enemy who might be at this place, as it lies on the map. */
PlannedUnit windowAt(Point at) {
    PlannedUnit shooter = planned(flip(at), KindId::RuRifle);
    shooter.isGuard = true;
    return shooter;
}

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
    plan.scriptedHit = ScriptedHit{2, 3, {windowAt({560, 1150}), windowAt({460, 1150})}};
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
        CHECK(hit != events.end() && down > hit && std::get<event::HitAsWritten>(*hit).from.x == 560 && std::ranges::count_if(events, isHit) == 1);
        CHECK(battle.side == 0 && !battle.over); // and now it is the player's turn
    }
}

TEST("the first window counts that nobody of ours is near and from which he can be seen") {
    const auto window = [](Point ours) {
        Battle battle = firstMorning(1);
        Unit& other = *std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.uid == 1; });
        other.x = ours.x;
        other.z = ours.z;
        const std::vector<Event> events = playTo(battle, 2);
        return std::get<event::HitAsWritten>(*std::ranges::find_if(events, [](const Event& event) { return std::holds_alternative<event::HitAsWritten>(event); })).from.x;
    };
    CHECK(window({490, 1200}) == 560 && window({550, 1150}) == 460);
}

TEST("nobody fires from a window from which he cannot see the man") {
    Battle battle = firstMorning(1);
    const Point far = {510, 100};
    battle.plan->scriptedHit->windows.front() = windowAt(far);
    const Unit& victim = *findPerson(battle, 3);
    CHECK(!clear(battle, far, MAN_HEIGHT, victim, bodyOf(victim)));
    playTo(battle, 2);
    CHECK(findUnit(std::as_const(battle), battle.shooter)->x == 460);
}

TEST("whoever has fired is an enemy like any other: in sight, armed, and without a second shot in that turn") {
    Battle battle = firstMorning(1);
    playTo(battle, 2);
    const Unit* shooter = findUnit(std::as_const(battle), battle.shooter);
    CHECK(shooter && shooter->side == 1 && !shooter->crew.empty() && seen(battle, 0, *shooter) && shooter->loud && !shooter->snap && battle.units.size() == 5);
}

TEST("nobody has won while the hit is to come, its shooter is still at his window or the man bleeds") {
    Battle battle = firstMorning(1);
    battle.plan->breaksAt = .5;
    Action action;
    destroy(battle, *std::ranges::find(battle.units, 1, &Unit::side), action);
    checkVictory(battle);
    CHECK(!battle.over);
    playTo(battle, 2);
    checkVictory(battle);
    CHECK(!battle.over && battle.shooter);
    destroy(battle, *findUnit(battle, battle.shooter), action);
    checkVictory(battle);
    CHECK(!battle.over);
    Battle neglected = battle;
    playTo(neglected, 5);
    CHECK(!neglected.over);
    playTo(neglected, 6);
    CHECK(neglected.over && neglected.over->winner == 0 && fateOf(neglected, 3) == Fate::Dead); // nobody has gone to him
    Unit& medic = *std::ranges::find(battle.units, KindId::UaMedic, &Unit::kind);
    static_cast<Point&>(medic) = battle.casualties[0];
    CHECK(applyOrder(battle, order::Treat{medic.id, battle.casualties[0].id}));
    CHECK(battle.over && battle.over->winner == 0 && fateOf(battle, 3) == Fate::SeriousWound);
}

TEST("beaten enemies also go in the round in which the hit comes") {
    Battle battle = firstMorning(1);
    battle.plan->breaksAt = .5;
    battle.plan->forces[1].resize(3, battle.plan->forces[1].front());
    std::ranges::find(battle.units, 1, &Unit::side)->z = 20;
    playTo(battle, 2);
    CHECK(battle.shooter && std::ranges::count(battle.units, 1, &Unit::side) == 1);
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

TEST("people near him throw themselves down") {
    Battle battle = firstMorning(1);
    playTo(battle, 2);
    CHECK(findPerson(battle, 2)->posture == Posture::Prone && findPerson(battle, 2)->hasBeenShotAt);
}

TEST("beaten enemies who are back at their end of the field are gone, while the man at the window goes on") {
    Battle battle = firstMorning(1);
    battle.plan->breaksAt = .5;
    playTo(battle, 2);
    const int shooter = battle.shooter;
    addUnit(battle, 1, KindId::RuRifle, {520, 20});
    addUnit(battle, 1, KindId::RuRifle, {520, 700});
    battle.plan->forces[1].resize(3, battle.plan->forces[1].front()); // three have come
    letBeatenGo(battle);
    CHECK(std::ranges::count(battle.units, 1, &Unit::side) == 4); // nobody is beaten yet
    battle.plan->forces[1].resize(6, battle.plan->forces[1].front());
    findUnit(battle, shooter)->z = 20;
    playTo(battle, 3);
    CHECK(std::ranges::count(battle.units, 1, &Unit::side) == 3 && findUnit(battle, shooter) && !battle.over);
}

TEST("once the vehicle is lost on the first morning, the men with it go back where they came from") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::FirstMorning, 1);
    Commander enemy;
    const auto theirTurn = [&] {
        applyOrder(battle, order::End{});
        while (enemy.step(battle)) continue;
        applyOrder(battle, order::End{});
    };
    const auto furthest = [&] {
        double most = 0;
        for (const Unit& unit : battle.units) most = unit.side == 1 && isSoldier(unit) ? std::max(most, unit.z) : most;
        return most;
    };
    theirTurn();
    theirTurn();
    const double before = furthest();
    Action action;
    destroy(battle, *std::ranges::find(battle.units, KindId::Btr, &Unit::kind), action);
    checkVictory(battle);
    CHECK(!battle.over && before > 560);
    theirTurn();
    CHECK(furthest() < before - 15);
}

TEST("the four of the first morning are those of the words, with Zakhar as the one who is hit and a rocket for the sergeant") {
    const Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::FirstMorning, 1);
    CHECK(testGroup(TestMission::FirstMorning).size() == 4 && findPerson(battle, battle.plan->scriptedHit->uid)->crew[0] == "Zakhar Perevoznyk");
    CHECK(findPerson(battle, 1)->ammo[WeaponId::Law] == 1 && findPerson(battle, 1)->holdsFire && findPerson(battle, 1)->plates == 0);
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
