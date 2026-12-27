#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

Battle fight(std::uint32_t seed = 1, TestMission mission = TestMission::Hold) { return newTestBattle(mapOf(MapId::Village), mission, seed); }

/** Hits the same soldier with one round again and again, and counts how it goes for him. */
struct Results {
    int light = 0, down = 0, dead = 0;
};
Results woundsBy(KindId shooter, WeaponId id) {
    Results results;
    for (int i = 0; i < 1000; i++) {
        Battle battle = scene({{0, KindId::UaRifle, 400, 400}});
        battle.rng = static_cast<std::uint32_t>(i * 7919 + 1);
        Unit& man = unitAt(battle, 0);
        man.uid = 1;
        man.plates = 0;
        Action action;
        injure(battle, man, weapon(shooter, id), action);
        results.light += isOnField(battle, man);
        results.down += !battle.casualties.empty();
        results.dead += !isOnField(battle, man) && battle.casualties.empty();
    }
    return results;
}

/** One of the group, down beside the medic. */
struct Bedside {
    Battle battle = fight();
    Unit& medic() { return *std::ranges::find(battle.units, KindId::UaMedic, &Unit::kind); }
    Bedside() {
        for (Unit& unit : battle.units) unit.traits = {};
        Unit& gunner = *std::ranges::find(battle.units, KindId::UaGunner, &Unit::kind);
        gunner.x = medic().x + 3;
        gunner.z = medic().z;
        gunner.isHurt = true;
        while (battle.casualties.empty()) {
            Battle tryout = battle;
            Action action;
            injure(tryout, *findUnit(tryout, gunner.id), weapon(KindId::RuRifle, WeaponId::Ak), action);
            if (!tryout.casualties.empty()) battle = tryout;
            else battle.rng++;
        }
    }
    Casualty& casualty() { return battle.casualties.front(); }
};

} // namespace

TEST("a hit usually wounds, and the weapon decides how badly") {
    const Results rifle = woundsBy(KindId::RuRifle, WeaponId::Ak), heavy = woundsBy(KindId::T90, WeaponId::Hmg);
    CHECK(rifle.light > 400 && rifle.down > 300 && rifle.dead > 60 && rifle.dead < 180);
    CHECK(heavy.light < 150 && heavy.dead > rifle.dead * 2);
    CHECK(rifle.light + rifle.down + rifle.dead == 1000);
}

TEST("posture: the lower, the harder to hit and to see, and the slower") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::RuRifle, x, z}, {1, KindId::UaRifle, x + 120, z}});
    Unit& man = unitAt(battle, 1);
    double chance = 1, pace = 1000;
    for (const Posture posture : {Posture::Stand, Posture::Crouch, Posture::Prone}) {
        man.posture = posture;
        const double now = hitChance(battle, unitAt(battle, 0), weapon(KindId::RuRifle, WeaponId::Ak), man);
        CHECK(now < chance && moveOf(man) < pace);
        chance = now;
        pace = moveOf(man);
    }
    CHECK(!seen(battle, 0, man));
    man.loud = true;
    CHECK(seen(battle, 0, man));
}

TEST("getting down takes a point, and the rest of the turn takes him less far") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z}});
    Unit& man = unitAt(battle, 0);
    CHECK(isNear(man.points, 10) && isNear(man.left, 60));
    CHECK(applyOrder(battle, order::Pose{man.id, Posture::Prone}) && isNear(man.points, 9) && isNear(man.left, 9 * 6 * .3, .5) && !applyOrder(battle, order::Pose{man.id, Posture::Prone}));
}

TEST("splinters find fewer people who lie down") {
    const auto [x, z] = openField();
    int hits[2] = {};
    for (const Posture posture : {Posture::Stand, Posture::Prone}) {
        for (int i = 0; i < 400; i++) {
            Battle battle = scene({{0, KindId::UaRifle, x, z}});
            battle.rng = static_cast<std::uint32_t>(i * 7919 + 1);
            unitAt(battle, 0).posture = posture;
            Action action;
            explode(battle, weapon(KindId::Btr, WeaponId::He), {x + 4, z}, action);
            hits[posture == Posture::Prone] += battle.units.empty() || unitAt(battle, 0).isHurt;
        }
    }
    CHECK(hits[1] < hits[0] * .85 && hits[1] > hits[0] * .5);
}

TEST("a wall helps against fire from its side only") {
    const Map& map = *mapOf(MapId::Village);
    const WallPost post = map.shelter.wallPosts[0][5];
    const Point behindWall = {post.x - post.outX * 60, post.z - post.outZ * 60}, inTheOpen = {post.x + post.outX * 60, post.z + post.outZ * 60};
    CHECK(coverFrom(Field(map, {}), post, behindWall) >= .5 && coverFrom(Field(map, {}), post, inTheOpen) < .3);
}

