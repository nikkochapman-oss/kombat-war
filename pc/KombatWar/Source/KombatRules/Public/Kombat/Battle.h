// The rules of Kombat-War, for a view to include. Everything is in the namespace kombat.
//
//   kombat::MapPtr map = kombat::loadMap(bytes);                       // the bytes of a .kmap file
//   kombat::Battle battle = kombat::newBattle(map, kombat::Faction::UA, seed);
//   if (auto outcome = kombat::applyOrder(battle, kombat::order::Move{unit.id, {x, z}}))
//       for (const kombat::Event& event : outcome->events) ...        // show what happened, in this order
//   kombat::Commander commander;                                       // the computer's turn: step until it returns nothing,
//   while (auto outcome = commander.step(battle)) ...                  // then give the order::End
//
// The view reads the battle's state as it likes, and changes it only through orders. Undo is a copy of the battle; a saved
// game is its map, factions, seed, size, rule set and orders, which replay() plays again.
//
// Nothing here throws, except when the computer runs out of memory. There are no global variables: several battles on
// several maps can go on at once, on different threads if each battle stays on one.
#pragma once

#include "Kombat/ActionPoints.h"
#include "Kombat/CollectionPoints.h"
#include "Kombat/Combat.h"
#include "Kombat/Commander.h"
#include "Kombat/Crews.h"
#include "Kombat/Deploy.h"
#include "Kombat/Drones.h"
#include "Kombat/Fires.h"
#include "Kombat/Instincts.h"
#include "Kombat/Kit.h"
#include "Kombat/Leaders.h"
#include "Kombat/Map.h"
#include "Kombat/Movement.h"
#include "Kombat/Pairs.h"
#include "Kombat/ParkedVehicles.h"
#include "Kombat/Pilots.h"
#include "Kombat/Prisoners.h"
#include "Kombat/Reactions.h"
#include "Kombat/Sight.h"
#include "Kombat/Soldiers.h"
#include "Kombat/Squads.h"
#include "Kombat/State.h"
#include "Kombat/Traits.h"
#include "Kombat/Turns.h"
#include "Kombat/Weather.h"
#include "Kombat/Works.h"
