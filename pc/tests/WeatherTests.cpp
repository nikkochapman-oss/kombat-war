#include "Kombat/District/Climate.h"
#include "Kombat/Fires.h"
#include "Kombat/Weather.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using district::Weather;

namespace {

/** One of each side on foot in the open, so many metres apart, in this weather. */
Battle facingEachOther(double metres, Weather weather) {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z, 1.5708}, {1, KindId::RuRifle, x + metres, z, -1.5708}});
    battle.conditions.weather = weather;
    return battle;
}

/** What it costs a unit of this kind to cross 60 m of open field. */
double acrossTheField(KindId kind, Conditions conditions) {
    const auto [x, z] = openField();
    Battle battle = scene({{0, kind, x, z}});
    battle.conditions = conditions;
    return flood(battle, unitAt(battle, 0), 400).cost[cellAt({x + 60, z})];
}

/** How many of 400 drones are still in the air after one round. */
int stillFlying(KindId kind, Weather weather, int skill = REGULAR) {
    int left = 0;
    for (std::uint32_t seed = 0; seed < 400; seed++) {
        Battle battle = scene({{0, kind, 500, 700}, {0, KindId::UaRifle, 100, 1300}, {1, KindId::RuRifle, 900, 60}});
        battle.conditions.weather = weather;
        battle.rng = seed;
        unitAt(battle, 0).skill = skill;
        Outcome outcome;
        loseDrones(battle, outcome);
        left += battle.units.size() == 3;
    }
    return left;
}

} // namespace

TEST("fog takes away the view of both sides alike") {
    for (const double metres : {150.0, 200.0}) {
        Battle clear = facingEachOther(metres, Weather::Clear), fog = facingEachOther(metres, Weather::Fog);
        const bool isNearEnough = metres < detailsOf(Weather::Fog).view;
        CHECK(seen(clear, 0, unitAt(clear, 1)) && seen(clear, 1, unitAt(clear, 0)));
        CHECK(seen(fog, 0, unitAt(fog, 1)) == isNearEnough && seen(fog, 1, unitAt(fog, 0)) == isNearEnough);
    }
}

TEST("thermal sights look further through fog than the eye, whoever has them") {
    const auto [x, z] = openField();
    for (const auto& [side, vehicle] : {std::pair{0, KindId::T64}, std::pair{1, KindId::Btr}}) {
        Battle battle = scene({{side, vehicle, x, z}, {side, KindId::UaRifle, x, z + 10}});
        battle.conditions.weather = Weather::Fog;
        CHECK(viewOf(battle, unitAt(battle, 0)) > viewOf(battle, unitAt(battle, 1)) * 1.4 && viewOf(battle, unitAt(battle, 0)) < sightOf(unitAt(battle, 0)));
    }
}

TEST("nobody can direct fire onto a place that the fog hides") {
    const Point at = {openField().x + 200, openField().z};
    Battle battle = facingEachOther(200, Weather::Clear);
    CHECK(observerFor(battle, unitAt(battle, 0), BatteryId::Mortar60, at));
    battle.conditions.weather = Weather::Fog;
    CHECK(!observerFor(battle, unitAt(battle, 0), BatteryId::Mortar60, at));
}

TEST("fog hides a target from whoever holds a laser on it, and from the drone that corrects the guns") {
    const Point at = {openField().x + 200, openField().z};
    Battle battle = scene({{1, KindId::RuRifle, openField().x, openField().z, 1.5708}, {1, KindId::Msta, 500, 60}, {0, KindId::UaRifle, at.x, at.z}, {1, KindId::Zala, at.x - 150, at.z + 100}});
    const Unit &gun = unitAt(battle, 1), &target = unitAt(battle, 2);
    const Weapon &guided = weapon(KindId::Msta, WeaponId::Krasnopol), &shell = weapon(KindId::Msta, WeaponId::He152);
    CHECK(trustIn(battle, gun, guided, target) == 1 && forecast(battle, gun, shell, target).corrector);
    battle.conditions.weather = Weather::Fog;
    CHECK(trustIn(battle, gun, guided, target) < .1 && !forecast(battle, gun, shell, target).corrector);
}

TEST("vehicles see less on a hot day and in the rain, and people on foot do not") {
    Battle battle = scene({{0, KindId::T64, 500, 700}, {0, KindId::UaRifle, 520, 700}});
    const Unit &tank = unitAt(battle, 0), &man = unitAt(battle, 1);
    const double fromTank = viewOf(battle, tank), onFoot = viewOf(battle, man);
    battle.conditions.weather = Weather::Heat;
    CHECK(viewOf(battle, tank) < fromTank * .8 && viewOf(battle, man) == onFoot);
}

