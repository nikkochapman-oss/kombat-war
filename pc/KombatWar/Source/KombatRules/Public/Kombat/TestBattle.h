// Small fights with single soldiers, to find out whether they are fun before anything else is built.
#pragma once

#include <span>
#include <string_view>

#include "Kombat/Loadout.h"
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
    std::optional<Load> bringsOne{};   // more than usual, for himself or for whoever is trained on it
    int closeTo = 0;                   // the friend he would miss most: a number in the same list, from 1
};

/**
 * Hold: the group holds the village square against one wave after another.
 * Assault: it takes the square from an enemy who is all there from the start. In both, a tank and a squad led by the computer fight beside it.
 * Raid: it goes in alone, destroys a howitzer and gets out before help comes.
 * FirstContact: four of them meet a reconnaissance vehicle and the men with it on the first morning of the war.
 * Drones: it crosses open ground to the square and holds it, or hunts the pilots, under the eyes of a drone team.
 * FirstMorning: the same moment as pc/words/first_morning.json tells it. One of the four is hit from a window that nobody has checked.
 */
enum class TestMission : std::uint8_t { Hold, Assault, Raid, FirstContact, Drones, FirstMorning };
template <> inline constexpr std::array<std::string_view, 6> KEYS<TestMission> = {"hold", "assault", "raid", "contact", "drones", "morning"};
/** Goal::limit of a mission that has no last round. */
inline constexpr int NO_LIMIT = 1000;

KOMBATRULES_API std::span<const Person> testGroup(TestMission mission);

/** What the group could take along on this day. */
KOMBATRULES_API std::span<const Load> storeFor(TestMission mission);
/** A sensible kit for each of them, in the order of the group. */
KOMBATRULES_API std::vector<Kit> suggestedKits(TestMission mission);

/** `village` is that map, and `kits` what somebody has chosen for each of the group. Without any they take what is suggested. */
KOMBATRULES_API Battle newTestBattle(MapPtr village, TestMission mission, std::uint32_t seed, std::span<const Kit> kits = {});

} // namespace kombat
