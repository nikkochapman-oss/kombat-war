#include "Scene.h"
#include "Testing.h"

using namespace kombat;

TEST("open ground can be seen across, a building cannot, and a drone looks over it") {
    const Map& map = *mapOf(MapId::River);
    const Field field(map, {});
    const Point open = openField();
    CHECK(clear(field, open, 2.4, {open.x + 200, open.z}, 2));
    const Box& house = map.houses[0];
    const Point left = {house.x - house.halfWidth - 15, house.z}, right = {house.x + house.halfWidth + 15, house.z};
    CHECK(!clear(field, left, 2, right, 2));
    CHECK(clear(field, {house.x - house.halfWidth - 5, house.z}, 30, {house.x + house.halfWidth + 25, house.z}, 2));
}

TEST("a sight line works the same both ways") {
    const Field field(*mapOf(MapId::River), {});
    for (int i = 0; i < 400; i++) {
        const Point a(i * 37 % 1000, i * 91 % 1400), b((i * 53 + 200) % 1000, (i * 71 + 300) % 1400);
        CHECK(clear(field, a, 2, b, 2) == clear(field, b, 2, a, 2));
    }
}

TEST("woods and trenches hide units until they fire") {
    const Map& map = *mapOf(MapId::River);
    const Point a = map.trenches[0][0], b = map.trenches[0][1];
    Battle battle = scene({{1, KindId::RuSquad, (a.x + b.x) / 2, (a.z + b.z) / 2}});
    Unit& squad = unitAt(battle, 0);
    CHECK(hides(map, squad) == MAN_IN_TRENCH.onGround);
    CHECK(hides(map, squad, true) == MAN_IN_TRENCH.inAir);
    squad.loud = true;
    CHECK(hides(map, squad) == 0);
}

TEST("smoke blocks sight and fire, lasts through the next round, then clears") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    const Unit &unit = unitAt(battle, 0), &enemy = unitAt(battle, 1);
    const Weapon& dart = weapon(KindId::T64, WeaponId::Ap);
    CHECK(seen(battle, 0, enemy) && whyNoShot(battle, unit, dart, enemy) == Refusal::Allowed);
    battle.smokes.push_back({{at.x + 100, at.z}, 16, SMOKE_ROUNDS});
    CHECK(!seen(battle, 0, enemy) && whyNoShot(battle, unit, dart, enemy) == Refusal::NotInSight);
    while (battle.turn < 2) applyOrder(battle, order::End{});
    CHECK(battle.smokes.size() == 1);
    while (battle.turn < 3) applyOrder(battle, order::End{});
    CHECK(battle.smokes.empty());
}

TEST("spotters are listed nearest first") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {0, KindId::Mtlb, at.x + 120, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    const std::vector<const Unit*> spotters = spottersOf(battle, 0, unitAt(battle, 2));
    CHECK(spotters.size() == 2 && spotters[0] == &unitAt(battle, 1) && spotters[1] == &unitAt(battle, 0));
}
