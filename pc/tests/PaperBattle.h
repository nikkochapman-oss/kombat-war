// A battle on paper, for tests of the campaign and for its simulator: strength against strength, the weather, and luck.
// Its numbers come from thousands of real battles between two computers, see DistrictBattles.cpp. Measure and set them again
// when the rules of the battle change. The computer is a poor attacker, so a person does better than this.
#pragma once

#include "Kombat/District/BattleContract.h"

kombat::district::BattleResult fightOnPaper(const kombat::district::BattleOrder& order);
