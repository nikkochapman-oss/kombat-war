#include <set>

#include "Commanding.h"
#include "Kombat/Leaving.h"
#include "Kombat/Listening.h"
#include "Kombat/TestBattle.h"
#include "Players.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** Bands of side 1 on the open field, whose plans can be read. Side 0 is the enemy they know of as long as he is in `memory`. */
struct Field1 {
    Battle battle;
    Memory memory;
    std::map<int, BandLog> logs;
    std::map<int, Wish> wishes;
    int firstContact = 1;
    bool isEnemyLeaving = false;

    Field1(std::initializer_list<Placed> list, std::vector<Band> bands) : battle(scene(list)) {
        battle.plan = Plan{};
        battle.plan->bands = std::move(bands);
        for (Unit& unit : battle.units) unit.band = unit.side;
    }
    Unit& unit(std::size_t number) { return unitAt(battle, number); }
    const Wish& wish(std::size_t number) { return wishes.at(unit(number).id); }
    void rank(int skill) {
        for (Unit& one : battle.units) one.skill = skill;
    }
    void plan() {
        std::vector<const Unit*> foes;
        const Known known = knownEnemies(battle, 1);
        for (const Unit& one : battle.units) {
            if (known.contains(one.id)) foes.push_back(&one);
        }
        planBands({battle, foes, known, memory, wishes, firstContact, isEnemyLeaving}, 1, logs, wishes);
    }
    void planNextRound() {
        battle.turn++;
        plan();
    }
    void lose(std::size_t number) { battle.units.erase(std::next(battle.units.begin(), static_cast<std::ptrdiff_t>(number))); }
};

constexpr KindId MAN = KindId::RuRifle, GUNNER = KindId::RuGunner;

bool isAt(Point a, Point b) { return gap(a, b) < 1; }

} // namespace

// ── Defend ──

TEST("defenders fall back when enough of them are lost, poor soldiers sooner than good ones") {
    const auto [x, z] = openField();
    const Point second = {x + 60, z};
    for (const int skill : {CONSCRIPT, VETERAN}) {
        Field1 field({{1, MAN, x, z}, {1, MAN, x + 10, z}, {1, MAN, x + 20, z}, {1, MAN, x + 30, z}, {1, GUNNER, x + 40, z}}, {{Way::Defend, {second}}});
        field.rank(skill);
        field.plan();
        CHECK(isAt(field.wish(1).goal, field.unit(1)));
        field.lose(1);
        field.lose(1);
        field.planNextRound();
        const bool hasFallenBack = gap(field.wish(0).goal, second) < 40;
        CHECK(hasFallenBack == (skill == CONSCRIPT));
        if (hasFallenBack) CHECK(field.wish(2).stays && field.wish(2).suppresses && field.wish(2).order < field.wish(0).order); // the machine gun covers the others
    }
}

TEST("good defenders take a lost position back, unless the enemy there is too strong") {
    const auto [x, z] = openField();
    for (const int skill : {CONSCRIPT, SEASONED}) {
        for (const int intruders : {1, 4}) {
            Field1 field({{1, MAN, x, z}, {1, MAN, x + 30, z}, {1, MAN, x + 40, z}, {1, MAN, x + 50, z}, {1, MAN, x + 60, z}}, {{Way::Defend, {}}});
            field.rank(skill);
            field.plan();
            field.lose(1);
            for (int i = 0; i < intruders; i++) field.memory[90 + i] = {{x + 28 + i, z}, 2, 0, 0};
            field.planNextRound();
            const bool strikesBack = gap(field.wish(0).goal, {x + 30, z}) < 10;
            CHECK(strikesBack == (skill == SEASONED && intruders == 1));
        }
    }
}

TEST("defenders share out the ground in front of them") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x + 90, z}, {1, MAN, x + 100, z}, {1, MAN, x + 110, z}}, {{Way::Defend, {}}});
    field.battle.side = 1;
    Commander commander;
    while (commander.step(field.battle)) {}
    std::set<int> faces;
    for (const Unit& unit : field.battle.units) {
        CHECK(unit.sector.has_value());
        if (unit.sector) faces.insert(static_cast<int>(unit.sector->face * 10));
    }
    CHECK(faces.size() == 3);
}

TEST("defenders let the enemy come close before they fire, unless they are under fire themselves") {
    const auto [x, z] = openField();
    for (const double pressure : {0.0, 30.0}) {
        Field1 field({{1, MAN, x, z}, {0, KindId::UaRifle, x + 190, z}}, {{Way::Defend, {}}});
        field.unit(0).pressure = pressure;
        field.battle.side = 1;
        field.battle.at = 1;
        Commander commander;
        while (commander.step(field.battle)) {}
        CHECK(field.battle.units.front().loud == (pressure > 0));
    }
}

