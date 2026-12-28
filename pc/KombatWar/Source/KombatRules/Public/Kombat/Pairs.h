// Two people who know each other. The campaign says how they stand to each other when a battle begins: Unit::friends are those
// whom somebody trusts, and Unit::grudges those with whom he does not get on. Both only count while they are beside each other,
// and neither does much. The player is never shown a number for it.
//
// What happens between them in the battle is written down in Battle::shared, for the campaign to make something of it.
#pragma once

#include "Kombat/State.h"

namespace kombat {

/** How somebody stands to another one. */
KOMBATRULES_API district::Tie tieTo(const Unit& unit, const Unit& other);

/**
 * In what company he is now: beside somebody whom he trusts, beside somebody with whom he does not get on, or None if it is
 * neither or both. With a friend beside him he reacts sooner to an enemy who crosses his front, and forgets pressure faster.
 * With the other one it is the opposite.
 */
KOMBATRULES_API district::Tie companyOf(const Battle& battle, const Unit& unit);

} // namespace kombat
