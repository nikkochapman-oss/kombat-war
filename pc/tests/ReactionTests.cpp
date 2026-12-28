#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr double EAST = 1.5708;

/** Shots fired at the mover in the turn of its own side. */
int reactions(const std::optional<Outcome>& outcome, std::optional<WeaponId> with = {}) {
    int shots = 0;
    for (const Event& event : outcome->events) {
        const event::Shot* shot = std::get_if<event::Shot>(&event);
        shots += shot && shot->reaction && (!with || shot->weapon == *with);
    }
    return shots;
}

/** Side 0 has one unit that crosses 150 m of open field up to 80 m in front of one of side 1. */
struct Crossing {
    Battle battle;
    explicit Crossing(KindId mover, KindId watcher, int skill = ELITE) : battle(scene({{0, mover, openField().x, openField().z}, {1, watcher, openField().x + 190, openField().z, -EAST}})) {
        guard().skill = skill;
        guard().aim = guard().face;
    }
    Unit& runner() { return unitAt(battle, 0); }
    Unit& guard() { return unitAt(battle, 1); }
    std::optional<Outcome> run(double metres = 100) { return applyOrder(battle, order::Move{runner().id, {openField().x + metres, openField().z}}); }
};

} // namespace

TEST("whoever crosses an enemy's front is shot at, once until that enemy's next turn") {
    Crossing crossing(KindId::Btr, KindId::T64);
    CHECK(alertOf(crossing.battle, crossing.guard()) == Alert::Ready);
    CHECK(reactions(crossing.run(60)) > 0 && alertOf(crossing.battle, crossing.guard()) == Alert::Spent && crossing.guard().loud);
    if (crossing.battle.units.size() == 2 && isManned(crossing.runner(), Station::Drive)) CHECK(reactions(crossing.run(90)) == 0);
    refresh(crossing.battle.units.back());
    CHECK(crossing.battle.units.back().snap);
}

TEST("behind its back nobody is noticed, and whoever holds his fire lets them pass") {
    Crossing behind(KindId::Btr, KindId::T64);
    behind.guard().face = behind.guard().aim = EAST;
    CHECK(reactions(behind.run()) == 0);
    Crossing quiet(KindId::Btr, KindId::T64);
    quiet.guard().holdsFire = true;
    CHECK(reactions(quiet.run()) == 0 && !quiet.guard().loud && alertOf(quiet.battle, quiet.guard()) == Alert::HoldingFire);
}

TEST("a tank that has just fired its gun can be passed by a vehicle, but its machine gun still stops soldiers") {
    for (const KindId mover : {KindId::T64, KindId::UaSquad}) {
        Crossing crossing(mover, KindId::T90, REGULAR);
        spendRound(crossing.battle, crossing.guard(), weapon(KindId::T90, WeaponId::Ap));
        CHECK(alertOf(crossing.battle, crossing.guard()) == Alert::Reloading);
        const std::optional<Outcome> outcome = crossing.run();
        CHECK(mover == KindId::T64 ? reactions(outcome) == 0 : reactions(outcome, WeaponId::Coax) > 0);
    }
}

TEST("an elite crew has loaded again in time") {
    Crossing crossing(KindId::T64, KindId::T90, ELITE);
    spendRound(crossing.battle, crossing.guard(), weapon(KindId::T90, WeaponId::Ap));
    CHECK(reactions(crossing.run()) == 1);
}

TEST("conscripts react late: a short dash is over before they fire") {
    Crossing slow(KindId::UaSquad, KindId::Btr, CONSCRIPT), quick(KindId::UaSquad, KindId::Btr, ELITE);
    CHECK(reactions(slow.run(30)) == 0 && reactions(quick.run(30)) > 0);
}

TEST("rifles do not waste rounds on armour, and drones and hidden teams are left out of it") {
    CHECK(reactions(Crossing(KindId::T64, KindId::RuSquad).run()) == 0);
    CHECK(reactions(Crossing(KindId::Fpv, KindId::Btr).run()) == 0);
    CHECK(reactions(Crossing(KindId::UaSquad, KindId::Kornet).run()) == 0);
}

