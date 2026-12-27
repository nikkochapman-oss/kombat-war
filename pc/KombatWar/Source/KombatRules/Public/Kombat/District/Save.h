// A campaign as text, to be kept in a file. Lists of names are written as words, so a saved game survives new kinds of things.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Kombat/District/Campaign.h"

namespace kombat::district {

KOMBATRULES_API std::string save(const Campaign& campaign);
/** Nothing if this is not a campaign, or one from a version that this game cannot read. */
KOMBATRULES_API std::optional<Campaign> load(std::string_view text);

} // namespace kombat::district
