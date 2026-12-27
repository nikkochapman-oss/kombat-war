#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using enum SoldierTrait;

namespace {

constexpr double EAST = 1.5708;

/** One of ours at the left end of the field, and one of theirs so many metres in front of him. They face each other. */
struct Duel {
    Battle battle;
    explicit Duel(double metres, Traits traits = {}, KindId kind = KindId::UaRifle)
        : battle(scene({{0, kind, openField().x, openField().z, EAST}, {1, KindId::RuRifle, openField().x + metres, openField().z, -EAST}})) {
        ours().traits = traits;
        ours().uid = 1;
        enlist(battle);
    }
    Unit& ours() { return unitAt(battle, 0); }
    Unit& theirs() { return unitAt(battle, 1); }
    const ServiceRecord& record() const { return *serviceOf(battle, 1); }
    double chance() { return hitChance(battle, ours(), weapon(KindId::UaRifle, WeaponId::Ak), theirs()); }
    /** The enemy's turn. */
    void theirTurn() { applyOrder(battle, order::End{}); }
};

int shotsBy(const std::optional<Outcome>& outcome, int unit) {
    return static_cast<int>(std::ranges::count_if(outcome->events, [&](const Event& event) {
        const event::Shot* shot = std::get_if<event::Shot>(&event);
        return shot && shot->unit == unit;
    }));
}

double aimOf(SoldierTrait trait, double metres) { return Duel(metres, traitsOf({trait})).chance() / Duel(metres).chance(); }

double paceWith(std::initializer_list<SoldierTrait> list, bool carries = false) {
    Duel duel(150, traitsOf(list));
    duel.ours().carrying = carries;
    return moveOf(duel.ours());
}

} // namespace

TEST("somebody who keeps calm fires back in the enemy's turn, for himself and for whoever is beside him") {
    for (const bool isCalm : {true, false}) {
        Battle battle = scene({{0, KindId::UaRifle, openField().x, openField().z}, {0, KindId::UaGunner, openField().x, openField().z + 12}, {1, KindId::RuRifle, openField().x + 120, openField().z}});
        Unit &target = unitAt(battle, 0), &friendly = unitAt(battle, 1), &enemy = unitAt(battle, 2);
        friendly.traits[CalmUnderFire] = isCalm;
        friendly.uid = 1;
        enlist(battle);
        applyOrder(battle, order::End{});
        const int id = friendly.id, foe = enemy.id;
        const std::optional<Outcome> outcome = applyOrder(battle, order::Fire{foe, WeaponId::Ak, target.id});
        CHECK((shotsBy(outcome, id) > 0) == isCalm && serviceOf(battle, 1)->answers == isCalm);
        if (!isCalm || !findUnit(battle, foe)) continue;
        CHECK(findUnit(battle, foe)->pressure > 0);
        findUnit(battle, foe)->points = 10;
        const std::optional<Outcome> again = applyOrder(battle, order::Fire{foe, WeaponId::Ak, id});
        CHECK(!again || shotsBy(again, id) == 0); // once until his next turn
    }
}

TEST("walking into an ambush is answered as well, but not by somebody who is pinned") {
    for (const double pressure : {0., 90.}) {
        Duel duel(120, traitsOf({CalmUnderFire}));
        const int ours = duel.ours().id;
        duel.theirs().skill = ELITE;
        duel.theirs().sector = sectorFor(duel.theirs(), weapon(KindId::RuRifle, WeaponId::Ak), duel.ours(), false);
        duel.ours().pressure = pressure;
        duel.ours().left = 60;
        const std::optional<Outcome> outcome = applyOrder(duel.battle, order::Move{ours, {openField().x + 15, openField().z}});
        CHECK(outcome && shotsBy(outcome, duel.theirs().id) > 0 && (shotsBy(outcome, ours) > 0) == (pressure == 0));
    }
}

TEST("range star and range washout are each other's opposite") {
    CHECK(aimOf(RangeWashout, 20) > 1.1 && aimOf(RangeWashout, 150) < .7);
    CHECK(aimOf(RangeStar, 20) < .85 && aimOf(RangeStar, 150) > 1.2);
    Duel washout(150, traitsOf({RangeWashout}));
    const Sector sector = sectorFor(washout.ours(), weapon(KindId::UaRifle, WeaponId::Ak), washout.theirs(), false);
    CHECK(sector.reach == 100);
}

