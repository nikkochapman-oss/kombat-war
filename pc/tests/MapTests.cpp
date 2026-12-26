#include <cstring>

#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {
constexpr MapId ALL_MAPS[] = {MapId::River, MapId::Village, MapId::Treelines, MapId::Town, MapId::Mine};
}

TEST("every map can be read, and both sides get the same ground, turned halfway round") {
    for (const MapId id : ALL_MAPS) {
        const MapPtr map = mapOf(id);
        CHECK(map && map->id == id);
        int different = 0;
        for (int cell = 0; cell < GX * GZ; cell++) different += map->kinds[cell] != map->kinds[GX * GZ - 1 - cell] || map->tall[cell] != map->tall[GX * GZ - 1 - cell];
        CHECK(different == 0);
    }
}

TEST("bytes that are not a whole map are refused") {
    CHECK(!loadMap({}));
    std::vector<std::byte> bytes(100);
    CHECK(!loadMap(bytes));
    std::memcpy(bytes.data(), "KMAP\1\0\0\0\5\0river\xFF\xFF", 17);
    CHECK(!loadMap(bytes));
}

TEST("starting places are free, dry, apart, and on cell centres, for any army") {
    std::vector<std::vector<KindId>> armies;
    for (std::size_t kind = 0; kind < COUNT_OF<KindId>; kind++) armies.emplace_back(ARMY_LIMIT, static_cast<KindId>(kind));
    for (const Mission& mission : missions()) armies.emplace_back(mission.enemy.begin(), mission.enemy.end());
    for (const Faction side : {Faction::UA, Faction::RU}) {
        armies.emplace_back(forcesOf(side).begin(), forcesOf(side).end());
        armies.back().insert(armies.back().end(), reinforcementsOf(side).begin(), reinforcementsOf(side).end());
    }
    for (const MapId id : ALL_MAPS) {
        const Map& map = *mapOf(id);
        for (const std::vector<KindId>& army : armies) {
            const std::vector<Start> starts = lineUp(map, army);
            for (std::size_t i = 0; i < starts.size(); i++) {
                const Ground under = map.kindAt(starts[i]);
                CHECK(kindOf(starts[i].kind).air || under == Ground::Field || under == Ground::Road);
                CHECK(std::fmod(starts[i].x, 5) == 2.5 && std::fmod(starts[i].z, 5) == 2.5);
                for (std::size_t other = 0; other < i; other++) CHECK(gap(starts[i], starts[other]) >= START_SPACING);
            }
        }
    }
}

TEST("two battles on two maps go on side by side without disturbing each other") {
    Battle alone = newBattle(mapOf(MapId::Town), Faction::RU, 5, BattleSize::Skirmish), together = alone, other = newBattle(mapOf(MapId::Mine), Faction::UA, 6, BattleSize::Skirmish);
    playOut(alone);
    Commander first, second;
    while (!together.over) {
        if (!first.step(together)) applyOrder(together, order::End{});
        if (!second.step(other)) applyOrder(other, order::End{});
    }
    CHECK(textOf(together) == textOf(alone));
}
