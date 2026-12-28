// How the player's people get off the battlefield alive. They have to walk or be carried: nothing ends a battle at once.
//
// In a raid they get in, hit one thing, and get out before help comes. A plan is a raid if it marks something as its target.
// Or they have an errand: to look, to search a place, or to fetch somebody. In other battles the plan may say from which round
// they may leave, for example when a bridge is ready to be blown.
//
// The player can also break off any battle with order::Retreat. That does not end it either. It is lost, and over when
// nobody of his is left on the field.
#pragma once

#include "Kombat/State.h"

namespace kombat {

KOMBATRULES_API bool isRaid(const Battle& battle);
/** Is it gone, or in the hands of the player's people if it is somebody who has given up? */
KOMBATRULES_API bool isTargetHit(const Battle& battle);
/** Has their errand been done? For a look somebody has to have the place before his eyes for two rounds, or in the picture of a good camera. The others are done as soon as somebody gets there. */
KOMBATRULES_API bool isErrandDone(const Battle& battle);
/** Have they done what they were sent for, so that it is no defeat to go? They may also stay and beat everybody. */
KOMBATRULES_API bool mayLeave(const Battle& battle);
/** Is whoever gets to a way out gone at the end of the round? */
KOMBATRULES_API bool canGetOut(const Battle& battle);
/** Can somebody leave the battlefield here? Along the edge at the player's end, or the near part of either side. */
KOMBATRULES_API bool isWayOut(const Battle& battle, Point at);
/** Is nobody of them on the field any more, and has somebody got out? Casualties who were not carried out are left behind. */
KOMBATRULES_API bool haveLeft(const Battle& battle);

} // namespace kombat
