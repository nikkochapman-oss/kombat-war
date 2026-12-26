// The battlefield: heights and what kind of ground lies where. The counterpart of bf/core/map.js.
//
// Distances are metres. x runs across the map, z runs down it, and heights are above the river bed.
// JavaScript works the lookup tables out from the shapes; here they come ready made from a .kmap file, see
// tools/export-rules.js. A map never changes after it is loaded, so any number of battles can share one.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/Api.h"
#include "Kombat/Generated/Ids.h"
#include "Kombat/Generated/Numbers.h"

namespace kombat {

struct Point {
    double x = 0, z = 0;
};

/** Distance between two points. */
KOMBATRULES_API double gap(Point a, Point b);

/** A place with a name: a goal or a flank. */
struct Place : Point {
    double r = 0;
    std::string name;
};

/** A rectangle, turned clockwise by `turn`. */
struct Box : Point {
    double halfWidth = 0, halfLength = 0, turn = 0;
};

/** What the things of one kind that lie about have in common. Sizes are real ones; on the map they are PROP_SCALE times as large. */
struct PropKind {
    std::string_view name;
    double halfWidth = 0, halfLength = 0, height = 0;
    bool solid = false;
};
KOMBATRULES_API const PropKind& propKindOf(PropId prop);

/** Something that lies about. */
struct Prop : Point {
    PropId kind{};
    double turn = 0;
};

KOMBATRULES_API extern const EnumArray<Ground, std::string_view> GROUND_NAME;

/** One value for each cell of the map, by cell number. */
template <class Value> class Grid {
public:
    Grid() = default;
    explicit Grid(Value everywhere) : values(CELLS, everywhere) {}
    Value& operator[](int cell) { return values[static_cast<std::size_t>(cell)]; }
    const Value& operator[](int cell) const { return values[static_cast<std::size_t>(cell)]; }

    static constexpr int CELLS = GX * GZ;

private:
    std::vector<Value> values;
};

constexpr int cellAt(Point at) {
    const auto across = static_cast<int>(std::clamp(at.x / CELL, 0.0, GX - 1.0)), down = static_cast<int>(std::clamp(at.z / CELL, 0.0, GZ - 1.0));
    return down * GX + across;
}
constexpr Point cellCentre(int cell) { return {(cell % GX + .5) * CELL, (cell / GX + .5) * CELL}; }

/** A place to stand against a wall, with the direction that faces away from it. */
struct WallPost : Point {
    double outX = 0, outZ = 0;
};

/** Everything that shelters soldiers, listed once for each map. See Squads.cpp. */
struct Shelter {
    std::vector<Point> trenchPosts, craters;
    std::vector<std::vector<WallPost>> wallPosts;  // for each building or solid thing
    std::vector<std::vector<Box>> coverSquares;    // the boxes that give cover, sorted into squares of the map
};

struct Map {
    MapId id{};
    std::string name;
    std::string look;                  // what it should look like
    Place goal;                        // what both sides fight for in a single battle
    std::optional<Place> flank;        // covered ground on the wing where a few of side 0's units may start

    Grid<Ground> kinds;                // kind of ground at each cell's centre
    Grid<std::uint8_t> tall;           // height of the building on each cell, 0 where there is none
    Grid<float> steep;                 // slope at each cell's centre, metres up per metre along
    std::vector<float> high;           // height at each cell's corners

    std::vector<std::vector<Point>> trenches;
    std::vector<Box> houses;
    std::vector<Prop> props;

    std::array<EnumArray<Drive, Grid<float>>, 2> tolls; // cost of one metre in each cell; the second set is for vehicles that swim
    Shelter shelter;

    Ground kindAt(Point at) const { return kinds[cellAt(at)]; }
    /** Terrain height, blended smoothly between the four corners of the cell. */
    KOMBATRULES_API double ground(Point at) const;
    /** Height that a unit stands at: the bridge deck, the water's surface or the ground. */
    KOMBATRULES_API double surface(Point at) const;
};

using MapPtr = std::shared_ptr<const Map>;

/** Read a map from the bytes of a .kmap file. Null if they are not a whole one. */
KOMBATRULES_API MapPtr loadMap(std::span<const std::byte> bytes);

/** A usable map position: real numbers, inside the map. */
KOMBATRULES_API bool isPoint(Point at);

} // namespace kombat
