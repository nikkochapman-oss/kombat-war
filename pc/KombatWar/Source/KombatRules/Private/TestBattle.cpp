#include "Kombat/TestBattle.h"

#include "Rules.h"

namespace kombat {
namespace {

using enum KindId;
using enum SoldierTrait;

constexpr Person GROUP[] = {
    {UaLeader, "Olena Marchenko", VETERAN, "A sergeant since 2022. She has seen columns burn on this very road, and nothing hurries her.", traitsOf({OldHand, KnowsHisPeople}), true, {}, 3},
    {UaGunner, "Bohdan Kravchuk", SEASONED, "Laid bricks before the war. Knows exactly what a wall will stop.", traitsOf({CalmUnderFire, Ox}), true, Load::Nlaw},
    {UaRocket, "Taras Melnyk", SEASONED, "Two tanks so far. He does not count them aloud.", traitsOf({Hunter, TunnelVision}), false, {}, 1},
    {UaMedic, "Iryna Sydorenko", REGULAR, "Rode an ambulance in Poltava. Gets there first and leaves last.", traitsOf({DragHim, Runner, EarForDrones}), false, {}, 6},
    {UaPilot, "Nadia Kravets", REGULAR, "An electrician who flies as if the drone were on rails. Has never fought beside a tank.", traitsOf({SticksLegend, Jumpy})},
    {UaRifle, "Petro Hnatiuk", RESERVIST, "Nineteen days at the front. Writes to his sister every evening.", traitsOf({EagleEyes, Freezes}), false, {}, 4},
};

/** The four of the first morning, before any of them had been in a fight. See pc/words/first_morning.json. */
constexpr Person FIRST_MORNING[] = {
    {UaLeader, "Andrii Stetsenko", REGULAR, "A crane driver, and a sergeant on paper. The officer cannot be reached, so since this morning everybody looks at him.", {}, true},
    {UaGunner, "Bohdan Kravchuk", REGULAR, "Laid bricks until yesterday. Knocks on a wall before he trusts it."},
    {UaRocket, "Zakhar Perevoznyk", REGULAR, "Has driven the minibus through this town for twenty years. Somebody had to carry the launcher.", {}, false, Load::Nlaw},
    {UaMedic, "Iryna Sydorenko", REGULAR, "Eleven years on an ambulance. Has checked where everybody keeps the tourniquet."},
};

constexpr int DRIVER = 3;           // Zakhar's number in that list

constexpr Area FIELD = {345, 515, 655, 890};
constexpr int ATTACK_CALLED_OFF = 30; // round after which brigade gives up on an attack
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

/** One of the enemy's people who flies drones of this kind. */
void addPilot(std::vector<PlannedUnit>& units, Point at, int band, KindId drone, int count) {
    addEnemies(units, SEASONED, band, {{at, RuRifle}});
    units.back().kit = kitOf(RuRifle);
    units.back().kit->drones = DroneLoad{drone, count};
}

void addGroup(std::vector<PlannedUnit>& units, std::span<const Person> group, std::initializer_list<Point> places) {
    const Point* place = places.begin();
    for (const Person& person : group) {
        PlannedUnit unit = planned({*place++, person.kind}, person.skill);
        const int uid = static_cast<int>(units.size()) + 1;
        unit.veteran = PlannedUnit::Veteran{uid, kindOf(person.kind).hp, {std::string(person.name)}, std::nullopt, 0}; // his drones are in his kit
        unit.traits = person.traits;
        unit.leads = person.leads;
        if (person.closeTo) unit.friends = {person.closeTo};
        units.push_back(std::move(unit));
    }
}

/** They stay where they are until the player calls them, so that little is won or lost without him. See defend() in Tactics.cpp. */
void addAllies(Plan& plan, std::initializer_list<Spot> spots) {
    plan.bands.push_back({Way::Defend, {}});
    for (const Spot& spot : spots) {
        PlannedUnit unit = planned(spot, REGULAR);
        unit.isAllied = true;
        unit.band = static_cast<int>(plan.bands.size());
        plan.forces[0].push_back(unit);
    }
}

/** A short trench at each of these places, as they lie on the map. */
void addTrenches(Plan& plan, std::initializer_list<Point> places) {
    for (const Point place : places) plan.works.push_back({place, WorkKind::Trench});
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
    plan.support = {{BatteryId::Mortars82, 0, REGULAR, 2}};
    plan.breaksAt = .76;
    addGroup(plan.forces[0], GROUP, {{497, 792}, {470, 776}, {527, 780}, {500, 812}, {486, 832}, {540, 800}});
    addTrenches(plan, {{497, 792}, {470, 776}, {527, 780}, {500, 812}, {486, 832}, {540, 800}});

    // People with a week of training are sent straight at the square, a few at a time. Those who know what they are doing come after them, on both sides at once.
    plan.bands = {{Way::Probe, {}}, {Way::Probe, {}}, {Way::Assault, {}, 2}, {Way::Assault, {}}, {Way::Assault, {}}, {Way::Assault, {}}};
    addAllies(plan, {{{456, 790}, T64}, {{430, 776}, UaLeader}, {{418, 770}, UaRifle}, {{440, 778}, UaGunner}, {{410, 790}, UaRifle}, {{430, 806}, UaRifle}}); // the tank sees most of the square from there
    Wave first{1, {}}, second{3, {}}, third{5, {}}, fourth{7, {}};
    addEnemies(first.units, CONSCRIPT, 1, {{{412, 530}, RuRifle}, {{424, 528}, RuRifle}, {{434, 532}, RuRifle}, {{556, 543}, RuRifle}, {{566, 541}, RuRifle}, {{576, 545}, RuRifle}, {{622, 548}, RuRifle}, {{360, 526}, RuRifle}});
    addEnemies(second.units, CONSCRIPT, 2, {{{418, 530}, RuRifle}, {{430, 528}, RuRifle}, {{552, 536}, RuGunner}, {{572, 542}, RuRifle}, {{626, 546}, RuRifle}});
    addEnemies(second.units, REGULAR, 3, {{{500, 526}, Btr}});
    addEnemies(third.units, SEASONED, 4, {{{356, 526}, RuGunner}, {{366, 524}, RuRocket}, {{376, 526}, RuRifle}});
    addEnemies(third.units, SEASONED, 5, {{{636, 548}, RuGunner}, {{626, 546}, RuRocket}, {{646, 552}, RuRifle}});
    addEnemies(fourth.units, REGULAR, 6, {{{505, 526}, T90}});
    addEnemies(fourth.units, REGULAR, 6, {{{420, 530}, RuRifle}, {{430, 528}, RuRifle}, {{564, 541}, RuRifle}, {{574, 543}, RuRocket}});
    plan.waves = {first, second, third, fourth};
    return plan;
}

/**
 * House by house from the west end of the village. Nobody sees the group where it starts, with the tank beside it. The enemy is
 * dug in round the square and falls back once enough of his people are lost. His carrier comes only after a few rounds.
 */
Plan takeTheSquare() {
    Plan plan = planFor({352, 736});
    plan.goal.limit = ATTACK_CALLED_OFF;
    plan.goal.holder = 1;
    plan.breaksAt = .7;
    plan.support = {{BatteryId::Mortars82, 0, REGULAR, 1}, {BatteryId::Howitzers155, 0, REGULAR, 1}};
    addGroup(plan.forces[0], GROUP, {{361, 703}, {360, 709}, {361, 715}, {354, 704}, {353, 711}, {355, 717}});

    plan.bands = {{Way::Defend, {{540, 690}, {560, 640}}}, {Way::Defend, {{560, 650}}}, {Way::Assault, {}}, {Way::Infiltrate, {{385, 668}}}, {Way::Fly, {}}}; // those who defend go back to the east, away from the attack
    addAllies(plan, {{{352, 693}, T64}, {{347, 700}, UaLeader}, {{347, 707}, UaRifle}, {{347, 714}, UaGunner}, {{348, 721}, UaRifle}, {{353, 724}, UaRifle}});
    std::vector<PlannedUnit>& enemies = plan.forces[1];
    addEnemies(enemies, CONSCRIPT, 1, {{{446, 712}, RuRifle}, {{470, 748}, RuRifle}, {{504, 742}, RuRifle}, {{526, 746}, RuRifle}, {{560, 740}, RuRifle}});
    addEnemies(enemies, RESERVIST, 1, {{{466, 734}, RuRifle}, {{560, 726}, RuRifle}, {{520, 690}, RuRocket}});
    addEnemies(enemies, SEASONED, 2, {{{530, 712}, RuGunner}, {{478, 740}, RuGunner}, {{500, 684}, RuRifle}, {{556, 684}, RuRocket}, {{468, 648}, RuRifle}});
    for (PlannedUnit& enemy : enemies) {
        enemy.isGuard = true;
        addTrenches(plan, {flip(enemy)});
    }
    addTrenches(plan, {{540, 690}, {560, 645}, {488, 712}, {438, 738}}); // for those who fall back, and two that stand empty
    Wave help{4, {}};
    addEnemies(help.units, REGULAR, 3, {{{640, 706}, Btr}});
    Wave round{4, {}, true}, more{6, {}, true}, eyes{7, {}, true}; // left alone, he sends somebody round the north, brings up people for the square, and looks from above
    addEnemies(round.units, SEASONED, 4, {{{452, 522}, RuRifle}, {{460, 520}, RuGunner}, {{444, 520}, RuRifle}});
    addEnemies(more.units, REGULAR, 3, {{{640, 700}, RuGunner}, {{644, 708}, RuRifle}, {{640, 716}, RuRifle}});
    addPilot(eyes.units, {620, 640}, 5, Quad, 2);
    addPilot(eyes.units, {628, 636}, 5, Ghoul, 3);
    plan.waves = {help, round, more, eyes};
    return plan;
}

/** A howitzer stands behind a house, under a net, while its crew sleeps. A few guards are round it, and better men are not far. The group starts behind another house, where none of the guards sees it. */
Plan raidTheGun() {
    Plan plan = planFor({610, 880});
    plan.goal.name = "the howitzer";
    plan.goal.x = 630;
    plan.goal.z = 677;
    plan.goal.r = 16;
    plan.goal.limit = 24;
    plan.goal.holder = 1;
    addGroup(plan.forces[0], GROUP, {{645, 870}, {640, 870}, {650, 870}, {640, 876}, {645, 876}, {650, 876}});

    plan.bands = {{Way::Defend, {{625, 668}}}, {Way::Assault, {{630, 690}}}, {Way::Assault, {{600, 730}}}};
    std::vector<PlannedUnit>& guards = plan.forces[1];
    addEnemies(guards, REGULAR, 0, {{plan.goal, Msta}});
    guards.back().isTarget = true;
    guards.back().veteran = PlannedUnit::Veteran{0, kindOf(Msta).hp, {}, std::nullopt, 0}; // nobody is in it
    guards.back().fitted[Upgrade::Netting] = guards.back().fitted[Upgrade::Cage] = true;
    addEnemies(guards, RESERVIST, 1, {{{641, 697}, RuRifle}});
    addEnemies(guards, CONSCRIPT, 1, {{{602, 704}, RuRifle}, {{608, 744}, RuRifle}});
    for (PlannedUnit& guard : guards) {
        guard.isGuard = true;
        guard.holdsFire = !guard.isTarget;
    }

    Wave near{12, {}}, far{15, {}};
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

/**
 * The same vehicle, seen from the school at the bend. They have fought for a turn or two and it seems to be over when a burst comes out of an
 * upstairs window across the road, and the man at the radio goes down in the open. Then it is about reaching him, and about that window.
 */
Plan holdTheSchool() {
    Plan plan = planFor({440, 880});
    plan.goal.win = {0, 3};
    plan.goal.limit = 14;
    plan.goal.holder = 0;
    plan.breaksAt = .2; // they have come to look, and go back as soon as they lose something
    addGroup(plan.forces[0], FIRST_MORNING, {{468, 726}, {468, 732}, {474, 748}, {463, 752}});
    for (PlannedUnit& person : plan.forces[0]) person.isGuard = person.holdsFire = true; // nobody fires until the sergeant does
    plan.bands = {{Way::Column, {}}};
    Wave scouts{1, {}};
    addEnemies(scouts.units, RESERVIST, 1, {{{505, 526}, Btr}, {{496, 530}, RuRifle}, {{512, 534}, RuRifle}, {{500, 540}, RuRifle}, {{509, 542}, RuRifle}});
    plan.waves = {scouts};
    ScriptedHit hit{5, DRIVER, {}};
    addEnemies(hit.windows, RESERVIST, 0, {{{537, 752}, RuRifle}, {{539, 663}, RuRifle}}); // the yellow house and the pharmacy
    for (PlannedUnit& shooter : hit.windows) shooter.isGuard = true;
    plan.scriptedHit = hit;
    return plan;
}

/**
 * Three pilots sit behind two houses at the far end: one looks from above, one flies attack drones over the radio and one on a
 * fibre. A few men guard them and the square. Whoever stands on the square for four rounds has it, but two people cannot hold it.
 * Without attack drones, or somebody to fly them, the rest go.
 */
Plan crossUnderDrones() {
    Plan plan = planFor({440, 880});
    plan.goal.win = {4, 0};
    plan.goal.limit = 30;
    plan.goal.holder = 1;
    plan.fewestToHold = 3;
    plan.restsOnDrones = true;
    plan.support = {{BatteryId::Mortars82, 0, REGULAR, 1}};
    addGroup(plan.forces[0], GROUP, {{436, 847}, {428, 848}, {445, 848}, {452, 846}, {440, 853}, {421, 846}});
    addTrenches(plan, {{436, 847}, {428, 848}, {445, 848}, {452, 846}, {421, 846}, {456, 806}, {478, 786}, {452, 768}, {478, 744}, {505, 751}, {490, 728}, {514, 726}, {478, 706}});
    plan.works.push_back({{440, 853}, WorkKind::Dugout, 0, 0});

    plan.bands = {{Way::Fly, {}}, {Way::Defend, {}}};
    std::vector<PlannedUnit>& enemies = plan.forces[1];
    addPilot(enemies, {430, 537}, 1, Quad, 2);
    addPilot(enemies, {420, 537}, 1, Fpv, 3);
    addPilot(enemies, {362, 532}, 1, Ghoul, 3);
    addEnemies(enemies, CONSCRIPT, 2, {{{512, 684}, RuRifle}});
    addEnemies(enemies, RESERVIST, 2, {{{396, 556}, RuRifle}, {{440, 552}, RuRifle}});
    for (PlannedUnit& enemy : enemies) enemy.isGuard = enemy.holdsFire = true;
    return plan;
}

Plan planOf(TestMission mission) {
    switch (mission) {
        case TestMission::Hold: return holdTheSquare();
        case TestMission::Assault: return takeTheSquare();
        case TestMission::Raid: return raidTheGun();
        case TestMission::FirstContact: return meetTheScouts();
        case TestMission::Drones: return crossUnderDrones();
        case TestMission::FirstMorning: return holdTheSchool();
    }
    return {};
}

/** Do they play on the first morning of the war? */
bool isFirstMorning(TestMission mission) { return mission == TestMission::FirstContact || mission == TestMission::FirstMorning; }

} // namespace

std::span<const Person> testGroup(TestMission mission) { return isFirstMorning(mission) ? std::span<const Person>(FIRST_MORNING) : GROUP; }

std::span<const Load> storeFor(TestMission mission) {
    static constexpr auto EVERYTHING = [] {
        std::array<Load, COUNT_OF<Load>> all{};
        for (std::size_t i = 0; i < all.size(); i++) all[i] = static_cast<Load>(i);
        return all;
    }();
    static constexpr Load ON_THE_FIRST_MORNING[] = {Load::Magazines, Load::Grenades, Load::SmokeGrenades, Load::M72, Load::Nlaw}; // nobody had given them plates or drones
    return isFirstMorning(mission) ? std::span<const Load>(ON_THE_FIRST_MORNING) : EVERYTHING;
}

namespace {

/** What somebody of the group takes along that is not usual for him. `person`: a number in the list, from 1. */
struct Change {
    int person = 0;
    Load load{};
    int count = 0;
};
/** No vehicle has been seen there, but plenty of drones. */
constexpr Change AGAINST_DRONES[] = {{2, Load::Nlaw, 0}, {2, Load::Jammer, 1}, {3, Load::Nlaw, 0}, {3, Load::Shotgun, 1}, {6, Load::M72, 0}, {6, Load::Quadcopter, 2}};

} // namespace

std::vector<Kit> suggestedKits(TestMission mission) {
    const std::span<const Load> store = storeFor(mission);
    const bool hasPlates = std::ranges::find(store, Load::Plates) != store.end();
    std::vector<Kit> kits;
    for (const Person& person : testGroup(mission)) {
        Kit& kit = kits.emplace_back(kitOf(person.kind));
        if (person.bringsOne) pack(kit, person.kind, *person.bringsOne, countOf(kit, person.kind, *person.bringsOne) + 1);
        if (!hasPlates) pack(kit, person.kind, Load::Plates, 0);
    }
    if (mission == TestMission::FirstMorning) pack(kits.front(), testGroup(mission).front().kind, Load::M72, 1); // for what the launcher does not stop, or for a window
    if (mission == TestMission::Drones) {
        for (const auto& [person, load, count] : AGAINST_DRONES) pack(kits[static_cast<std::size_t>(person - 1)], GROUP[person - 1].kind, load, count);
    }
    return kits;
}

Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed, std::span<const Kit> chosen) {
    const std::vector<Kit> suggested = suggestedKits(mission);
    const std::span<const Kit> kits = chosen.empty() ? suggested : chosen;
    Plan plan = planOf(mission);
    for (std::size_t i = 0; i < kits.size(); i++) plan.forces[0][i].kit = kits[i]; // the group comes before its allies
    return newBattle(std::move(village), Faction::UA, seed, std::move(plan));
}

} // namespace kombat
