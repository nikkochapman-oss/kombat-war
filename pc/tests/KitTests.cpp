#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using enum SoldierTrait;

namespace {

/** Somebody of ours in the open field, another one beside him, and an enemy 100 m away. */
struct Position {
    Battle battle;
    explicit Position(KindId kind = KindId::UaRifle) : battle(scene({{0, kind, openField().x, openField().z}, {0, KindId::UaRifle, openField().x, openField().z + 3}, {1, KindId::RuRifle, openField().x + 100, openField().z}})) {}
    Unit& man() { return unitAt(battle, 0); }
    Unit& friendly() { return unitAt(battle, 1); }
    int enemy() { return unitAt(battle, 2).id; }
};

const Weapon& RIFLE = weapon(KindId::UaRifle, WeaponId::Ak);
const Weapon& MACHINE_GUN = weapon(KindId::UaGunner, WeaponId::Pk);

} // namespace

TEST("everybody carries what his weapons and his gear really weigh") {
    Position rifleman, gunner(KindId::UaGunner), launcher(KindId::UaRocket);
    CHECK(isNear(loadOf(rifleman.man()), 3.1 + 7 * .551 + 3.6 + 2 * .4 + 2 * .5 + 1.3 + 3 + 7 + .323));
    CHECK(loadOf(rifleman.man()) < comfortableLoad(rifleman.man()) && loadOf(gunner.man()) > 28 && isNear(loadOf(launcher.man()), 2.7 + 7 * .551 + 12.5 + 2 * .4 + 1.3 + 3 + 7 + .323));
}

TEST("too much weight costs action points, and an ox feels it later than a runner") {
    Position position(KindId::UaRocket);
    Unit& man = position.man();
    const int laden = poolOf(man);
    CHECK(laden == pointsAt(REGULAR) - 1);
    man.ammo[WeaponId::Nlaw] = 2;
    CHECK(poolOf(man) == pointsAt(REGULAR) - 4);
    man.ammo[WeaponId::Nlaw] = 1;
    man.traits[Ox] = true;
    CHECK(poolOf(man) > laden);
    man.traits = traitsOf({Runner});
    CHECK(poolOf(man) < laden && poolOf(man) >= 5);
    man.traits = {};
    man.ammo[WeaponId::Nlaw] = 0;
    refresh(man);
    CHECK(man.points > laden && isNear(man.left, man.points * strideOf(man)));
}

TEST("a rifle fires three bursts from a magazine, changes it by itself for points, and in the end there is none left") {
    Position position;
    Unit& man = position.man();
    for (int burst = 0; burst < 3; burst++) {
        CHECK(whyNoWeapon(man, RIFLE) == Refusal::Allowed);
        spendRound(position.battle, man, RIFLE);
    }
    CHECK(man.loaded[WeaponId::Ak] == 0 && whyNoWeapon(man, RIFLE) == Refusal::HasToReload && whyNoWeapon(man, inMode(RIFLE, FireMode::Aimed)) == Refusal::HasToReload);
    refresh(man);
    CHECK(man.loaded[WeaponId::Ak] == 30 && man.ammo[WeaponId::Ak] == 5 && isNear(man.points, 8));
    man.loaded[WeaponId::Ak] = man.ammo[WeaponId::Ak] = 0;
    refresh(man);
    CHECK(whyNoWeapon(man, RIFLE) == Refusal::NoneLeft && whyNoReload(man, RIFLE) == Refusal::NoneLeft && isNear(man.points, 10));
    CHECK(whyNoSector(man, RIFLE, false) == Refusal::NoneLeft);
}

TEST("aimed shots and snap shots save rounds, and suppression eats them") {
    CHECK(inMode(RIFLE, FireMode::Aimed).spends == 1 && inMode(RIFLE, FireMode::Snap).spends == 5);
    Position position(KindId::UaGunner);
    Unit& gunner = position.man();
    const int id = gunner.id;
    CHECK(applyOrder(position.battle, order::Suppress{id, WeaponId::Pk, unitAt(position.battle, 2)}));
    CHECK(findUnit(position.battle, id)->loaded[WeaponId::Pk] == MACHINE_GUN.magazine - 2 * MACHINE_GUN.spends);
    gunner.points = 10;
    gunner.loaded[WeaponId::Pk] = MACHINE_GUN.spends;
    CHECK(whyNoWeapon(gunner, MACHINE_GUN) == Refusal::Allowed && whyNoSuppression(position.battle, gunner, MACHINE_GUN, unitAt(position.battle, 2)) == Refusal::HasToReload);
}

