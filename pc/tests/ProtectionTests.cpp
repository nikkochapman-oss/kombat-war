#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr double FROM_SIDE = 0, FROM_FRONT = -1.5708, FROM_REAR = 1.5708; // where the target faces, when it is hit from the left

/** Chance that a hit by this weapon comes through, from this far away. */
double pierce(KindId shooter, WeaponId id, KindId target, double face, double distance) {
    const auto [x, z] = openField();
    Battle battle = scene({{0, shooter, x, z}, {1, target, x + distance, z, face}});
    const Unit &from = unitAt(battle, 0), &to = unitAt(battle, 1);
    const Weapon& used = weapon(shooter, id);
    return pierceChance(used, to, plateOf(from, to, used), gap(from, to));
}

struct Toll {
    int inside = 0;
    double hull = 0;
};

/** Fires a weapon many times at a fresh target and counts what gets in. */
Toll tollOf(KindId shooter, WeaponId id, KindId target, double face, double distance, int attacks) {
    const auto [x, z] = openField();
    Toll toll;
    for (int i = 0; i < attacks; i++) {
        Battle battle = scene({{0, shooter, x, z}, {1, target, x + distance, z, face}});
        battle.rng = static_cast<std::uint32_t>(i * 7919 + 1);
        const std::optional<Outcome> outcome = applyOrder(battle, order::Fire{unitAt(battle, 0).id, id, unitAt(battle, 1).id});
        CHECK(outcome);
        for (const Event& event : outcome->events) {
            toll.inside += std::holds_alternative<event::CrewHit>(event);
            if (const event::Hurt* hurt = std::get_if<event::Hurt>(&event)) toll.hull += hurt->amount;
        }
    }
    return toll;
}

} // namespace

TEST("rifles never get through any vehicle, from any side, however many fire") {
    for (const KindId target : {KindId::T64, KindId::T90, KindId::Btr, KindId::Mtlb, KindId::Bohdana, KindId::Bradley, KindId::Bmd4, KindId::Gepard, KindId::Msta}) {
        for (const double face : {FROM_FRONT, FROM_SIDE, FROM_REAR}) {
            const Toll toll = tollOf(KindId::UaSquad, WeaponId::Rifle, target, face, 40, 40);
            CHECK(toll.inside == 0 && toll.hull == 0);
        }
    }
}

TEST("a BTR stops 7.62 mm all round and 12.7 mm at the front, but not always at the side") {
    CHECK(pierce(KindId::T64, WeaponId::Coax, KindId::Btr, FROM_SIDE, 30) == 0 && pierce(KindId::T64, WeaponId::Coax, KindId::Btr, FROM_REAR, 30) == 0);
    CHECK(pierce(KindId::T64, WeaponId::Hmg, KindId::Btr, FROM_FRONT, 30) == 0);
    const double near = pierce(KindId::T64, WeaponId::Hmg, KindId::Btr, FROM_SIDE, 60), middling = pierce(KindId::T64, WeaponId::Hmg, KindId::Btr, FROM_SIDE, 180);
    CHECK(near > .5 && near < 1 && middling > 0 && middling < near && pierce(KindId::T64, WeaponId::Hmg, KindId::Btr, FROM_SIDE, 360) == 0);
    const Toll toll = tollOf(KindId::T64, WeaponId::Hmg, KindId::Btr, FROM_SIDE, 60, 300);
    CHECK(toll.inside > 30 && toll.inside < 150); // now and then, not every time
}

TEST("the thin sides of an MT-LB let a 7.62 mm machine gun in up close, but no rifle; tanks shrug at all of them") {
    CHECK(pierce(KindId::T90, WeaponId::Coax, KindId::Mtlb, FROM_SIDE, 60) > 0 && pierce(KindId::T90, WeaponId::Coax, KindId::Mtlb, FROM_FRONT, 60) == 0);
    for (const double face : {FROM_FRONT, FROM_SIDE, FROM_REAR}) CHECK(pierce(KindId::T90, WeaponId::Hmg, KindId::T64, face, 30) == 0 && pierce(KindId::T90, WeaponId::Hmg, KindId::Bradley, face, 30) == 0);
}

