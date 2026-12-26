#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** A squad, an empty carrier 60 m away, and an enemy at the other end of the map. */
Battle ride() {
    const Point at = openField();
    Battle battle = scene({{0, KindId::UaSquad, at.x, at.z}, {0, KindId::Mtlb, at.x + 60, at.z}, {1, KindId::T90, 500, 60}});
    for (Unit& unit : battle.units) unit.acted = unit.side == 0 ? battle.turn : 0;
    return battle;
}

} // namespace

TEST("in a trench the whole squad spreads out along it") {
    const Map& map = *mapOf(MapId::River);
    for (const std::vector<Point>& line : map.trenches) {
        const std::vector<Point> men = formation(map, Shape::Cover, {(line[0].x + line[1].x) / 2, (line[0].z + line[1].z) / 2}, 0, 6);
        CHECK(men.size() == 6);
        for (const Point man : men) CHECK(map.kindAt(man) == Ground::Trench);
    }
}

TEST("every shape gives each man his own place close by, wherever it is used") {
    const Map& map = *mapOf(MapId::River);
    for (const Shape shape : {Shape::Cover, Shape::Line, Shape::Spread, Shape::Stack}) {
        for (int i = 0; i < 300; i++) {
            const Point at(20 + i * 137 % 960, 20 + i * 211 % 1360);
            if (TOLL[Drive::Foot][map.kindAt(at)] == 0) continue;
            const std::vector<Point> men = formation(map, shape, at, i, 6);
            CHECK(men.size() == 6);
            for (const Point man : men) CHECK(TOLL[Drive::Foot][map.kindAt(man)] > 0 && gap(man, at) <= SQUAD_REACH);
        }
    }
}

TEST("a squad wholly behind a building is neither seen nor shot at") {
    const Map& map = *mapOf(MapId::River);
    const Box& house = map.houses[0];
    Battle battle = scene({{0, KindId::T64, house.x, house.z - 120}, {1, KindId::RuSquad, house.x, house.z + 200}});
    Unit& squad = unitAt(battle, 1);
    placeSquad(map, squad, {house.x, house.z + house.halfLength + 4}, 0, Shape::Stack);
    CHECK(exposedMen(battle, unitAt(battle, 0), squad).empty() && !seen(battle, 0, squad));
}

TEST("only soldiers on their feet with a clear line fire") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::UaSquad, at.x, at.z}, {1, KindId::RuSquad, at.x + 150, at.z}});
    Unit& squad = unitAt(battle, 0);
    CHECK(shootersAt(battle, squad, unitAt(battle, 1)).size() == 6);
    CHECK(forecast(battle, squad, weapon(KindId::UaSquad, WeaponId::Rifle), unitAt(battle, 1)).inView == 6);
    squad.men[0].hp = 0;
    CHECK(shootersAt(battle, squad, unitAt(battle, 1)).size() == 5);
}

TEST("changing shape costs movement and is refused when it makes no sense") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::UaSquad, at.x, at.z}, {0, KindId::T64, at.x + 50, at.z}, {1, KindId::RuSquad, 500, 60}});
    Unit& squad = unitAt(battle, 0);
    CHECK(applyOrder(battle, order::Form{squad.id, Shape::Spread, 0.0}));
    CHECK(squad.left == kindOf(squad).move - FORM_COST && squad.shape == Shape::Spread);
    const std::string before = textOf(battle);
    CHECK(!applyOrder(battle, order::Form{unitAt(battle, 1).id, Shape::Line, 0.0}));
    CHECK(!applyOrder(battle, order::Form{unitAt(battle, 2).id, Shape::Line, 0.0}));
    CHECK(!applyOrder(battle, order::Form{squad.id, Shape::Line, HUGE_VAL}));
    CHECK(textOf(battle) == before);
}

TEST("a squad walks to a carrier, rides unseen, and has no movement left when it gets out in the same round") {
    Battle battle = ride();
    Unit &squad = unitAt(battle, 0), &carrier = unitAt(battle, 1);
    CHECK(applyOrder(battle, order::Board{squad.id, carrier.id}));
    CHECK(!findUnit(battle, squad.id) && &carrier.riders.front() == &squad);
    CHECK(applyOrder(battle, order::Unload{carrier.id, {carrier.x, carrier.z + 15}}));
    CHECK(findUnit(battle, squad.id) == &squad && carrier.riders.empty() && squad.left == 0 && squad.main);
}

TEST("a squad that has not acted yet joins the carrier's turn at half movement") {
    Battle battle = ride();
    Unit &squad = unitAt(battle, 0), &carrier = unitAt(battle, 1);
    applyOrder(battle, order::Board{squad.id, carrier.id});
    battle.turn++; // it rode through a whole round
    applyOrder(battle, order::Unload{carrier.id, {carrier.x, carrier.z + 15}});
    CHECK(isActive(battle, squad) && squad.left == kindOf(squad).move / 2);
    CHECK(std::ranges::count(battle.order, squad.id, &Entry::id) == 1);
}

TEST("when a carrier is destroyed, about half the men inside get out") {
    int out = 0;
    for (std::uint32_t seed = 0; seed < 200; seed++) {
        Battle battle = ride();
        battle.rng = seed;
        Unit &squad = unitAt(battle, 0), &carrier = unitAt(battle, 1);
        applyOrder(battle, order::Board{squad.id, carrier.id});
        Action action;
        wound(battle, carrier, 999, action);
        out += alive(squad);
        CHECK(isOnField(battle, squad) == (alive(squad) > 0));
    }
    CHECK(out > 1200 * .42 && out < 1200 * .58);
}