TEST("allies who are called somewhere all go at once, machine gun and tank too") {
    const auto [x, z] = openField();
    for (const auto kind : {Call::Hold, Call::Push}) {
        Battle battle = scene({{0, KindId::UaGunner, x, z}, {0, KindId::T64, x + 20, z}});
        for (Unit& unit : battle.units) unit.isAllied = true;
        battle.call = Call{kind, {x + 190, z}};
        const Memory memory;
        std::map<int, BandLog> logs;
        std::map<int, Wish> wishes;
        planBands({battle, {}, {}, memory, wishes}, 0, logs, wishes);
        CHECK(wishes.size() == 2);
        for (const auto& [id, wish] : wishes) CHECK(!wish.stays && gap(wish.goal, {x + 190, z}) < 10);
    }
}

TEST("a tank that is called sets off in the same round, though nobody has found the enemy yet") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Assault, 1);
    const Unit& tank = *std::ranges::find(battle.units, KindId::T64, &Unit::kind);
    const Point start = tank;
    applyOrder(battle, order::Call{{Call::Push, {440, 740}}}); // out of sight from where it stands, so that it has to drive
    for (Commander allies(Commander::Whose::Allies); allies.step(battle);) {}
    CHECK(gap(tank, start) > 20);
}

TEST("whoever is left alone uses the time, and whoever is attacked needs his people elsewhere") {
    for (const bool isAttacked : {false, true}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Assault, 1);
        const auto enemies = [&] { return std::ranges::count(battle.units, 1, &Unit::side); };
        const auto begun = enemies();
        const Wave& last = battle.plan->waves.back();
        const int end = last.round;
        CHECK(last.isAnswerToQuiet);
        if (isAttacked) std::ranges::find(battle.units, true, &Unit::isAllied)->x += 60;
        while (battle.turn <= end) applyOrder(battle, order::End{});
        CHECK(enemies() == begun + (isAttacked ? 1 : 9)); // his carrier comes either way
        CHECK((battle.plan->waves.size() == 1) == isAttacked);
    }
}

TEST("allies whom nobody has called let the enemy come close, and their tank does not win the battle alone") {
    const auto [x, z] = openField();
    for (const bool isCalled : {false, true}) {
        Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::Btr, x + 190, z}});
        battle.plan = Plan{};
        battle.plan->bands = {{Way::Defend, {}}};
        battle.units.front().isAllied = true;
        battle.units.front().band = 1;
        if (isCalled) battle.call = Call{Call::Hold, {x, z}};
        Commander allies(Commander::Whose::Allies);
        bool hasFired = false;
        for (int round = 0; round < 2; round++) { // in the first one he would be surprised anyway
            while (allies.step(battle)) {}
            hasFired |= battle.units.front().loud;
            battle.turn++;
            refresh(battle.units.front());
        }
        CHECK(hasFired == isCalled && (isCalled || gap(battle.units.front(), {x, z}) == 0));
    }
}

TEST("whoever lies in wait does not give himself away with smoke") {
    const auto [x, z] = openField();
    for (const double pressure : {0.0, 30.0}) {
        Field1 field({{1, MAN, x, z}, {0, KindId::Bradley, x + 190, z}}, {{Way::Defend, {}}});
        field.unit(0).pressure = pressure;
        field.battle.side = 1;
        field.battle.at = 1;
        Commander commander;
        while (commander.step(field.battle)) {}
        CHECK(field.battle.smokes.empty() == (pressure == 0));
    }
}

TEST("whoever is not to fire yet does not suppress either") {
    const auto [x, z] = openField();
    Field1 field({{1, GUNNER, x, z}, {0, KindId::UaRifle, x + 120, z}}, {{Way::Defend, {}}});
    field.memory[field.unit(1).id] = {field.unit(1), 1, 0, 0};
    const Known known = {field.unit(1).id};
    const std::vector<const Unit*> foes = {&field.unit(1)};
    const Situation now{field.battle, foes, known, field.memory, field.wishes};
    const Weapon& gun = kindOf(GUNNER).weapons[0];
    CHECK(targetToSuppress(now, field.unit(0), gun));
    field.wishes[field.unit(0).id].opensWithin = 60;
    CHECK(!targetToSuppress(now, field.unit(0), gun));
}

TEST("guards who expect nobody do not fire at the first one who shows himself, but then the alarm is raised") {
    for (const bool isExpected : {false, true}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
        for (Unit& unit : battle.units) unit.holdsFire &= !isExpected;
        const std::optional<Outcome> outcome = applyOrder(battle, order::Move{battle.units.front().id, {633, 842}});
        CHECK(outcome && std::ranges::any_of(outcome->events, [](const Event& event) { return std::holds_alternative<event::Shot>(event); }) == isExpected);
        applyOrder(battle, order::End{});
        Commander enemy;
        while (enemy.step(battle)) {}
        CHECK(std::ranges::none_of(battle.units, &Unit::holdsFire));
    }
    Battle quiet = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
    applyOrder(quiet, order::End{});
    Commander enemy;
    while (enemy.step(quiet)) {}
    CHECK(std::ranges::all_of(quiet.units, [](const Unit& unit) { return unit.side == 0 || unit.isTarget || (unit.holdsFire && !unit.sector); }));
}