TEST("whoever has time can reload before he has to, and quick hands do it in half of it") {
    Position position;
    Unit& man = position.man();
    CHECK(!applyOrder(position.battle, order::Reload{man.id, WeaponId::Ak}));
    man.loaded[WeaponId::Ak] = 12;
    man.traits[QuickHands] = true;
    CHECK(applyOrder(position.battle, order::Reload{man.id, WeaponId::Ak}) && man.loaded[WeaponId::Ak] == 30 && isNear(man.points, 9));
}

TEST("a machine gunner without belts is of use again once somebody brings him one") {
    Position position(KindId::UaGunner);
    Unit &gunner = position.man(), &friendly = position.friendly();
    gunner.loaded[WeaponId::Pk] = gunner.ammo[WeaponId::Pk] = 0;
    CHECK(whyNoWeapon(gunner, MACHINE_GUN) == Refusal::NoneLeft && whyNoHandover(friendly, gunner, WeaponId::Pk) == Refusal::NoneLeft);
    const double before = loadOf(friendly);
    friendly.ammo[WeaponId::Pk] = 1;
    CHECK(isNear(loadOf(friendly), before + 3.4));
    CHECK(applyOrder(position.battle, order::HandOver{friendly.id, gunner.id, WeaponId::Pk}) && isNear(loadOf(friendly), before));
    CHECK(whyNoWeapon(gunner, MACHINE_GUN) == Refusal::HasToReload && applyOrder(position.battle, order::Reload{gunner.id, WeaponId::Pk}));
    friendly.ammo[WeaponId::Pk] = 1;
    friendly.z += 20;
    CHECK(whyNoHandover(friendly, gunner, WeaponId::Pk) == Refusal::TooFarAway);
}

TEST("whoever is sent right up to a friend is close enough to hand him something") {
    for (double angle = 0; angle < 6; angle += .5) {
        const Point friendly = {openField().x + 60 + angle, openField().z + angle}; // how far off he stops depends on where the cells of the map lie
        Battle battle = scene({{0, KindId::UaRifle, friendly.x, friendly.z}, {0, KindId::UaRifle, friendly.x + 25 * math::sin(angle), friendly.z + 25 * math::cos(angle)}});
        const Unit &man = unitAt(battle, 1), &other = unitAt(battle, 0);
        const Point besideHim = {friendly.x + 2 * math::cos(angle * 3), friendly.z + 2 * math::sin(angle * 3)};
        CHECK(applyOrder(battle, order::Move{man.id, besideHim}) && whyNoHandover(man, other, WeaponId::Ak) == Refusal::Allowed);
    }
}

TEST("in the test battle nobody is worn down by his kit, and the second missile comes from the machine gunner") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Assault, 1);
    for (const Unit& unit : battle.units) {
        if (isOurs(unit)) CHECK(poolOf(unit) >= pointsAt(unit.skill) - 1);
    }
    Unit& launcher = *std::ranges::find(battle.units, KindId::UaRocket, &Unit::kind);
    Unit& gunner = *std::ranges::find_if(battle.units, [](const Unit& unit) { return isOurs(unit) && unit.kind == KindId::UaGunner; });
    const Weapon& missile = weapon(KindId::UaRocket, WeaponId::Nlaw);
    spendRound(battle, launcher, missile);
    launcher.x = gunner.x + 2;
    launcher.z = gunner.z;
    CHECK(whyNoWeapon(launcher, missile) == Refusal::NoneLeft && applyOrder(battle, order::HandOver{gunner.id, launcher.id, WeaponId::Nlaw}));
    CHECK(whyNoWeapon(launcher, missile) == Refusal::Allowed && gunner.ammo[WeaponId::Nlaw] == 0);
}

