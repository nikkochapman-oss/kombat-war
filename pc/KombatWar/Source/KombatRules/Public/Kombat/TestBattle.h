// Two small fights with single soldiers, to find out whether they are fun before anything else is built.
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
    Traits traits{};
    bool leads = false;
    std::optional<WeaponId> bringsOne{}; // for whoever has such a weapon
    int closeTo = 0;                   // the friend he would miss most: a number in the same list, from 1
};
KOMBATRULES_API std::span<const Person> testGroup();

/** The group holds the village square against one wave after another, or takes it from an enemy who is all there from the start. */
enum class TestMission : std::uint8_t { Hold, Assault };

/** Six people fight together with a tank and a squad that the computer leads. `village` is that map. */
KOMBATRULES_API Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed);

} // namespace kombat
