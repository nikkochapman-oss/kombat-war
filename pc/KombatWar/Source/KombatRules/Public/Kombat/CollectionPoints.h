// Casualty collection points. The commander's is far back by the friendly lines, set up before the battle: whoever gets there
// is safe for good. The medic sets up others further forward while the battle goes on. There the bleeding stops, but such a
// point is lost when the enemy gets to it and nobody is there to defend it.
#pragma once

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** Metres from the middle of a point within which somebody has reached it. */
inline constexpr double COLLECTED_WITHIN = 8;
/** Metres within which an enemy takes a forward point, or a friend defends it. */
inline constexpr double OVERRUN_WITHIN = 15;

/** Setting up a point takes the medic, or the leader once no medic is on his feet. */
KOMBATRULES_API Refusal whyNoCollectionPoint(const Battle& battle, const Unit& unit);

} // namespace kombat