TEST("a sector of fire takes the action, reaches further than a snap shot, and ends when the unit moves or its turn comes") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Btr, x + 190, z, -EAST}, {1, KindId::RuSquad, x, z}});
    Unit& gun = unitAt(battle, 0);
    CHECK(applyOrder(battle, order::Sector{gun.id, WeaponId::Ap, {x, z}, false}) && !gun.main && covers(gun, {x, z}) && !covers(gun, {x + 190, z + 100}));
    CHECK(!applyOrder(battle, order::Sector{gun.id, WeaponId::He, {x, z}, false}) && alertOf(battle, gun) == Alert::Covering);
    CHECK(applyOrder(battle, order::End{}));
    CHECK(gun.sector);
    CHECK(reactions(applyOrder(battle, order::Move{unitAt(battle, 1).id, {x + 40, z}}), WeaponId::Ap) > 0);
    refresh(gun);
    CHECK(!gun.sector);
}

TEST("an aimed shot from a sector hits more often than a snap shot") {
    int aimed = 0, snapped = 0;
    for (int i = 0; i < 150; i++) {
        for (const bool hasSector : {true, false}) {
            Crossing crossing(KindId::Btr, KindId::T90, REGULAR);
            crossing.battle.rng = static_cast<std::uint32_t>(i + 1);
            if (hasSector) crossing.guard().sector = Sector{WeaponId::Ap, crossing.guard().face, .4, 700, 1, false};
            const std::optional<Outcome> outcome = crossing.run();
            for (const Event& event : outcome->events) {
                const event::Shot* shot = std::get_if<event::Shot>(&event);
                if (shot && shot->reaction && shot->hit) (hasSector ? aimed : snapped)++;
            }
        }
    }
    CHECK(aimed > snapped * 3 / 2);
}

TEST("only machine guns lay a final protective line, a narrow lane that fires again and again") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Mtlb, x, z, EAST}, {0, KindId::T64, x, z + 40, EAST}, {1, KindId::RuSquad, x + 200, z}});
    Unit &carrier = unitAt(battle, 0), &tank = unitAt(battle, 1);
    CHECK(whyNoSector(tank, weapon(KindId::T64, WeaponId::Ap), true) == Refusal::NoMachineGun && whyNoSector(tank, weapon(KindId::T64, WeaponId::Smoke), false) == Refusal::CannotCover);
    CHECK(applyOrder(battle, order::Sector{tank.id, WeaponId::Coax, {x + 200, z + 40}, true}) && tank.main && !tank.bonus);
    CHECK(applyOrder(battle, order::Sector{carrier.id, WeaponId::Pkt, {x + 200, z}, true}));
    CHECK(carrier.sector->shots > 2 && covers(carrier, {x + 150, z + 5}) && !covers(carrier, {x + 150, z + 30}));
}

TEST("a rifle lays no final protective line, but covers a sector") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z, EAST}, {0, KindId::UaGunner, x, z + 10, EAST}, {0, KindId::UaSquad, x, z - 20, EAST}, {1, KindId::RuRifle, 900, 60}});
    const Unit &rifleman = unitAt(battle, 0), &gunner = unitAt(battle, 1), &squad = unitAt(battle, 2);
    const Weapon &rifle = weapon(KindId::UaRifle, WeaponId::Ak), &rifles = kindOf(squad).weapons[0];
    CHECK(whyNoSector(rifleman, rifle, true) == Refusal::NoMachineGun && whyNoSector(rifleman, rifle, false) == Refusal::Allowed);
    CHECK(whyNoSector(gunner, weapon(KindId::UaGunner, WeaponId::Pk), true) == Refusal::Allowed);
    CHECK(rifles.perMan > 0 && whyNoSector(squad, rifles, true) == Refusal::NoMachineGun);
}

TEST("a shot says whether it came from the sector, and not every shot of somebody who covers one does") {
    for (const double aside : {0.0, .8}) { // the runner is outside the wedge in the second case, but still in front of the tank
        Crossing crossing(KindId::Btr, KindId::T64);
        crossing.guard().sector = Sector{WeaponId::Ap, crossing.guard().face + aside, .4, 700, 1, false};
        CHECK(alertOf(crossing.battle, crossing.guard()) == Alert::Covering);
        const std::optional<Outcome> outcome = crossing.run(60);
        const auto shot = std::ranges::find_if(outcome->events, [](const Event& event) { return std::holds_alternative<event::Shot>(event); });
        CHECK(shot != outcome->events.end() && std::get<event::Shot>(*shot).reaction && std::get<event::Shot>(*shot).fromSector == (aside == 0));
    }
}

