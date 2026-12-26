// How good a unit is at its job, from people sent to the front after a week of training to those who have seen everything.
#pragma once

#include <string_view>

#include "Kombat/Api.h"

namespace kombat {

inline constexpr int CONSCRIPT = -2, RESERVIST = -1, REGULAR = 0, SEASONED = 1, VETERAN = 2, ELITE = 3;

struct Rank {
    std::string_view name;
    double aim = 1;       // factor on its chance to hit
    double exposed = 1;   // factor on the enemy's chance to hit it: experience knows where to stand
    int xp = 0;           // experience that the player's units need for it
};
/** `skill` is one of the numbers above. */
KOMBATRULES_API const Rank& rankAt(int skill);
/** The rank that experience has earned. */
KOMBATRULES_API int skillFor(int xp);

} // namespace kombat