TEST("extra bricks keep heavy bullets out of a BTR's side") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::Btr, x + 60, z}});
    const Weapon& gun = weapon(KindId::T64, WeaponId::Hmg);
    Unit& target = unitAt(battle, 1);
    target.fitted[Upgrade::Bricks] = true;
    CHECK(pierceChance(gun, target, plateOf(unitAt(battle, 0), target, gun), 60) == 0);
}

TEST("a hand grenade does nothing to a vehicle; a howitzer shell beside a light one hurts people inside") {
    const auto [x, z] = openField();
    int hurtByGrenade = 0, hurtByShell = 0;
    for (int i = 0; i < 100; i++) {
        Battle battle = scene({{1, KindId::Btr, x, z}});
        battle.rng = static_cast<std::uint32_t>(i + 1);
        Action grenade, shell;
        explode(battle, weapon(KindId::UaSquad, WeaponId::Frag), {x + 3, z}, grenade);
        CHECK(unitAt(battle, 0).hp == kindOf(KindId::Btr).hp);
        for (const Event& event : grenade.events) hurtByGrenade += std::holds_alternative<event::CrewHit>(event);
        explode(battle, weapon(KindId::Bohdana, WeaponId::He155), {x + 12, z}, shell);
        for (const Event& event : shell.events) hurtByShell += std::holds_alternative<event::CrewHit>(event);
    }
    CHECK(hurtByGrenade == 0 && hurtByShell > 10);
}

TEST("what comes through the side of a carrier can hit the squad inside, and through the front only the crew") {
    const auto [x, z] = openField();
    for (const Plate plate : {Plate::Side, Plate::Front}) {
        int riders = 0;
        for (int i = 0; i < 60; i++) {
            Battle battle = scene({{1, KindId::Btr, x, z}, {1, KindId::RuSquad, x + 20, z}});
            battle.rng = static_cast<std::uint32_t>(i + 1);
            Unit& carrier = unitAt(battle, 0);
            transfer(battle.units, unitAt(battle, 1), carrier.riders);
            Action action;
            hurtInside(battle, carrier, plate, false, action);
            const auto fine = std::ranges::count_if(carrier.riders.front().men, [](const Soldier& man) { return man.hp == 100; });
            riders += fine < 6;
        }
        CHECK(plate == Plate::Front ? riders == 0 : riders > 20);
    }
}

TEST("a hurt gunner shoots worse and a hurt driver strays, and experience softens both") {
    const auto [x, z] = openField();
    double aimBefore = 0, strayBefore = 1000;
    for (int skill = CONSCRIPT; skill <= ELITE; skill++) {
        Battle battle = scene({{0, KindId::Btr, x, z}});
        Unit& unit = unitAt(battle, 0);
        unit.skill = skill;
        CHECK(steadinessOf(unit, weapon(KindId::Btr, WeaponId::Ap)) == 1 && strayOf(unit, {x + 100, z}) == 0);
        unit.wounds = {Wound::None, Wound::Light, Wound::Light};
        const double aim = steadinessOf(unit, weapon(KindId::Btr, WeaponId::Ap)), stray = strayOf(unit, {x + 100, z});
        CHECK(aim > aimBefore && aim < 1 && stray < strayBefore && stray > 0);
        aimBefore = aim;
        strayBefore = stray;
        CHECK(moveOf(unit) == kindOf(KindId::Btr).move); // the engine is fine
    }
}