TEST("good defenders do not take it for a retreat when the nearest of several enemies falls") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 10, z}, {0, KindId::UaRifle, x + 100, z}, {0, KindId::UaRifle, x + 190, z}}, {{Way::Defend, {}}});
    field.battle.goal = {{{x + 40, z}, 20, ""}, {}, 100, {}};
    field.rank(SEASONED);
    field.battle.side = 1;
    field.battle.at = 2;
    Commander commander;
    while (commander.step(field.battle)) {}
    field.lose(2);
    field.battle.turn++;
    for (Unit& unit : field.battle.units) refresh(unit);
    while (commander.step(field.battle)) {}
    CHECK(std::ranges::none_of(field.battle.units, [](const Unit& unit) { return unit.side == 1 && unit.loud; })); // they still let the other one come
}

// ── Probe and assault ──

TEST("conscripts are sent forward three at a time") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 5, z}, {1, MAN, x + 10, z}, {1, MAN, x + 15, z}, {1, MAN, x + 20, z}}, {{Way::Probe, {}}});
    const auto going = [&] { return std::ranges::count_if(field.wishes, [](const auto& entry) { return !entry.second.stays; }); };
    field.plan();
    CHECK(going() == 3);
    field.planNextRound();
    CHECK(going() == 5);
}

TEST("experienced men wait behind them until enough enemies have given themselves away") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x + 60, z}, {1, MAN, x, z}, {1, MAN, x + 5, z}}, {{Way::Assault, {}, 2}, {Way::Probe, {}}});
    field.unit(0).band = 2;
    field.plan();
    CHECK(isAt(field.wish(1).goal, field.unit(0)) && field.wish(1).standOff > 50 && field.wish(1).stealth > 0);
    field.memory[90] = {{x + 150, z}, 2, 1, 2};
    field.memory[91] = {{x + 160, z}, 2, 1, 2};
    field.planNextRound();
    CHECK(field.wish(1).standOff == 0 && !isAt(field.wish(1).goal, field.unit(0)));
}

TEST("in an assault the machine gun fires while the others move behind smoke") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 5, z}, {1, GUNNER, x + 10, z}, {0, KindId::UaRifle, x + 150, z}}, {{Way::Assault, {{x + 190, z}}}});
    field.memory[field.unit(3).id] = {field.unit(3), 1, 0, 0};
    field.plan();
    CHECK(field.wish(2).suppresses && field.wish(2).stays && field.wish(2).order < field.wish(0).order);
    CHECK(!field.wish(0).stays && field.wish(0).screens && !field.wish(0).suppresses);
    field.unit(0).x = field.unit(1).x = x + 120; // they are well ahead, so it is their turn to cover
    field.planNextRound();
    CHECK(field.wish(0).suppresses && !field.wish(2).suppresses && !field.wish(2).stays);
}

TEST("without its leader an assault falls apart into single men") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 5, z}, {1, GUNNER, x + 10, z}, {0, KindId::UaRifle, x + 150, z}}, {{Way::Assault, {{x + 190, z}}}});
    field.memory[field.unit(3).id] = {field.unit(3), 1, 0, 0};
    field.plan();
    field.lose(0);
    field.planNextRound();
    CHECK(!field.wish(1).suppresses && !field.wish(0).screens);
}

TEST("experienced soldiers hit whoever has been firing first, and poor ones never take careful aim") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {0, KindId::UaRifle, x + 100, z + 10}, {0, KindId::UaRifle, x + 104, z - 10}}, {{Way::Assault, {}}});
    const std::vector<const Unit*> foes = {&field.unit(1), &field.unit(2)};
    const Known known = {field.unit(1).id, field.unit(2).id};
    field.memory[field.unit(2).id] = {field.unit(2), 1, 2, 1};
    const Situation now{field.battle, foes, known, field.memory, field.wishes};
    for (const int skill : {CONSCRIPT, VETERAN}) {
        field.unit(0).skill = skill;
        const std::optional<Shot> shot = bestShot(now, field.unit(0), WeaponSlot::Main);
        CHECK(shot && shot->target.unit == &field.unit(skill == VETERAN ? 2 : 1));
        CHECK(shot && (skill == VETERAN || shot->weapon.mode != FireMode::Aimed));
    }
}

TEST("a column rolls at walking pace until it meets somebody, and then fights") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, KindId::Btr, x + 20, z}}, {{Way::Column, {{x + 190, z}}}});
    field.firstContact = 0;
    field.plan();
    CHECK(gap(field.wish(1).goal, field.unit(1)) < 50 && isAt(field.wish(0).goal, field.unit(1)) && field.logs[1].stage == 0);
    CHECK(field.wish(1).opensWithin > 0); // surprise costs them a round
    field.firstContact = 1;
    field.planNextRound();
    CHECK(field.logs[1].stage == 1 && isAt(field.wish(1).goal, {x + 190, z}) && field.wish(1).opensWithin == 0);
}

