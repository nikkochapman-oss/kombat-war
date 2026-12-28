// Enemies who have had enough: their group is broken, its leader gone, they are hurt, have nothing left to fire, are alone, pinned
// or caught between us, and somebody of ours is right in front of them. Whoever gives up is out of the fight: he does nothing more,
// sees nothing for his side, and nobody can aim at him or hurt him.
//
// Somebody has to take him and look after him, or his own people fetch him back. The guard has his eyes on the prisoner: he
// walks at his pace and does not react to what goes on around him. At a collection point the prisoner is in good hands and the
// guard is free again. Whoever leaves the map takes his prisoners along. Questioning belongs to the campaign.
#pragma once

#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** Is this unit in the fight? Not if it has given up, nor is a vehicle in which nobody sits. */
inline bool isFighting(const Unit& unit) { return !unit.hasGivenUp && !unit.isParked; }

/** Who looks after this prisoner, or null. */
KOMBATRULES_API const Unit* guardOf(const Battle& battle, const Unit& prisoner);
/** Is he at a collection point, where somebody looks after him? */
KOMBATRULES_API bool isHeld(const Battle& battle, const Unit& prisoner);

KOMBATRULES_API Refusal whyNoCapture(const Battle& battle, const Unit& unit, const Unit& prisoner);
/** May he hand one of his prisoners to somebody beside him? */
KOMBATRULES_API Refusal whyNoPassingOn(const Battle& battle, const Unit& unit, const Unit& prisoner, const Unit& to);

/** Everybody whom the player's side has for certain: guarded, held, or led off the map. If it holds the field in the end, all who have given up. */
KOMBATRULES_API std::vector<const Unit*> prisonersOf(const Battle& battle);

} // namespace kombat
