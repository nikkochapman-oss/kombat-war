#include "Kombat/Leaving.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** One of ours, an enemy 40 m in front of him, and another enemy far away who fights on. */
Battle encounter() {
    const auto [x, z] = openField();
    return scene({{0, KindId::UaRifle, x, z, 1.5708}, {1, KindId::RuRifle, x + 40, z, -1.5708}, {1, KindId::RuRifle, 900, 60}});
}

/** Two of ours, and an enemy right beside the first who has given up. Another enemy is far away. */
struct Taking {
    Battle battle = scene({{0, KindId::UaRifle, openField().x, openField().z, 1.5708}, {0, KindId::UaRifle, openField().x, openField().z + 5}, {1, KindId::RuRifle, openField().x + 5, openField().z}, {1, KindId::RuRifle, 900, 60}});
    Unit &guard = unitAt(battle, 0), &friendly = unitAt(battle, 1), &prisoner = unitAt(battle, 2), &enemy = unitAt(battle, 3);

    Taking() {
        guard.uid = 1;
        friendly.uid = 2;
        Action action;
        giveUp(battle, prisoner, action);
    }
    bool take() { return applyOrder(battle, order::Capture{guard.id, prisoner.id}).has_value(); }
    /** Everybody gets his whole turn again. */
    void rest() {
        for (Unit& unit : battle.units) refresh(unit);
    }
    bool isFetched() {
        Outcome outcome;
        fetchPrisoners(battle, outcome);
        return !outcome.events.empty();
    }
};

} // namespace

TEST("whoever has given up is out of the fight, and cannot be aimed at or hurt") {
    Battle battle = encounter();
    Unit &ours = unitAt(battle, 0), &theirs = unitAt(battle, 1);
    const Weapon &rifle = weapon(KindId::UaRifle, WeaponId::Ak), &grenade = weapon(KindId::UaRifle, WeaponId::Frag);
    CHECK(whyNoShot(battle, ours, rifle, theirs) == Refusal::Allowed && knownEnemies(battle, 0).size() == 1);
    Action action;
    giveUp(battle, theirs, action);
    giveUp(battle, theirs, action);
    CHECK(action.events.size() == 1 && std::holds_alternative<event::GaveUp>(action.events[0]));
    CHECK(whyNoShot(battle, ours, rifle, theirs) == Refusal::HasGivenUp && knownEnemies(battle, 0).empty() && !seen(battle, 1, ours));
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        battle.rng = seed;
        explode(battle, grenade, theirs, action);
        injure(battle, theirs, rifle, action);
    }
    CHECK(isOnField(battle, theirs) && !theirs.isHurt);
}

TEST("he lets go of a casualty, his jammer falls silent, and his drone falls") {
    Battle battle = encounter();
    Unit &carrier = unitAt(battle, 0), &pilot = unitAt(battle, 1);
    battle.casualties.push_back({carrier, 99, 2, KindId::UaRifle, "", Severity::Serious, 4, false, false, false, carrier.id});
    carrier.carrying = 99;
    carrier.isJamming = true;
    const int drone = addUnit(battle, 1, KindId::Ghoul, {500, 500}).id;
    findUnit(battle, drone)->pilot = pilot.id;
    Action action;
    giveUp(battle, carrier, action);
    giveUp(battle, pilot, action);
    CHECK(carrier.carrying == 0 && !carrier.isJamming && battle.casualties[0].carrier == 0 && !findUnit(battle, drone));
}

TEST("he does nothing more, and a side of which everybody has given up has lost") {
    Battle battle = encounter();
    Action action;
    giveUp(battle, unitAt(battle, 1), action);
    CHECK(!battle.over);
    applyOrder(battle, order::End{});
    CHECK(battle.side == 1 && active(battle).size() == 1 && !isActive(battle, unitAt(battle, 1)) && whoCovers(battle, 0, unitAt(battle, 0)).empty());
    giveUp(battle, unitAt(battle, 2), action);
    CHECK(battle.over && battle.over->winner == 0 && battle.over->why == Ending::Wiped);
}

TEST("somebody who has given up can be taken from close by, by one man, and nobody else can") {
    Taking scene;
    const double before = scene.guard.points;
    CHECK(whyNoCapture(scene.battle, scene.guard, scene.enemy) == Refusal::NotNow);
    CHECK(scene.take() && scene.guard.points == before - costOf(scene.guard, Deed::Capture) && guardOf(scene.battle, scene.prisoner) == &scene.guard);
    CHECK(whyNoCapture(scene.battle, scene.friendly, scene.prisoner) == Refusal::NotNow);
    Taking apart;
    apart.prisoner.x += 10;
    CHECK(whyNoCapture(apart.battle, apart.guard, apart.prisoner) == Refusal::TooFarAway);
}

