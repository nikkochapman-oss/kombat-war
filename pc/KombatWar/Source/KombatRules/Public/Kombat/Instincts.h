// What people do by themselves in the moment when the shooting starts, before anybody can tell them what to do: when fire
// comes near them for the first time in a battle, and whenever it comes from an enemy they had not seen. Most hit the deck.
// It costs no action points, and on his own turn everybody is the player's again.
#pragma once

#include "Kombat/State.h"

namespace kombat {

/** What a soldier would do if he came under fire from there now. His traits decide it, or else his experience. */
KOMBATRULES_API Instinct instinctOf(const Battle& battle, const Unit& unit, Point from);

} // namespace kombat
