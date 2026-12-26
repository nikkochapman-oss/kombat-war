#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr double FROM_SIDE = 0, FROM_FRONT = -1.5708, FROM_REAR = 1.5708; // where the target faces, when it is hit from the left

/** What many hits by one weapon did, each on a fresh vehicle. */
struct Record {
    int hits = 0, exploded = 0, immobilised = 0, blinded = 0, gunBroken = 0, untouched = 0;
    double share(int count) const { return static_cast<double>(count) / hits; }
};

Record hit(KindId shooter, WeaponId id, KindId target, double face, int times = 500) {
    const auto [x, z] = openField();
    const Weapon& used = weapon(shooter, id);
    Record record;
    for (int i = 0; i < times; i++) {
        Battle battle = scene({{0, shooter, x, z}, {1, target, x + 100, z, face}, {1, KindId::RuSquad, 60, 60}});
        battle.rng = static_cast<std::uint32_t>(i * 7919 + 1);
        const Unit& from = unitAt(battle, 0);
        Unit& victim = unitAt(battle, 1);
        const Impact impact = plateOf(from, victim, used);
        Action action;
        strike(battle, from, used, victim, impact, hullHit(battle, from, used, victim, impact), action);
        record.hits++;
        for (const Event& event : action.events) {
            record.exploded += std::holds_alternative<event::Exploded>(event);
            const event::Broken* broken = std::get_if<event::Broken>(&event);
            if (!broken) continue;
            (broken->fault == Fault::Drive ? record.immobilised : broken->fault == Fault::Sights ? record.blinded : record.gunBroken)++;
        }
        record.untouched += action.events.size() == 1 && std::holds_alternative<event::Said>(action.events[0]);
    }
    return record;
}

} // namespace

TEST("a rocket into the side of a T-90 often sets off its ammunition, into the rear it often kills the engine") {
    const Record side = hit(KindId::RuSquad, WeaponId::Rpg, KindId::T90, FROM_SIDE), rear = hit(KindId::RuSquad, WeaponId::Rpg, KindId::T90, FROM_REAR), front = hit(KindId::RuSquad, WeaponId::Rpg, KindId::T90, FROM_FRONT);
    CHECK(side.share(side.exploded) > .3 && side.share(side.exploded) < .5);
    CHECK(rear.share(rear.exploded) > .2 && rear.share(rear.exploded) < side.share(side.exploded) && rear.share(rear.immobilised) > .3);
    CHECK(front.exploded == 0 && front.blinded > 0);
}

TEST("a T-64 blows up less often than a T-90, and a Bradley less often than either") {
    const auto explosions = [](KindId target) { return hit(KindId::Stugna, WeaponId::Stugna, target, FROM_SIDE).exploded; };
    CHECK(explosions(KindId::T90) > explosions(KindId::T64) && explosions(KindId::T64) > explosions(KindId::Bradley));
}

TEST("a big warhead usually destroys a light vehicle at once, a dart goes straight through") {
    const auto lost = [](KindId shooter, WeaponId id) {
        const Record record = hit(shooter, id, KindId::Btr, FROM_SIDE);
        return record.share(record.exploded);
    };
    CHECK(lost(KindId::RuSquad, WeaponId::Rpg) > .45 && lost(KindId::T64, WeaponId::Ap) < .15);
}

TEST("25 mm rounds do not get through the front of a T-90 but smash its sights") {
    const Record record = hit(KindId::Bradley, WeaponId::Ap, KindId::T90, FROM_FRONT, 1000);
    CHECK(record.exploded == 0 && record.immobilised == 0 && record.share(record.blinded) > .08 && record.share(record.blinded) < .16);
    const Record rifles = hit(KindId::UaSquad, WeaponId::Rifle, KindId::T90, FROM_FRONT);
    CHECK(rifles.untouched == rifles.hits);
}

TEST("armour-piercing rounds beat high-explosive ones against armour, for every gun that has both") {
    const auto [x, z] = openField();
    for (const auto& [shooter, he] : {std::pair{KindId::Btr, WeaponId::He}, std::pair{KindId::Bradley, WeaponId::He}, std::pair{KindId::Gepard, WeaponId::Flak}}) {
        for (const KindId target : {KindId::Btr, KindId::Bmd4, KindId::Mtlb}) {
            const Battle battle = scene({{0, shooter, x, z}, {1, target, x + 100, z}});
            const Unit &from = battle.units.front(), &to = battle.units.back();
            const auto harm = [&](WeaponId id) {
                const Weapon& used = weapon(shooter, id);
                return hullHit(battle, from, used, to, plateOf(from, to, used)) * used.shots;
            };
            CHECK(harm(WeaponId::Ap) > harm(he) * 1.5);
        }
    }
}