TEST("nobody looks after a prisoner with somebody on his shoulders, nor after more than two") {
    Taking scene;
    scene.guard.carrying = 99;
    CHECK(whyNoCapture(scene.battle, scene.guard, scene.prisoner) == Refusal::HandsFull);
    scene.guard.carrying = 0;
    scene.guard.prisoners = {98, 99};
    CHECK(whyNoCapture(scene.battle, scene.guard, scene.prisoner) == Refusal::HandsFull);
}

TEST("a prisoner walks where his guard walks, and the guard goes no faster than he does") {
    Taking scene;
    const double alone = moveOf(scene.guard);
    CHECK(scene.take() && moveOf(scene.guard) < alone * .8);
    scene.rest();
    CHECK(applyOrder(scene.battle, order::Move{scene.guard.id, {scene.guard.x, scene.guard.z - 25}, {}}));
    CHECK(isNear(gap(scene.guard, scene.prisoner), 3) && scene.prisoner.z < openField().z - 15);
}

TEST("the guard has his eyes on the prisoner: he does not react, covers no sector, flies no drone and lifts nobody") {
    Taking scene;
    CHECK(readyWeapon(scene.battle, scene.guard, scene.enemy) == nullptr);
    scene.enemy.x = scene.guard.x + 40;
    scene.enemy.z = scene.guard.z;
    const Weapon& rifle = weapon(KindId::UaRifle, WeaponId::Ak);
    CHECK(readyWeapon(scene.battle, scene.guard, scene.enemy) && whyNoSector(scene.guard, rifle, false) == Refusal::Allowed);
    CHECK(scene.take());
    scene.rest();
    CHECK(!readyWeapon(scene.battle, scene.guard, scene.enemy) && whyNoSector(scene.guard, rifle, false) == Refusal::HandsFull);
    CHECK(whyNoShot(scene.battle, scene.guard, rifle, scene.enemy) == Refusal::Allowed && whyNoWeapon(scene.guard, rifle) == Refusal::Allowed);
    scene.battle.casualties.push_back({scene.guard, 99, 3, KindId::UaRifle, "", Severity::Serious, 4, false, false, false, 0});
    CHECK(whyNoLift(scene.battle, scene.guard, scene.battle.casualties[0]) == Refusal::HandsFull);
    scene.guard.flies = KindId::Quad;
    scene.guard.drones = 1;
    CHECK(whyNoLaunch(scene.battle, scene.guard) == Refusal::HandsFull);
}

TEST("a prisoner can be handed to somebody else, who then leads him, or left where he is") {
    Taking scene;
    CHECK(scene.take());
    CHECK(whyNoPassingOn(scene.battle, scene.friendly, scene.prisoner, scene.guard) == Refusal::NotNow);
    const auto mayPassOn = [&] { return whyNoPassingOn(scene.battle, scene.guard, scene.prisoner, scene.friendly); };
    scene.friendly.isAllied = true;
    CHECK(mayPassOn() == Refusal::NotNow); // the computer has no orders for a guard
    scene.friendly.isAllied = false;
    scene.friendly.z += 10;
    CHECK(mayPassOn() == Refusal::TooFarAway);
    scene.friendly.z -= 10;
    scene.friendly.sector = Sector{WeaponId::Ak, 0, .4, 300, 2, false};
    CHECK(applyOrder(scene.battle, order::PassOn{scene.guard.id, scene.prisoner.id, scene.friendly.id}));
    CHECK(!scene.friendly.sector);
    CHECK(scene.guard.prisoners.empty() && guardOf(scene.battle, scene.prisoner) == &scene.friendly);
    CHECK(applyOrder(scene.battle, order::LeaveBe{scene.friendly.id}) && !guardOf(scene.battle, scene.prisoner) && !applyOrder(scene.battle, order::LeaveBe{scene.friendly.id}));
}

