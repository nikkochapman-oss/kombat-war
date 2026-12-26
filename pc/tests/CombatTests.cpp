#include <limits>

#include "Scene.h"
#include "Testing.h"

using namespace kombat;

TEST("the side of the armour that is hit follows the hull, not the turret") {
    Battle battle = scene({{1, KindId::T90, 500, 600}});
    Unit& target = unitAt(battle, 0);
    const Weapon& dart = weapon(KindId::T64, WeaponId::Ap);
    struct Case { double turn; Plate plate; };
    for (const double face : {0.0, 1.0, 2.5, -2.0, 6.0}) {
        target.face = face;
        target.aim = 2;
        for (const auto [turn, plate] : {Case{0, Plate::Front}, {.85, Plate::Front}, {-.85, Plate::Front}, {.95, Plate::Side}, {-1.57, Plate::Side}, {2.25, Plate::Side}, {2.35, Plate::Rear}, {3.14, Plate::Rear}, {-2.5, Plate::Rear}}) {
            const Point from = {target.x + math::sin(face + turn) * 90, target.z - math::cos(face + turn) * 90};
            CHECK(plateOf(from, target, dart).plate == plate);
            CHECK(plateOf(from, target, weapon(KindId::UaSquad, WeaponId::Nlaw)).plate == Plate::Roof);
        }
    }
}

TEST("blast fades over its rings") {
    const Rings rings = {5, 10, 15};
    CHECK(ringDamage(rings, 5) == 1 && isNear(ringDamage(rings, 7.5), .725) && isNear(ringDamage(rings, 10), .45));
    CHECK(isNear(ringDamage(rings, 15), .08) && ringDamage(rings, 15.1) == 0);
}

TEST("nobody in the open survives the lethal ring; further out men are only hurt") {
    const Point at = openField();
    Battle battle = scene({{1, KindId::RuSquad, at.x, at.z}, {1, KindId::T90, 500, 60}});
    Unit& squad = unitAt(battle, 0);
    const double distances[] = {0, 4.9, 9, 14, 16, 40};
    for (std::size_t man = 0; man < 6; man++) squad.men[man] = {{distances[man], 0}, 100};
    Action action;
    explode(battle, weapon(KindId::UaSquad, WeaponId::Frag), squad, action);
    CHECK(squad.men[0].hp <= 0 && squad.men[1].hp <= 0 && squad.men[2].hp > 20 && squad.men[2].hp < 60);
    CHECK(squad.men[3].hp > 70 && squad.men[3].hp < 100 && squad.men[4].hp == 100 && squad.men[5].hp == 100);
}

TEST("firing uses the action and the ammunition, and gives the unit away") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    Unit& unit = unitAt(battle, 0);
    const Weapon& missile = weapon(KindId::T64, WeaponId::Atgm);
    CHECK(applyOrder(battle, order::Fire{unit.id, WeaponId::Atgm, unitAt(battle, 1).id}));
    CHECK(!unit.main && unit.bonus && unit.loud && unit.ammo[WeaponId::Atgm] == missile.ammo - 1);
    CHECK(whyNoWeapon(unit, missile) == Refusal::ActionUsed);
    unit.main = true;
    unit.ammo[WeaponId::Atgm] = 0;
    CHECK(whyNoWeapon(unit, missile) == Refusal::NoneLeft);
}

TEST("a one-way drone is gone after its dive, hit or miss") {
    const Point at = openField();
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        Battle battle = scene({{0, KindId::Fpv, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
        battle.rng = seed;
        const int drone = unitAt(battle, 0).id;
        CHECK(applyOrder(battle, order::Fire{drone, WeaponId::Dive, unitAt(battle, 1).id}));
        CHECK(!findUnit(battle, drone));
    }
}

TEST("a unit can destroy itself with its own blast") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::T90, 500, 60}});
    Unit& unit = unitAt(battle, 0);
    unit.hp = .5;
    CHECK(applyOrder(battle, order::Fire{unit.id, WeaponId::He, Point{at.x + 1, at.z}}));
    CHECK(battle.units.size() == 1 && battle.wrecks.size() == 1 && battle.over && battle.over->winner == 1);
}

TEST("a spotter drone is out of reach of everything but air defence, and Verba hits nothing else") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::Gepard, at.x, at.z}, {0, KindId::UaSquad, at.x + 10, at.z + 25}, {1, KindId::Zala, at.x + 120, at.z}});
    const Unit& spotter = unitAt(battle, 2);
    CHECK(whyNoShot(battle, unitAt(battle, 0), weapon(KindId::Gepard, WeaponId::Flak), spotter) == Refusal::Allowed);
    CHECK(whyNoShot(battle, unitAt(battle, 1), weapon(KindId::UaSquad, WeaponId::Rifle), spotter) == Refusal::FliesTooHigh);
    CHECK(whyNoMatch(weapon(KindId::Verba, WeaponId::Verba), kindOf(KindId::T64)) == Refusal::OnlyHitsDrones);
}

TEST("illegal shots are refused and change nothing") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {0, KindId::Mtlb, at.x, at.z + 25}, {1, KindId::T90, at.x + 200, at.z}, {1, KindId::Ghoul, at.x + 100, at.z}});
    const int unit = unitAt(battle, 0).id, own = unitAt(battle, 1).id, enemy = unitAt(battle, 2).id, drone = unitAt(battle, 3).id;
    const auto isRefused = [&](const order::Fire& fire) {
        const std::string before = textOf(battle);
        return !applyOrder(battle, fire) && textOf(battle) == before;
    };
    CHECK(isRefused({enemy, WeaponId::Ap, unit}));
    CHECK(isRefused({unit, WeaponId::Dive, enemy}));
    CHECK(isRefused({unit, WeaponId::Ap, 999}));
    CHECK(isRefused({unit, WeaponId::Ap, Point{at.x + 200, at.z}}));
    CHECK(isRefused({unit, WeaponId::Ap, own}));
    CHECK(isRefused({unit, WeaponId::He, drone}));
    CHECK(isRefused({unit, WeaponId::He, Point{std::numeric_limits<double>::quiet_NaN(), 5}}));
    CHECK(isRefused({unit, WeaponId::He, Point{at.x, -20}}));
}
