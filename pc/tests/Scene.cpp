#include "Scene.h"

#include <iterator>

#include "Words.h"

using namespace kombat;

namespace {

std::string textOf(const record::Lines& lines) {
    std::string text;
    for (const auto& [key, words] : lines) text += key + ' ' + words.text() + '\n';
    return text;
}

bool isOpen(const Map& map, Point at) {
    for (int along = -20; along <= 220; along += 5) {
        for (const int aside : {-30, 0, 30}) {
            if (map.kindAt({at.x + along, at.z + aside}) != Ground::Field) return false;
        }
    }
    return clear(Field(map, {}), at, 1.3, {at.x + 200, at.z}, 1);
}

} // namespace

Battle scene(std::initializer_list<Placed> list) {
    Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 1);
    battle.units.clear();
    battle.order.clear();
    battle.side = 0;
    battle.at = 0;
    for (const Placed& placed : list) addUnit(battle, placed.side, placed.kind, {placed.x, placed.z}).face = placed.face;
    for (const int side : {0, 1}) {
        for (const Unit& unit : battle.units) {
            if (unit.side == side) battle.order.push_back({unit.id, side, 0, {}});
        }
    }
    return battle;
}

Unit& unitAt(Battle& battle, std::size_t number) { return *std::next(battle.units.begin(), static_cast<std::ptrdiff_t>(number)); }

PlannedUnit planned(Point at, KindId kind) {
    PlannedUnit unit;
    unit.x = at.x;
    unit.z = at.z;
    unit.kind = kind;
    return unit;
}

Point openField() {
    static const Point found = [] {
        const Map& map = *mapOf(MapId::River);
        for (int z = 100; z < 1300; z += 10) {
            for (int x = 100; x < 750; x += 10) {
                if (isOpen(map, Point(x, z))) return Point(x, z);
            }
        }
        return Point();
    }();
    return found;
}

const Weapon& weapon(KindId kind, WeaponId id) { return *weaponOf(kindOf(kind), id); }

void playOut(Battle& battle) {
    Commander commander;
    while (!battle.over) {
        if (!commander.step(battle)) applyOrder(battle, order::End{});
    }
}

std::string textOf(const Battle& battle) {
    record::Lines lines;
    addLines(battle, lines);
    return textOf(lines);
}

std::string textOf(const Campaign& campaign) {
    record::Lines lines;
    addLines(campaign, lines);
    return textOf(lines);
}
