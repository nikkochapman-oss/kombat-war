// The district: invented places joined by roads, and who can reach what over his own ground.
#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Kombat/Api.h"
#include "Kombat/Generated/Ids.h"

namespace kombat {

enum class PlaceId : std::uint8_t {
    StaraVarta, LypovaHreblia, KolisnyiDvir, TryDorohy, MedovaBalka, VilkhovaStantsiia, SovynyiHai, KovalskyiBrid, DovhiSady,
    OrlynaMohyla, HirkaKrynytsia, ChornyiTerykon, NoviKuchuhury, TsehelnyiZavod, StepovaBrama, SkhidnyiVuzol
};
template <> inline constexpr std::array<std::string_view, 16> KEYS<PlaceId> = {"staraVarta", "lypovaHreblia", "kolisnyiDvir", "tryDorohy", "medovaBalka", "vilkhovaStantsiia", "sovynyiHai", "kovalskyiBrid", "dovhiSady",
    "orlynaMohyla", "hirkaKrynytsia", "chornyiTerykon", "noviKuchuhury", "tsehelnyiZavod", "stepovaBrama", "skhidnyiVuzol"};

enum class Holder : std::uint8_t { Us, Them };
template <> inline constexpr std::array<std::string_view, 2> KEYS<Holder> = {"us", "them"};

/** What a place is good for. */
enum class PlaceUse : std::uint8_t { Headquarters, Hospital, RepairYard, DroneWorkshop, RailStop, Crossroads, HighGround, Bridge, Village, CommandPost, Railhead };

enum class Region : std::uint8_t { North, Centre, South };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Region> = {"north", "centre", "south"};

struct Place {
    std::string_view name;
    PlaceUse use{};
    Region region{};
    MapId map{};                       // the battlefield
    Holder start{};                    // who has it when the campaign begins
    int worth = 0;                     // to either side
};
KOMBATRULES_API const Place& placeOf(PlaceId id);
KOMBATRULES_API std::span<const PlaceId> allPlaces();
KOMBATRULES_API std::span<const PlaceId> neighboursOf(PlaceId id);
KOMBATRULES_API bool areNeighbours(PlaceId a, PlaceId b);

/** Where a side's supplies come from. */
constexpr PlaceId sourceOf(Holder side) { return side == Holder::Us ? PlaceId::StaraVarta : PlaceId::SkhidnyiVuzol; }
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

} // namespace kombat
