#include <utility>

#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

Battle setUp(MapId map, std::uint32_t seed = 1) {
    Battle battle = newBattle(mapOf(map), Faction::UA, seed);
    CHECK(applyOrder(battle, order::Setup{}));
    return battle;
}

const Unit& own(const Battle& battle, KindId kind) {
    return *std::ranges::find_if(battle.units, [&](const Unit& unit) { return unit.side == 0 && unit.kind == kind; });
}

bool placeNear(Battle& battle, KindId kind, Point at) {
    const std::optional<Point> spot = nearestPlace(battle, own(battle, kind), at);
    return spot && applyOrder(battle, order::Place{own(battle, kind).id, *spot});
}

} // namespace

TEST("nothing but placing is allowed during set-up, and it opens only at the very start") {
    Battle battle = setUp(MapId::River);
    const Unit& tank = own(battle, KindId::T64);
    const std::string before = textOf(battle);
    CHECK(active(std::as_const(battle)).empty());
    CHECK(!applyOrder(battle, order::Move{tank.id, {tank.x, tank.z - 50}, {}}));
    CHECK(!applyOrder(battle, order::End{}) && !applyOrder(battle, order::Setup{}) && !applyOrder(battle, order::Retreat{}));
    CHECK(!Commander().step(battle));
    CHECK(textOf(battle) == before);
}

TEST("units stay inside the area, off each other, and only two may flank") {
    Battle battle = setUp(MapId::Village);
    const Unit &tank = own(battle, KindId::T64), &carrier = own(battle, KindId::Mtlb);
    const Point flank = *flankOf(*battle.map, 0);
    CHECK(whyNoPlace(battle, tank, {500, MH - HOME_DEPTH - 5}) == Refusal::OutsideStartingArea);
    CHECK(whyNoPlace(battle, tank, {carrier.x + 1, carrier.z}) == Refusal::TooCloseToUnit);
    CHECK(whyNoPlace(battle, own(battle, KindId::Bohdana), flank) == Refusal::CannotFlank);
    CHECK(placeNear(battle, KindId::T64, flank) && placeNear(battle, KindId::Mtlb, flank) && flankers(battle, 0) == FLANK_ROOM);
    CHECK(whyNoPlace(battle, own(battle, KindId::UaSquad), flank) == Refusal::FlankFull);
    CHECK(placeNear(battle, KindId::Mtlb, flank)); // one that is there already may move about
}

TEST("a battle with a set-up phase plays on, and its orders give the same battle again") {
    for (const MapId map : {MapId::River, MapId::Treelines}) {
        Battle battle = setUp(map, 5);
        CHECK(placeNear(battle, KindId::T64, {300, 1300}));
        CHECK(applyOrder(battle, order::Begin{}) && !applyOrder(battle, order::Begin{}));
        CHECK(battle.order.size() == battle.units.size());
        playOut(battle);
        Battle again = newBattle(mapOf(map), Faction::UA, 5);
        CHECK(replay(again, battle.orders) && textOf(again) == textOf(battle));
    }
}
