// Where units start, and the player's set-up phase. The counterpart of bf/core/deploy.js.
#pragma once

#include <optional>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** The covered place on the wing where a few units of a side may start, if the map has one. */
KOMBATRULES_API std::optional<Place> flankOf(const Map& map, int side);
KOMBATRULES_API bool isHome(int side, Point at);
KOMBATRULES_API bool isOnFlank(const Map& map, int side, Point at);
/** How many units a side has on its flank. */
KOMBATRULES_API int flankers(const Battle& battle, int side);

/** May this unit start here? */
KOMBATRULES_API Refusal whyNoPlace(const Battle& battle, const Unit& unit, Point at);
/** The nearest place where the unit can start, if there is one close by. */
KOMBATRULES_API std::optional<Point> nearestPlace(const Battle& battle, const Unit& unit, Point at);

} // namespace kombat