TEST("the ox carries, the runner runs, and two traits add up") {
    const double plain = paceWith({}), laden = paceWith({}, true);
    CHECK(paceWith({Ox}) < plain && paceWith({Ox}, true) > laden * 1.4);
    CHECK(paceWith({Runner}) > plain && paceWith({Runner}, true) < laden);
    CHECK(paceWith({DragHim}) == plain && paceWith({DragHim}, true) > laden * 1.3);
    CHECK(paceWith({Ox, DragHim}, true) > paceWith({Ox}, true));
}

TEST("a tourniquet specialist works as fast as a medic, and drag him takes one point") {
    Duel duel(150);
    const int treat = costOf(duel.ours(), Deed::Treat), lift = costOf(duel.ours(), Deed::Lift);
    duel.ours().traits = traitsOf({Tourniquet, DragHim});
    CHECK(costOf(duel.ours(), Deed::Treat) < treat && costOf(duel.ours(), Deed::Lift) < lift);
    int saved = 0;
    for (std::uint32_t seed = 0; seed < 60; seed++) {
        Battle battle = duel.battle;
        battle.rng = seed;
        battle.casualties.push_back({duel.ours(), 99, 2, KindId::UaRifle, "", Severity::Serious, 4, false, false, false, 0});
        applyOrder(battle, order::Treat{duel.ours().id, 99});
        saved += battle.casualties[0].isStable;
        CHECK(serviceOf(battle, 1)->treated == battle.casualties[0].isStable);
    }
    CHECK(saved > 45);
}

TEST("a hunter is deadly after a turn in which he kept still, until he moves") {
    Duel duel(150, traitsOf({Hunter}));
    const double before = duel.chance();
    for (int round = 0; round < 2; round++) {
        duel.theirTurn();
        applyOrder(duel.battle, order::End{});
    }
    const double after = duel.chance();
    CHECK(isNear(after / before, 1.35, .01));
    duel.ours().moved = true;
    CHECK(isNear(duel.chance(), before));
}

TEST("an old hand feels less pressure, and somebody with a glass jaw goes down sooner") {
    Duel plain(150), old(150, traitsOf({OldHand}));
    press(plain.ours(), 40);
    press(old.ours(), 40);
    CHECK(old.ours().pressure < plain.ours().pressure * .7);
    int light[2] = {};
    for (const bool isGlass : {false, true}) {
        for (std::uint32_t seed = 0; seed < 300; seed++) {
            Duel duel(150, isGlass ? traitsOf({GlassJaw}) : Traits{});
            duel.battle.rng = seed * 7919;
            Action action;
            injure(duel.battle, duel.ours(), weapon(KindId::RuRifle, WeaponId::Ak), action);
            light[isGlass] += duel.battle.casualties.empty() && duel.battle.fallen.empty();
        }
    }
    CHECK(light[1] > 0 && light[1] < light[0] * .7);
}

TEST("the jumpy one fires far too early and will not hold his fire") {
    for (const bool isJumpy : {true, false}) {
        Duel duel(190, isJumpy ? traitsOf({Jumpy}) : Traits{});
        const int ours = duel.ours().id;
        CHECK(applyOrder(duel.battle, order::HoldFire{ours, true}).has_value() != isJumpy);
        duel.ours().holdsFire = false;
        duel.theirTurn();
        const std::optional<Outcome> outcome = applyOrder(duel.battle, order::Move{duel.theirs().id, {openField().x + 175, openField().z}});
        CHECK(outcome && (shotsBy(outcome, ours) > 0) == isJumpy);
    }
}

TEST("a hothead runs through fire and will not sit still") {
    Duel plain(150), hothead(150, traitsOf({Hothead}));
    plain.ours().pressure = hothead.ours().pressure = 70;
    CHECK(moveOf(hothead.ours()) > moveOf(plain.ours()) * 1.3 && exposureOf(hothead.ours()) > exposureOf(plain.ours()));
    const Weapon& rifle = weapon(KindId::UaRifle, WeaponId::Ak);
    CHECK(whyNoSector(hothead.ours(), rifle, false) == Refusal::WillNotWait && whyNoSector(plain.ours(), rifle, false) == Refusal::Allowed);
    CHECK(whyNoHoldingFire(hothead.ours()) == Refusal::WillNotWait);
}

