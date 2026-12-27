// Vehicles that stand about and belong to nobody (Plan::parked). Single soldiers can get in and drive off.
//
// Each of them takes a seat of the crew, or rides along. Everybody can sit at the wheel or the gun, but whoever has not learned
// it does it badly: Unit::drives, Unit::guns. A casualty and prisoners can be brought along. The people inside stay who they
// are: they are in Unit::riders, a hit that comes through hurts one of them, and when the last one gets out the vehicle belongs
// to nobody again. It does not count for victory by itself, only the people in it do.
//
// The player's allies do not know who drives it. They fire at it when it moves in front of them, until somebody tells them over
// the radio.
#pragma once

#include <optional>
#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** Who does the job with this number in a vehicle that has been taken, or null. */
KOMBATRULES_API const Unit* riderAt(const Unit& vehicle, std::size_t job);
/** Places that are free in it, in the crew and in the back. */
KOMBATRULES_API std::size_t roomIn(const Battle& battle, const Unit& vehicle);

/** May he get in, to do this job or, without one, to ride along? Whoever brings a casualty or prisoners can only ride along. */
KOMBATRULES_API Refusal whyNoGettingIn(const Battle& battle, const Unit& unit, const Unit& vehicle, std::optional<std::size_t> job);
/** May this one of its riders get out here? */
KOMBATRULES_API Refusal whyNoGettingOut(const Battle& battle, const Unit& vehicle, int rider, Point at);
/** May he tell the allies over the radio whose vehicles these are now? A vehicle speaks for whoever sits in it with a radio. */
KOMBATRULES_API Refusal whyNoTelling(const Battle& battle, const Unit& unit);

/** The vehicles that the player's people sit in, on the field or after they have left the map in them. */
KOMBATRULES_API std::vector<const Unit*> takenVehicles(const Battle& battle);

} // namespace kombat
