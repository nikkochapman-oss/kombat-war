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

TEST("every trait gives something and costs something") {
    constexpr Traits GIVES_BY_NAME = traitsOf({CalmUnderFire, EagleEyes, SticksLegend, Tourniquet, Hunter, LoneWolf, MortarMan}), COSTS_BY_NAME = traitsOf({EagleEyes}); // these have tests of their own
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        const auto trait = static_cast<SoldierTrait>(i);
        const TraitKind& kind = detailsOf(trait);
        CHECK(kind.gift != Effects{} || kind.leading.isLeading || GIVES_BY_NAME[trait]);
        CHECK(kind.cost != Effects{} || kind.instinct || kind.leading.grip < 0 || COSTS_BY_NAME[trait]);
    }
}

TEST("on his own turn everybody does what he is told, whatever his traits and however frightened he is") {
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        Duel duel(60, traitsOf({static_cast<SoldierTrait>(i)}));
        duel.ours().pressure = 100;
        refresh(duel.ours());
        const int ours = duel.ours().id;
        const Point ahead = {openField().x + 5, openField().z};
        for (const Order& order : {Order(order::Move{ours, ahead}), Order(order::Pose{ours, Posture::Prone}), Order(order::Fire{ours, WeaponId::Ak, duel.theirs().id}), Order(order::Sector{ours, WeaponId::Ak, duel.theirs(), false}),
                 Order(order::Suppress{ours, WeaponId::Ak, duel.theirs()}), Order(order::HoldFire{ours, true}), Order(order::Dig{ours})}) {
            Battle battle = duel.battle;
            CHECK(applyOrder(battle, order).has_value());
        }
    }
}

