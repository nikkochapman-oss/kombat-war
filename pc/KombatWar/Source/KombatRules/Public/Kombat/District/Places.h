// The district: invented places joined by roads, and who can reach what over his own ground.
#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Kombat/Api.h"
#include "Kombat/District/Ids.h"
#include "Kombat/Map.h"

namespace kombat::district {

/** What a place is good for. */
enum class PlaceUse : std::uint8_t { Depot, Hospital, RepairYard, DroneWorkshop, RailStop, Crossroads, HighGround, Bridge, Village, CommandPost, Railhead };

struct Place {
    std::string_view name;
    PlaceUse use{};
    Region region{};
    MapId map{};                       // the battlefield is a part of this map, and always the same one
    Holder start{};                    // who has it when the campaign begins
    int worth = 0;                     // to either side
    Point middle;                      // what is fought over there, as it lies on the map. We always come from the bottom of it and the enemy from the top
    std::string_view goal;             // and what it is called
};
KOMBATRULES_API const Place& placeOf(PlaceId id);
KOMBATRULES_API std::span<const PlaceId> allPlaces();
KOMBATRULES_API std::span<const PlaceId> neighboursOf(PlaceId id);
KOMBATRULES_API bool areNeighbours(PlaceId a, PlaceId b);

/** Where a side's supplies come from: brigade's depot and the enemy's railhead. */
constexpr PlaceId sourceOf(Holder side) { return side == Holder::Us ? PlaceId::HoncharnaSloboda : PlaceId::DuboviKolodiazi; }
constexpr bool isSource(PlaceId id) { return id == sourceOf(Holder::Us) || id == sourceOf(Holder::Them); }

using Holders = EnumArray<PlaceId, Holder>;
KOMBATRULES_API Holders startHolders();

/** The shortest way from one place to another over ground of the same holder, without the first place. Nothing if there is none. */
KOMBATRULES_API std::optional<std::vector<PlaceId>> routeBetween(const Holders& holders, PlaceId from, PlaceId to);
/** Is there a way over its holder's own ground to his source? Otherwise it is cut off. */
KOMBATRULES_API bool isSupplied(const Holders& holders, PlaceId id);
/** Does this side hold a place of this use, with a way to its source? */
KOMBATRULES_API bool hasUseOf(const Holders& holders, Holder side, PlaceUse use);
/** Does a place touch ground that the other side holds? */
KOMBATRULES_API bool isAtFront(const Holders& holders, PlaceId id);

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 11> KEYS<district::PlaceUse> = {"depot", "hospital", "repairYard", "droneWorkshop", "railStop", "crossroads", "highGround", "bridge", "village", "commandPost", "railhead"};

} // namespace kombat
