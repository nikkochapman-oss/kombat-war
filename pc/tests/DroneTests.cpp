#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** A place on the river map with this kind of ground for some metres round it. */
Point placeOn(Ground ground) {
    const Map& map = *mapOf(MapId::River);
    for (int cell = GX * 20; cell < Grid<Ground>::CELLS - GX * 20; cell++) {
        const Point at = cellCentre(cell);
        const bool isAllRound = at.x > 60 && at.x < MW - 60 && map.kinds[cell] == ground && map.kindAt({at.x + 5, at.z}) == ground && map.kindAt({at.x - 5, at.z}) == ground;
        if (isAllRound) return at;
    }
    return {};
}

/** An enemy soldier at this place, and how far away a drone of this kind shows him. */
struct Watched {
    Battle battle;
    explicit Watched(Point at) : battle(scene({{0, KindId::Quad, at.x, at.z}, {1, KindId::RuRifle, at.x, at.z}})) {}
    Unit& soldier() { return unitAt(battle, 1); }
    double from(KindId drone = KindId::Quad) {
        unitAt(battle, 0).kind = drone;
        return shownWithin(battle, unitAt(battle, 0), soldier(), soldier());
    }
};

/** One of ours with a shotgun beside a friend at whom a drone dives. */
struct Guard {
    Battle battle;
    explicit Guard(double beside = 8) : battle(scene({{0, KindId::UaRifle, openField().x, openField().z}, {0, KindId::UaRifle, openField().x, openField().z + beside}, {1, KindId::Ghoul, openField().x + 40, openField().z}, {1, KindId::RuRifle, 900, 60}})) {
        Kit kit = kitOf(KindId::UaRifle);
        kit.extras = {WeaponId::Shotgun};
        kit.ammo[WeaponId::Shotgun] = 2;
        equip(guard(), kit);
        guard().uid = 1;
        enlist(battle);
    }
    Unit& target() { return unitAt(battle, 0); }
    Unit& guard() { return unitAt(battle, 1); }
    Unit& drone() { return unitAt(battle, 2); }
};

int shotgunShots(const Action& action) {
    return static_cast<int>(std::ranges::count_if(action.events, [](const Event& event) {
        const event::Shot* shot = std::get_if<event::Shot>(&event);
        return shot && shot->weapon == WeaponId::Shotgun && shot->reaction;
    }));
}

/** Soldiers whom the enemy's drone sees after it has flown over the wood they are in. */
bool isFoundFromAbove(Posture posture, bool hasMoved, KindId drone) {
    const Point wood = placeOn(Ground::Woods);
    Battle battle = scene({{0, KindId::UaRifle, wood.x, wood.z}, {1, drone, wood.x + 45, wood.z}});
    unitAt(battle, 0).posture = posture;
    unitAt(battle, 0).moved = hasMoved;
    return seen(battle, 1, unitAt(battle, 0));
}

} // namespace

// ── What a camera shows ──

TEST("the cheap camera of an attack drone shows less than a quadcopter, and a fixed wing shows the most") {
    Watched open(openField());
    CHECK(open.from(KindId::Ghoul) < open.from(KindId::Quad) * .7 && open.from(KindId::Quad) < open.from(KindId::Zala) && open.from(KindId::Fpv) == open.from(KindId::Ghoul));
}

TEST("from the drones somebody hides by keeping still, by keeping low, under trees and below ground, and not by firing") {
    Watched open(openField()), wood(placeOn(Ground::Woods)), dug(openField());
    dug.battle.works = {{dug.soldier(), WorkKind::Trench, 0, 0}};
    const double still = open.from();
    CHECK(wood.from() < still * .4 && dug.from() < still * .7);
    dug.battle.works[0].kind = WorkKind::Dugout;
    CHECK(dug.from() < 30);
    open.soldier().posture = Posture::Prone;
    CHECK(open.from() < still * .8);
    for (Watched* watched : {&open, &wood}) {
        const double before = watched->from();
        watched->soldier().moved = true;
        CHECK(watched->from() > before * 1.5);
        watched->soldier().loud = true;
        CHECK(watched->from() > still * 1.5);
    }
}

