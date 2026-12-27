// From an operation of the campaign to a battle, and back. BattleContract.h says what goes in and what comes out.
//
//   if (canBeFought(order->kind)) {
//       Battle battle = battleFor(map, *order);        // `map` is the one of placeOf(order->place).map
//       ...                                            // fight it until battle.over
//       settle(campaign, resultOf(battle, *order));
//   }
//
// A person has the uid 1 + his number in BattleOrder::people. The same place is always the same piece of the same map.
// What the battle has no rules for yet is listed in docs/PC_CAMPAIGN_MAP.md.
#pragma once

#include "Kombat/District/BattleContract.h"

namespace kombat::district {

/** Not every kind of operation has a battle yet. The others are settled on paper, see PaperBattle.h. */
KOMBATRULES_API bool canBeFought(OperationKind kind);
KOMBATRULES_API Battle battleFor(MapPtr map, const BattleOrder& order);
/** Of a battle that is over. */
KOMBATRULES_API BattleResult resultOf(const Battle& battle, const BattleOrder& order);

} // namespace kombat::district
