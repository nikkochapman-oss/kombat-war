#include <limits>

#include "Scene.h"
#include "Testing.h"

using namespace kombat;

TEST("reach grows evenly in all directions for a drone and never passes the limit") {
    Battle battle = scene({{0, KindId::Fpv, 502.5, 702.5}});
    const Reach reach = flood(battle, unitAt(battle, 0), 200);
    CHECK(reach.cost[cellAt({652.5, 702.5})] == 150);
    CHECK(isNear(reach.cost[cellAt({412.5, 822.5})], 150, .01));
    CHECK(reach.cost[cellAt({707.5, 702.5})] > 200);
}

TEST("a move costs metres, and what is left can be spent later") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::RuSquad, 500, 60}});
    const Unit& unit = unitAt(battle, 0);
    const double before = unit.left;
    CHECK(applyOrder(battle, order::Move{unit.id, {at.x + 60, at.z}, {}}));
    CHECK(unit.x == at.x + 60 && unit.moved && before - unit.left > 50);
    CHECK(isNear(unit.face, math::HALF_TURN / 2, .3));
    const double left = unit.left;
    CHECK(applyOrder(battle, order::Move{unit.id, {at.x + 90, at.z}, {}}) && unit.left < left);
}

TEST("units do not stop on top of each other") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {0, KindId::Mtlb, at.x + 60, at.z}});
    const Unit &unit = unitAt(battle, 0), &other = unitAt(battle, 1);
    CHECK(applyOrder(battle, order::Move{unit.id, other, {}}));
    CHECK(gap(unit, other) >= kindOf(unit).size + kindOf(other).size);
}

TEST("a path does not turn aside for an enemy whom nobody sees") {
    const Point at = openField(), behind = cellCentre(cellAt({at.x + 60, at.z}));
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z}, {1, KindId::RuRifle, behind.x, behind.z}});
    const Unit &unit = unitAt(battle, 0), &enemy = unitAt(battle, 1);
    const auto endsAtHim = [&] {
        const std::optional<Route> path = route(battle, unit, flood(battle, unit, 100), enemy);
        return path && gap(path->points.back(), enemy) == 0;
    };
    CHECK(seen(battle, 0, enemy) && !endsAtHim());
    battle.smokes.push_back({{at.x + 30, at.z}, 16, SMOKE_ROUNDS});
    CHECK(!seen(battle, 0, enemy) && endsAtHim());
}

TEST("a step of two or three metres is possible, wherever in its cell somebody stands, and costs what it is long") {
    const Point centre = cellCentre(cellAt({openField().x + 40, openField().z}));
    for (const double start : {-1.5, 0.0, 2.0}) {
        for (const double metres : {-3.0, -2.0, 2.0, 3.0}) {
            Battle battle = scene({{0, KindId::UaRifle, centre.x + start, centre.z}, {1, KindId::RuRifle, 900, 60}});
            Unit& unit = unitAt(battle, 0);
            const double left = unit.left;
            const Point to = {centre.x + start + metres, centre.z};
            CHECK(applyOrder(battle, order::Move{unit.id, to, {}}) && gap(unit, to) == 0);
            CHECK(isNear(left - unit.left, 2.6, 1.4));
        }
    }
}

TEST("nobody steps onto somebody else, further than he has time for, or in the phone game within a cell") {
    const Point at = cellCentre(cellAt(openField())), to = {at.x + 2, at.z};
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z}, {0, KindId::UaRifle, at.x + 3, at.z}, {1, KindId::RuRifle, 900, 60}});
    const Unit& unit = unitAt(battle, 0);
    const auto stepsThere = [&](double limit) {
        const std::optional<Route> path = route(battle, unit, flood(battle, unit, limit), to);
        return path && gap(path->points.back(), to) == 0;
    };
    CHECK(!stepsThere(50));
    unitAt(battle, 1).x += 40;
    CHECK(stepsThere(50) && !stepsThere(1));
    battle.rules = RuleSet::Phone;
    CHECK(!stepsThere(50));
}

TEST("an enemy tank holds a bridge") {
    const Point bridge = {190, 528.651}, farBank = {bridge.x, bridge.z - 45};
    Battle battle = scene({{0, KindId::T64, bridge.x, bridge.z + 45}, {1, KindId::T90, bridge.x, bridge.z}});
    const Unit& unit = unitAt(battle, 0);
    CHECK(battle.map->kindAt(bridge) == Ground::Bridge);
    CHECK(flood(battle, unit, 300).cost[cellAt(farBank)] > 300);
    applyOrder(battle, order::Move{unit.id, farBank, {}});
    CHECK(unit.z > bridge.z);
    battle.units.pop_back();
    CHECK(flood(battle, unit, 300).cost[cellAt(farBank)] < 300);
}

TEST("a move that uncovers an enemy stops there and says so") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::UaSquad, at.x, at.z - 5}, {1, KindId::RuSquad, at.x + 200, at.z - 5}});
    battle.smokes.push_back({{at.x + 100, at.z - 5}, 16, SMOKE_ROUNDS});
    CHECK(!seen(battle, 0, unitAt(battle, 1)));
    const std::optional<Outcome> outcome = applyOrder(battle, order::Move{unitAt(battle, 0).id, {at.x, at.z + 100}, {}});
    CHECK(outcome && outcome->revealed && outcome->events.size() == 2);
    const event::Said* said = outcome ? std::get_if<event::Said>(&outcome->events.back()) : nullptr;
    CHECK(said && said->note == event::Note::Contact);
    CHECK(unitAt(battle, 0).z < at.z + 60);
}

TEST("illegal moves are refused and change nothing") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::T64, at.x, at.z}, {1, KindId::T90, at.x + 200, at.z}});
    Unit& unit = unitAt(battle, 0);
    const int enemy = unitAt(battle, 1).id;
    const auto isRefused = [&](const order::Move& move) {
        const std::string before = textOf(battle);
        return !applyOrder(battle, move) && textOf(battle) == before;
    };
    constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
    CHECK(isRefused({enemy, {at.x + 150, at.z}, {}}));
    CHECK(isRefused({999, {at.x + 50, at.z}, {}}));
    CHECK(isRefused({unit.id, {NOT_A_NUMBER, at.z}, {}}));
    CHECK(isRefused({unit.id, {-5, at.z}, {}}));
    CHECK(isRefused({unit.id, unit, {}}));
    CHECK(isRefused({unit.id, {at.x + 50, at.z}, Shape::Line}));
    unit.left = 2;
    CHECK(isRefused({unit.id, {at.x + 50, at.z}, {}}));
    unit.left = 300;
    battle.over = Verdict{0, Ending::Goal};
    CHECK(isRefused({unit.id, {at.x + 50, at.z}, {}}));
}