TEST("good soldiers go after an enemy who leaves, the others take the ground and stay") {
    const auto [x, z] = openField();
    for (const int skill : {RESERVIST, SEASONED}) {
        Field1 field({{1, MAN, x, z}, {1, MAN, x + 10, z}}, {{Way::Assault, {}}});
        field.battle.goal = {{{x + 40, z}, 20, ""}, {}, 100, {}};
        field.rank(skill);
        field.isEnemyLeaving = true;
        field.memory[90] = {{x + 180, z}, 1, 0, 0};
        field.plan();
        CHECK(isAt(field.wish(0).goal, skill == SEASONED ? Point{x + 180, z} : Point{x + 40, z}));
    }
}

// ── Drone teams ──

namespace {

/** A pilot who only looks, one with attack drones, and one of ours far away on the open field. */
struct Team : Field1 {
    Team() : Field1({{1, MAN, openField().x, openField().z}, {1, MAN, openField().x + 6, openField().z}, {0, KindId::UaRifle, openField().x + 190, openField().z}}, {{Way::Fly, {}}}) {
        battle.goal = {{{openField().x + 190, openField().z}, 30, ""}, {}, 100, {}};
        for (const auto& [number, kind] : {std::pair{0, KindId::Quad}, std::pair{1, KindId::Ghoul}}) {
            unit(static_cast<std::size_t>(number)).flies = kind;
            unit(static_cast<std::size_t>(number)).drones = 2;
        }
    }
    /** Puts the pilot's drone into the air. */
    Unit& launch() {
        Unit& drone = addUnit(battle, 1, KindId::Ghoul, unit(1));
        drone.pilot = unit(1).id;
        unit(1).drones--;
        return drone;
    }
    void find() { memory[unit(2).id] = {unit(2), battle.turn, 0, 0}; }
};

} // namespace

TEST("a drone team looks first, and launches an attack drone only when somebody has been found") {
    Team team;
    team.plan();
    CHECK(team.wish(0).launches && !team.wish(1).launches && team.wish(1).stays && team.wish(1).isQuiet);
    team.find();
    team.planNextRound();
    CHECK(team.wish(1).launches);
    Team late;
    late.find();
    late.battle.turn += 2;
    late.plan();
    CHECK(!late.wish(1).launches); // they will be somewhere else by now
}

TEST("whoever looks from above does not stay where there is nothing to see, not even over houses") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Drones, 1);
    std::erase_if(battle.units, [](const Unit& unit) { return unit.side == 0 && unit.uid != 1; });
    Unit& hidden = battle.units.front();
    static_cast<Point&>(hidden) = {650, 885}; // the last place that he looks at
    Commander enemy;
    std::set<std::pair<int, int>> places;
    while (battle.turn <= 8 && !battle.over) {
        while (battle.side == 1 && enemy.step(battle)) {}
        for (const Unit& unit : battle.units) {
            if (unit.kind == KindId::Quad) places.insert({static_cast<int>(unit.x / 20), static_cast<int>(unit.z / 20)});
        }
        applyOrder(battle, order::End{});
    }
    CHECK(places.size() >= 5);
}

TEST("an attack drone waits a round close to the place before it dives, goes home if nobody shows himself, and the next one takes time") {
    Team team;
    team.find();
    team.plan();
    const int drone = team.launch().id;
    const auto wish = [&] { return team.wishes.at(drone); };
    team.planNextRound();
    CHECK(!wish().strikes && gap(wish().goal, team.unit(2)) > 90 && gap(wish().goal, team.unit(2)) < 130);
    team.planNextRound();
    CHECK(wish().strikes && !wish().goesHome && gap(wish().goal, team.unit(2)) < 70);
    team.memory.clear();
    for (int round = 0; round < 3; round++) team.planNextRound();
    CHECK(wish().goesHome);
    std::erase_if(team.battle.units, [&](const Unit& unit) { return unit.id == drone; });
    team.find();
    team.planNextRound();
    CHECK(!team.wish(1).launches);
    team.planNextRound();
    team.find();
    team.planNextRound();
    CHECK(team.wish(1).launches);
}

TEST("an attack drone dives only on somebody who is worth it") {
    for (const bool isWorthIt : {false, true}) {
        Team team;
        Unit& drone = team.launch();
        static_cast<Point&>(drone) = {team.unit(2).x - 40, team.unit(2).z};
        team.battle.side = 1;
        team.battle.order = {{drone.id, 1, 0, {}}};
        team.battle.at = 0;
        refresh(drone);
        const std::map<int, Wish> wishes = {{drone.id, {.goal = drone, .strikes = true, .strikesFor = isWorthIt ? 0. : 5.}}};
        const std::vector<const Unit*> foes = {&team.unit(2)};
        const std::optional<Outcome> outcome = flyAsTold({team.battle, foes, knownEnemies(team.battle, 1), team.memory, wishes}, drone);
        CHECK(outcome.has_value() == isWorthIt);
    }
}

