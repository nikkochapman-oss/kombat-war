// What a leader does for the people around him. Near him, and less over the radio, his presence takes the edge off what their
// traits cost them, and corrects a bad first reaction. What he is good at himself helps them as well.
//
// Losing somebody can throw a man off the leash: a close friend, or a true leader who fell beside him. For two to four turns he
// runs at the enemy, feels hardly any pressure and listens to nobody. No more than two people do so at once. Each of them runs
// when his side ends its turn. Until then another leader who comes before him in the turn order can spend his own whole turn on
// calling him back.
#pragma once

#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** How good a leader he is: from 0 for somebody who does not lead to 1. */
KOMBATRULES_API double authorityOf(const Unit& unit);

/** Would losing the other one hit him harder than losing anybody else? */
KOMBATRULES_API bool isCloseTo(const Unit& unit, const Unit& other);

KOMBATRULES_API bool isOffTheLeash(const Unit& unit);

/** Where somebody off the leash will run when his side ends its turn, and at whom, as things are now. */
struct Charge {
    std::vector<Point> path;           // empty if he stays where he is
    int target = 0;                    // id of an enemy, or 0 if he sees none
};
KOMBATRULES_API Charge chargeOf(const Battle& battle, const Unit& unit);

/** May this leader call that soldier back? A good one ends it at once. A new one stops him for this turn and halves the rest. */
KOMBATRULES_API Refusal whyNoCallingBack(const Battle& battle, const Unit& leader, const Unit& soldier);

} // namespace kombat
