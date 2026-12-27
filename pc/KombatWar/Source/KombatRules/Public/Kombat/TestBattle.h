// The grey battle: one small fight with single soldiers, to find out whether it is fun before anything else is built.
#pragma once

#include <span>
#include <string_view>

#include "Kombat/State.h"

namespace kombat {

/** Somebody of the player's group. Uid of the units and casualties is the number in this list, from 1. */
struct Person {
    KindId kind{};
    std::string_view name;
    int skill = 0;
    std::string_view story;
};
KOMBATRULES_API std::span<const Person> testGroup();

/** Six people hold the village square together with a tank and a squad that the computer leads. `village` is that map. */
KOMBATRULES_API Battle newTestBattle(MapPtr village, std::uint32_t seed);

} // namespace kombat