TEST("two pilots do not go after the same people, and the last drone of a pilot is for something better") {
    Team team;
    team.unit(0).flies = KindId::Fpv;
    team.find();
    team.plan();
    CHECK(team.wish(0).launches != team.wish(1).launches);
    const int drone = team.launch().id;
    team.planNextRound();
    const double first = team.wishes.at(drone).strikesFor;
    team.unit(1).drones = 0;
    team.planNextRound();
    CHECK(team.wishes.at(drone).strikesFor > first);
}

TEST("nobody in the mission with the drone team is struck without a warning: the drone was in the air for two rounds, and somebody heard or saw it in his own turn before") {
    int strikes = 0;
    for (std::uint32_t seed = 1; seed <= 25; seed++) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Drones, seed), again = battle;
        play(battle, TestMission::Drones, Player::Able, 40);
        std::map<int, int> launched;
        std::set<int> known;
        for (const Order& order : battle.orders) {
            if (again.side == 0) {
                known.clear();
                for (const Heard& heard : heardBy(again, 0)) known.insert(heard.drone);
                for (const Unit& unit : again.units) {
                    if (kindOf(unit).air && seen(again, 0, unit)) known.insert(unit.id);
                }
            }
            const int turn = again.turn, side = again.side;
            const std::optional<Outcome> outcome = applyOrder(again, order);
            CHECK(outcome);
            if (!outcome) break;
            for (const Event& event : outcome->events) {
                if (const event::Launched* launch = std::get_if<event::Launched>(&event)) launched[launch->drone] = turn;
                const event::Shot* shot = std::get_if<event::Shot>(&event);
                if (!shot || !shot->suicide || side == 0) continue;
                strikes++;
                CHECK(turn >= launched.at(shot->unit) + 2 && known.contains(shot->unit));
            }
        }
    }
    CHECK(strikes > 10);
}

// ── Search ──

TEST("whoever has taken the place and finds nobody looks for the rest, each in his own way") {
    const auto [x, z] = openField();
    for (const int skill : {CONSCRIPT, SEASONED}) {
        Field1 field({{1, MAN, x, z}, {1, MAN, x + 4, z}, {1, MAN, x + 8, z}, {1, MAN, x + 12, z}, {1, GUNNER, x + 16, z}}, {{skill == CONSCRIPT ? Way::Probe : Way::Assault, {}}});
        field.battle.goal = {{{x, z}, 30, ""}, {0, 3}, 100, {}};
        field.rank(skill);
        const auto searches = [&](std::size_t number) { return !field.wish(number).stays && gap(field.wish(number).goal, field.battle.goal) > 30; };
        field.battle.hold[1] = 3;
        field.plan();
        CHECK(isAt(field.wish(0).goal, field.battle.goal)); // it still decides something to stand there
        field.battle.hold[1] = 4;
        field.planNextRound();
        CHECK(searches(0) && searches(1) && searches(2) && !searches(4) && field.wish(4).sharesGround); // the machine gun watches
        CHECK(searches(3) == (skill == SEASONED));                                                      // poor soldiers go three at a time
        CHECK(field.wish(4).order < field.wish(0).order);                                               // whoever watches is ready before the others go
        const Point first = field.wish(0).goal;
        for (int i = 0; i < 4; i++) static_cast<Point&>(field.unit(static_cast<std::size_t>(i))) = {first.x + i * 4, first.z};
        field.planNextRound();
        CHECK(gap(field.wish(skill == SEASONED ? 4 : 0).goal, first) > 20); // nobody is there, so on to the next place
        CHECK(searches(4) == (skill == SEASONED));                          // good soldiers change over
        field.memory[90] = {{x + 150, z}, field.battle.turn, 0, 0};
        field.planNextRound();
        CHECK(isAt(field.wish(0).goal, {x + 150, z}));
    }
}

TEST("attackers without a place of their own look for the rest, and do not stop when the place changes hands") {
    const auto [x, z] = openField();
    const auto isSearching = [](const Field1& field) { return !field.logs.begin()->second.unsearched.empty(); };
    for (const auto& [band, searches] : {std::pair{Band{Way::Probe, {}}, true}, std::pair{Band{Way::Column, {}}, true}, std::pair{Band{Way::Assault, {}}, true}, std::pair{Band{Way::Assault, {{x + 100, z}}}, false}, std::pair{Band{Way::Defend, {}}, false}}) {
        Field1 field({{1, MAN, x, z}, {1, MAN, x + 4, z}}, {band});
        field.battle.goal = {{{x, z}, 30, ""}, {0, 3}, 100, {}};
        field.battle.hold[1] = 4;
        field.plan();
        CHECK(isSearching(field) == searches);
        field.battle.hold[1] = 0;
        field.planNextRound();
        CHECK(!searches || !isAt(field.wish(1).goal, field.battle.goal));
    }
}