TEST("whoever lies still in a wood is not found by an attack drone 45 m away, and whoever has just run is") {
    CHECK(!isFoundFromAbove(Posture::Prone, false, KindId::Ghoul) && isFoundFromAbove(Posture::Stand, true, KindId::Ghoul));
    CHECK(isFoundFromAbove(Posture::Prone, false, KindId::Zala));
}

TEST("the computer searches with an attack drone right at the goal, where its cheap camera shows something") {
    const Point goal = mapOf(MapId::River)->goal;
    Battle battle = scene({{0, KindId::UaPilot, goal.x, goal.z + 280}, {1, KindId::RuRifle, 900, 60}, {0, KindId::Fpv, goal.x, goal.z + 260}});
    const int drone = unitAt(battle, 2).id;
    findUnit(battle, drone)->pilot = unitAt(battle, 0).id;
    Commander commander;
    while (battle.turn < 3) {
        if (!commander.step(battle)) applyOrder(battle, order::End{});
    }
    CHECK(gap(*findUnit(battle, drone), goal) < 90);
}

// ── The shotgun ──

TEST("a shotgun is good against a drone close by, and no rifle is") {
    Guard post;
    post.drone().x = openField().x + 30;
    const Weapon& gun = *weaponOf(post.guard(), WeaponId::Shotgun);
    CHECK(hitChance(post.battle, post.guard(), gun, post.drone()) > .2 && hitChance(post.battle, post.target(), weapon(KindId::UaRifle, WeaponId::Ak), post.drone()) < .1);
    CHECK(whyNoShot(post.battle, post.guard(), gun, post.drone()) == Refusal::Allowed);
    post.drone().x = openField().x + 70;
    CHECK(whyNoShot(post.battle, post.guard(), gun, post.drone()) == Refusal::OutOfRange);
    CHECK(gun.range < weapon(KindId::UaRifle, WeaponId::Ak).range / 4);
}

TEST("whoever has a shotgun fires at a drone that dives on somebody beside him, and brings some of them down") {
    int fired = 0, down = 0, hitWith = 0, hitWithout = 0;
    for (std::uint32_t seed = 0; seed < 300; seed++) {
        for (const bool isLoaded : {true, false}) {
            Guard post;
            post.battle.rng = seed * 7919;
            if (!isLoaded) post.guard().loaded[WeaponId::Shotgun] = 0;
            Action action;
            shoot(post.battle, post.drone(), kindOf(post.drone()).weapons[0], post.target(), 1, Occasion::OwnTurn, action);
            const bool isBlast = std::ranges::any_of(action.events, [](const Event& event) { return std::holds_alternative<event::Blast>(event); });
            (isLoaded ? hitWith : hitWithout) += isBlast;
            if (!isLoaded) CHECK(shotgunShots(action) == 0);
            if (!isLoaded) continue;
            fired += shotgunShots(action);
            down += serviceOf(post.battle, 1)->dronesDowned;
        }
    }
    CHECK(fired > 100 && down > 40 && hitWith < hitWithout * .85);
}

TEST("he has to be near, unhurried and loaded, and every shot costs him shells") {
    const auto shots = [](Guard post) {
        Action action;
        fendOff(post.battle, post.drone(), post.target(), action);
        return shotgunShots(action);
    };
    Guard ready, far(40), pinned, frozen, carrying, empty, own;
    pinned.guard().pressure = 95;
    frozen.guard().traits = traitsOf({SoldierTrait::Freezes});
    frozen.guard().pressure = 45;
    carrying.guard().carrying = 99;
    own.drone().side = 0;
    empty.guard().loaded[WeaponId::Shotgun] = 1;
    CHECK(shots(ready) == 1 && shots(far) == 0 && shots(pinned) == 0 && shots(frozen) == 0 && shots(carrying) == 0 && shots(empty) == 0 && shots(own) == 0);
    Action action;
    fendOff(ready.battle, ready.drone(), ready.target(), action);
    CHECK(ready.guard().loaded[WeaponId::Shotgun] == 8);
}

TEST("with the weapon of another trade somebody aims worse, and with a shotgun he does not") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRocket, x, z}, {0, KindId::UaRifle, x, z}, {1, KindId::T90, x + 60, z}});
    unitAt(battle, 1).extras = {WeaponId::Nlaw};
    const Weapon& missile = weapon(KindId::UaRocket, WeaponId::Nlaw);
    const auto aim = [&](std::size_t who) { return hitChance(battle, unitAt(battle, who), missile, unitAt(battle, 2)); };
    CHECK(!isTrainedOn(unitAt(battle, 1), missile) && isNear(aim(1), aim(0) * .7, .01));
}

