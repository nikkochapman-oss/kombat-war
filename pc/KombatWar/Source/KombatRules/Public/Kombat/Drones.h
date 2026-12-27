// Drones in the PC version: what their cameras show, and what people on the ground can do about them. Hide: under trees, in a
// trench, or simply by keeping still. Jam them: a portable jammer cuts off those that hang on a radio, and the own radios with
// them. Shoot them down: whoever has a shotgun in his hands fires at one that dives on somebody close by.
#pragma once

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** Metres within which a drone's camera shows a soldier at this place, with a clear line to him. */
KOMBATRULES_API double shownWithin(const Field& field, const Unit& drone, const Unit& soldier, Point at);

inline constexpr double JAMMER_REACH = 70; // metres
/** Is there a jammer at work so close that radio is of no use? */
KOMBATRULES_API bool isJammed(const Battle& battle, Point at);
/** May he switch his jammer on or off? */
KOMBATRULES_API Refusal whyNoJamming(const Unit& unit, bool on);

} // namespace kombat
