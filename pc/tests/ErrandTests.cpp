// What the player's people are sent for when it is not the ground, breaking off, being noticed, and a civilian among them.
#include "Commanding.h"
#include "Kombat/Leaving.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr Area FIELD{300, 500, 700, 900};
constexpr Point GOAL{500, 700};

PlannedUnit somebody(KindId kind, Point at, int uid = 0) {
    PlannedUnit unit;
    static_cast<Point&>(unit) = at;
    unit.kind = kind;
    if (uid) unit.veteran = PlannedUnit::Veteran{uid, 100, {"Number " + std::to_string(uid)}, std::nullopt, 0};
    return unit;
}

/** One of ours at each of these places, and an enemy far away behind houses. */
Battle errandOf(std::optional<Errand> errand, std::initializer_list<Point> ours, Point enemy = {320, 510}) {
    Plan plan;
    plan.map = MapId::Village;
    plan.area = FIELD;
    plan.sideBySide = true;
    plan.goal.r = 10;
    static_cast<Point&>(plan.goal) = GOAL;
    plan.goal.limit = 1000;
    plan.errand = errand;
    for (const Point at : ours) plan.forces[0].push_back(somebody(KindId::UaRifle, at, static_cast<int>(plan.forces[0].size()) + 1));
    plan.forces[1].push_back(somebody(KindId::RuRifle, flip(enemy)));
    if (errand == Errand::Fetch) plan.sought = {Casualty{{510, 800}, 0, 9, KindId::UaPilot, "The one we look for", Severity::Serious, 3, true}, Casualty{{540, 800}, 0, 10, KindId::UaRifle, "Somebody else", Severity::Serious, 3, true}};
    return newBattle(mapOf(MapId::Village), Faction::UA, 1, std::move(plan));
}

void passRound(Battle& battle) {
    for (const int round = battle.turn; !battle.over && battle.turn == round;) applyOrder(battle, order::End{});
}

} // namespace

TEST("a look is done when somebody has had the place before his eyes for two rounds, and not from far away") {
    for (const bool isNear : {true, false}) {
        Battle battle = errandOf(Errand::Look, {isNear ? Point{500, 745} : Point{500, 890}});
        passRound(battle);
        CHECK(!isErrandDone(battle) && !mayLeave(battle));
        passRound(battle);
        CHECK(isErrandDone(battle) == isNear && mayLeave(battle) == isNear);
    }
}

TEST("the cheap camera of an attack drone cannot tell what is there, one with zoom can") {
    for (const KindId drone : {KindId::Quad, KindId::UaRadioFpv}) {
        Battle battle = errandOf(Errand::Look, {{500, 890}});
        addUnit(battle, 0, drone, {500, 740}).pilot = battle.units.front().id;
        runErrand(battle);
        CHECK((battle.errandRounds > 0) == (drone == KindId::Quad));
    }
}

TEST("a search is done as soon as somebody gets to the place") {
    Battle battle = errandOf(Errand::Search, {{500, 760}});
    runErrand(battle);
    CHECK(!isErrandDone(battle));
    static_cast<Point&>(battle.units.front()) = {505, 703};
    runErrand(battle);
    CHECK(isErrandDone(battle));
}

TEST("whoever is sought lies there from the start, and is home once he has been carried out") {
    Battle battle = errandOf(Errand::Fetch, {{510, 803}});
    CHECK(battle.casualties.size() == 2 && battle.casualties[0].isStable && !isErrandDone(battle));
    CHECK(applyOrder(battle, order::Lift{battle.units.front().id, battle.casualties[0].id}));
    runErrand(battle);
    CHECK(mayLeave(battle));
    Unit& carrier = battle.units.front();
    static_cast<Point&>(carrier) = static_cast<Point&>(battle.casualties[0]) = {510, 895};
    letOut(battle);
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 0 && fateOf(battle, 9) == Fate::SeriousWound && fateOf(battle, 10) == Fate::Missing && (battle.shared.front() == Shared{Shared::BroughtIn, 1, 9}));
}

TEST("an errand that is done counts, also when time runs out before they are home, and one that is not does not") {
    for (const bool isDone : {true, false}) {
        Battle battle = errandOf(Errand::Search, {{500, 760}});
        battle.goal.limit = 3;
        battle.errandRounds = isDone;
        battle.turn = 3;
        checkVictory(battle);
        CHECK(!battle.over);
        battle.turn = 4;
        checkVictory(battle);
        CHECK(battle.over && (battle.over->winner == 0) == isDone && (battle.over->why == Ending::Away) == isDone);
    }
}