TEST("a place has been looked into when somebody close by has a clear view of it, and nobody is sent where there is no way") {
    const auto [x, z] = openField();
    for (const bool isSmoky : {false, true}) {
        Field1 field({{1, MAN, x, z}, {1, MAN, x + 4, z}}, {{Way::Probe, {}}});
        field.battle.goal = {{{x, z}, 30, ""}, {0, 3}, 100, {}};
        field.battle.hold[1] = 4;
        if (isSmoky) field.battle.smokes.push_back({{x + 2, z}, 12, 2});
        field.plan();
        const std::vector<Point>& places = field.logs.begin()->second.unsearched;
        const Unit& man = field.unit(0);
        CHECK(std::ranges::any_of(places, [&](Point place) { return gap(man, place) < 40; }) == isSmoky);
        CHECK(isSmoky || std::ranges::any_of(places, [&](Point place) { return gap(man, place) > 50 && gap(man, place) < 120 && clear(field.battle, man, eyeOf(man), place, .4); }));
        const Reach reach = flood(field.battle, man, MW + MH);
        CHECK(std::ranges::all_of(places, [&](Point place) { return reach.cost[cellAt(place)] < NO_WAY; }));
    }
}

TEST("every test mission comes to an end, whatever the player does not do") {
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        for (const std::uint32_t seed : {8u, 22u, 25u}) { // in these the last people in Hold were never found
            Battle battle = newTestBattle(mapOf(MapId::Village), static_cast<TestMission>(i), seed);
            play(battle, static_cast<TestMission>(i), Player::Passive, 40);
            CHECK(battle.over);
        }
    }
}

// ── Infiltrate ──

TEST("infiltrators stay quiet and low until they have gathered, and then strike together") {
    const auto [x, z] = openField();
    const Point meeting = {x + 150, z};
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 5, z}, {1, MAN, x + 10, z}}, {{Way::Infiltrate, {meeting}}});
    field.plan();
    CHECK(field.wish(0).isQuiet && field.wish(0).stealth > 0 && isAt(field.wish(0).goal, meeting));
    field.unit(0).x = field.unit(1).x = meeting.x;
    field.planNextRound();
    CHECK(!field.wish(0).isQuiet && isAt(field.wish(0).goal, field.battle.goal));
}

TEST("an infiltrator who is under fire defends himself") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x, z}, {1, MAN, x + 5, z}}, {{Way::Infiltrate, {{x + 150, z}}}});
    field.unit(0).pressure = 20;
    field.plan();
    CHECK(!field.wish(0).isQuiet && field.wish(1).isQuiet);
}

TEST("somebody is easier to notice in front of an enemy than behind a wall") {
    const Map& map = *mapOf(MapId::Village);
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, 1);
    battle.goal.x = battle.goal.z = 0; // nobody looks out from there
    const WallPost post = map.shelter.wallPosts[0][5];
    Unit& man = battle.units.front();
    Memory memory;
    const std::map<int, Wish> wishes;
    const auto exposureFrom = [&](double side) {
        man.x = post.x;
        man.z = post.z;
        memory[1] = {{post.x + side * post.outX * 40, post.z + side * post.outZ * 40}, 1, 0, 0};
        return eyesOn({battle, {}, {}, memory, wishes}, man);
    };
    CHECK(exposureFrom(1) > exposureFrom(-1));
}

TEST("whoever stands behind a house finds the way round it") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
    Unit& man = battle.units.front();
    static_cast<Point&>(man) = {633, 865}; // in the corner of a house, with the goal right behind it
    man.posture = Posture::Crouch;
    settle(man);
    const Memory memory;
    std::map<int, Wish> wishes;
    const Situation now{battle, {}, {}, memory, wishes};
    Wish& wish = wishes[man.id];
    wish.goal = {650, 800};
    wish.stride = 20;
    CHECK(!pickSpot(now, man, flood(battle, man, man.left)));
    const std::optional<Point> next = wayRound(now, man, wish);
    CHECK(next && flood(battle, man, man.left).cost[cellAt(*next)] <= man.left);
}

TEST("a vehicle that arrives on soft ground in the rain does not stand still, but gets to the road and on to the village") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::FirstMorning, 1);
    battle.conditions.weather = district::Weather::RainAndWind;
    Commander enemy;
    std::vector<double> way;
    while (!battle.over && battle.turn < 5) {
        applyOrder(battle, order::End{});
        while (battle.side == 1 && enemy.step(battle)) continue;
        applyOrder(battle, order::End{});
        const auto vehicle = std::ranges::find(battle.units, KindId::Btr, &Unit::kind);
        if (vehicle != battle.units.end()) way.push_back(vehicle->z);
    }
    CHECK(way.size() == 4 && way.back() > way.front() + 60);
}

