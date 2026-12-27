#include "Kombat/TestBattle.h"

#include "Rules.h"

namespace kombat {
namespace {

using enum KindId;
using enum SoldierTrait;

constexpr Person GROUP[] = {
    {UaLeader, "Olena Marchenko", VETERAN, "A sergeant since 2022. She has seen columns burn on this very road, and nothing hurries her.", traitsOf({OldHand, KnowsHisPeople}), true, {}, 3},
    {UaGunner, "Bohdan Kravchuk", SEASONED, "Laid bricks before the war. Knows exactly what a wall will stop.", traitsOf({CalmUnderFire, Ox}), true, WeaponId::Nlaw},
    {UaRocket, "Taras Melnyk", SEASONED, "Two tanks so far. He does not count them aloud.", traitsOf({Hunter, TunnelVision}), false, {}, 1},
    {UaMedic, "Iryna Sydorenko", REGULAR, "Rode an ambulance in Poltava. Gets there first and leaves last.", traitsOf({DragHim, Runner}), false, {}, 6},
    {UaPilot, "Nadia Kravets", REGULAR, "An electrician who flies as if the drone were on rails. Has never fought beside a tank.", traitsOf({SticksLegend, Jumpy})},
    {UaRifle, "Petro Hnatiuk", RESERVIST, "Nineteen days at the front. Writes to his sister every evening.", traitsOf({EagleEyes, Freezes}), false, {}, 4},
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

/** Places of side 1 are given as they lie on the map, and turned round for the plan. */
void addEnemies(std::vector<PlannedUnit>& units, int skill, std::initializer_list<Spot> spots) {
    for (const auto& [at, kind] : spots) units.push_back(planned({flip(at), kind}, skill));
}

void addGroup(std::vector<PlannedUnit>& units, const std::array<Point, std::size(GROUP)>& places) {
    for (std::size_t i = 0; i < std::size(GROUP); i++) {
        PlannedUnit unit = planned({places[i], GROUP[i].kind}, GROUP[i].skill);
        const std::optional<DroneLoad>& load = kindOf(GROUP[i].kind).drones;
        unit.veteran = PlannedUnit::Veteran{static_cast<int>(i) + 1, kindOf(GROUP[i].kind).hp, {std::string(GROUP[i].name)}, std::nullopt, load ? load->count : 0};
        unit.traits = GROUP[i].traits;
        unit.leads = GROUP[i].leads;
        if (GROUP[i].closeTo) unit.friends = {GROUP[i].closeTo};
        if (GROUP[i].bringsOne) {
            unit.kit = kitOf(GROUP[i].kind);
            unit.kit->ammo[*GROUP[i].bringsOne]++;
        }
        units.push_back(std::move(unit));
    }
}

void addAllies(std::vector<PlannedUnit>& units, std::initializer_list<Spot> spots) {
    for (const Spot& spot : spots) {
        units.push_back(planned(spot, REGULAR));
        units.back().isAllied = true;
    }
}

/** What both battles have in common: the same small field round the same square. */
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
    plan.goal.limit = 10;
    plan.goal.holder = 0;
    addGroup(plan.forces[0], {{{497, 792}, {470, 776}, {527, 780}, {500, 812}, {486, 832}, {540, 800}}});
    addAllies(plan.forces[0], {{{386, 790}, T64}, {{372, 776}, UaLeader}, {{360, 770}, UaRifle}, {{400, 778}, UaGunner}, {{352, 790}, UaRifle}, {{372, 806}, UaRifle}});

    Wave first{1, {}}, second{3, {}}, third{5, {}}, fourth{7, {}};
    // People with a week of training come first, out of the yards and straight at the square.
    addEnemies(first.units, CONSCRIPT, {{{412, 530}, RuRifle}, {{424, 528}, RuRifle}, {{434, 532}, RuRifle}, {{556, 543}, RuRifle}, {{566, 541}, RuRifle}, {{576, 545}, RuRifle}, {{622, 548}, RuRifle}, {{360, 526}, RuRifle}});
    addEnemies(second.units, CONSCRIPT, {{{418, 530}, RuRifle}, {{430, 528}, RuRifle}, {{552, 536}, RuGunner}, {{572, 542}, RuRifle}, {{626, 546}, RuRifle}});
    addEnemies(second.units, REGULAR, {{{500, 526}, Btr}});
    // Then those who know what they are doing, on both sides at once.
    addEnemies(third.units, SEASONED, {{{356, 526}, RuGunner}, {{366, 524}, RuRocket}, {{636, 548}, RuGunner}, {{626, 546}, RuRocket}, {{646, 552}, RuRifle}});
    addEnemies(fourth.units, REGULAR, {{{505, 526}, T90}});
    addEnemies(fourth.units, RESERVIST, {{{420, 530}, RuRifle}, {{430, 528}, RuRifle}, {{564, 541}, RuRifle}, {{574, 543}, RuRocket}});
    plan.waves = {first, second, third, fourth};
    return plan;
}

/**
 * House by house from the west end of the village. Nobody sees the group where it starts, with the tank beside it. The enemy is
 * dug in round the square and falls back once enough of his people are lost. His carrier comes only after a few rounds.
 */
Plan takeTheSquare() {
    Plan plan = planFor({352, 736});
    plan.goal.limit = NO_LIMIT;
    plan.goal.holder = 1;
    plan.breaksAt = .7;
    addGroup(plan.forces[0], {{{361, 703}, {360, 709}, {361, 715}, {354, 704}, {353, 711}, {355, 717}}});
    addAllies(plan.forces[0], {{{352, 693}, T64}, {{347, 700}, UaLeader}, {{347, 707}, UaRifle}, {{347, 714}, UaGunner}, {{348, 721}, UaRifle}, {{353, 724}, UaRifle}});

    std::vector<PlannedUnit>& enemies = plan.forces[1];
    addEnemies(enemies, CONSCRIPT, {{{446, 712}, RuRifle}, {{470, 748}, RuRifle}, {{504, 742}, RuRifle}, {{526, 746}, RuRifle}, {{560, 740}, RuRifle}});
    addEnemies(enemies, RESERVIST, {{{466, 734}, RuRifle}, {{560, 726}, RuRifle}, {{520, 690}, RuRocket}});
    addEnemies(enemies, SEASONED, {{{530, 712}, RuGunner}, {{478, 740}, RuGunner}, {{500, 684}, RuRifle}, {{556, 684}, RuRocket}, {{468, 648}, RuRifle}});
    for (PlannedUnit& enemy : enemies) enemy.isGuard = true;
    Wave help{4, {}};
    addEnemies(help.units, REGULAR, {{{640, 706}, Btr}});
    plan.waves = {help};
    return plan;
}

} // namespace

std::span<const Person> testGroup() { return GROUP; }

Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed) {
    return newBattle(std::move(village), Faction::UA, seed, mission == TestMission::Hold ? holdTheSquare() : takeTheSquare());
}

} // namespace kombat
