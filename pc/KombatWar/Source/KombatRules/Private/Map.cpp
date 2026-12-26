#include <bit>
#include <cstring>

#include "Rules.h"

namespace kombat {
namespace {

static_assert(std::endian::native == std::endian::little, "a .kmap file is read without swapping bytes");

/** Reads values one after another. Once something did not fit, isGood stays false and everything reads as nothing. */
class MapReader {
public:
    explicit MapReader(std::span<const std::byte> bytes) : rest(bytes) {}

    bool isGood = true;

    template <class Value> Value read() {
        Value value{};
        copyTo(&value, sizeof(Value));
        return value;
    }
    template <class Value> std::vector<Value> readMany(std::size_t count) {
        if (count > rest.size() / sizeof(Value)) isGood = false;
        std::vector<Value> values(isGood ? count : 0);
        copyTo(values.data(), values.size() * sizeof(Value));
        return values;
    }
    std::string readText() {
        const std::vector<char> letters = readMany<char>(read<std::uint16_t>());
        return {letters.begin(), letters.end()};
    }
    Point readPoint() {
        const auto x = read<double>(), z = read<double>();
        return {x, z};
    }
    Place readPlace() {
        const Point at = readPoint();
        const auto r = read<double>();
        return {at, r, readText()};
    }
    bool isAtEnd() const { return isGood && rest.empty(); }

private:
    void copyTo(void* target, std::size_t size) {
        if (size > rest.size()) isGood = false;
        if (!isGood || size == 0) return;
        std::memcpy(target, rest.data(), size);
        rest = rest.subspan(size);
    }

    std::span<const std::byte> rest;
};

template <class Value> Grid<Value> readGrid(MapReader& reader, std::uint8_t limit) {
    Grid<Value> grid{Value{}};
    const std::vector<std::uint8_t> values = reader.readMany<std::uint8_t>(Grid<Value>::CELLS);
    for (std::size_t cell = 0; cell < values.size(); cell++) {
        if (values[cell] >= limit) reader.isGood = false;
        grid[static_cast<int>(cell)] = static_cast<Value>(values[cell]);
    }
    return grid;
}

void readTables(MapReader& reader, Map& map) {
    if (reader.read<std::uint32_t>() != GX || reader.read<std::uint32_t>() != GZ) reader.isGood = false;
    map.kinds = readGrid<Ground>(reader, COUNT_OF<Ground>);
    map.tall = readGrid<std::uint8_t>(reader, 255);
    map.steep = Grid<float>(0);
    const std::vector<float> steep = reader.readMany<float>(Grid<float>::CELLS);
    for (std::size_t cell = 0; cell < steep.size(); cell++) map.steep[static_cast<int>(cell)] = steep[cell];
    map.high = reader.readMany<float>((GX + 1) * (GZ + 1));
}

void readShapes(MapReader& reader, Map& map) {
    for (auto lines = reader.read<std::uint32_t>(); lines > 0 && reader.isGood; lines--) {
        auto& line = map.trenches.emplace_back();
        for (auto points = reader.read<std::uint32_t>(); points > 0 && reader.isGood; points--) line.push_back(reader.readPoint());
    }
    for (auto houses = reader.read<std::uint32_t>(); houses > 0 && reader.isGood; houses--) {
        const Point at = reader.readPoint();
        const auto halfWidth = reader.read<double>(), halfLength = reader.read<double>(), turn = reader.read<double>();
        map.houses.push_back({at, halfWidth, halfLength, turn});
    }
    for (auto props = reader.read<std::uint32_t>(); props > 0 && reader.isGood; props--) {
        const auto kind = reader.read<std::uint8_t>();
        if (kind >= COUNT_OF<PropId>) reader.isGood = false;
        const Point at = reader.readPoint();
        map.props.push_back({at, static_cast<PropId>(kind), reader.read<double>()});
    }
}

} // namespace

MapPtr loadMap(std::span<const std::byte> bytes) {
    constexpr std::array<char, 4> MAGIC = {'K', 'M', 'A', 'P'};
    constexpr std::uint32_t LAYOUT_VERSION = 1;
    MapReader reader(bytes);
    if (reader.read<std::array<char, 4>>() != MAGIC || reader.read<std::uint32_t>() != LAYOUT_VERSION) return nullptr;
    const std::optional<MapId> id = fromKey<MapId>(reader.readText());
    if (!id) return nullptr;

    const auto map = std::make_shared<Map>();
    map->id = *id;
    map->name = reader.readText();
    map->look = reader.readText();
    map->goal = reader.readPlace();
    if (reader.read<std::uint8_t>()) map->flank = reader.readPlace();
    readTables(reader, *map);
    readShapes(reader, *map);
    if (!reader.isAtEnd()) return nullptr;

    fillTolls(*map);
    findShelter(*map);
    return map;
}

double gap(Point a, Point b) { return math::hypot(a.x - b.x, a.z - b.z); }

double segD(Point at, Point a, Point b) {
    const double dx = b.x - a.x, dz = b.z - a.z;
    const double along = std::clamp(((at.x - a.x) * dx + (at.z - a.z) * dz) / (dx * dx + dz * dz), 0.0, 1.0);
    return math::hypot(at.x - a.x - dx * along, at.z - a.z - dz * along);
}

bool insideBox(Point at, const Box& box) {
    const double dx = at.x - box.x, dz = at.z - box.z, cosine = math::cos(box.turn), sine = math::sin(box.turn);
    return std::abs(dx * cosine + dz * sine) < box.halfWidth && std::abs(-dx * sine + dz * cosine) < box.halfLength;
}

double Map::ground(Point at) const {
    const double gx = std::clamp(at.x / CELL, 0.0, GX - .001), gz = std::clamp(at.z / CELL, 0.0, GZ - .001);
    const auto i = static_cast<std::size_t>(gx), j = static_cast<std::size_t>(gz);
    const double u = gx - static_cast<double>(i), v = gz - static_cast<double>(j);
    const std::size_t top = j * (GX + 1) + i, bottom = top + GX + 1;
    return (high[top] * (1 - u) + high[top + 1] * u) * (1 - v) + (high[bottom] * (1 - u) + high[bottom + 1] * u) * v;
}

double Map::surface(Point at) const {
    const Ground kind = kindAt(at);
    return kind == Ground::Bridge ? BRIDGE_DECK : kind == Ground::Water ? WATER_LEVEL : ground(at);
}

bool isPoint(Point at) { return std::isfinite(at.x) && std::isfinite(at.z) && at.x >= 0 && at.x <= MW && at.z >= 0 && at.z <= MH; }

} // namespace kombat
