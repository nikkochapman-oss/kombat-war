// What a single soldier can do in one turn. Walking, shooting and everything else are paid from one pool of action points,
// and experience makes the pool bigger. Vehicles, drones and the phone game's squads still have an action, a bonus action and
// their metres.
#pragma once

#include <string_view>

#include "Kombat/State.h"

namespace kombat {

KOMBATRULES_API bool usesPoints(const Unit& unit);
/** Action points that a soldier of this rank has each turn, if he does not carry too much: see poolOf() in Kit.h. */
KOMBATRULES_API int pointsAt(int skill);
/** Metres that he walks for one point, as he is now. */
KOMBATRULES_API double strideOf(const Unit& unit);

struct FireModeText {
    std::string_view name, tip;
};
KOMBATRULES_API const FireModeText& detailsOf(FireMode mode);
KOMBATRULES_API bool hasMode(const Weapon& weapon, FireMode mode);
/** The weapon as it works when it is fired this way. */
KOMBATRULES_API Weapon inMode(const Weapon& weapon, FireMode mode);

/** What takes time but no weapon. */
enum class Deed : std::uint8_t { Pose, Treat, Lift, Launch, Establish, HandOver, Jam, Capture, PassOn, GetIn, Tell };
KOMBATRULES_API int costOf(const Unit& unit, Deed deed);

} // namespace kombat