TEST("suppression pins people, conscripts sooner than old hands, and wears off") {
    const auto [x, z] = openField();
    double onConscript = 0;
    for (const int skill : {CONSCRIPT, VETERAN}) {
        Battle battle = scene({{0, KindId::UaGunner, x, z}, {1, KindId::RuRifle, x + 150, z}, {1, KindId::RuRifle, 60, 60}});
        Unit& target = unitAt(battle, 1);
        target.skill = skill;
        const int id = target.id;
        const double move = moveOf(target);
        CHECK(applyOrder(battle, order::Suppress{unitAt(battle, 0).id, WeaponId::Pk, {x + 146, z}}) && isNear(unitAt(battle, 0).points, 3));
        const Unit* after = findUnit(std::as_const(battle), id);
        if (!after) continue;
        CHECK(after->pressure > 0 && moveOf(*after) < move && nerveOf(*after) < 1);
        if (skill == CONSCRIPT) onConscript = after->pressure;
        else CHECK(after->pressure < onConscript);
        Unit later = *after;
        refresh(later);
        CHECK(later.pressure < after->pressure);
    }
    CHECK(onConscript >= 80);
}

TEST("the medic stops the bleeding, others only sometimes") {
    int saved = 0;
    for (int i = 0; i < 60; i++) {
        Bedside bed;
        Unit& leader = *std::ranges::find(bed.battle.units, KindId::UaLeader, &Unit::kind);
        leader.x = bed.casualty().x;
        leader.z = bed.casualty().z + 3;
        bed.battle.rng = static_cast<std::uint32_t>(i);
        CHECK(applyOrder(bed.battle, order::Treat{leader.id, bed.casualty().id}));
        saved += bed.casualty().isStable;
    }
    CHECK(saved > 15 && saved < 45);
    Bedside bed;
    CHECK(applyOrder(bed.battle, order::Treat{bed.medic().id, bed.casualty().id}) && bed.casualty().isStable && isNear(bed.medic().points, 6));
}

TEST("whoever is left alone bleeds to death within four rounds") {
    Bedside bed;
    const int rounds = bed.casualty().rounds;
    CHECK(rounds >= 3 && rounds <= 4);
    Outcome outcome;
    for (int i = 0; i < rounds; i++) bleed(bed.battle, outcome);
    CHECK(bed.casualty().severity == Severity::Deadly && fateOf(bed.battle, bed.casualty().uid) == Fate::Dead);
}

TEST("a casualty can be carried home, at half the pace and with no hand free") {
    Bedside bed;
    Unit& medic = bed.medic();
    const double before = medic.left;
    CHECK(applyOrder(bed.battle, order::Lift{medic.id, bed.casualty().id}) && isNear(medic.points, 7) && medic.left < before * .7 / 2 + .01 && whyNoWeapon(medic, weapon(KindId::UaMedic, WeaponId::Ak)) == Refusal::HandsFull);
    refresh(medic);
    CHECK(isNear(medic.left, 60 / 2., .6));
    medic.left = 200;
    const CollectionPoint rear = bed.battle.collectionPoints.front();
    CHECK(rear.isRear && applyOrder(bed.battle, order::Move{medic.id, rear}));
    CHECK(bed.casualty().isSafe && medic.carrying == 0 && isNear(bed.casualty().x, medic.x));
}

TEST("whoever is out of the fight comes back, goes home, or is missing, depending on the wound and the battle") {
    for (const int winner : {0, 1}) {
        Bedside bed;
        bed.battle.over = Verdict{winner, Ending::Time};
        const Fate fate = fateOf(bed.battle, bed.casualty().uid);
        CHECK(winner == 1 ? fate == Fate::Missing : fate == (bed.casualty().severity == Severity::Crippling ? Fate::Crippled : Fate::SeriousWound));
    }
}

TEST("in the test battle one side acts after the other, each wave at once, and nobody leaves the field") {
    Battle battle = fight();
    CHECK(std::ranges::none_of(battle.units, [](const Unit& unit) { return unit.side == 1; }) && !battle.over);
    CHECK(applyOrder(battle, order::End{}) && battle.side == 1 && battle.turn == 1 && active(battle).size() == 8);
    const Unit* somebody = active(std::as_const(battle)).front();
    CHECK(!applyOrder(battle, order::Move{somebody->id, {somebody->x, 505}}));
    CHECK(applyOrder(battle, order::End{}) && battle.side == 0 && battle.turn == 2);
}

TEST("the computer gives orders to the allies alone, and they go where they are called") {
    Battle battle = fight();
    Commander allies(Commander::Whose::Allies);
    CHECK(applyOrder(battle, order::Call{{Call::Push, {500, 760}}}));
    double before = 0, after = 0;
    std::vector<Point> own;
    for (const Unit& unit : battle.units) {
        if (unit.isAllied) before += gap(unit, {500, 760});
        else own.push_back(unit);
    }
    while (allies.step(battle)) {}
    std::size_t i = 0;
    for (const Unit& unit : battle.units) {
        if (unit.isAllied) after += gap(unit, {500, 760});
        else CHECK(unit.x == own[i].x && unit.z == own[i++].z);
    }
    CHECK(after < before - 100);
}

