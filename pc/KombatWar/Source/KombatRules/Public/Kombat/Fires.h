// Fire that is called and not aimed: the 60 mm mortar that two people of the group can carry, and the mortars and guns far behind
// that answer over the radio a turn or two later. How well it falls depends on two people. The crew decides how close together the
// rounds land, and the observer how far off the first ones are and how much of that each correction takes away. The observer is
// whoever sees the place, with his own eyes or in the picture of a drone. A correction counts for him and for that place: when he
// goes down or the target moves away, it begins again.
//
// Danger close: fire on people of one's own is allowed. The first answer to such an order is a warning, event::DangerClose, and
// nothing else happens. The same order confirmed is carried out. Before the rounds fall, the own people near them get down.
#pragma once

#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

struct Battery {
    std::string_view name, tip;
    double min = 0, range = 0;         // metres, for the one that the group carries
    int rounds = 0, salvos = 0;        // rounds at once, and how often
    int delay = 0;                     // rounds of the battle until the first ones fall
    double spread = 0;                 // metres round the same spot in which a regular crew puts them
    Weapon he, smoke;
};
KOMBATRULES_API const Battery& detailsOf(BatteryId battery);

/** Why this unit cannot call that fire on a place. `unit`: who carries the mortar, or who calls over the radio: a soldier, or a drone for its pilot. */
KOMBATRULES_API Refusal whyNoFireCall(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke, Point at);
/** The same as long as no place has been chosen: what would stop him wherever it is. */
KOMBATRULES_API Refusal whyNoFireCall(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke);
/** Why he cannot end the fire that he has called. */
KOMBATRULES_API Refusal whyNoCeaseFire(const Battle& battle, const Unit& unit);
/** Action points that the call takes. A mortar takes fewer with somebody beside the gunner who hands him the rounds. */
KOMBATRULES_API int fireCallCost(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke);
/** Who would watch where the rounds fall, or null. For the group's own mortar it is whoever does it best. */
KOMBATRULES_API const Unit* observerFor(const Battle& battle, const Unit& unit, BatteryId battery, Point at);
/** Metres that his first rounds are off, on average. */
KOMBATRULES_API double errorOf(const Battle& battle, const Unit& observer, Point at);
/** Has he already seen rounds of this call fall there, so that the next ones come nearer than errorOf() says? */
KOMBATRULES_API bool isCorrection(const Battle& battle, const Unit& unit, BatteryId battery, Point at);
/** Ids of the player's or the caller's own people who are too close to the place. */
KOMBATRULES_API std::vector<int> dangerClose(const Battle& battle, const Unit& unit, BatteryId battery, Point at);

} // namespace kombat