TEST("anybody can take along what is not his by trade: it weighs something, and he flies worse than a pilot") {
    Guard post;
    Unit& man = post.guard();
    CHECK(isNear(loadOf(man), loadOf(post.target()) + 3.7 + 3 * .45) && weaponsOf(man).size() == weaponsOf(post.target()).size() + 1);
    CHECK(!weaponOf(post.target(), WeaponId::Shotgun) && isTrainedOn(man, *weaponOf(man, WeaponId::Shotgun)));
    CHECK(applyOrder(post.battle, order::Sector{man.id, WeaponId::Shotgun, post.drone(), false}));
    Kit kit = kitOf(KindId::UaRifle);
    kit.drones = DroneLoad{KindId::Quad, 1};
    equip(man, kit);
    refresh(man);
    CHECK(applyOrder(post.battle, order::Launch{man.id}));
    const Unit& flown = post.battle.units.back();
    CHECK(flown.kind == KindId::Quad && flown.skill == CONSCRIPT && whyNoLaunch(post.battle, post.target()) == Refusal::HasNoDrones);
}

// ── The jammer ──

namespace {

/** Somebody with a jammer, a leader far behind him, and a drone overhead. */
struct Jammer {
    Battle battle;
    explicit Jammer(KindId drone = KindId::Ghoul) : battle(scene({{0, KindId::UaRifle, openField().x, openField().z}, {0, KindId::UaLeader, openField().x, openField().z + 90}, {1, drone, openField().x + 30, openField().z}, {1, KindId::RuRifle, 900, 60}})) {
        Kit kit = kitOf(KindId::UaRifle);
        kit.gear[Item::Jammer] = true;
        equip(man(), kit);
        man().points = poolOf(man());
        guide(battle);
    }
    Unit& man() { return unitAt(battle, 0); }
    std::optional<Outcome> turn(bool on) { return applyOrder(battle, order::Jam{man().id, on}); }
};

} // namespace

TEST("a jammer cuts off radio drones around it and nothing on a fibre, for as long as it runs") {
    int fallen = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        for (const KindId kind : {KindId::Ghoul, KindId::Fpv}) {
            Jammer jammer(kind);
            jammer.battle.rng = seed;
            const double points = jammer.man().points, before = arrivalOf(jammer.battle, unitAt(jammer.battle, 2), jammer.man());
            CHECK(jammer.turn(true) && !jammer.turn(true) && isNear(jammer.man().points, points - 1));
            const bool isUp = jammer.battle.units.size() == 4;
            if (kind == KindId::Ghoul) fallen += !isUp;
            else CHECK(isUp);
            if (!isUp) continue;
            const double after = arrivalOf(jammer.battle, unitAt(jammer.battle, 2), jammer.man());
            CHECK(kind == KindId::Ghoul ? after < before * .5 : after == before);
            CHECK(jammer.turn(false) && arrivalOf(jammer.battle, unitAt(jammer.battle, 2), jammer.man()) == before);
        }
    }
    CHECK(fallen > 8 && fallen < 32);
}

TEST("a radio drone that flies to where a jammer runs may fall, no matter whose") {
    int fallen = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        Jammer jammer;
        jammer.man().isJamming = true;
        Unit& own = addUnit(jammer.battle, 0, KindId::Quad, {openField().x + 120, openField().z});
        joinGroup(jammer.battle, own, jammer.man(), Reason::Launched);
        const int id = own.id;
        jammer.battle.rng = seed;
        CHECK(applyOrder(jammer.battle, order::Move{id, {openField().x + 50, openField().z}}));
        fallen += !findUnit(jammer.battle, id);
    }
    CHECK(fallen > 8 && fallen < 32);
}

TEST("where a jammer runs nobody hears his leader over the radio either") {
    Jammer jammer;
    CHECK(jammer.man().guidance.leader && jammer.turn(true) && !jammer.man().guidance.leader);
    CHECK(jammer.turn(false) && jammer.man().guidance.leader);
    CHECK(whyNoJamming(unitAt(jammer.battle, 1), true) == Refusal::NotNow);
}