TEST("a wounded driver ends up somewhere near where he was sent, and the battle still replays") {
    const auto [x, z] = openField();
    double furthest = 0;
    for (int i = 0; i < 40; i++) {
        Battle battle = scene({{0, KindId::Btr, x, z}});
        battle.rng = static_cast<std::uint32_t>(i + 1);
        Unit& unit = unitAt(battle, 0);
        unit.wounds[2] = Wound::Serious;
        Battle again = battle;
        const Point goal = {x + 120, z};
        CHECK(applyOrder(battle, order::Move{unit.id, goal}) && replay(again, battle.orders) && textOf(battle) == textOf(again));
        const double off = gap(unitAt(battle, 0), goal);
        CHECK(off <= strayOf(unitAt(again, 0), {unitAt(again, 0).x + 120, z}) * 1.2 + 8);
        furthest = std::max(furthest, off);
    }
    CHECK(furthest > 15);
}

TEST("without a driver nobody drives, without a gunner nobody fires, until somebody changes seats for a whole turn") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Btr, x, z}, {1, KindId::Mtlb, x + 150, z}});
    Unit& unit = unitAt(battle, 0);
    unit.wounds = {Wound::None, Wound::Dead, Wound::Dead};
    CHECK(!applyOrder(battle, order::Move{unit.id, {x + 50, z}}) && whyNoWeapon(unit, weapon(KindId::Btr, WeaponId::Ap)) == Refusal::NobodyAtWeapon);
    CHECK(!applyOrder(battle, order::Swap{unit.id, 1, 2}) && !applyOrder(battle, order::Swap{unit.id, 0, 7}));
    CHECK(applyOrder(battle, order::Swap{unit.id, 0, 2}) && !unit.main && unit.left == 0);
    refresh(unit);
    CHECK(applyOrder(battle, order::Move{unit.id, {x + 50, z}}) && troubleAt(unit, Station::Drive) > 0);
}

TEST("poor crews run from a vehicle after a bad hit, regulars never do") {
    const auto [x, z] = openField();
    int fled = 0;
    for (const int skill : {CONSCRIPT, REGULAR}) {
        for (int i = 0; i < 60; i++) {
            Battle battle = scene({{1, KindId::Btr, x, z}, {1, KindId::RuSquad, x + 40, z}});
            battle.rng = static_cast<std::uint32_t>(i + 1);
            Unit& carrier = unitAt(battle, 0);
            carrier.skill = skill;
            transfer(battle.units, unitAt(battle, 1), carrier.riders);
            Action action;
            hurtInside(battle, carrier, Plate::Front, true, action);
            const bool ran = std::ranges::any_of(action.events, [](const Event& event) { return std::holds_alternative<event::Abandoned>(event); });
            CHECK(!ran || (skill == CONSCRIPT && battle.units.size() == 1 && alive(battle.units.front()) == 6 && battle.wrecks.size() == 1));
            fled += ran;
        }
    }
    CHECK(fled > 5 && fled < 50);
}

TEST("a crewman killed in a vehicle that comes home stays dead, and a new one costs points") {
    Campaign campaign = newCampaign(1, ProfileId::Maneuver);
    Battle battle = *march(campaign, mapOf(missionOf(campaign).map));
    Unit& tank = *std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.side == 0 && unit.kind == KindId::T64; });
    const std::string name = tank.crew[1];
    for (int i = 0; tank.wounds[1] != Wound::Dead; i++) { // until the gunner is hit badly enough
        Battle tryout = battle;
        tryout.rng = static_cast<std::uint32_t>(i + 1);
        Unit& other = *findUnit(tryout, tank.id);
        Action action;
        hurtInside(tryout, other, Plate::Front, true, action);
        if (other.wounds[1] == Wound::Dead) {
            battle.rng = static_cast<std::uint32_t>(i + 1);
            hurtInside(battle, tank, Plate::Front, true, action);
        }
    }
    battle.over = Verdict{0, Ending::Time};
    CHECK(settle(campaign, battle));
    Member& member = *std::ranges::find(campaign.army, KindId::T64, &Member::kind);
    CHECK(member.crew.size() == 2 && std::ranges::find(campaign.report->fallen, name) != campaign.report->fallen.end());
    CHECK(repairCost(campaign, member) == 1 && repair(campaign, member.id) && member.crew.size() == 3);
}
