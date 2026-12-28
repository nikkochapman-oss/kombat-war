// Simple players for the campaign on the district map. They see the picture and never the truth.
#pragma once

#include <functional>
#include <string_view>

#include "Kombat/District/Decisions.h"

/** Careful looks before he goes, rests his people and asks for help. Greedy storms whatever he can. Raider lives on small operations. Passive fights only when he is attacked. Random does anything. */
enum class Campaigner { Careful, Greedy, Raider, Passive, Random };
inline constexpr std::string_view CAMPAIGNER_NAMES[] = {"careful", "greedy", "raider", "passive", "random"};

/** How a battle is decided: fightOnPaper(), or anything else that takes an order. */
using Fight = std::function<kombat::district::BattleResult(const kombat::district::BattleOrder&)>;

/** A new campaign the way this player would begin it. */
kombat::district::Campaign beginAs(Campaigner player, std::uint32_t seed);
/** Everything he does in one day, the battle and the night included. False if the day could not be ended. */
bool playDay(kombat::district::Campaign& campaign, Campaigner player, std::uint32_t& rng, const Fight& fight);
