// Simple players for the campaign on the district map. They see the picture and never the truth.
#pragma once

#include <string_view>

#include "Kombat/District/Decisions.h"

/** Careful looks before he goes, rests his people and asks for help. Greedy storms whatever he can. Raider lives on small operations. Passive fights only when he is attacked. Random does anything. */
enum class Player { Careful, Greedy, Raider, Passive, Random };
inline constexpr std::string_view PLAYER_NAMES[] = {"careful", "greedy", "raider", "passive", "random"};

/** A new campaign the way this player would begin it. */
kombat::district::Campaign beginAs(Player player, std::uint32_t seed);
/** Everything he does in one day, the battle and the night included. False if the day could not be ended. */
bool playDay(kombat::district::Campaign& campaign, Player player, std::uint32_t& rng);
