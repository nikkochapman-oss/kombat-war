// Different people at the controls: how a battle goes must not depend on the best of them.
#pragma once

#include "Kombat/Battle.h"
#include "Kombat/TestBattle.h"

/**
 * Able: fights by the same ways as the enemy, looks after the wounded, and does what the mission asks.
 * Leaving: the same, but goes as soon as the plan allows it.
 * Wary: the same as the able one, but listens. When an attack drone is about, whoever is near it hides and lies still, and the jammer runs.
 * Late: the same as the able one, but keeps everybody, allies too, behind the first houses for nine rounds before he attacks.
 * Passive: only ends the turns.
 * Clumsy: everybody walks 30 m towards the goal, all together, without a shot.
 */
enum class Player : std::uint8_t { Able, Leaving, Wary, Late, Passive, Clumsy };

/** What an able player sets out to do. */
struct Task {
    kombat::Band band;                 // how his people go about it
    std::optional<kombat::Call> call{}; // to his allies, at the start
    kombat::Point wayOut;
    bool breaksOff = false;            // once half of his people are down
    kombat::Point road = {495, 640};   // where his vehicles would come, for whoever has the missiles
    kombat::Point waitsAt{};           // where the late player keeps everybody at first
    bool fliesTogether = false;        // his pilots work as a team, as the enemy's do
};
Task taskFor(kombat::TestMission mission);

/** Plays until the battle is over or this round has ended. Returns how many of the group had fallen by the end of each round. `hitByDrones` counts those whom a drone has struck. */
std::vector<int> play(kombat::Battle& battle, const Task& task, Player player, int lastRound, int* hitByDrones = nullptr);
inline std::vector<int> play(kombat::Battle& battle, kombat::TestMission mission, Player player, int lastRound, int* hitByDrones = nullptr) { return play(battle, taskFor(mission), player, lastRound, hitByDrones); }