TEST("reactive armour goes off once, and the next hit in the same place finds less") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::T90, x + 100, z, FROM_SIDE}});
    const Unit& from = unitAt(battle, 0);
    Unit& target = unitAt(battle, 1);
    const Weapon& heat = weapon(KindId::T64, WeaponId::Heat);
    const double before = plateOf(from, target, heat).armour;
    CHECK(before == kindOf(KindId::T90).armour.side);
    target.bare[static_cast<std::size_t>(Plate::Side)] = true;
    CHECK(plateOf(from, target, heat).armour < before);
    target.face = FROM_FRONT;
    CHECK(plateOf(from, target, heat).armour == kindOf(KindId::T90).armour.front);
}

TEST("hardly anybody survives an explosion, and the squad inside goes with the vehicle") {
    const auto [x, z] = openField();
    int out = 0, blasts = 0;
    for (int i = 0; blasts < 60; i++) {
        Battle battle = scene({{0, KindId::Stugna, x, z}, {1, KindId::Bmd4, x + 100, z}, {1, KindId::RuSquad, x + 130, z}});
        battle.rng = static_cast<std::uint32_t>(i + 1);
        const Unit& from = unitAt(battle, 0);
        Unit& victim = unitAt(battle, 1);
        victim.crew = {"A", "B", "C"};
        transfer(battle.units, unitAt(battle, 2), victim.riders);
        const Weapon& used = weapon(KindId::Stugna, WeaponId::Stugna);
        Action action;
        strike(battle, from, used, victim, plateOf(from, victim, used), 60, action);
        if (std::ranges::none_of(action.events, [](const Event& event) { return std::holds_alternative<event::Exploded>(event); })) continue;
        blasts++;
        CHECK(!isOnField(battle, victim) && battle.wrecks.size() == 1);
        for (const Escaped& crew : battle.escaped) out += static_cast<int>(crew.crew.size());
        CHECK(battle.units.size() <= 2 && (battle.units.size() == 1 || alive(battle.units.back()) < 6));
    }
    CHECK(out < 60 * 3 / 5); // of 180 people
}

TEST("an immobilised vehicle stays and fights, a blinded one aims badly, and one without its gun has its machine gun left") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::T64, x, z}, {1, KindId::Btr, x + 150, z}});
    Unit& tank = unitAt(battle, 0);
    const Weapon &gun = weapon(KindId::T64, WeaponId::Heat), &coax = weapon(KindId::T64, WeaponId::Coax);
    const double sight = sightOf(tank), aim = hitChance(battle, tank, gun, unitAt(battle, 1));
    tank.faults[Fault::Drive] = true;
    CHECK(!applyOrder(battle, order::Move{tank.id, {x + 50, z}}) && whyNoDriving(tank) == Refusal::Immobilised && whyNoWeapon(tank, gun) == Refusal::Allowed);
    tank.faults[Fault::Sights] = true;
    CHECK(sightOf(tank) < sight * .7 && hitChance(battle, tank, gun, unitAt(battle, 1)) < aim * .6);
    tank.faults[Fault::Gun] = true;
    CHECK(whyNoWeapon(tank, gun) == Refusal::GunBroken && whyNoWeapon(tank, coax) == Refusal::Allowed);
    Battle other = scene({{0, KindId::Bradley, x, z}});
    unitAt(other, 0).faults[Fault::Gun] = true;
    CHECK(whyNoWeapon(unitAt(other, 0), weapon(KindId::Bradley, WeaponId::Tow)) == Refusal::Allowed);
}

TEST("the forecast tells how likely the hit is to blow the target up") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Stugna, x, z}, {1, KindId::T90, x + 150, z, FROM_SIDE}});
    const Unit &team = unitAt(battle, 0), &tank = unitAt(battle, 1);
    const Forecast side = forecast(battle, team, weapon(KindId::Stugna, WeaponId::Stugna), tank);
    CHECK(side.kill > .25 && side.kill < *side.p);
}

TEST("what is broken costs repairs, and a vehicle that cannot move is lost with the battle while its crew walks home") {
    for (const int winner : {0, 1}) {
        Campaign campaign = newCampaign(1, ProfileId::Maneuver);
        Battle battle = *march(campaign, mapOf(missionOf(campaign).map));
        std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.side == 0 && unit.kind == KindId::T64; })->faults[Fault::Drive] = true;
        battle.over = Verdict{winner, Ending::Time};
        CHECK(settle(campaign, battle));
        const auto tank = std::ranges::find(campaign.army, KindId::T64, &Member::kind);
        CHECK((tank == campaign.army.end()) == (winner == 1));
        if (winner == 0) CHECK(tank->hp == 90 && repairCost(campaign, *tank) > 0);
        else CHECK(nextCrew(campaign)->crew.size() == 3);
    }
}
