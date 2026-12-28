// Different people at the controls, for the test missions: how a battle goes must not depend on the best of them.
#pragma once

#include "Kombat/Battle.h"
#include "Kombat/TestBattle.h"

/**
 * Able: fights by the same ways as the enemy, looks after the wounded, and does what the mission asks. In fog he creeps up to the square and strikes from close by.
 * Leaving: the same, but goes as soon as the plan allows it.
 * Wary: the same as the able one, but listens. When an attack drone is about, whoever is near it hides and lies still, and the jammer runs.
 * Late: the same as the able one, but keeps everybody, allies too, behind the first houses for nine rounds before he attacks.
 * Passive: only ends the turns.
 * Clumsy: everybody walks 30 m towards the goal, all together, without a shot.
 */
enum class Player : std::uint8_t { Able, Leaving, Wary, Late, Passive, Clumsy };

/** Plays until the battle is over or this round has ended. Returns how many of the group had fallen by the end of each round. `hitByDrones` counts those whom a drone has struck. */
std::vector<int> play(kombat::Battle& battle, kombat::TestMission mission, Player player, int lastRound, int* hitByDrones = nullptr);
