// Fire in the enemy's turn. Only the PC version has it.
//
// A unit that sees an enemy move across its front fires one snap shot at it before its own next turn: quick, and badly aimed.
// A unit that has been given a sector of fire takes aimed shots at whatever moves through it. Both need a loaded weapon, so
// whoever has just fired a big gun can be passed until it is loaded again. Drones are not fired at in this way.
#pragma once

#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** What a unit would do if an enemy crossed its front now. Everybody can see that a gun is being loaded. */
enum class Alert : std::uint8_t { Ready, Covering, Reloading, HoldingFire, Spent };
KOMBATRULES_API Alert alertOf(const Battle& battle, const Unit& unit);

/** May it cover a sector with this weapon, or lay a final protective line? Either takes the weapon's action. */
KOMBATRULES_API Refusal whyNoSector(const Unit& unit, const Weapon& weapon, bool isFinal);
/** May it be told to hold its fire? */
KOMBATRULES_API Refusal whyNoHoldingFire(const Unit& unit);
/** The sector that it would cover when told to watch this point. */
KOMBATRULES_API Sector sectorFor(const Unit& unit, const Weapon& weapon, Point at, bool isFinal);
/** Does the unit's sector of fire take in this place? */
KOMBATRULES_API bool covers(const Unit& unit, Point at);

/** Ids of the enemies this side can see that might fire at somebody who moves through this place. */
KOMBATRULES_API std::vector<int> whoCovers(const Battle& battle, int side, Point at);

} // namespace kombat
