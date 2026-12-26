#include "Maps.h"

#include <filesystem>
#include <fstream>
#include <iterator>

kombat::MapPtr mapOf(kombat::MapId id) {
    static kombat::EnumArray<kombat::MapId, kombat::MapPtr> maps;
    kombat::MapPtr& map = maps[id];
    if (!map) {
        std::ifstream file(std::filesystem::path(MAP_FOLDER) / (std::string(kombat::keyOf(id)) + ".kmap"), std::ios::binary);
        const std::vector<char> bytes(std::istreambuf_iterator<char>(file), {});
        map = kombat::loadMap(std::as_bytes(std::span(bytes)));
    }
    return map;
}
