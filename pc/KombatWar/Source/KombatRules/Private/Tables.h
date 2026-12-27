// The tables of the rules that only the rules read. Their contents are in Generated/, written by tools/export-rules.js.
#pragma once

#include "Kombat/Crews.h"
#include "Kombat/Kinds.h"
#include "Kombat/Map.h"
#include "Kombat/Squads.h"

namespace kombat {

/** Cost of one metre by kind of ground. 0 means no way through. */
extern const EnumArray<Drive, EnumArray<Ground, double>> TOLL;

/** Metres within which something hidden is found, by an observer on the ground and by a camera in the air. */
struct Discovery {
    double onGround = 0, inAir = 0;
    double by(bool fromAir) const { return fromAir ? inAir : onGround; }
};
extern const Discovery MAN_IN_WOODS, VEHICLE_IN_WOODS, MAN_IN_TRENCH;
constexpr Discovery MAN_IN_DUGOUT = {40, 25}; // through the entrance: it is dark in there

/** Where the men of a squad stand in the open: metres to the right and forward. */
struct Offset {
    double right = 0, forward = 0;
};
using OpenOrder = std::array<Offset, 6>;
extern const EnumArray<Shape, OpenOrder> OPEN_ORDER;

/** How far down the map each sort of unit starts, for side 0. */
struct StartRows {
    double vehicle = 0, inf = 0, drones = 0, gun = 0;
};
extern const StartRows ROWS;

/** What to make names from. */
struct NameLists {
    std::span<const std::string_view> first, last;
};
const NameLists& namesOf(Faction faction);

} // namespace kombat
