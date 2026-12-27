#include "Kombat/TestBattle.h"

#include "Rules.h"

namespace kombat {
namespace {

using enum KindId;

constexpr Person GROUP[] = {
    {UaLeader, "Olena Marchenko", VETERAN, "A sergeant since 2022. She has seen columns burn on this very road, and nothing hurries her."},
    {UaGunner, "Bohdan Kravchuk", SEASONED, "Laid bricks before the war. Knows exactly what a wall will stop."},
    {UaRocket, "Taras Melnyk", SEASONED, "Two tanks so far. He does not count them aloud."},
    {UaMedic, "Iryna Sydorenko", REGULAR, "Rode an ambulance in Poltava. Gets there first and leaves last."},
    {UaPilot, "Nadia Kravets", REGULAR, "An electrician who flies as if the drone were on rails. Has never fought beside a tank."},
    {UaRifle, "Petro Hnatiuk", RESERVIST, "Nineteen days at the front. Writes to his sister every evening."},
};

/** The same people on the first morning, before any of them had been in a fight. */
constexpr Person FIRST_MORNING[] = {
    {UaLeader, "Olena Marchenko", REGULAR, "A sergeant on paper. The officer cannot be reached, so since five o'clock this morning everybody looks at her."},
    {UaGunner, "Bohdan Kravchuk", REGULAR, "Laid bricks until yesterday. He has fired the machine gun on the range, twice."},
    {UaRocket, "Taras Melnyk", REGULAR, "Has had two days with the launcher and has read the manual three times."},
    {UaMedic, "Iryna Sydorenko", REGULAR, "Came straight from her ambulance, with her own bag."},
};

constexpr Area FIELD = {345, 515, 655, 890};
constexpr int NO_LIMIT = 1000;      // rounds
constexpr double VEHICLE_PACE = .3; // the field is a third as wide as the maps that vehicles were made for

struct Spot {
    Point at;
    KindId kind{};
};

PlannedUnit planned(Spot spot, int skill) {
    PlannedUnit unit;
    unit.x = spot.at.x;
    unit.z = spot.at.z;
    unit.kind = spot.kind;
    unit.skill = skill;
    if (!kindOf(spot.kind).inf) unit.boost.move = VEHICLE_PACE;
    return unit;
}

/** Places of side 1 are given as they lie on the map, and turned round for the plan. `band`: its number, or 0. */
void addEnemies(std::vector<PlannedUnit>& units, int skill, int band, std::initializer_list<Spot> spots) {
    for (const auto& [at, kind] : spots) {
        units.push_back(planned({flip(at), kind}, skill));
        units.back().band = band;
    }
}

void addGroup(std::vector<PlannedUnit>& units, std::span<const Person> group, std::initializer_list<Point> places) {
    const Point* place = places.begin();
    for (const Person& person : group) {
        PlannedUnit unit = planned({*place++, person.kind}, person.skill);
        const std::optional<DroneLoad>& load = kindOf(person.kind).drones;
        const int uid = static_cast<int>(units.size()) + 1;
        unit.veteran = PlannedUnit::Veteran{uid, kindOf(person.kind).hp, {std::string(person.name)}, std::nullopt, load ? load->count : 0};
        units.push_back(std::move(unit));
    }
}

void addAllies(std::vector<PlannedUnit>& units, std::initializer_list<Spot> spots) {
    for (const Spot& spot : spots) {
        units.push_back(planned(spot, REGULAR));
        units.back().isAllied = true;
    }
}

/** What all battles have in common: the same small field round the same square. */
Plan planFor(Point rearPoint) {
    Plan plan;
    plan.map = MapId::Village;
    plan.area = FIELD;
    plan.sideBySide = true;
    plan.goal.name = "the village square";
    plan.goal.x = 500;
    plan.goal.z = 712;
    plan.goal.r = 45;
    plan.rearPoint = rearPoint;
    return plan;
}

/** The enemy comes in waves, the worst soldiers first. */
Plan holdTheSquare() {
    Plan plan = planFor({500, 874});
    plan.goal.win = {0, 3};
    plan.goal.limit = NO_LIMIT;
    plan.goal.holder = 0;
    plan.leaveFrom = 9;
    plan.breaksAt = .85;
    addGroup(plan.forces[0], GROUP, {{497, 792}, {470, 776}, {527, 780}, {500, 812}, {486, 832}, {540, 800}});
    addAllies(plan.forces[0], {{{386, 790}, T64}, {{372, 776}, UaLeader}, {{360, 770}, UaRifle}, {{400, 778}, UaGunner}, {{352, 790}, UaRifle}, {{372, 806}, UaRifle}});

    // People with a week of training are sent straight at the square, a few at a time. Those who know what they are doing come after them, on both sides at once.
    plan.bands = {{Way::Probe, {}}, {Way::Probe, {}}, {Way::Assault, {}, 2}, {Way::Assault, {}}, {Way::Assault, {}}, {Way::Assault, {}}};
    Wave first{1, {}}, second{3, {}}, third{5, {}}, fourth{7, {}};
    addEnemies(first.units, CONSCRIPT, 1, {{{412, 530}, RuRifle}, {{424, 528}, RuRifle}, {{434, 532}, RuRifle}, {{556, 543}, RuRifle}, {{566, 541}, RuRifle}, {{576, 545}, RuRifle}, {{622, 548}, RuRifle}, {{360, 526}, RuRifle}});
    addEnemies(second.units, CONSCRIPT, 2, {{{418, 530}, RuRifle}, {{430, 528}, RuRifle}, {{552, 536}, RuGunner}, {{572, 542}, RuRifle}, {{626, 546}, RuRifle}});
    addEnemies(second.units, REGULAR, 3, {{{500, 526}, Btr}});
    addEnemies(third.units, SEASONED, 4, {{{356, 526}, RuGunner}, {{366, 524}, RuRocket}});
    addEnemies(third.units, SEASONED, 5, {{{636, 548}, RuGunner}, {{626, 546}, RuRocket}, {{646, 552}, RuRifle}});
    addEnemies(fourth.units, REGULAR, 6, {{{505, 526}, T90}});
    addEnemies(fourth.units, RESERVIST, 6, {{{420, 530}, RuRifle}, {{430, 528}, RuRifle}, {{564, 541}, RuRifle}, {{574, 543}, RuRocket}});
    plan.waves = {first, second, third, fourth};
    return plan;
}

/** The group starts behind a farmhouse, out of most of the enemy's sight. He is there from the start, dug in round the square, and falls back once enough of his people are lost. */
Plan takeTheSquare() {
    Plan plan = planFor({440, 879});
    plan.goal.limit = NO_LIMIT;
    plan.goal.holder = 1;
    plan.breaksAt = .7;
    addGroup(plan.forces[0], GROUP, {{436, 849}, {432, 849}, {428, 849}, {436, 853}, {432, 853}, {428, 853}});
    addAllies(plan.forces[0], {{{582, 873}, T64}, {{583, 862}, UaLeader}, {{579, 862}, UaRifle}, {{575, 862}, UaGunner}, {{651, 868}, UaRifle}, {{647, 871}, UaRifle}});

    plan.bands = {{Way::Defend, {{500, 690}, {500, 640}}}, {Way::Defend, {{520, 650}}}};
    std::vector<PlannedUnit>& enemies = plan.forces[1];
    addEnemies(enemies, CONSCRIPT, 1, {{{436, 740}, RuRifle}, {{468, 748}, RuRifle}, {{526, 746}, RuRifle}, {{612, 756}, RuRifle}, {{400, 734}, RuRifle}, {{504, 742}, RuRifle}, {{642, 760}, RuRifle}});
    addEnemies(enemies, RESERVIST, 1, {{{446, 718}, RuRifle}, {{560, 740}, RuRifle}, {{520, 690}, RuRocket}, {{606, 742}, RuRocket}});
    addEnemies(enemies, SEASONED, 2, {{{530, 712}, RuGunner}, {{468, 722}, RuGunner}, {{578, 728}, RuGunner}, {{480, 684}, RuRifle}, {{556, 684}, RuRocket}, {{428, 668}, RuRifle}});
    addEnemies(enemies, REGULAR, 0, {{{498, 664}, Btr}});
    for (PlannedUnit& enemy : enemies) enemy.isGuard = true;
    return plan;
}

/** A howitzer stands behind a house, under a net, while its crew sleeps. A few guards are round it, and better men are not far. */
Plan raidTheGun() {
    Plan plan = planFor({610, 880});
    plan.goal.name = "the howitzer";
    plan.goal.x = 630;
    plan.goal.z = 677;
    plan.goal.r = 20;
    plan.goal.limit = 24;
    plan.goal.holder = 1;
    addGroup(plan.forces[0], GROUP, {{636, 872}, {630, 872}, {642, 872}, {633, 876}, {639, 876}, {627, 876}});

    plan.bands = {{Way::Defend, {{625, 668}}}, {Way::Assault, {{630, 690}}}, {Way::Assault, {{600, 730}}}};
    std::vector<PlannedUnit>& guards = plan.forces[1];
    addEnemies(guards, REGULAR, 0, {{plan.goal, Msta}});
    guards.back().isTarget = true;
    guards.back().veteran = PlannedUnit::Veteran{0, kindOf(Msta).hp, {}, std::nullopt, 0}; // nobody is in it
    guards.back().fitted[Upgrade::Netting] = guards.back().fitted[Upgrade::Cage] = true;
    addEnemies(guards, RESERVIST, 1, {{{602, 704}, RuGunner}, {{641, 697}, RuRifle}});
    addEnemies(guards, CONSCRIPT, 1, {{{598, 676}, RuRifle}, {{608, 744}, RuRifle}, {{645, 762}, RuRifle}});
    for (PlannedUnit& guard : guards) guard.isGuard = true;

    Wave near{8, {}}, far{10, {}};
    addEnemies(near.units, SEASONED, 2, {{{600, 552}, RuGunner}, {{608, 548}, RuRifle}, {{616, 552}, RuRifle}});
    addEnemies(far.units, REGULAR, 3, {{{496, 530}, RuRifle}, {{505, 526}, RuGunner}, {{514, 530}, RuRifle}});
    plan.waves = {near, far};
    return plan;
}

/** A vehicle drives in ahead of the column, with men on foot beside it. Nobody has told them that anybody is here. */
Plan meetTheScouts() {
    Plan plan = planFor({500, 874});
    plan.goal.win = {0, 3};
    plan.goal.limit = 10;
    plan.goal.holder = 0;
    plan.breaksAt = .6;
    addGroup(plan.forces[0], FIRST_MORNING, {{487, 746}, {465, 710}, {535, 696}, {461, 750}});
    for (PlannedUnit& person : plan.forces[0]) person.isGuard = true; // lying in wait
    plan.bands = {{Way::Column, {}}};
    Wave scouts{1, {}};
    addEnemies(scouts.units, REGULAR, 1, {{{496, 530}, RuRifle}, {{505, 526}, Btr}, {{512, 534}, RuGunner}, {{500, 540}, RuRifle}});
    plan.waves = {scouts};
    return plan;
}

Plan planOf(TestMission mission) {
    switch (mission) {
        case TestMission::Hold: return holdTheSquare();
        case TestMission::Assault: return takeTheSquare();
        case TestMission::Raid: return raidTheGun();
        case TestMission::FirstContact: return meetTheScouts();
    }
    return {};
}

} // namespace

std::span<const Person> testGroup(TestMission mission) { return mission == TestMission::FirstContact ? std::span<const Person>(FIRST_MORNING) : GROUP; }

Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed) { return newBattle(std::move(village), Faction::UA, seed, planOf(mission)); }

} // namespace kombat
