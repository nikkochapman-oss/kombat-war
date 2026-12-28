// What gives a drone away, and whoever flies it. Soldiers hear one in the air before they see it, and know roughly where it is. When
// one takes off they know the direction, so two launches heard from different places show where the pilot sits. And a drone on a
// fibre leaves its thread on the ground, which leads to him.
#pragma once

#include <vector>

#include "Kombat/State.h"

namespace kombat {

/** A drone of the other side in the air, and whoever hears it best. */
struct Heard {
    int drone = 0, by = 0;             // ids
    double face = 0;                   // from him, to the nearest eighth of a turn: nobody can tell more by ear
    bool isClose = false;
};
KOMBATRULES_API std::vector<Heard> heardBy(const Battle& battle, int side);

/** Metres between the pieces of a thread that are found one by one. */
inline constexpr double THREAD_PIECE = 10;
KOMBATRULES_API Point pieceOf(const Thread& thread, std::size_t piece);

} // namespace kombat