TEST("the battle ends when the player's own people are gone, and replays from its orders") {
    const Battle start = fight(7);
    Battle played = start, again = start;
    playOut(played);
    CHECK(replay(again, played.orders) && textOf(again) == textOf(played));
    Battle alone = start;
    std::erase_if(alone.units, [](const Unit& unit) { return !unit.isAllied; });
    checkVictory(alone);
    CHECK(alone.over && alone.over->winner == 1);
}

TEST("nobody starts in a wall or off the battlefield") {
    CHECK(testGroup(TestMission::Hold).size() == 6 && testGroup(TestMission::FirstContact).size() == 4);
    for (const TestMission mission : {TestMission::Hold, TestMission::Assault, TestMission::Raid, TestMission::FirstContact}) {
        const Battle battle = fight(1, mission);
        for (const Unit& unit : battle.units) {
            const Ground under = battle.map->kindAt(unit);
            CHECK(under != Ground::House && under != Ground::Obstacle && under != Ground::Water && isInArea(battle, unit));
        }
    }
}

// ── Action points ──

TEST("experience gives more points, and walking and shooting are paid from the same ones") {
    const auto [x, z] = openField();
    int last = 0;
    for (int skill = CONSCRIPT; skill <= ELITE; skill++) {
        CHECK(pointsAt(skill) > last);
        last = pointsAt(skill);
    }
    Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, x + 150, z}});
    Unit& man = unitAt(battle, 0);
    const int foe = unitAt(battle, 1).id;
    CHECK(applyOrder(battle, order::Move{man.id, {x + 30, z}}) && isNear(man.points, 5, .4) && isNear(man.left, man.points * 6, .1));
    man.points = 10;
    CHECK(applyOrder(battle, order::Fire{man.id, WeaponId::Ak, foe}) && isNear(man.points, 5));
    CHECK(applyOrder(battle, order::Fire{man.id, WeaponId::Smokeg, Point{x + 45, z}}) && isNear(man.points, 2));
    CHECK(whyNoWeapon(man, inMode(weapon(KindId::UaRifle, WeaponId::Ak), FireMode::Snap)) == Refusal::NotEnoughTime && man.main && man.bonus);
}

TEST("a snap shot is cheap, and an aimed one is better far away and against cover") {
    const Weapon &rifle = weapon(KindId::UaRifle, WeaponId::Ak), &gun = weapon(KindId::UaGunner, WeaponId::Pk);
    const Weapon snap = inMode(rifle, FireMode::Snap), aimed = inMode(rifle, FireMode::Aimed);
    CHECK(snap.points < rifle.points && rifle.points < aimed.points && snap.shots < rifle.shots && aimed.shots == 1);
    CHECK(hasMode(gun, FireMode::Snap) && !hasMode(gun, FireMode::Aimed) && !hasMode(weapon(KindId::UaRocket, WeaponId::Nlaw), FireMode::Snap) && !hasMode(weapon(KindId::T64, WeaponId::Coax), FireMode::Snap));
    CHECK(!hasMode(*anyWeapon(WeaponId::Shotgun), FireMode::Snap) && !hasMode(*anyWeapon(WeaponId::Shotgun), FireMode::Aimed)); // it is as quick as a snap shot anyway
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, x + 200, z}});
    const auto chance = [&](const Weapon& way) { return 1 - math::pow(1 - hitChance(battle, unitAt(battle, 0), way, unitAt(battle, 1)), way.shots); };
    CHECK(chance(aimed) > chance(rifle) * 1.3 && chance(snap) < chance(rifle));
    unitAt(battle, 1).x = x + 25;
    CHECK(chance(aimed) < chance(rifle) * 1.2);
    CHECK(applyOrder(battle, order::Fire{unitAt(battle, 0).id, WeaponId::Ak, unitAt(battle, 1).id, FireMode::Aimed}) && isNear(unitAt(battle, 0).points, 3) && alertOf(battle, unitAt(battle, 0)) != Alert::Reloading);
}

TEST("watching a sector takes the rest of the turn, and more of it means more shots") {
    const auto [x, z] = openField();
    int last = 0;
    for (const double points : {5.0, 8.0, 12.0}) {
        Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, 60, 60}});
        Unit& man = unitAt(battle, 0);
        man.points = points;
        CHECK(applyOrder(battle, order::Sector{man.id, WeaponId::Ak, {x + 100, z}}) && man.points == 0 && man.left == 0 && man.sector->shots > last);
        last = man.sector->shots;
    }
}

