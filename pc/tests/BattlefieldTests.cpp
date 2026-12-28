// The ground that each place of the district is fought over, and who stands where on it when a battle begins.
#include "DistrictScene.h"
#include "Kombat/District/Battles.h"
#include "Kombat/Leaving.h"
#include "Maps.h"
#include "Players.h"
#include "Testing.h"

using namespace kombat;
using namespace scene;

namespace {

Battle battleOf(const BattleOrder& order) { return battleFor(mapOf(placeOf(order.place).map), order); }
Area groundOf(PlaceId place) { return *battleOf(orderFor(OperationKind::Assault, place)).plan->area; }
bool overlap(const Area& a, const Area& b) { return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom; }

/** Calls `look` for every kind that can be fought at every place, against a strong enemy. */
template <class Look> void everywhere(Look look) {
    for (const PlaceId place : allPlaces()) {
        for (const std::string_view key : KEYS<OperationKind>) {
            const OperationKind kind = *fromKey<OperationKind>(key);
            if (!canBeFought(kind)) continue;
            BattleOrder order = orderFor(kind, place, {.soldiers = 22, .skill = SEASONED, .vehicles = 2, .drones = 3, .hasGuns = true, .dug = 100});
            order.phase = static_cast<Phase>(static_cast<std::size_t>(place) % COUNT_OF<Phase>);
            order.allies = isBig(kind) ? 14 : 0;
            look(order);
        }
    }
}

} // namespace

TEST("every place is a piece of a map of its own, inside the map, and what happens there again happens on the same ground") {
    for (const PlaceId place : allPlaces()) {
        const Area area = groundOf(place);
        CHECK(area.left >= 0 && area.top >= 0 && area.right <= MW && area.bottom <= MH && !placeOf(place).goal.empty());
        for (const PlaceId other : allPlaces()) CHECK(place == other || placeOf(place).map != placeOf(other).map || gap(placeOf(place).middle, placeOf(other).middle) > 200);
        BattleOrder later = orderFor(OperationKind::Hold, place);
        later.seed = 77;
        const Area again = *battleOf(later).plan->area;
        CHECK(again.left == area.left && again.bottom == area.bottom);
    }
}

TEST("no two places that are joined by a road share any ground") {
    for (const PlaceId place : allPlaces()) {
        for (const PlaceId next : neighboursOf(place)) CHECK(placeOf(place).map != placeOf(next).map || !overlap(groundOf(place), groundOf(next)));
    }
}

TEST("where the enemy stands changes from one battle to the next") {
    BattleOrder order = orderFor(OperationKind::Assault, PlaceId::HirkaKrynytsia);
    const Battle first = battleOf(order), same = battleOf(order);
    order.seed++;
    const Battle second = battleOf(order);
    const auto isLike = [&](const Battle& other) { return std::ranges::equal(first.units, other.units, [](const Unit& a, const Unit& b) { return a.x == b.x && a.z == b.z; }); };
    CHECK(isLike(same) && !isLike(second));
}

TEST("nobody of ours is seen before his first turn, wherever and whatever it is") {
    everywhere([](const BattleOrder& order) {
        const Battle battle = battleOf(order);
        CHECK(std::ranges::none_of(battle.units, [&](const Unit& unit) { return unit.side == 0 && seen(battle, 1, unit); }));
    });
}

TEST("whoever only waits for a round loses nobody and nobody is hurt, wherever and whatever it is") {
    everywhere([](const BattleOrder& order) {
        Battle battle = battleOf(order);
        play(battle, Task{}, Player::Passive, 1);
        const auto isFit = [](const Unit& unit) { return unit.side == 0 && isOurs(unit) && !unit.isHurt; };
        CHECK(std::ranges::count_if(battle.units, isFit) == std::ssize(order.people));
    });
}

TEST("whoever attacks appears where nobody in the trenches can see him, wherever the ground allows it") {
    const auto isHidden = [](PlaceId place) {
        const Battle battle = battleOf(orderFor(OperationKind::Hold, place, {.soldiers = 6}));
        return std::ranges::none_of(battle.plan->waves.front().units, [&](const PlannedUnit& arrived) {
            return std::ranges::any_of(battle.units, [&](const Unit& unit) { return isOurs(unit) && clear(battle, unit, 1.6, flip(arrived), 1.5); });
        });
    };
    CHECK(std::ranges::count_if(allPlaces(), isHidden) >= 12); // of 16. By chance it would be 4
}

TEST("everybody has room and can get to the middle of the place, those too who come later") {
    everywhere([](const BattleOrder& order) {
        const Battle battle = battleOf(order);
        Battle empty = battle;
        std::erase_if(empty.units, [](const Unit& unit) { return unit.side == 1; }); // nobody walks through his vehicles
        const Reach reach = flood(empty, *std::ranges::find_if(empty.units, isOurs), MW + MH);
        const auto isReached = [&](Point at) { return reach.cost[cellAt(at)] < NO_WAY; };
        CHECK(isReached(battle.goal));
        for (const Unit& unit : battle.units) CHECK(isInArea(battle, unit) && isReached(unit));
        for (const Wave& wave : battle.plan->waves) {
            for (const PlannedUnit& unit : wave.units) CHECK(isInArea(battle, flip(unit)) && isReached(flip(unit)));
        }
    });
}

TEST("nobody starts at a way out, so that whoever breaks off a battle has to walk") {
    everywhere([](const BattleOrder& order) {
        const Battle battle = battleOf(order);
        CHECK(std::ranges::none_of(battle.units, [&](const Unit& unit) { return unit.side == 0 && isOurs(unit) && isWayOut(battle, unit); }));
    });
}