TEST("somebody hidden who gives himself away and falls to the answer is seen where he falls, and somebody hidden who only falls is not") {
    const auto [x, z] = openField();
    const auto fallen = [](const Outcome& outcome, int id) -> const event::Dead* {
        for (const Event& event : outcome.events) {
            if (const event::Dead* dead = std::get_if<event::Dead>(&event); dead && dead->unit == id) return dead;
        }
        return nullptr;
    };
    int answered = 0;
    for (std::uint32_t seed = 0; seed < 200; seed++) {
        Battle battle = scene({{0, KindId::UaGunner, x, z, EAST}, {1, KindId::RuRifle, x + 120, z, -EAST}, {1, KindId::RuRifle, 900, 60}});
        Unit &gunner = unitAt(battle, 0), &hidden = unitAt(battle, 1);
        gunner.skill = ELITE;
        gunner.traits[SoldierTrait::CalmUnderFire] = true;
        hidden.posture = Posture::Prone;
        battle.side = 1;
        battle.at = 1;
        battle.rng = seed;
        const int id = hidden.id;
        const Point at = hidden;
        CHECK(!seen(battle, 0, hidden));
        const std::optional<Outcome> outcome = applyOrder(battle, order::Fire{id, WeaponId::Ak, gunner.id, FireMode::Burst});
        const event::Dead* dead = outcome ? fallen(*outcome, id) : nullptr;
        if (!dead) continue;
        answered++;
        CHECK(dead->wasSeen && gap(dead->at, at) == 0);
    }
    CHECK(answered > 0);
    Battle battle = scene({{0, KindId::UaGunner, x, z, EAST}, {1, KindId::RuRifle, x + 120, z, -EAST}, {1, KindId::RuRifle, 900, 60}});
    unitAt(battle, 1).posture = Posture::Prone;
    Outcome outcome;
    Action action;
    const int id = unitAt(battle, 1).id;
    goDown(battle, unitAt(battle, 1), Severity::Deadly, action);
    outcome.events = action.events;
    CHECK(fallen(outcome, id) && !fallen(outcome, id)->wasSeen);
}

TEST("nobody fires a big gun when a friend stands beside the target") {
    for (const bool hasFriend : {true, false}) {
        Crossing crossing(KindId::Btr, KindId::T90, REGULAR);
        crossing.guard().sector = Sector{WeaponId::He, crossing.guard().face, .4, 700, 1, false};
        if (hasFriend) addUnit(crossing.battle, 1, KindId::RuSquad, {openField().x + 15, openField().z + 18}).holdsFire = true;
        CHECK((reactions(crossing.run(30), WeaponId::He) == 0) == hasFriend);
    }
}

TEST("smoke covers a crossing") {
    Crossing crossing(KindId::Btr, KindId::T90);
    crossing.battle.smokes.push_back({{openField().x + 165, openField().z}, 16, 2});
    CHECK(reactions(crossing.run()) == 0);
}

TEST("a view can warn of the enemies who cover a place") {
    Crossing crossing(KindId::Btr, KindId::T90);
    const Point ahead = {openField().x + 100, openField().z};
    CHECK(whoCovers(crossing.battle, 0, ahead) == std::vector{crossing.guard().id});
    crossing.guard().snap = false;
    CHECK(whoCovers(crossing.battle, 0, ahead).empty());
}

TEST("the phone's battles know nothing of all this") {
    Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 5, BattleSize::Full, RuleSet::Phone);
    playOut(battle);
    CHECK(std::ranges::all_of(battle.units, [](const Unit& unit) { return unit.wounds.empty() && unit.snap && !unit.reloading && !unit.sector; }));
}

TEST("a battle by the rules of the PC version replays from its orders") {
    const Battle start = newBattle(mapOf(MapId::Village), Faction::UA, 9);
    Battle played = start, again = start;
    playOut(played);
    CHECK(replay(again, played.orders) && textOf(again) == textOf(played));
}
