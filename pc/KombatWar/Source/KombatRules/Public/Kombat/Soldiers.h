// Single soldiers with a name, who are units of their own. Only the PC version has them.
//
// A soldier stands, crouches or lies. Fire that passes close puts pressure on him: he moves and aims worse, and in the end
// keeps his head down. A hit usually wounds. How badly is decided by a hidden roll, and the weapon sets the odds. Whoever is
// down and not dead lies there as a Casualty until a friend treats him, carries him home, or time runs out.
#pragma once

#include <string_view>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

KOMBATRULES_API bool isSoldier(const Unit& unit);

struct PostureText {
    std::string_view name, tip;
};
KOMBATRULES_API const PostureText& detailsOf(Posture posture);
KOMBATRULES_API Refusal whyNoPosture(const Unit& unit, Posture posture);

/** So much pressure that he does not lift his head. */
KOMBATRULES_API bool isPinned(const Unit& unit);
/** Fire at a patch of ground to keep heads down there. */
KOMBATRULES_API Refusal whyNoSuppression(const Battle& battle, const Unit& unit, const Weapon& weapon, Point at);
/** Metres around the aim point that suppression reaches. */
inline constexpr double SUPPRESSED_WITHIN = 14;

/** Share of fire from there that something close to this place stops, 0 to 1. A wall helps only on the side it is on, and a scrape only somebody who lies in it. */
KOMBATRULES_API double coverFrom(const Field& field, Point at, Point from, Posture posture = Posture::Stand);

KOMBATRULES_API const Casualty* findCasualty(const Battle& battle, int id);
KOMBATRULES_API Refusal whyNoTreatment(const Battle& battle, const Unit& unit, const Casualty& casualty);
KOMBATRULES_API Refusal whyNoLift(const Battle& battle, const Unit& unit, const Casualty& casualty);

/** Somebody of the player's group who is on his feet: on the field, away, or in a vehicle on either. Null if there is nobody with this uid. */
KOMBATRULES_API const Unit* findPerson(const Battle& battle, int uid);
/** How it went for somebody of the player's group. */
enum class Fate : std::uint8_t { Unhurt, LightWound, SeriousWound, Crippled, Dead, Missing };
template <> inline constexpr std::array<std::string_view, 6> KEYS<Fate> = {"unhurt", "lightWound", "seriousWound", "crippled", "dead", "missing"};
KOMBATRULES_API Fate fateOf(const Battle& battle, int uid);

} // namespace kombat