TEST("what somebody is good at has its price") {
    CHECK(aimOf(QuickHands, 150) < .9 && isNear(aimOf(QuickHands, 20), 1) && aimOf(SteadyVoice, 20) < .9);
    const auto changed = [](SoldierTrait trait, auto&& numberOf) { return numberOf(Duel(150, traitsOf({trait})).ours()) / numberOf(Duel(150).ours()); };
    CHECK(changed(Mule, exposureOf) > 1.05 && changed(FieldEngineer, comfortableLoad) < .95);
    for (const auto& [trait, metres] : {std::pair{Tourniquet, 100}, std::pair{Freezes, 100}}) {
        Duel duel(metres, traitsOf({trait}));
        CHECK((traitFactor(duel.ours(), &Effects::watching) > 1) == (trait == Freezes));
    }
    for (const SoldierTrait trait : {DragHim, KnowsHisPeople}) {
        Duel duel(150, traitsOf({trait}));
        CHECK(traitFactor(duel.ours(), &Effects::grief) > 1);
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
        CHECK((serviceOf(battle, 1)->treated == 1) == battle.casualties[0].isStable);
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
    CHECK(duel.chance() < before);
}

TEST("an old hand feels less pressure, and somebody with a glass jaw goes down sooner") {
    Duel plain(150), old(150, traitsOf({OldHand}));
    press(plain.ours(), 40);
    press(old.ours(), 40);
    CHECK(old.ours().pressure < plain.ours().pressure * .7);
    int light[2] = {}, dead[2] = {};
    for (const bool isGlass : {false, true}) {
        for (std::uint32_t seed = 0; seed < 300; seed++) {
            Duel duel(150, isGlass ? traitsOf({GlassJaw}) : Traits{});
            duel.battle.rng = seed * 7919;
            Action action;
            injure(duel.battle, duel.ours(), weapon(KindId::RuRifle, WeaponId::Ak), action);
            const bool isUp = duel.battle.units.size() == 2;
            light[isGlass] += isUp;
            dead[isGlass] += !isUp && duel.battle.casualties.empty();
        }
    }
    CHECK(light[1] > 0 && light[1] < light[0] * .7 && dead[1] < dead[0]);
}

TEST("the jumpy one fires far too early even when he should hold his fire, and finds hidden people sooner") {
    for (const bool isJumpy : {true, false}) {
        Duel duel(190, isJumpy ? traitsOf({Jumpy}) : Traits{});
        const int ours = duel.ours().id;
        for (const bool holds : {false, true}) {
            Battle battle = duel.battle;
            if (holds) CHECK(applyOrder(battle, order::HoldFire{ours, true}));
            applyOrder(battle, order::End{});
            const std::optional<Outcome> outcome = applyOrder(battle, order::Move{duel.theirs().id, {openField().x + 175, openField().z}});
            CHECK(outcome && (shotsBy(outcome, ours) > 0) == isJumpy);
        }
        duel.theirs().posture = Posture::Prone;
        duel.theirs().x = openField().x + 110;
        CHECK(seen(duel.battle, 0, duel.theirs()) == isJumpy);
    }
}

TEST("a hothead is good up close and a bad guard, and the reckless one runs when nobody else does") {
    CHECK(aimOf(Hothead, 20) > 1.05 && isNear(aimOf(Hothead, 150), 1));
    int hits[2] = {};
    for (const bool isHothead : {false, true}) {
        for (std::uint32_t seed = 0; seed < 200; seed++) {
            Duel duel(100, isHothead ? traitsOf({Hothead}) : Traits{});
            duel.battle.rng = seed * 7919;
            CHECK(applyOrder(duel.battle, order::Sector{duel.ours().id, WeaponId::Ak, duel.theirs(), false}));
            applyOrder(duel.battle, order::End{});
            const std::optional<Outcome> outcome = applyOrder(duel.battle, order::Move{duel.theirs().id, {openField().x + 90, openField().z}});
            for (const Event& event : outcome->events) {
                const event::Shot* shot = std::get_if<event::Shot>(&event);
                hits[isHothead] += shot && shot->hit;
            }
        }
    }
    CHECK(hits[1] < hits[0] * .85);
    Duel plain(150), reckless(150, traitsOf({Reckless}));
    CHECK(exposureOf(reckless.ours()) > exposureOf(plain.ours()));
    for (Duel* duel : {&plain, &reckless}) {
        duel->ours().pressure = 60;
        CHECK((moveOf(duel->ours()) > 35) == (duel == &reckless));
        Unit& friendly = addUnit(duel->battle, 0, KindId::UaRifle, {openField().x, openField().z + 10});
        while (isOnField(duel->battle, friendly)) {
            Action action;
            injure(duel->battle, friendly, weapon(KindId::T90, WeaponId::Hmg), action);
        }
        CHECK((duel->ours().pressure < 60) == (duel == &reckless)); // somebody has to go and get him
    }
}

TEST("whoever freezes loses part of his next turn, and only under heavy fire") {
    for (const double pressure : {0., 60.}) {
        Duel duel(150, traitsOf({Freezes}));
        duel.ours().pressure = pressure;
        refresh(duel.ours());
        CHECK(isNear(duel.ours().points, pressure > 0 ? 7 : 10));
    }
}

TEST("tunnel vision misses what crosses from the side, and eagle eyes what is right in front") {
    for (const bool isNarrow : {true, false}) {
        Duel duel(60, isNarrow ? traitsOf({TunnelVision}) : Traits{});
        duel.ours().face = EAST - .8;
        const auto watchers = whoCovers(duel.battle, 1, duel.theirs());
        CHECK(watchers.empty() == isNarrow);
    }
    for (const bool isEagle : {true, false}) {
        Duel duel(18, isEagle ? traitsOf({EagleEyes}) : Traits{});
        duel.ours().skill = ELITE;
        const int ours = duel.ours().id;
        duel.theirTurn();
        const std::optional<Outcome> outcome = applyOrder(duel.battle, order::Move{duel.theirs().id, {openField().x + 10, openField().z}});
        CHECK(outcome && (shotsBy(outcome, ours) > 0) != isEagle);
    }
}

TEST("an old hand learned the war under an empty sky") {
    Battle battle = scene({{0, KindId::UaPilot, 60, 60}, {1, KindId::RuRifle, 200, 60}});
    applyOrder(battle, order::Launch{unitAt(battle, 0).id});
    const Unit& drone = unitAt(battle, 2);
    const Weapon& dive = kindOf(drone).weapons[0];
    addUnit(battle, 1, KindId::RuGunner, {205, 60}).posture = Posture::Prone;
    unitAt(battle, 1).posture = Posture::Prone;
    const double before = hitChance(battle, drone, dive, unitAt(battle, 1));
    unitAt(battle, 1).traits[OldHand] = true;
    CHECK(hitChance(battle, drone, dive, unitAt(battle, 1)) > before * 1.1);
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
    for (const bool isGuided : {true, false}) {
        Battle battle = newBattle(mapOf(MapId::Treelines), Faction::UA, 1);
        battle.units.clear();
        const int pilot = addUnit(battle, 0, KindId::UaPilot, {60, 1300}).id;
        addUnit(battle, 0, KindId::UaLeader, {64, 1300}).traits[EagleEyes] = isGuided;
        Unit& drone = addUnit(battle, 0, KindId::Fpv, trench);
        drone.pilot = pilot;
        const Unit& hidden = addUnit(battle, 1, KindId::RuRifle, trench);
        drone.x += shownWithin(Field(map, {}), drone, hidden, trench) * 1.25; // without anybody beside the pilot
        CHECK(spotsFrom(battle, drone, drone, hidden) == isGuided);
    }
}

TEST("the service record tells what really happened to each of ours, and nobody else's") {
    int kills = 0;
    double metres = 0;
    for (std::uint32_t seed = 1; seed <= 6; seed++) {
        Battle battle = newTestBattle(mapOf(MapId::Village), TestMission::Hold, seed);
        CHECK(battle.service.size() == testGroup(TestMission::Hold).size() && !serviceOf(battle, 99));
        playOut(battle);
        for (const ServiceRecord& record : battle.service) {
            CHECK((record.wounds > 0) == (fateOf(battle, record.uid) != Fate::Unhurt));
            CHECK(record.killsNear + record.killsFar <= record.kills && (record.kills == 0 || record.shots > 0) && record.roundsPinned <= record.roundsUnderFire);
            const auto unit = std::ranges::find(battle.units, record.uid, &Unit::uid);
            if (unit != battle.units.end()) CHECK(unit->kills == record.kills + record.droneKills);
            kills += record.kills;
            metres += record.metres;
        }
    }
    CHECK(kills > 0 && metres > 300);
}
