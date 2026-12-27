// A battle on paper, for tests of the campaign and for its simulator: strength against strength, the weather, and luck.
// It is no forecast of the real battle. It only has to be plausible, and hard on whoever is outnumbered, tired or careless.
#pragma once

#include "Kombat/District/BattleContract.h"

kombat::district::BattleResult fightOnPaper(const kombat::district::BattleOrder& order);
