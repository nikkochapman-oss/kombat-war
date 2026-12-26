#include "Kombat/Ranks.h"

#include <array>

namespace kombat {
namespace {

constexpr std::array<Rank, 6> RANKS = {{
    {"Conscripts", .62, 1.15, 0, 1.6, .5, .3, 40},
    {"Reservists", .8, 1.07, 0, 1.3, .25, .4, 25},
    {"Regulars"},
    {"Seasoned", 1.12, .93, 5, .75, 0, .6, 10},
    {"Veterans", 1.25, .85, 12, .5, 0, .7, 5},
    {"Elite", 1.4, .75, 22, .3, 0, .8, 0},
}};

} // namespace

const Rank& rankAt(int skill) { return RANKS.at(static_cast<std::size_t>(skill - CONSCRIPT)); }

int skillFor(int xp) {
    int skill = REGULAR;
    while (skill < ELITE && xp >= rankAt(skill + 1).xp) skill++;
    return skill;
}

} // namespace kombat