// ── What the computer may know ──

TEST("the computer does the same wherever an enemy is whom it has never seen") {
    std::vector<Point> ends;
    for (const double hiddenAt : {850.0, 885.0}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::FirstContact, 3);
        for (Unit& unit : battle.units) unit.z = hiddenAt; // behind the rise in the ground
        applyOrder(battle, order::End{});
        Commander enemy;
        while (enemy.step(battle)) CHECK(knownEnemies(battle, 1).empty());
        std::size_t i = 0;
        for (const Unit& unit : battle.units) {
            if (unit.side == 0) continue;
            if (hiddenAt < 860) ends.push_back(unit);
            else CHECK(gap(ends[i++], unit) == 0);
        }
    }
    CHECK(ends.size() == 4);
}

TEST("a drone that hunts howitzers knows where one has fired, but not where it went after that") {
    const auto [x, z] = openField();
    Battle battle = scene({{1, KindId::Lancet, x, z}, {0, KindId::Bohdana, x + 150, z}});
    const Memory memory;
    const std::map<int, Wish> wishes;
    const Situation now{battle, {}, {}, memory, wishes};
    Unit& gun = unitAt(battle, 1);
    const auto isFound = [&] { return gap(ownWish(now, unitAt(battle, 0)).goal, gun) < 160; };
    CHECK(!isFound());
    gun.loud = true;
    CHECK(isFound());
    gun.moved = true;
    CHECK(!isFound());
}

// ── Raids, and leaving ──

namespace {

Unit& gunOf(Battle& battle) { return *std::ranges::find_if(battle.units, &Unit::isTarget); }

void moveOwn(Battle& battle, Point at) {
    for (Unit& unit : battle.units) {
        if (unit.side == 0) static_cast<Point&>(unit) = at;
    }
}

} // namespace

TEST("the ways out are the edge at the player's end and the near part of both sides") {
    const Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
    const Area area = areaOf(battle);
    for (const Point out : {Point{500, area.bottom - 5}, Point{area.left + 5, area.bottom - 80}, Point{area.right - 5, area.bottom - 80}}) CHECK(isWayOut(battle, out));
    for (const Point inside : {Point{area.right - 5, area.top + 100}, Point{500, area.top + 5}, Point{500, 800}}) CHECK(!isWayOut(battle, inside));
}

TEST("once a raid is done, whoever reaches the edge is out, and it is over when nobody is left on the field") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
    moveOwn(battle, {600, 700});
    battle.units.front().z = 880;
    letOut(battle);
    CHECK(isRaid(battle) && !mayLeave(battle) && battle.away.empty());
    battle.units.erase(std::ranges::find_if(battle.units, &Unit::isTarget));
    letOut(battle);
    CHECK(battle.away.size() == 1 && battle.units.front().uid == 2 && fateOf(battle, 1) == Fate::Unhurt && !haveLeft(battle));
    moveOwn(battle, {600, 880});
    letOut(battle);
    checkVictory(battle);
    CHECK(battle.away.size() == 6 && battle.over && battle.over->winner == 0 && battle.over->why == Ending::Away);
}

TEST("whoever is carried out is safe, and whoever is left behind is missing even if the others got away") {
    for (const bool isCarried : {true, false}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
        battle.units.erase(std::ranges::find_if(battle.units, &Unit::isTarget));
        battle.units.erase(std::ranges::find(battle.units, 6, &Unit::uid));
        moveOwn(battle, {600, 880});
        battle.casualties.push_back({{600, isCarried ? 880.0 : 700.0}, 99, 6, KindId::UaRifle, "", Severity::Serious, 3, false, false, false, 0});
        letOut(battle);
        checkVictory(battle);
        CHECK(battle.over && battle.over->winner == 0 && fateOf(battle, 6) == (isCarried ? Fate::SeriousWound : Fate::Missing));
    }
}

TEST("whoever withdraws lets the machine gun fire first, and everybody goes") {
    const auto [x, z] = openField();
    Field1 field({{1, MAN, x + 100, z}, {1, GUNNER, x + 110, z}}, {{Way::Withdraw, {{x, z}}}});
    field.isEnemyLeaving = true; // it does not tempt them to turn round
    field.memory[90] = {{x + 180, z}, 1, 0, 0};
    field.plan();
    for (std::size_t number = 0; number < 2; number++) CHECK(isAt(field.wish(number).goal, {x, z}) && !field.wish(number).stays && field.wish(number).screens);
    CHECK(field.wish(1).suppresses && field.wish(1).order < field.wish(0).order);
}