TEST("a man with the NLAW has learned on the RPG-7, and the computer fires what somebody was given on top") {
    Battle battle = scene({{0, KindId::UaRocket, openField().x, openField().z}, {0, KindId::UaRifle, openField().x, openField().z + 3}, {1, KindId::Btr, openField().x + 90, openField().z}});
    Unit& man = unitAt(battle, 0);
    const Weapon& launcher = weapon(KindId::RuRocket, WeaponId::Rpg);
    CHECK(isTrainedOn(man, launcher) && !isTrainedOn(unitAt(battle, 1), launcher));
    man.ammo = {};
    man.extras = {WeaponId::Rpg};
    man.ammo[WeaponId::Rpg] = 2;
    Commander everybody;
    while (everybody.step(battle)) {}
    CHECK(findUnit(battle, man.id)->ammo[WeaponId::Rpg] < 2);
}

TEST("plates stop a rifle bullet twice at most, a machine gun once, and a heavy one never") {
    for (const auto& [kind, id, most] : {std::tuple{KindId::RuRifle, WeaponId::Ak, 2}, std::tuple{KindId::RuGunner, WeaponId::Pk, 1}, std::tuple{KindId::T90, WeaponId::Hmg, 0}}) {
        int stoppedEver = 0;
        for (std::uint32_t seed = 0; seed < 200; seed++) {
            Position position;
            position.battle.rng = seed * 7919;
            Action action;
            const int man = position.man().id;
            int stopped = 0;
            for (int hit = 0; hit < 12 && findUnit(position.battle, man); hit++) {
                injure(position.battle, *findUnit(position.battle, man), weapon(kind, id), action);
                stopped = static_cast<int>(std::ranges::count_if(action.events, [](const Event& event) { return std::holds_alternative<event::Stopped>(event); }));
            }
            CHECK(stopped <= most);
            stoppedEver = std::max(stoppedEver, stopped);
        }
        CHECK(stoppedEver == most);
    }
}

TEST("without plates more people go down, and without a vest splinters kill more") {
    int down[2] = {}, dead[2] = {};
    for (const bool isProtected : {false, true}) {
        for (std::uint32_t seed = 0; seed < 600; seed++) {
            for (const bool isBlast : {false, true}) {
                Position position;
                position.battle.rng = seed * 7919;
                Unit& man = position.man();
                man.uid = 1;
                if (!isProtected) equip(man, Kit{});
                Action action;
                if (isBlast) injureByBlast(position.battle, man, 60, action);
                else injure(position.battle, man, weapon(KindId::RuRifle, WeaponId::Ak), action);
                const bool isDown = position.battle.units.size() < 3;
                if (isBlast) dead[isProtected] += isDown && position.battle.casualties.empty();
                else down[isProtected] += isDown;
            }
        }
    }
    CHECK(down[1] < down[0] * .85 && dead[1] < dead[0] * .7);
}

TEST("a plan can give somebody other things than his kind usually has") {
    Kit kit = kitOf(KindId::UaRifle);
    kit.gear[Item::Plates] = false;
    kit.ammo[WeaponId::Law] = 0;
    kit.ammo[WeaponId::Pk] = 2;
    PlannedUnit planned;
    planned.x = 300;
    planned.z = 300;
    planned.kind = KindId::UaRifle;
    planned.kit = kit;
    Plan plan;
    plan.goal.limit = 10;
    plan.forces[0] = {planned};
    const Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 1, plan);
    const Unit& man = battle.units.front();
    CHECK(man.plates == 0 && !man.gear[Item::Plates] && man.ammo[WeaponId::Law] == 0 && man.ammo[WeaponId::Pk] == 2 && man.loaded[WeaponId::Ak] == 30);
}

TEST("without a radio nobody hears his leader from far away") {
    Battle battle = scene({{0, KindId::UaLeader, 300, 300}, {0, KindId::UaRifle, 300, 400}});
    Unit &leader = unitAt(battle, 0), &man = unitAt(battle, 1);
    guide(battle);
    CHECK(man.guidance.leader == leader.id);
    man.gear[Item::Radio] = false;
    guide(battle);
    CHECK(man.guidance.leader == 0);
    man.z = 320;
    guide(battle);
    CHECK(man.guidance.leader == leader.id);
}
