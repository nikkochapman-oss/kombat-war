#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** A drone team and an enemy 150 m away. */
Battle flight() {
    const Point at = openField();
    Battle battle = scene({{0, KindId::FpvTeam, at.x, at.z}, {1, KindId::Btr, at.x + 150, at.z}});
    unitAt(battle, 0).crew = {"Pilot One", "Second Two"};
    return battle;
}

Unit& droneIn(Battle& battle) { return battle.units.back(); }

} // namespace

TEST("everybody in a battle has a name of his own, and heroes lead the first unit of their kind") {
    const Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 5);
    std::set<std::string> names;
    std::size_t count = 0;
    for (const Unit& unit : battle.units) {
        CHECK(unit.crew.size() == kindOf(unit).jobs.size() && unit.trait);
        names.insert(unit.crew.begin(), unit.crew.end());
        count += unit.crew.size();
    }
    CHECK(names.size() == count && names.contains(std::string(hunter().name)));
}

TEST("each trait does what it says") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    Unit& tank = unitAt(battle, 0);
    const Weapon& heat = weapon(KindId::T64, WeaponId::Heat);
    const double plain = hitChance(battle, tank, heat, unitAt(battle, 1));
    tank.trait = Trait::Aim;
    CHECK(isNear(hitChance(battle, tank, heat, unitAt(battle, 1)) / plain, 1 + AIM_BONUS, 1e-9));
    tank.trait = Trait::Legs;
    CHECK(moveOf(tank) == math::round(kindOf(tank).move * (1 + LEGS_BONUS)));
    tank.trait = Trait::Out;
    tank.crew = {"A", "B", "C"};
    Action action;
    destroy(battle, tank, action);
    CHECK(battle.escaped.size() == 1 && battle.escaped[0].crew.size() == 3 && battle.fallen.empty());
}

TEST("a team loses its trait with its leader and shoots worse without him") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::Stugna, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    Unit& team = unitAt(battle, 0);
    team.crew = {"Gunner", "Loader", "Lookout"};
    team.trait = Trait::Legs;
    const Weapon& missile = weapon(KindId::Stugna, WeaponId::Stugna);
    const double before = hitChance(battle, team, missile, unitAt(battle, 1));
    Action action;
    wound(battle, team, 100, action, 1);
    CHECK(team.trait && hitChance(battle, team, missile, unitAt(battle, 1)) == before);
    wound(battle, team, 100, action, 0);
    CHECK(!team.trait && hitChance(battle, team, missile, unitAt(battle, 1)) < before * .85);
    CHECK(battle.fallen.size() == 2 && battle.fallen[1].job == "Missile gunner");
}

TEST("a pilot flies one drone at a time, and the drone has the turn") {
    Battle battle = flight();
    Unit& team = unitAt(battle, 0);
    const int drones = team.drones;
    CHECK(applyOrder(battle, order::Launch{team.id}));
    const Unit& drone = droneIn(battle);
    CHECK(team.drones == drones - 1 && pilotOf(battle, drone) == &team && drone.left == kindOf(drone).move / 2);
    CHECK(isActive(battle, drone) && !isActive(battle, team) && whyNoLaunch(battle, team) == Refusal::AlreadyFlying);
    rollOrder(battle);
    CHECK(battle.order.size() == 2 && std::ranges::find(battle.order, team.id, &Entry::id) == battle.order.end());
}

TEST("a drone comes home if it has the distance left, and can be flown again") {
    Battle battle = flight();
    Unit& team = unitAt(battle, 0);
    const int drones = team.drones;
    applyOrder(battle, order::Launch{team.id});
    Unit& drone = droneIn(battle);
    drone.x = team.x + 180;
    drone.left = 100;
    CHECK(!applyOrder(battle, order::Recall{drone.id}));
    drone.left = 200;
    CHECK(applyOrder(battle, order::Recall{drone.id}));
    CHECK(team.drones == drones && isActive(battle, team) && battle.units.size() == 2);
}

TEST("without its pilots a drone falls") {
    Battle battle = flight();
    Unit& team = unitAt(battle, 0);
    applyOrder(battle, order::Launch{team.id});
    Action action;
    wound(battle, team, 100, action, 0);
    CHECK(droneIn(battle).relief && battle.units.size() == 3);
    wound(battle, team, 100, action, 1);
    CHECK(battle.units.size() == 1);
    const event::Dead* last = std::get_if<event::Dead>(&action.events.back());
    CHECK(last && last->adrift && last->kind == KindId::Fpv);
}
