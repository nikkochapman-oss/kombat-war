// Who can see what. The counterpart of bf/core/sight.js.
#pragma once

#include <vector>

#include "Kombat/State.h"

namespace kombat {

/** Height above the ground of the point that others look and aim at. */
KOMBATRULES_API double bodyHeight(const UnitKind& kind);

/** Can a straight line pass from `eyeHeight` above point a to `targetHeight` above point b? Hills, buildings, smoke and deep woods stop it. */
KOMBATRULES_API bool clear(const Field& field, Point a, double eyeHeight, Point b, double targetHeight);

/** Distance within which a hidden unit is found, or 0 if it is in the open. Firing gives it away. */
KOMBATRULES_API double hides(const Map& map, const Unit& unit, bool fromAir = false);

/** Would `observer`, standing at `from`, see `target`? */
KOMBATRULES_API bool spotsFrom(const Field& field, const Unit& observer, Point from, const Unit& target);

/** Can anyone on `side` see `target`? A side shares everything its units see. */
KOMBATRULES_API bool seen(const Battle& battle, int side, const Unit& target);

/** Units on `side` that can see `target` right now, nearest to it first. */
KOMBATRULES_API std::vector<const Unit*> spottersOf(const Battle& battle, int side, const Unit& target);

} // namespace kombat