TEST("a prisoner gets no further in a turn than one guard takes him, so a chain of guards does not bring him across the map") {
    Taking scene;
    const auto walk = [&](Unit& unit, double metres) { return applyOrder(scene.battle, order::Move{unit.id, {unit.x + metres, unit.z}, {}}).has_value(); };
    CHECK(scene.take() && walk(scene.guard, 15));
    static_cast<Point&>(scene.friendly) = {scene.guard.x, scene.guard.z + 5};
    scene.rest();
    CHECK(applyOrder(scene.battle, order::PassOn{scene.guard.id, scene.prisoner.id, scene.friendly.id}));
    CHECK(whyNoDriving(scene.friendly) == Refusal::HasToWait && scene.friendly.left == 0 && scene.friendly.points > 0 && !walk(scene.friendly, 15));
    CHECK(applyOrder(scene.battle, order::PassOn{scene.friendly.id, scene.prisoner.id, scene.guard.id}) && walk(scene.guard, 5)); // the first one has not used up what he could walk
    CHECK(scene.friendly.left > 0);
    CHECK(applyOrder(scene.battle, order::PassOn{scene.guard.id, scene.prisoner.id, scene.friendly.id}) && applyOrder(scene.battle, order::LeaveBe{scene.friendly.id}) && walk(scene.friendly, 5));
}

TEST("whoever takes over a prisoner who has come as far as he can waits until the next round, not only until his own turn") {
    Taking scene;
    CHECK(scene.take() && applyOrder(scene.battle, order::Move{scene.guard.id, {scene.guard.x + 15, scene.guard.z}, {}}));
    static_cast<Point&>(scene.friendly) = {scene.guard.x, scene.guard.z + 5};
    CHECK(applyOrder(scene.battle, order::PassOn{scene.guard.id, scene.prisoner.id, scene.friendly.id}));
    startGroup(scene.battle);
    CHECK(scene.friendly.waits && scene.friendly.left == 0);
    scene.battle.turn++;
    startGroup(scene.battle);
    CHECK(!scene.friendly.waits && scene.friendly.left > 0);
}

TEST("at a collection point somebody else looks after him, until the point is lost") {
    Taking scene;
    scene.battle.collectionPoints = {{{openField().x, openField().z - 25}, false}};
    CHECK(scene.take());
    scene.rest();
    CHECK(applyOrder(scene.battle, order::Move{scene.guard.id, scene.battle.collectionPoints[0], {}}));
    CHECK(scene.guard.prisoners.empty() && isHeld(scene.battle, scene.prisoner) && prisonersOf(scene.battle).size() == 1);
    scene.guard.x -= 60;
    scene.enemy.x = scene.prisoner.x + 10;
    scene.enemy.z = scene.prisoner.z;
    CHECK(!scene.isFetched());
    scene.battle.collectionPoints.clear();
    CHECK(prisonersOf(scene.battle).empty() && scene.isFetched());
}

TEST("whom nobody looks after is fetched by his own people, unless one of ours is nearer or they are far away") {
    Taking alone, ours, guarded;
    CHECK(!alone.isFetched());
    for (Taking* scene : {&alone, &ours, &guarded}) {
        scene->enemy.x = scene->prisoner.x + 12;
        scene->enemy.z = scene->prisoner.z;
    }
    CHECK(guarded.take());
    guarded.guard.x -= 20;
    guarded.friendly.x = alone.guard.x = alone.friendly.x = 100;
    CHECK(alone.isFetched() && alone.battle.units.size() == 3 && !ours.isFetched() && !guarded.isFetched());
    ours.guard.isUnarmed = ours.friendly.isUnarmed = true; // a reporter does not hold anybody
    CHECK(ours.isFetched());
}

TEST("they come for him when the round is over") {
    Taking scene;
    scene.enemy.x = scene.prisoner.x + 12;
    scene.enemy.z = scene.prisoner.z;
    scene.guard.x = scene.friendly.x = 100;
    const int prisoner = scene.prisoner.id;
    while (scene.battle.turn == 1) applyOrder(scene.battle, order::End{});
    CHECK(!findUnit(scene.battle, prisoner));
}

TEST("a guard keeps his head when his friend goes down, and whoever gives up himself guards nobody") {
    Taking scene;
    CHECK(scene.take());
    scene.guard.friends = {2};
    Action action;
    while (isOnField(scene.battle, scene.friendly)) injure(scene.battle, scene.friendly, weapon(KindId::T90, WeaponId::Hmg), action);
    CHECK(!isOffTheLeash(scene.guard));
    giveUp(scene.battle, scene.guard, action);
    CHECK(!guardOf(scene.battle, scene.prisoner));
}

TEST("whoever leaves the map takes his prisoner along, and one who is left standing there stays") {
    for (const bool isTaken : {true, false}) {
        Taking scene;
        scene.battle.plan = Plan{};
        scene.battle.plan->leaveFrom = 1;
        CHECK(!isTaken || scene.take());
        scene.guard.z = scene.prisoner.z = MH - 5;
        letOut(scene.battle);
        CHECK(scene.battle.away.size() == (isTaken ? 2u : 1u) && prisonersOf(scene.battle).size() == (isTaken ? 1u : 0u));
        CHECK(fateOf(scene.battle, 1) == Fate::Unhurt);
    }
}

