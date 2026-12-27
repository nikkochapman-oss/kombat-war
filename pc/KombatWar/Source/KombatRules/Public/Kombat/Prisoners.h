// Enemies who have had enough. Whoever gives up is out of the fight: he does nothing more, sees nothing for his side, and
// nobody can aim at him or hurt him.
#pragma once

#include "Kombat/State.h"

namespace kombat {

/** Is this unit still in the fight? */
inline bool isFighting(const Unit& unit) { return !unit.hasGivenUp; }

} // namespace kombat
