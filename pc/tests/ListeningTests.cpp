#include "Kombat/Listening.h"

#include <set>

#include "Kombat/Commander.h"
#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using district::Weather;
using enum SoldierTrait;

namespace {

/** Somebody of ours at the left end of the field, and a pilot of theirs so many metres in front of him with a drone in the air. */
struct Sky {
    Battle battle;
    explicit Sky(double metres, KindId kind = KindId::Ghoul, Traits traits = {})
        : battle(scene({{0, KindId::UaRifle, openField().x, openField().z}, {1, KindId::RuRifle, openField().x + 190, openField().z}, {1, kind, openField().x + metres, openField().z}})) {
        listener().traits = traits;
        drone().pilot = pilot().id;
        pilot().flies = kind;
    }
    Unit& listener() { return unitAt(battle, 0); }
    Unit& pilot() { return unitAt(battle, 1); }
    Unit& drone() { return unitAt(battle, 2); }
};

} // namespace

TEST("an attack drone is heard before it is seen, a quiet one only from close by, and an ear for drones hears both twice as far") {
    const auto hears = [](double metres, KindId kind, Traits traits = {}) { return !heardBy(Sky(metres, kind, traits).battle, 0).empty(); };
    CHECK(hears(180, KindId::Ghoul) && !hears(230, KindId::Ghoul) && hears(230, KindId::Ghoul, traitsOf({EarForDrones})));
    CHECK(hears(80, KindId::Quad) && !hears(120, KindId::Quad) && hears(120, KindId::Quad, traitsOf({EarForDrones})));
    CHECK(!hears(180, KindId::Ghoul, traitsOf({OldHand})) && !hears(180, KindId::Ghoul, traitsOf({MortarMan})) && hears(230, KindId::Ghoul, traitsOf({Jumpy})));
    Sky sky(180);
    CHECK(!seen(sky.battle, 0, sky.drone()));
    CHECK(heardBy(sky.battle, 1).empty()); // his own side need not be told
    sky.listener().pressure = 100;
    CHECK(heardBy(sky.battle, 0).empty()); // he has his head in the dirt
}

TEST("rain and wind drown a drone that would be heard on a clear day") {
    Sky sky(180);
    CHECK(!heardBy(sky.battle, 0).empty());
    sky.battle.conditions.weather = district::Weather::RainAndWind;
    CHECK(heardBy(sky.battle, 0).empty());
}

TEST("whoever hears a drone knows the direction to an eighth of a turn, and whether it is close") {
    Sky sky(150);
    sky.drone().z += 20;
    const Heard far = heardBy(sky.battle, 0).at(0);
    CHECK(far.drone == sky.drone().id && far.by == sky.listener().id && isNear(far.face, math::HALF_TURN / 2) && !far.isClose);
    static_cast<Point&>(sky.drone()) = {sky.listener().x - 50, sky.listener().z - 50};
    const Heard near = heardBy(sky.battle, 0).at(0);
    CHECK(isNear(near.face, -math::HALF_TURN / 4) && near.isClose);
}

TEST("a launch gives away the direction of the pilot, never his place, and takes no dice") {
    std::set<double> mistakes;
    for (int metres = 40; metres <= 190; metres += 10) {
        Battle battle = scene({{1, KindId::RuRifle, openField().x + metres, openField().z}, {0, KindId::UaRifle, openField().x, openField().z}});
        Unit& pilot = unitAt(battle, 0);
        for (int i = 0; i < metres / 10; i++) battle.nid++; // another number for the drone
        Kit kit = kitOf(KindId::RuRifle);
        kit.drones = DroneLoad{KindId::Ghoul, 1};
        equip(pilot, kit);
        battle.side = 1;
        battle.order = {{pilot.id, 1, 0, {}}};
        battle.at = 0;
        refresh(pilot);
        const std::uint32_t dice = battle.rng;
        CHECK(applyOrder(battle, order::Launch{pilot.id}) && battle.rng == dice);
        const Bearing& bearing = battle.bearings.at(0);
        CHECK(bearing.side == 0 && isInArc(bearing.face, bearing.half, bearing, pilot) && gap(bearing, pilot) < bearing.reach);
        mistakes.insert(bearing.face);
    }
    CHECK(mistakes.size() > 5); // the middle of it is no use as a line to him
}