TEST("in fog a drone's camera shows almost nothing, and in rain less than on a clear day") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Quad, x, z}, {1, KindId::RuRifle, x, z}});
    const auto shown = [&](Weather weather) {
        battle.conditions.weather = weather;
        return shownWithin(battle, unitAt(battle, 0), unitAt(battle, 1), unitAt(battle, 1));
    };
    CHECK(shown(Weather::Fog) < shown(Weather::Clear) * .4 && shown(Weather::RainAndWind) < shown(Weather::Clear) * .75);
}

TEST("tracks in the snow lead a drone to whoever has walked, even into a trench, and lying down does not hide his warmth") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Quad, x + 100, z}, {1, KindId::RuRifle, x + 60, z}, {0, KindId::UaRifle, x, z + 30}});
    battle.conditions.weather = Weather::Snow;
    battle.works = {{{x, z}, WorkKind::Trench, 0, 0}};
    Unit &drone = unitAt(battle, 0), &man = unitAt(battle, 1);
    const Unit waiting = man;
    battle.side = 1;
    battle.at = 2;
    CHECK(applyOrder(battle, order::Move{man.id, {x, z}, {}}));
    man.moved = false; // rounds later
    CHECK(man.hasLeftTracks && shownWithin(battle, drone, man, Point{x, z}) > 2 * shownWithin(battle, drone, waiting, Point{x, z}));
    const double upright = shownWithin(battle, drone, waiting, waiting);
    Unit lying = waiting;
    lying.posture = Posture::Prone;
    CHECK(shownWithin(battle, drone, lying, lying) == upright);
    battle.conditions.weather = Weather::Clear;
    CHECK(shownWithin(battle, drone, lying, lying) < shownWithin(battle, drone, waiting, waiting));
}

TEST("nobody leaves tracks where there is no snow") {
    Battle battle = facingEachOther(100, Weather::Clear);
    CHECK(applyOrder(battle, order::Move{unitAt(battle, 0).id, {openField().x, openField().z + 20}, {}}) && !unitAt(battle, 0).hasLeftTracks);
}

TEST("rain drowns a leader's voice, and the noise of whoever is in a trench, but hides nobody in the open") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaLeader, x, z}, {0, KindId::UaRifle, x + 25, z}, {1, KindId::RuRifle, x + 110, z}});
    Unit &man = unitAt(battle, 1), &enemy = unitAt(battle, 2);
    man.gear[Item::Radio] = false;
    battle.works = {{enemy, WorkKind::Trench, 0, 0}};
    guide(battle);
    CHECK(man.guidance.isNear && seen(battle, 0, enemy));
    battle.conditions.weather = Weather::RainAndWind;
    guide(battle);
    CHECK(!man.guidance.leader && !seen(battle, 0, enemy));
    battle.works.clear();
    enemy.posture = Posture::Crouch;
    CHECK(seen(battle, 0, enemy));
}

TEST("mud slows people a little, tracks more and wheels most of all, and does nothing to a road") {
    const Conditions dry{}, muddy{Weather::Fog, true}, raining{Weather::RainAndWind, false};
    CHECK(acrossTheField(KindId::UaRifle, muddy) > acrossTheField(KindId::UaRifle, dry) * 1.03 && acrossTheField(KindId::UaRifle, muddy) < acrossTheField(KindId::UaRifle, dry) * 1.1);
    CHECK(acrossTheField(KindId::T64, muddy) > acrossTheField(KindId::T64, dry) * 1.15);
    CHECK(acrossTheField(KindId::Btr, muddy) > acrossTheField(KindId::Btr, dry) * 2.7);
    CHECK(acrossTheField(KindId::Btr, raining) == acrossTheField(KindId::Btr, muddy));
    Battle battle = scene({});
    battle.conditions = muddy;
    const Grid<float>&before = tollsFor(*battle.map, kindOf(KindId::Btr)), after = tollsIn(battle, kindOf(KindId::Btr));
    for (int cell = 0; cell < Grid<float>::CELLS; cell++) {
        if (battle.map->kinds[cell] == Ground::Road) CHECK(after[cell] == before[cell]);
    }
}

TEST("frost makes the mud hard, and the snow on it is less of a hindrance for vehicles") {
    const Conditions muddy{Weather::Fog, true}, snow{Weather::Snow, true};
    CHECK(acrossTheField(KindId::Btr, snow) < acrossTheField(KindId::Btr, muddy) * .6 && acrossTheField(KindId::UaRifle, snow) > acrossTheField(KindId::UaRifle, {}) * 1.03);
}