// ── Collection points ──

namespace {

/** The enemy stands on the medic's point with nobody of ours around. */
void overrun(Battle& battle, Point at) {
    Unit& foe = addUnit(battle, 1, KindId::RuRifle, {at.x + 6, at.z});
    static_cast<void>(foe);
    for (Unit& unit : battle.units) {
        if (unit.side == 0) unit.z = 880;
    }
    Outcome outcome;
    holdPoints(battle, outcome);
}

} // namespace

TEST("the medic sets up a collection point, where the bleeding stops until the enemy takes it") {
    Bedside bed;
    Unit& medic = bed.medic();
    CHECK(applyOrder(bed.battle, order::Establish{medic.id}) && isNear(medic.points, 4) && bed.battle.collectionPoints.size() == 2);
    CHECK(bed.casualty().isStable && bed.casualty().isCollected && !bed.casualty().isSafe);
    CHECK(whyNoCollectionPoint(bed.battle, medic) == Refusal::NotEnoughTime);
    refresh(medic);
    CHECK(whyNoCollectionPoint(bed.battle, medic) == Refusal::PointCloseBy);
    overrun(bed.battle, bed.battle.collectionPoints.back());
    CHECK(bed.battle.collectionPoints.size() == 1 && !bed.casualty().isCollected && !bed.casualty().isStable && bed.casualty().rounds > 0);
}

TEST("only without a medic does the leader set one up, and nobody else ever") {
    Bedside bed;
    Unit& leader = *std::ranges::find(bed.battle.units, KindId::UaLeader, &Unit::kind);
    const Unit& rifleman = *std::ranges::find_if(bed.battle.units, [](const Unit& unit) { return unit.kind == KindId::UaRifle && unit.uid; });
    CHECK(whyNoCollectionPoint(bed.battle, leader) == Refusal::NeedsMedic);
    std::erase_if(bed.battle.units, [](const Unit& unit) { return unit.kind == KindId::UaMedic; });
    CHECK(whyNoCollectionPoint(bed.battle, leader) == Refusal::Allowed && whyNoCollectionPoint(bed.battle, rifleman) == Refusal::NeedsMedic);
}

TEST("somebody at the rear point is safe even when the battle is lost") {
    Bedside bed;
    Casualty& casualty = bed.casualty();
    const Point rear = bed.battle.collectionPoints.front();
    casualty.x = rear.x + 3;
    casualty.z = rear.z;
    Outcome outcome;
    holdPoints(bed.battle, outcome);
    CHECK(casualty.isSafe);
    bed.battle.over = Verdict{1, Ending::Wiped};
    CHECK(fateOf(bed.battle, casualty.uid) != Fate::Missing);
}

// ── The assault ──

TEST("in the assault everybody is there from the start, and the rest fall back when enough are lost") {
    Battle battle = fight(3, TestMission::Assault);
    const auto enemies = [&] { return std::ranges::count(battle.units, 1, &Unit::side); };
    const auto sent = enemies();
    CHECK(sent >= 12);
    while (!battle.over) {
        battle.units.erase(std::ranges::find(battle.units, 1, &Unit::side));
        checkVictory(battle);
    }
    CHECK(battle.over->winner == 0 && battle.over->why == Ending::Broken && enemies() > 2 && enemies() < sent / 2);
}

TEST("the attackers start unseen, and a round of waiting costs them nobody") {
    for (std::uint32_t seed = 1; seed <= 10; seed++) {
        Battle battle = fight(seed, TestMission::Assault);
        const auto isOfTheGroup = [](const Unit& unit) { return unit.uid && !unit.isAllied; };
        for (const Unit& unit : battle.units) {
            if (isOfTheGroup(unit)) CHECK(std::ranges::none_of(battle.units, [&](const Unit& foe) { return foe.side == 1 && hasLine(battle, foe, unit); }));
        }
        Commander everybodyElse;
        while (battle.turn == 1) {
            const bool isMyTurn = std::ranges::any_of(active(battle), [&](const Unit* unit) { return unit->side == 0 && !unit->isAllied; });
            if (isMyTurn || !everybodyElse.step(battle)) applyOrder(battle, order::End{});
        }
        CHECK(std::ranges::count_if(battle.units, isOfTheGroup) == std::ssize(testGroup(TestMission::Assault)));
    }
}

TEST("the defenders stay near their places") {
    Battle battle = fight(4, TestMission::Assault);
    for (int round = 0; round < 3 && !battle.over; round++) {
        applyOrder(battle, order::End{});
        Commander enemy;
        while (enemy.step(battle)) {}
        applyOrder(battle, order::End{});
    }
    for (const Unit& unit : battle.units) {
        if (unit.side == 1 && isSoldier(unit)) CHECK(unit.guards && gap(unit, *unit.guards) < 60);
    }
}