TEST("a guard who goes down guards nobody, and whoever holds the field in the end has all who gave up") {
    Taking scene;
    CHECK(scene.take());
    Action action;
    while (isOnField(scene.battle, scene.guard)) injure(scene.battle, scene.guard, weapon(KindId::T90, WeaponId::Hmg), action);
    CHECK(!guardOf(scene.battle, scene.prisoner) && prisonersOf(scene.battle).empty());
    scene.battle.over = {0, Ending::Wiped};
    CHECK(prisonersOf(scene.battle).size() == 1);
    scene.battle.over = {1, Ending::Goal};
    CHECK(prisonersOf(scene.battle).empty());
}

TEST("a prisoner at a forward point is lost with the field, as a casualty there is, and one in the rear is not") {
    for (const bool isRear : {false, true}) {
        Taking scene;
        scene.battle.collectionPoints = {{scene.prisoner, isRear}};
        for (const Verdict lost : {Verdict{0, Ending::Away}, Verdict{1, Ending::Goal}}) {
            scene.battle.over.reset();
            CHECK(prisonersOf(scene.battle).size() == 1);
            scene.battle.over = lost;
            CHECK(prisonersOf(scene.battle).size() == (isRear ? 1u : 0u));
        }
    }
}

TEST("nobody hands a prisoner to somebody who is off the leash") {
    Taking scene;
    CHECK(scene.take() && whyNoPassingOn(scene.battle, scene.guard, scene.prisoner, scene.friendly) == Refusal::Allowed);
    scene.friendly.wild = 2;
    CHECK(whyNoPassingOn(scene.battle, scene.guard, scene.prisoner, scene.friendly) == Refusal::NotNow);
}

TEST("whoever falls on his way leaves his prisoner or his casualty where he falls, not where he set out") {
    for (const bool hasPrisoner : {true, false}) {
        Taking scene;
        if (hasPrisoner) {
            CHECK(scene.take());
        } else {
            scene.battle.casualties.push_back({scene.guard, 99, 3, KindId::UaRifle, "", Severity::Serious, 4, true, false, false, scene.guard.id});
            scene.guard.carrying = 99;
        }
        scene.guard.x += 20;
        const Point fallen = scene.guard;
        Action action;
        goDown(scene.battle, scene.guard, Severity::Serious, action);
        CHECK(gap(hasPrisoner ? Point(scene.prisoner) : Point(scene.battle.casualties[0]), fallen) < 1);
    }
}

TEST("a prisoner shields nobody: a blast does him no harm, so nobody holds his fire for his sake") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x + 40, z}, {1, KindId::RuRifle, x + 43, z}, {1, KindId::RuRifle, x + 5, z, 1.5708}, {1, KindId::RuRifle, 900, 60}});
    const Unit& thrower = unitAt(battle, 2);
    const Weapon& grenade = weapon(KindId::RuRifle, WeaponId::Frag);
    const Point at = unitAt(battle, 0);
    CHECK(expectedResult(battle, thrower, grenade, at, nullptr).own.size() == 1);
    unitAt(battle, 1).hasGivenUp = true;
    const Expected expected = expectedResult(battle, thrower, grenade, at, nullptr);
    CHECK(expected.own.empty() && expected.foes.size() == 1);
}

TEST("nobody has to walk round somebody who has given up") {
    const auto walked = [](bool hasGivenUp) {
        const auto [x, z] = openField();
        const int cell = cellAt({x + 20, z});
        Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, cellCentre(cell).x, cellCentre(cell).z}});
        unitAt(battle, 1).hasGivenUp = hasGivenUp;
        return flood(battle, unitAt(battle, 0), 60).toll[cell] > 0;
    };
    CHECK(walked(true) && !walked(false));
    Taking scene;
    CHECK(applyOrder(scene.battle, order::Move{scene.guard.id, {scene.guard.x + 25, scene.guard.z}, {}}) && scene.guard.x > scene.prisoner.x + 10); // straight past him
}

TEST("prisoners lead a battle to the same end when its orders are played again") {
    Taking first;
    Battle again = first.battle;
    CHECK(first.take() && applyOrder(first.battle, order::Move{first.guard.id, {first.guard.x, first.guard.z - 15}, {}}) && applyOrder(first.battle, order::End{}));
    CHECK(replay(again, first.battle.orders) && textOf(again) == textOf(first.battle));
}
