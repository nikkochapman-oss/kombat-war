#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

Battle fight(std::uint32_t seed = 1) { return newTestBattle(mapOf(MapId::Village), seed); }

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

TEST("getting down takes three metres, and changes what is left of the turn") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z}});
    Unit& man = unitAt(battle, 0);
    man.left = 33;
    CHECK(applyOrder(battle, order::Pose{man.id, Posture::Prone}) && isNear(man.left, 9) && !applyOrder(battle, order::Pose{man.id, Posture::Prone}));
}

TEST("a wall helps against fire from its side only") {
    const Map& map = *mapOf(MapId::Village);
    const WallPost post = map.shelter.wallPosts[0][5];
    const Point behindWall = {post.x - post.outX * 60, post.z - post.outZ * 60}, inTheOpen = {post.x + post.outX * 60, post.z + post.outZ * 60};
    CHECK(coverFrom(map, post, behindWall) >= .5 && coverFrom(map, post, inTheOpen) < .3);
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
        CHECK(applyOrder(battle, order::Suppress{unitAt(battle, 0).id, WeaponId::Pk, {x + 146, z}}) && !unitAt(battle, 0).main);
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
    CHECK(applyOrder(bed.battle, order::Treat{bed.medic().id, bed.casualty().id}) && bed.casualty().isStable && !bed.medic().main);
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
    CHECK(applyOrder(bed.battle, order::Lift{medic.id, bed.casualty().id}) && medic.left <= before / 2 && whyNoWeapon(medic, weapon(KindId::UaMedic, WeaponId::Ak)) == Refusal::HandsFull);
    refresh(medic);
    CHECK(isNear(medic.left, kindOf(KindId::UaMedic).move * (medic.trait == Trait::Legs ? 1.15 : 1) / 2, .6));
    medic.left = 200;
    CHECK(applyOrder(bed.battle, order::Move{medic.id, {medic.x, 885}}));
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

TEST("nobody of the group starts in a wall or in sight of the end of the battlefield") {
    const Battle battle = fight();
    CHECK(testGroup().size() == 6);
    for (const Unit& unit : battle.units) {
        const Ground under = battle.map->kindAt(unit);
        CHECK(under != Ground::House && under != Ground::Obstacle && under != Ground::Water && isInArea(battle, unit));
    }
}
