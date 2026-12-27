#include "Kombat/District/Places.h"

#include <algorithm>

namespace kombat::district {
namespace {

using enum PlaceId;

constexpr EnumArray<PlaceId, Place> PLACES = {{{
    {"Stara Varta", PlaceUse::Headquarters, Region::Centre, MapId::Village, Holder::Us, 6},
    {"Lypova Hreblia", PlaceUse::Hospital, Region::North, MapId::River, Holder::Us, 5},
    {"Kolisnyi Dvir", PlaceUse::RepairYard, Region::South, MapId::Town, Holder::Us, 4},
    {"Try Dorohy", PlaceUse::Crossroads, Region::Centre, MapId::Treelines, Holder::Us, 5},
    {"Medova Balka", PlaceUse::DroneWorkshop, Region::North, MapId::Village, Holder::Us, 4},
    {"Vilkhova Stantsiia", PlaceUse::RailStop, Region::South, MapId::Town, Holder::Us, 5},
    {"Sovynyi Hai", PlaceUse::Village, Region::North, MapId::Treelines, Holder::Us, 2},
    {"Kovalskyi Brid", PlaceUse::Bridge, Region::Centre, MapId::River, Holder::Us, 4},
    {"Dovhi Sady", PlaceUse::Village, Region::South, MapId::Village, Holder::Us, 2},
    {"Orlyna Mohyla", PlaceUse::HighGround, Region::North, MapId::Treelines, Holder::Them, 4},
    {"Hirka Krynytsia", PlaceUse::Village, Region::Centre, MapId::Village, Holder::Them, 2},
    {"Chornyi Terykon", PlaceUse::HighGround, Region::South, MapId::Mine, Holder::Them, 4},
    {"Novi Kuchuhury", PlaceUse::Village, Region::North, MapId::River, Holder::Them, 3},
    {"Tsehelnyi Zavod", PlaceUse::RepairYard, Region::Centre, MapId::Mine, Holder::Them, 3},
    {"Stepova Brama", PlaceUse::CommandPost, Region::South, MapId::Town, Holder::Them, 5},
    {"Skhidnyi Vuzol", PlaceUse::Railhead, Region::Centre, MapId::Town, Holder::Them, 6},
}}};

struct Road {
    PlaceId a{}, b{};
};
constexpr Road ROADS[] = {
    {StaraVarta, LypovaHreblia}, {StaraVarta, TryDorohy}, {StaraVarta, KolisnyiDvir}, {LypovaHreblia, MedovaBalka}, {LypovaHreblia, TryDorohy}, {KolisnyiDvir, TryDorohy}, {KolisnyiDvir, VilkhovaStantsiia},
    {MedovaBalka, SovynyiHai}, {TryDorohy, KovalskyiBrid}, {TryDorohy, VilkhovaStantsiia}, {VilkhovaStantsiia, DovhiSady}, {SovynyiHai, KovalskyiBrid}, {KovalskyiBrid, DovhiSady},
    {SovynyiHai, OrlynaMohyla}, {KovalskyiBrid, HirkaKrynytsia}, {DovhiSady, ChornyiTerykon}, {OrlynaMohyla, HirkaKrynytsia}, {HirkaKrynytsia, ChornyiTerykon},
    {OrlynaMohyla, NoviKuchuhury}, {HirkaKrynytsia, TsehelnyiZavod}, {ChornyiTerykon, StepovaBrama}, {NoviKuchuhury, TsehelnyiZavod}, {TsehelnyiZavod, StepovaBrama}, {NoviKuchuhury, SkhidnyiVuzol}, {StepovaBrama, SkhidnyiVuzol},
};

using Neighbours = EnumArray<PlaceId, std::vector<PlaceId>>;
const Neighbours& neighbours() {
    static const Neighbours ALL = [] {
        Neighbours all;
        for (const auto& [a, b] : ROADS) {
            all[a].push_back(b);
            all[b].push_back(a);
        }
        return all;
    }();
    return ALL;
}

} // namespace

const Place& placeOf(PlaceId id) { return PLACES[id]; }

std::span<const PlaceId> allPlaces() {
    static constexpr auto ALL = [] {
        std::array<PlaceId, COUNT_OF<PlaceId>> all{};
        for (std::size_t i = 0; i < all.size(); i++) all[i] = static_cast<PlaceId>(i);
        return all;
    }();
    return ALL;
}

std::span<const PlaceId> neighboursOf(PlaceId id) { return neighbours()[id]; }

bool areNeighbours(PlaceId a, PlaceId b) { return std::ranges::find(neighboursOf(a), b) != neighboursOf(a).end(); }

Holders startHolders() {
    Holders holders;
    for (const PlaceId id : allPlaces()) holders[id] = placeOf(id).start;
    return holders;
}

std::optional<std::vector<PlaceId>> routeBetween(const Holders& holders, PlaceId from, PlaceId to) {
    EnumArray<PlaceId, std::optional<PlaceId>> cameFrom; // breadth first, so the first way found is a shortest one
    cameFrom[from] = from;
    std::vector<PlaceId> reached = {from};
    for (std::size_t i = 0; i < reached.size() && !cameFrom[to]; i++) {
        for (const PlaceId next : neighboursOf(reached[i])) {
            if (cameFrom[next] || holders[next] != holders[from]) continue;
            cameFrom[next] = reached[i];
            reached.push_back(next);
        }
    }
    if (!cameFrom[to]) return std::nullopt;
    std::vector<PlaceId> route;
    for (PlaceId at = to; at != from; at = *cameFrom[at]) route.push_back(at);
    std::ranges::reverse(route);
    return route;
}

bool isSupplied(const Holders& holders, PlaceId id) { return routeBetween(holders, id, sourceOf(holders[id])).has_value(); }

bool hasUseOf(const Holders& holders, Holder side, PlaceUse use) {
    return std::ranges::any_of(allPlaces(), [&](PlaceId id) { return holders[id] == side && placeOf(id).use == use && isSupplied(holders, id); });
}

bool isAtFront(const Holders& holders, PlaceId id) {
    return std::ranges::any_of(neighboursOf(id), [&](PlaceId other) { return holders[other] != holders[id]; });
}

} // namespace kombat::district