TEST("a drone on a fibre leaves a thread that leads to its pilot, and whoever comes close finds it piece by piece") {
    for (const KindId kind : {KindId::Fpv, KindId::Ghoul}) {
        Sky sky(60, kind);
        Action action;
        destroy(sky.battle, sky.drone(), action);
        CHECK(sky.battle.threads.size() == (kind == KindId::Fpv ? 1u : 0u));
        if (sky.battle.threads.empty()) continue;
        Thread& thread = sky.battle.threads[0];
        const auto found = [&] { return std::ranges::count(thread.found, true); };
        CHECK(found() == 0 && gap(pieceOf(thread, 0), {openField().x + 60, openField().z}) < 1 && gap(pieceOf(thread, thread.found.size() - 1), sky.pilot()) < THREAD_PIECE);
        sky.pilot().holdsFire = true;
        applyOrder(sky.battle, order::Move{sky.listener().id, {openField().x + 50, openField().z}});
        const auto first = found();
        CHECK(first > 0 && thread.found[0] && !thread.found.back());
        sky.listener().x += 60;
        findThreads(sky.battle);
        CHECK(found() > first && thread.found[0]); // what has been seen stays known
    }
}

TEST("a drone on a fibre that dives on somebody leaves its thread there, hit or miss") {
    Sky sky(60, KindId::Fpv);
    Action action;
    shoot(sky.battle, sky.drone(), kindOf(sky.drone()).weapons[0], sky.listener(), 1, Occasion::OwnTurn, action);
    CHECK(sky.battle.threads.size() == 1 && gap(sky.battle.threads.at(0).end, openField()) < 1);
}

TEST("beside a house a camera finds somebody from less far away") {
    const MapPtr village = mapOf(MapId::Village);
    Battle battle = newTestBattle(village, TestMission::Raid, 1);
    Unit& drone = addUnit(battle, 1, KindId::Quad, {500, 800});
    Unit& man = battle.units.front();
    int beside = 0;
    for (double x = 420; x < 456; x++) {
        double wall = 838;
        while (village->kindAt({x, wall}) == Ground::House) wall++;
        if (wall == 838) continue; // no house there
        const Point at = {x, wall + 1}, open = {x, wall + 25};
        beside++;
        CHECK(shownWithin(battle, drone, man, at) < shownWithin(battle, drone, man, open) * .7);
    }
    CHECK(beside > 5);
}

TEST("under the drones, three people can hold the square and two cannot") {
    for (const int left : {3, 2}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Drones, 1);
        std::erase_if(battle.units, [&](const Unit& unit) { return unit.side == 0 ? unit.uid > left : !unit.flies; });
        static_cast<Point&>(battle.units.front()) = battle.goal; // one of them is enough on the square itself
        while (battle.turn == 1) applyOrder(battle, order::End{});
        CHECK(canHoldGoal(battle) == (left == 3) && battle.hold[0] == (left == 3 ? 1 : 0));
    }
}

TEST("a side that rests on its drones falls back when it has no attack drone left, or nobody to fly it") {
    const auto isAttacker = [](const Unit& unit) { return unit.side == 1 && unit.flies && unit.flies != KindId::Quad; };
    const Battle begun = newTestBattle(mapOf(MapId::Village), TestMission::Drones, 1);
    Battle spent = begun, shot = begun;
    for (Unit& unit : spent.units) {
        if (isAttacker(unit)) unit.drones = 0;
    }
    std::erase_if(shot.units, isAttacker);
    Battle flying = spent;
    addUnit(flying, 1, KindId::Ghoul, {500, 600}).pilot = std::ranges::find_if(flying.units, isAttacker)->id; // the last one is still in the air
    Battle untouched = begun;
    for (Battle* battle : {&untouched, &flying, &spent, &shot}) checkVictory(*battle);
    CHECK(!untouched.over && !flying.over);
    for (const Battle* battle : {&spent, &shot}) CHECK(battle->over && battle->over->winner == 0 && battle->over->why == Ending::Broken);
}
