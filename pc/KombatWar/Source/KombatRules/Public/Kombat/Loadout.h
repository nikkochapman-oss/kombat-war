// Choosing what somebody takes along, one thing after the other. A kit can hold any mix: what it weighs and who is trained on it
// is all that speaks against one.
#pragma once

#include "Kombat/Kit.h"

namespace kombat {

/** What can be taken along or left behind. Rounds for the mortar can be carried by somebody else than the tube. */
enum class Load : std::uint8_t { Plates, Magazines, Grenades, SmokeGrenades, M72, Nlaw, FibreFpv, RadioFpv, Quadcopter, Shotgun, Jammer, Mortar, Bombs, SmokeBombs };
template <> inline constexpr std::array<std::string_view, 14> KEYS<Load> = {"plates", "magazines", "grenades", "smokeGrenades", "m72", "nlaw", "fibreFpv", "radioFpv", "quadcopter", "shotgun", "jammer", "mortar", "bombs", "smokeBombs"};

struct LoadKind {
    std::string_view one, many, tip; // as in "a belt" and "two belts". Nobody has many of what he can only take once
    int most = 0;                    // that one person can hold on to
};
KOMBATRULES_API LoadKind detailsOf(Load load, KindId who);

/** How many of it somebody of this kind has in his kit. */
KOMBATRULES_API int countOf(const Kit& kit, KindId who, Load load);
/** Gives him so many of it, instead of what he had. Nobody can fly two kinds of drones, so the new ones replace the old. A shotgun and a mortar come with what they usually fire. */
KOMBATRULES_API void pack(Kit& kit, KindId who, Load load, int count);

/** Is it something of his own trade, or something that takes none? Whoever fires or flies what he has not learned is worse at it. */
KOMBATRULES_API bool isOfHisTrade(KindId who, Load load);

} // namespace kombat
