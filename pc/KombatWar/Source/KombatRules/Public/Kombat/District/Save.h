// A campaign as text, to be kept in a file, and a battle order and its result, to be handed from one program to another. Lists of names are written as words, so a saved game survives new kinds of things.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Kombat/District/Campaign.h"

namespace kombat::district {

KOMBATRULES_API std::string save(const Campaign& campaign);
/** Nothing if this is not a campaign, or one from a version that this game cannot read. */
KOMBATRULES_API std::optional<Campaign> load(std::string_view text);

KOMBATRULES_API std::string save(const BattleOrder& order);
KOMBATRULES_API std::optional<BattleOrder> loadOrder(std::string_view text);
KOMBATRULES_API std::string save(const BattleResult& result);
KOMBATRULES_API std::optional<BattleResult> loadResult(std::string_view text);

} // namespace kombat::district