TEST("whoever was treated comes home if anybody gets away, and whoever still bleeds does not") {
    for (const bool isAnybodyLeft : {true, false}) {
        Battle battle = errandOf(std::nullopt, {{500, 895}, {500, 800}, {500, 790}});
        for (const bool isTreated : {true, false}) {
            const Unit man = battle.units.front().uid == 1 ? *std::next(battle.units.begin()) : battle.units.front();
            battle.casualties.push_back({man, man.id, *man.uid, man.kind, "", Severity::Serious, 3, isTreated});
            battle.units.remove_if([&](const Unit& unit) { return unit.id == man.id; });
        }
        if (isAnybodyLeft) transfer(battle.units, battle.units.front(), battle.away);
        else battle.units.pop_front();
        battle.over = {1, Ending::Retreat};
        CHECK(fateOf(battle, battle.casualties[0].uid) == (isAnybodyLeft ? Fate::SeriousWound : Fate::Missing) && fateOf(battle, battle.casualties[1].uid) == Fate::Missing);
    }
}

TEST("breaking off ends nothing by itself: it is over when everybody has walked out, and it is lost") {
    Battle battle = errandOf(std::nullopt, {{500, 895}, {500, 800}});
    letOut(battle);
    CHECK(battle.away.empty() && !canGetOut(battle)); // to stand at the edge is not enough
    CHECK(applyOrder(battle, order::Retreat{}) && !battle.over && canGetOut(battle) && !mayLeave(battle));
    CHECK(!applyOrder(battle, order::Retreat{}));
    letOut(battle);
    checkVictory(battle);
    CHECK(battle.away.size() == 1 && !battle.over);
    static_cast<Point&>(battle.units.front()) = {500, 895};
    letOut(battle);
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 1 && battle.over->why == Ending::Retreat && fateOf(battle, 1) == Fate::Unhurt);
}

TEST("the enemy who stands on the goal does not end a battle while ours are on their way out") {
    for (const bool isLeaving : {true, false}) {
        Battle battle = errandOf(std::nullopt, {{500, 800}});
        battle.goal.win = {0, 3};
        battle.hold[1] = 3;
        battle.isBrokenOff = isLeaving;
        checkVictory(battle);
        CHECK(battle.over.has_value() != isLeaving);
    }
}

TEST("they are noticed if the enemy sees them first, and not any more once they have struck") {
    for (const bool hasStruck : {false, true}) {
        Battle battle = errandOf(Errand::Look, {{500, 760}}, {500, 740});
        if (hasStruck) battle.service.front().shots = 1;
        noticeIntruders(battle);
        CHECK(battle.isNoticed != hasStruck);
    }
    Battle seenAtOnce = errandOf(Errand::Look, {{500, 760}}, {500, 740});
    applyOrder(seenAtOnce, order::End{});
    CHECK(seenAtOnce.isNoticed);
    Battle hidden = errandOf(Errand::Look, {{500, 880}});
    noticeIntruders(hidden);
    CHECK(!hidden.isNoticed);
}

TEST("a civilian has no weapon to fire, not even when he is told to, and stays behind the player's people") {
    Battle battle = errandOf(std::nullopt, {{500, 720}});
    battle.plan->bands = {{Way::Follow, {}, 0, 45}};
    Unit& reporter = addUnit(battle, 0, KindId::UaRifle, {500, 860});
    reporter.isAllied = reporter.isUnarmed = true;
    reporter.band = 1;
    battle.order.insert(battle.order.begin(), {reporter.id, 0, 0, {}});
    for (const Weapon* weapon : weaponsOf(reporter)) CHECK(whyNoWeapon(reporter, *weapon) == Refusal::IsUnarmed);
    CHECK(!applyOrder(battle, order::Sector{reporter.id, WeaponId::Ak, GOAL}));
    const int id = reporter.id;
    battle.call = Call{Call::Push, {320, 520}}; // that is not for him
    const auto distance = [&] {
        const Unit* unit = findUnit(std::as_const(battle), id);
        return unit ? gap(*unit, {500, 720}) : 0;
    };
    for (int round = 0; round < 6; round++) {
        Commander allies(Commander::Whose::Allies);
        while (allies.step(battle)) {}
        CHECK(distance() < 135 && distance() > 40);
        passRound(battle);
    }
    CHECK(distance() < 80);
}
