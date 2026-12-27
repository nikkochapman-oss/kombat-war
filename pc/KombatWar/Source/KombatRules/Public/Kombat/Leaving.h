// How the player's people get off the battlefield alive. They have to walk or be carried: nothing ends a battle at once.
//
// In a raid they get in, hit one thing, and get out before help comes. A plan is a raid if it marks something as its target.
// In other battles the plan may say from which round they may leave, for example when a bridge is ready to be blown.
#pragma once

#include "Kombat/State.h"

namespace kombat {

KOMBATRULES_API bool isRaid(const Battle& battle);
KOMBATRULES_API bool isTargetHit(const Battle& battle);
/** Have they done what they were sent for, so that it is no defeat to go? They may also stay and beat everybody. */
KOMBATRULES_API bool mayLeave(const Battle& battle);
/** Can somebody leave the battlefield here? Along the edge at the player's end, or the near part of either side. */
KOMBATRULES_API bool isWayOut(const Battle& battle, Point at);
/** Is nobody of them on the field any more, and has somebody got out? Whoever ends a round at a way out is gone, once they may leave. Casualties who were not carried out are left behind. */
KOMBATRULES_API bool haveLeft(const Battle& battle);

} // namespace kombat
