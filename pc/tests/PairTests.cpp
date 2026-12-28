#include "Kombat/Leaving.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using district::Tie;

namespace {

/** Two of ours beside each other, an enemy in front of them, and somebody of ours far away. */
struct Pair {
    Point at = openField();
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z, 1.5708}, {0, KindId::UaRifle, at.x, at.z + 8, 1.5708}, {0, KindId::UaRifle, 100, 1300}, {1, KindId::RuRifle, at.x + 50, at.z - 20, -1.5708}});
    Unit &one = unitAt(battle, 0), &two = unitAt(battle, 1), &third = unitAt(battle, 2), &enemy = unitAt(battle, 3);

    explicit Pair(Tie tie = Tie::None) {
        one.uid = 1;
        two.uid = 2;
        third.uid = 3;
        if (tie == Tie::Trusts) one.friends = {2};
        if (tie == Tie::DoesNotGetOn) one.grudges = {2};
        enlist(battle);
        guide(battle);
    }
    bool has(Shared::What what, int by, int to) const { return std::ranges::count(battle.shared, Shared{what, by, to}) == 1; }
};

/** Metres that an enemy gets across the front before the first one fires at him. */
double walkedUnpunished(Tie tie) {
    Pair pair(tie);
    pair.two.holdsFire = pair.third.holdsFire = true;
    pair.battle.side = 1;
    pair.battle.at = 3;
    const double from = pair.enemy.z;
    const std::optional<Outcome> outcome = applyOrder(pair.battle, order::Move{pair.enemy.id, {pair.enemy.x, from + 40}, {}});
    for (const Event& event : outcome->events) {
        if (const event::Moved* moved = std::get_if<event::Moved>(&event)) return std::abs(moved->path.back().z - from); // the first leg ends where the shot is fired
    }
    return 0;
}

double pressureAfterRest(Tie tie) {
    Pair pair(tie);
    pair.one.pressure = 80;
    refresh(pair.one);
    return pair.one.pressure;
}

} // namespace

TEST("what counts is who is beside him: a friend, somebody he does not get on with, or both, which is neither") {
    Pair none, trust(Tie::Trusts), grudge(Tie::DoesNotGetOn);
    CHECK(companyOf(none.battle, none.one) == Tie::None && companyOf(trust.battle, trust.one) == Tie::Trusts && companyOf(grudge.battle, grudge.one) == Tie::DoesNotGetOn);
    trust.two.z += 20;
    CHECK(companyOf(trust.battle, trust.one) == Tie::None);
    trust.two.z -= 20;
    trust.two.hasGivenUp = true;
    CHECK(companyOf(trust.battle, trust.one) == Tie::None);
    trust.two.hasGivenUp = false;
    trust.third.x = trust.one.x - 5;
    trust.third.z = trust.one.z;
    trust.one.grudges = {3};
    CHECK(companyOf(trust.battle, trust.one) == Tie::None);
}

TEST("beside a friend pressure fades faster, and beside the other one more slowly") {
    CHECK(pressureAfterRest(Tie::Trusts) < pressureAfterRest(Tie::None) - 3 && pressureAfterRest(Tie::DoesNotGetOn) > pressureAfterRest(Tie::None) + 2);
}

TEST("beside a friend he reacts sooner to whoever crosses his front, and beside the other one later") {
    CHECK(walkedUnpunished(Tie::Trusts) < walkedUnpunished(Tie::None) && walkedUnpunished(Tie::None) < walkedUnpunished(Tie::DoesNotGetOn));
}

TEST("a plan says who does not get on") {
    Plan plan;
    plan.goal.limit = 20;
    plan.forces[0] = {planned({500, 1200}, KindId::UaRifle)};
    plan.forces[0][0].grudges = {2};
    plan.forces[1] = {planned({500, 1200}, KindId::RuRifle)};
    CHECK(newBattle(mapOf(MapId::River), Faction::UA, 3, plan).units.front().grudges == std::vector<int>{2});
}

