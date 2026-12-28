// Setting up a battle, the turn order, and carrying out orders. The counterpart of bf/core/turns.js.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/State.h"

namespace kombat {

/** Start a battle on a map with `faction` as side 0. The same seed and orders always give the same battle. */
KOMBATRULES_API Battle newBattle(MapPtr map, Faction faction, std::uint32_t seed, BattleSize size = BattleSize::Full, RuleSet rules = RuleSet::Pc);
/** The same with the forces and the goal of a campaign's plan. See march() in Campaign.h. */
KOMBATRULES_API Battle newBattle(MapPtr map, Faction faction, std::uint32_t seed, Plan plan);

/** Carry out an order. Nothing, with the battle unchanged, if it is not allowed. */
KOMBATRULES_API std::optional<Outcome> applyOrder(Battle& battle, const Order& order);

/** Play recorded orders on a battle that has just been made. False if one of them was refused. */
KOMBATRULES_API bool replay(Battle& battle, std::span<const Order> orders);

/** The unit with this id, if it is on the field. */
KOMBATRULES_API const Unit* findUnit(const Battle& battle, int id);
/** Living units of the group whose turn it is, without teams that have a drone in the air. */
KOMBATRULES_API std::vector<const Unit*> active(const Battle& battle);
KOMBATRULES_API bool isActive(const Battle& battle, const Unit& unit);
/** May the player give this unit orders now? In the set-up phase that goes for all of his units. */
KOMBATRULES_API bool canOrder(const Battle& battle, const Unit& unit);
/** Can enough of the player's people still fight to hold the goal? See Plan::fewestToHold. */
KOMBATRULES_API bool canHoldGoal(const Battle& battle);
/** The units that side 1 sends into a battle, all its waves included, and how many of them still fight or are still on their way. Drones do not count among those, and whoever only comes if he is left alone counts once he is there. */
struct Side1Tally {
    std::size_t sent = 0, left = 0;
};
KOMBATRULES_API Side1Tally tallyOfSide1(const Battle& battle);

/** A reason for a unit's place in the turn order in words, as in "Eyes on +4". */
KOMBATRULES_API std::string describe(const Reason& reason);

} // namespace kombat