TEST("the empty gun can be blown up by hand, but not with an enemy beside it") {
    for (const bool isGuarded : {false, true}) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1);
        const Point gun = gunOf(battle);
        CHECK(whyNoDriving(gunOf(battle)) != Refusal::Allowed && !isManned(gunOf(battle), Station::Gun));
        for (Unit& unit : battle.units) {
            if (unit.side == 1 && !unit.isTarget) static_cast<Point&>(unit) = isGuarded ? Point{gun.x + 10, gun.z} : Point{400, 530};
        }
        Outcome outcome;
        destroyByHand(battle, outcome);
        CHECK(!isTargetHit(battle));
        static_cast<Point&>(battle.units.front()) = {gun.x - 8, gun.z};
        destroyByHand(battle, outcome);
        CHECK(isTargetHit(battle) == !isGuarded);
    }
}

TEST("whoever has held long enough may go or stay, and is not beaten for leaving the square") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, 1);
    battle.hold[1] = battle.goal.win[1];
    Battle later = battle;
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 1);
    later.turn = later.plan->leaveFrom;
    for (int i = 0; i < 9; i++) addUnit(later, 1, KindId::RuRifle, {500.0 + i * 5, 712});
    checkVictory(later);
    CHECK(!later.over && mayLeave(later));
    moveOwn(later, {600, 880});
    letOut(later);
    checkVictory(later);
    CHECK(later.over && later.over->winner == 0 && later.over->why == Ending::Away);
}

TEST("an attack is not beaten as long as more of it is on the way") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, 1);
    checkVictory(battle);
    CHECK(!battle.over);
    battle.turn = battle.plan->waves.back().round;
    battle.side = 1;
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 0);
}

TEST("everybody in the test missions who carries a missile has the points to fire it") {
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const Battle battle = newTestBattle(mapOf(MapId::Village), static_cast<TestMission>(i), 1);
        for (const Unit& unit : battle.units) {
            const Weapon* missile = isSoldier(unit) ? weaponOf(kindOf(unit), WeaponId::Nlaw) : nullptr;
            CHECK(!missile || poolOf(unit) >= missile->points);
        }
    }
}

TEST("every defender of the square lies in a trench, and some trenches are empty") {
    const Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Assault, 1);
    const auto isManned = [&](const Work& work) { return std::ranges::any_of(battle.units, [&](const Unit& unit) { return gap(unit, work) < 1; }); };
    CHECK(std::ranges::all_of(battle.units, [&](const Unit& unit) { return unit.side == 0 || workAt(battle, unit); }));
    CHECK(!std::ranges::all_of(battle.works, isManned));
}

TEST("nobody starts a test mission inside a house, where he could neither see nor be found, and neither does a trench") {
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const Battle battle = newTestBattle(mapOf(MapId::Village), static_cast<TestMission>(i), 1);
        const auto isInside = [&](Point at) { return battle.map->kindAt(at) == Ground::House || battle.map->kindAt(at) == Ground::Obstacle; };
        CHECK(std::ranges::none_of(battle.units, isInside));
        CHECK(std::ranges::none_of(battle.works, isInside));
    }
}

TEST("every wave of the test missions has room to arrive") {
    for (const TestMission mission : {TestMission::Hold, TestMission::Raid, TestMission::FirstContact}) {
        const Battle battle = newTestBattle(mapOf(MapId::Village), mission, 1);
        for (const Wave& wave : battle.plan->waves) {
            for (const PlannedUnit& unit : wave.units) {
                const Point at = flip(unit);
                const Ground under = battle.map->kindAt(at);
                CHECK(isInArea(battle, at) && under != Ground::House && under != Ground::Obstacle);
                CHECK(unit.band <= static_cast<int>(battle.plan->bands.size()));
            }
        }
    }
}

TEST("no mission starts unfairly: whoever only waits loses nobody in the first round, and whoever blunders on loses less than one") {
    constexpr int BATTLES = 20;
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const auto mission = static_cast<TestMission>(i);
        int blunders = 0;
        for (std::uint32_t seed = 1; seed <= BATTLES; seed++) {
            Battle waited = newTestBattle(mapOf(MapId::Village), mission, seed), blundered = waited;
            CHECK(play(waited, mission, Player::Passive, 1).front() == 0);
            blunders += play(blundered, mission, Player::Clumsy, 1).front();
        }
        CHECK(blunders < BATTLES);
    }
}

TEST("a vehicle that has just driven up does not fire its big gun at people before its next turn") {
    const auto [x, z] = openField();
    Field1 field({{1, KindId::Btr, x, z}, {0, KindId::UaRifle, x + 150, z}}, {{Way::Assault, {}}});
    const std::vector<const Unit*> foes = {&field.unit(1)};
    const Known known = {field.unit(1).id};
    const Situation now{field.battle, foes, known, field.memory, field.wishes};
    CHECK(bestShot(now, field.unit(0), WeaponSlot::Main));
    field.unit(0).moved = true;
    CHECK(!bestShot(now, field.unit(0), WeaponSlot::Main) && bestShot(now, field.unit(0), WeaponSlot::Bonus));
    field.plan();
    CHECK(field.wish(0).opensWithin > 0); // nor in the round in which it arrives
    field.planNextRound();
    CHECK(field.wish(0).opensWithin == 0);
}
