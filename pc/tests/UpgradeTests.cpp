#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** Chance that the first unit hits the second. */
double odds(const Battle& battle, WeaponId id) {
    const Unit &shooter = battle.units.front(), &target = *std::next(battle.units.begin());
    return hitChance(battle, shooter, weapon(shooter.kind, id), target);
}

double harm(const Battle& battle, WeaponId id) {
    const Unit &shooter = battle.units.front(), &target = *std::next(battle.units.begin());
    const Weapon& used = weapon(shooter.kind, id);
    return hullHit(battle, shooter, used, target, plateOf(shooter, target, used));
}

} // namespace

TEST("ranks: the better the troops, the more they hit and the less they are hit") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::T90, x + 150, z}});
    double aimBefore = 0, exposedBefore = 2;
    for (int skill = CONSCRIPT; skill <= ELITE; skill++) {
        CHECK(rankAt(skill).aim > aimBefore && rankAt(skill).exposed < exposedBefore);
        aimBefore = rankAt(skill).aim;
        exposedBefore = rankAt(skill).exposed;
    }
    const double regular = odds(battle, WeaponId::Heat);
    unitAt(battle, 0).skill = CONSCRIPT;
    CHECK(isNear(odds(battle, WeaponId::Heat), regular * rankAt(CONSCRIPT).aim));
    CHECK(skillFor(0) == REGULAR && skillFor(rankAt(VETERAN).xp) == VETERAN && skillFor(1000) == ELITE);
}

TEST("conscripts lay down their arms when half of them are down; regulars fight on") {
    const auto [x, z] = openField();
    for (const int skill : {CONSCRIPT, REGULAR}) {
        Battle battle = scene({{0, KindId::UaSquad, x, z}, {1, KindId::RuSquad, x + 60, z}});
        Unit& squad = unitAt(battle, 1);
        squad.skill = skill;
        const int id = squad.id;
        for (const std::size_t man : {0u, 1u, 2u}) squad.men[man].hp = 0;
        const std::optional<Outcome> outcome = applyOrder(battle, order::Fire{unitAt(battle, 0).id, WeaponId::Rifle, id});
        const bool gaveUp = std::ranges::any_of(outcome->events, [](const Event& event) { return std::holds_alternative<event::Surrendered>(event); });
        CHECK(outcome && (skill == REGULAR || gaveUp || !alive(squad)) && !(skill == REGULAR && gaveUp));
        if (gaveUp) CHECK(!findUnit(battle, id) && unitAt(battle, 0).kills == 1 && battle.fallen.size() < 6);
    }
}

TEST("a cage takes the sting out of a diving drone and costs some sight") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Fpv, x, z}, {1, KindId::T90, x + 150, z}});
    Unit& tank = unitAt(battle, 1);
    const double before = harm(battle, WeaponId::Dive), sight = sightOf(tank);
    tank.fitted[Upgrade::Cage] = true;
    CHECK(harm(battle, WeaponId::Dive) < before * .5 && sightOf(tank) < sight);
}

TEST("bricks and screens protect the sides they are on") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::T90, x + 150, z}}); // the T-90 faces up the map, so its side is hit
    Unit& tank = unitAt(battle, 1);
    const double heat = harm(battle, WeaponId::Heat), dart = harm(battle, WeaponId::Ap);
    tank.fitted[Upgrade::Screens] = true;
    CHECK(harm(battle, WeaponId::Heat) < heat && harm(battle, WeaponId::Ap) == dart);
    tank.fitted = {};
    tank.fitted[Upgrade::Bricks] = true;
    CHECK(plateOf(unitAt(battle, 0), tank, weapon(KindId::T64, WeaponId::Ap)).armour > kindOf(KindId::T90).armour.side);
}

TEST("a jammer, no matter whose, stops radio drones but not those on a fiber") {
    const auto [x, z] = openField();
    for (const auto& [drone, tank] : {std::pair{KindId::Ghoul, KindId::T64}, std::pair{KindId::Fpv, KindId::T90}}) {
        for (const int side : {0, 1}) {
            Battle battle = scene({{0, drone, x, z}, {1, tank, x + 150, z}, {side, KindId::Mtlb, x + 150, z + 40}});
            const double before = odds(battle, WeaponId::Dive);
            unitAt(battle, 2).fitted[Upgrade::Jammer] = true;
            CHECK(drone == KindId::Ghoul ? odds(battle, WeaponId::Dive) < before * .5 : odds(battle, WeaponId::Dive) == before);
        }
    }
}

TEST("netting hides a vehicle until it moves or fires") {
    const auto [x, z] = openField();
    const double far = kindOf(KindId::T90).sight * .8;
    Battle battle = scene({{0, KindId::T90, x, z}, {1, KindId::T64, x, z}});
    Unit& tank = unitAt(battle, 1);
    CHECK(showsAt(tank) == 1);
    tank.fitted[Upgrade::Netting] = true;
    CHECK(showsAt(tank) * kindOf(KindId::T90).sight < far);
    tank.moved = true;
    CHECK(showsAt(tank) == 1);
    tank.moved = false;
    tank.loud = true;
    CHECK(showsAt(tank) == 1);
}
