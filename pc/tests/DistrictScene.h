// Helpers for the tests of the campaign on the district map.
#pragma once

#include "District/Internals.h"
#include "Kombat/District/Decisions.h"
#include "Kombat/District/Save.h"

namespace scene {

using namespace kombat::district;
using kombat::Fate;
using kombat::KindId;

/** A campaign on its first day, with nothing going on: no attack, no operations, and no end of the phase in sight. The first team stands at Rachyi Brid, the second one at headquarters. */
Campaign quietCampaign(std::uint32_t seed = 1);
/** The enemy attacks this place today, with so many soldiers. */
void attackNow(Campaign& campaign, PlaceId from, PlaceId target, int soldiers);
/** Offers this operation and starts it with a team. False if that is not possible. */
bool begin(Campaign& campaign, const Operation& operation, std::size_t team = 0);
/** The same, and it ends like this. */
bool fight(Campaign& campaign, const Operation& operation, const BattleResult& result, std::size_t team = 0);

Person& anyone(Campaign& campaign, std::size_t team = 0);
bool isInNews(const Campaign& campaign, NewsKind kind);
/** What the first team would go into, whoever holds that place. */
BattleOrder orderFor(OperationKind kind, PlaceId place, const Force& enemy = {.soldiers = 12});
/** All that the player can see, as text. */
std::string pictureOf(const Campaign& campaign);

} // namespace scene
