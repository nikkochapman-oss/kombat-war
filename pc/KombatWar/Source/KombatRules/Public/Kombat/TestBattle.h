// Small fights with single soldiers, to find out whether they are fun before anything else is built.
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
    std::optional<WeaponId> bringsOne{}; // more than usual, for himself or for whoever has such a weapon
    int closeTo = 0;                   // the friend he would miss most: a number in the same list, from 1
};

/**
 * Hold: the group holds the village square against one wave after another.
 * Assault: it takes the square from an enemy who is all there from the start. In both, a tank and a squad led by the computer fight beside it.
 * Raid: it goes in alone, destroys a howitzer and gets out before help comes.
 * FirstContact: four of them meet a reconnaissance vehicle and the men with it on the first morning of the war.
 */
enum class TestMission : std::uint8_t { Hold, Assault, Raid, FirstContact };
template <> inline constexpr std::array<std::string_view, 4> KEYS<TestMission> = {"hold", "assault", "raid", "contact"};

KOMBATRULES_API std::span<const Person> testGroup(TestMission mission);

/** `village` is that map. */
KOMBATRULES_API Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed);

} // namespace kombat