TEST("treating somebody and bringing him in are remembered, each once") {
    Pair pair;
    pair.battle.casualties.push_back({pair.one, 50, 3, KindId::UaRifle, "", Severity::Serious, 4, false, false, false, 0});
    pair.two.kind = KindId::UaMedic;
    pair.two.points = 12;
    pair.two.z = pair.one.z + 3;
    CHECK(applyOrder(pair.battle, order::Treat{pair.two.id, 50}) && pair.has(Shared::Treated, 2, 3));
    pair.battle.collectionPoints = {{{pair.one.x, pair.one.z}, true}};
    CHECK(applyOrder(pair.battle, order::Lift{pair.one.id, 50}) && pair.has(Shared::BroughtIn, 1, 3) && pair.battle.shared.size() == 2);
}

TEST("carrying somebody off the map is bringing him in as well") {
    Pair pair;
    pair.battle.plan = Plan{};
    pair.battle.plan->leaveFrom = 1;
    pair.one.z = MH - 5;
    pair.battle.casualties.push_back({pair.one, 50, 3, KindId::UaRifle, "", Severity::Serious, 4, true, false, false, pair.one.id});
    pair.one.carrying = 50;
    letOut(pair.battle);
    CHECK(pair.has(Shared::BroughtIn, 1, 3));
}

TEST("whoever takes out an enemy close to somebody pinned has covered him, and nobody else has") {
    Pair pair;
    noteKill(pair.battle, pair.one, pair.enemy);
    CHECK(pair.battle.shared.empty());
    pair.two.pressure = pair.third.pressure = 90;
    noteKill(pair.battle, pair.one, pair.enemy);
    noteKill(pair.battle, pair.one, pair.enemy);
    CHECK(pair.battle.shared.size() == 1 && pair.has(Shared::Covered, 1, 2)); // the third is far away
}

TEST("a grenade that comes down beside a friend is remembered, and one that does not is forgotten") {
    const Weapon& grenade = weapon(KindId::UaRifle, WeaponId::Frag);
    for (const double beside : {1.0, 60.0}) {
        Pair pair;
        pair.one.x -= 20;
        Action action;
        shoot(pair.battle, pair.one, grenade, Point{pair.two.x, pair.two.z + beside}, 1, Occasion::OwnTurn, action);
        CHECK(pair.has(Shared::NearlyHit, 1, 2) == (beside < 10));
        CHECK(!pair.has(Shared::NearlyHit, 1, 1));
    }
}

TEST("so are mortar rounds that somebody corrects onto a friend, and the first ones fall too far off for that") {
    int atOnce = 0, corrected = 0;
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        Pair pair;
        pair.battle.rng = seed;
        pair.enemy.x = 900;
        pair.two.x = pair.one.x + 100;
        pair.one.extras = {WeaponId::Mortar60};
        pair.one.ammo[WeaponId::Mortar60] = 4;
        const order::CallFire call{pair.one.id, BatteryId::Mortar60, false, pair.two, true};
        for (int round = 0; round < 4; round++) {
            pair.one.points = 10;
            CHECK(applyOrder(pair.battle, call));
            if (round == 0) atOnce += pair.has(Shared::NearlyHit, 1, 2);
        }
        corrected += pair.has(Shared::NearlyHit, 1, 2);
    }
    CHECK(atOnce == 0 && corrected > 10);
}

TEST("what a drone does is its pilot's doing") {
    Pair pair;
    pair.two.pressure = 90;
    Unit& drone = addUnit(pair.battle, 0, KindId::Ghoul, {500, 500});
    drone.pilot = pair.one.id;
    noteKill(pair.battle, drone, pair.enemy);
    CHECK(pair.has(Shared::Covered, 1, 2));
}

TEST("only what ours do to each other is remembered") {
    Pair pair;
    pair.two.pressure = 90;
    pair.one.isAllied = true;
    noteKill(pair.battle, pair.one, pair.enemy);
    CHECK(pair.battle.shared.empty());
}
