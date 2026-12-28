// Units that the computer leads together, and how they fight. The ways are described in docs/PC_COMBAT.md with their sources.
#pragma once

#include <vector>

#include "Kombat/Map.h"

namespace kombat {

enum class Way : std::uint8_t {
    Straight,   // everybody for himself, towards the goal
    Defend,     // hold positions, share out the ground in front, fall back when too many are lost, and strike back if they are good
    Assault,    // some fire while the others move
    Column,     // down the road with the vehicles in front, as if nobody were there, until somebody is
    Probe,      // a few at a time straight on, to find out who shoots
    Infiltrate, // unseen past the enemy, and together from behind
    Fly,        // drone pilots: one looks from above, and the others launch when somebody has been found
    Withdraw,   // out, behind smoke, with the machine guns firing before they go too
    Follow,     // stay behind the player's people, as a civilian does
};

/** Units with one task. The first of them leads. */
struct Band {
    Way way{};
    std::vector<Point> places; // as they lie on the map. Defend: where to fall back to, one after the other. Assault and column: what to take instead of the goal. Infiltrate: where to gather. Withdraw: the way out
    int behind = 0;            // Assault: number of the band that goes first and draws the fire
    double apart = 0;          // Follow: metres that are kept
};

} // namespace kombat
