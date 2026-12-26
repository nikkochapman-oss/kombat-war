// Drone pilots: soldiers on the ground who fly one drone after another. The counterpart of bf/core/pilots.js.
#pragma once

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** The team that flies this drone, or null. */
KOMBATRULES_API const Unit* pilotOf(const Battle& battle, const Unit& unit);
/** The drone that this team has in the air, or null. */
KOMBATRULES_API const Unit* droneOf(const Battle& battle, const Unit& team);

KOMBATRULES_API Refusal whyNoLaunch(const Battle& battle, const Unit& team);
KOMBATRULES_API Refusal whyNoRecall(const Battle& battle, const Unit& drone);

} // namespace kombat