TEST("whoever freezes loses half of his next turn, and only under heavy fire") {
    for (const double pressure : {0., 60.}) {
        Duel duel(150, traitsOf({Freezes}));
        duel.ours().pressure = pressure;
        refresh(duel.ours());
        CHECK(isNear(duel.ours().points, pressure > 0 ? 5 : 10));
    }
}

TEST("tunnel vision misses what crosses from the side") {
    for (const bool isNarrow : {true, false}) {
        Duel duel(60, isNarrow ? traitsOf({TunnelVision}) : Traits{});
        duel.ours().face = EAST - .8;
        const auto watchers = whoCovers(duel.battle, 1, duel.theirs());
        CHECK(watchers.empty() == isNarrow);
    }
}

TEST("a legend on the sticks flies better, and so does anybody with eagle eyes beside him") {
    const auto [x, z] = openField();
    const auto flight = [&](Traits pilot, Traits partner, double beside) {
        Battle battle = scene({{0, KindId::UaPilot, x, z}, {0, KindId::UaLeader, x, z + beside}, {1, KindId::RuRifle, x + 150, z}});
        unitAt(battle, 0).traits = pilot;
        unitAt(battle, 1).traits = partner;
        applyOrder(battle, order::Launch{unitAt(battle, 0).id});
        return battle;
    };
    const auto aim = [&](Battle battle) { return hitChance(battle, unitAt(battle, 3), kindOf(unitAt(battle, 3)).weapons[0], unitAt(battle, 2)); };
    const auto target = [&](Battle battle) {
        unitAt(battle, 3).x = x + 130;
        return hitChance(battle, unitAt(battle, 2), weapon(KindId::RuRifle, WeaponId::Ak), unitAt(battle, 3));
    };
    const double plain = aim(flight({}, {}, 8));
    CHECK(aim(flight(traitsOf({SticksLegend}), {}, 8)) > plain * 1.05 && target(flight(traitsOf({SticksLegend}), {}, 8)) < target(flight({}, {}, 8)) * .7);
    CHECK(aim(flight({}, traitsOf({EagleEyes}), 8)) > plain * 1.05 && isNear(aim(flight({}, traitsOf({EagleEyes}), 40)), plain) && isNear(aim(flight(traitsOf({EagleEyes}), {}, 8)), plain));
}

TEST("eagle eyes find somebody in a trench from further off") {
    const Map& map = *mapOf(MapId::Treelines);
    const Point trench = map.trenches[0][0];
    const Discovery usual = MAN_IN_TRENCH;
    for (const bool isGuided : {true, false}) {
        Battle battle = newBattle(mapOf(MapId::Treelines), Faction::UA, 1);
        battle.units.clear();
        const int pilot = addUnit(battle, 0, KindId::UaPilot, {60, 1300}).id;
        addUnit(battle, 0, KindId::UaLeader, {64, 1300}).traits[EagleEyes] = isGuided;
        Unit& drone = addUnit(battle, 0, KindId::Fpv, {trench.x + usual.inAir * 1.25, trench.z});
        drone.pilot = pilot;
        const Unit& hidden = addUnit(battle, 1, KindId::RuRifle, trench);
        CHECK(spotsFrom(battle, drone, drone, hidden) == isGuided);
    }
}

TEST("the service record counts what each of ours has done, and nobody else's") {
    Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, 3);
    CHECK(battle.service.size() == testGroup().size() && !serviceOf(battle, 99));
    playOut(battle);
    int shots = 0, kills = 0, wounds = 0;
    double metres = 0;
    for (const ServiceRecord& record : battle.service) {
        CHECK(record.killsNear + record.killsFar <= record.kills && record.roundsPinned <= record.roundsUnderFire);
        shots += record.shots;
        kills += record.kills;
        wounds += record.wounds;
        metres += record.metres;
    }
    CHECK(shots > 5 && kills > 0 && wounds > 0 && metres > 50 && kills <= shots * 7);
}