TEST("a stopped walk through mud costs what the mud costs") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, x + 65, z}});
    battle.conditions.isMuddy = true;
    battle.conditions.weather = Weather::Fog;
    Unit& man = unitAt(battle, 0);
    unitAt(battle, 1).posture = Posture::Prone;
    battle.works = {{unitAt(battle, 1), WorkKind::Dugout, -1.5708, 0}}; // found only from 40 m
    const double before = man.left;
    const std::optional<Outcome> outcome = applyOrder(battle, order::Move{man.id, {x + 50, z}, {}});
    const double walked = man.x - x;
    CHECK(outcome && walked > 5 && walked < 45);
    CHECK(before - man.left > walked * 1.04);
}

TEST("wind and rain make a shot worse the further it goes, for both sides, and guided missiles do not care") {
    const auto aim = [](Weather weather, double metres, std::size_t shooter) {
        Battle battle = facingEachOther(metres, weather);
        const Unit& unit = unitAt(battle, shooter);
        return hitChance(battle, unit, *weaponsOf(unit)[0], unitAt(battle, 1 - shooter));
    };
    for (const std::size_t shooter : {0u, 1u}) {
        const double near = aim(Weather::RainAndWind, 15, shooter) / aim(Weather::Clear, 15, shooter), far = aim(Weather::RainAndWind, 200, shooter) / aim(Weather::Clear, 200, shooter);
        CHECK(near > .98 && far < .985);
    }
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::Stugna, x, z}, {1, KindId::T90, x + 200, z}});
    const Weapon& missile = weaponsOf(unitAt(battle, 0))[0][0];
    const double before = hitChance(battle, unitAt(battle, 0), missile, unitAt(battle, 1));
    battle.conditions.weather = Weather::RainAndWind;
    CHECK(missile.flat && hitChance(battle, unitAt(battle, 0), missile, unitAt(battle, 1)) == before);
}

TEST("fewer attack drones arrive in fog, rain and snow, and none is ever forbidden to try") {
    Battle battle = scene({{0, KindId::Ghoul, 500, 700}, {1, KindId::RuRifle, 520, 700}});
    const auto arrive = [&](Weather weather) {
        battle.conditions.weather = weather;
        return arrivalOf(battle, unitAt(battle, 0), unitAt(battle, 1));
    };
    for (const Weather weather : {Weather::Fog, Weather::RainAndWind, Weather::Snow}) CHECK(arrive(weather) < arrive(Weather::Clear) * .85 && arrive(weather) > .2);
    battle = scene({{0, KindId::UaPilot, 500, 700}, {1, KindId::RuRifle, 520, 400}});
    battle.conditions.weather = Weather::RainAndWind;
    CHECK(whyNoLaunch(battle, unitAt(battle, 0)) == Refusal::Allowed);
}

TEST("bad weather brings down drones in the air, small ones and those of poor pilots first") {
    CHECK(stillFlying(KindId::Quad, Weather::Clear) == 400 && stillFlying(KindId::Quad, Weather::Heat) == 400);
    const int small = stillFlying(KindId::Quad, Weather::RainAndWind);
    CHECK(small > 300 && small < 370 && stillFlying(KindId::Leleka, Weather::RainAndWind) > small && stillFlying(KindId::Quad, Weather::RainAndWind, CONSCRIPT) < small);
}

TEST("the weather takes its toll at the end of every round") {
    int lost = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        Battle battle = scene({{0, KindId::Quad, 500, 700}, {0, KindId::UaRifle, 100, 1300}, {1, KindId::RuRifle, 900, 60}});
        battle.conditions.weather = Weather::RainAndWind;
        battle.rng = seed;
        while (battle.turn == 1) applyOrder(battle, order::End{});
        lost += battle.units.size() == 2;
    }
    CHECK(lost > 0 && lost < 20);
}

TEST("the campaign and the battle agree on when it is safe to fly") {
    for (std::size_t i = 0; i < COUNT_OF<Weather>; i++) {
        const auto weather = static_cast<Weather>(i);
        CHECK(district::isFlyingWeather(weather) == (detailsOf(weather).lost == 0));
    }
}

TEST("a plan brings its weather into the battle, and a clear day rolls no dice for it") {
    const auto fought = [](Weather weather) {
        Plan plan;
        plan.goal.limit = 20;
        plan.conditions.weather = weather;
        plan.forces[0] = {planned({500, 1200}, KindId::UaPilot)};
        plan.forces[1] = {planned({500, 1200}, KindId::RuRifle)};
        Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 3, plan);
        CHECK(battle.conditions.weather == weather);
        addUnit(battle, 0, KindId::Quad, {500, 1100});
        const std::uint32_t before = battle.rng;
        Outcome outcome;
        loseDrones(battle, outcome);
        return battle.rng != before;
    };
    CHECK(!fought(Weather::Clear) && fought(Weather::RainAndWind));
}
