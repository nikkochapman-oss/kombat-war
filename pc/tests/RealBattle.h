// A battle of the campaign fought by the real rules, computer against computer. Compare it with PaperBattle.h.
#pragma once

#include "Kombat/District/Battles.h"
#include "Players.h"

/** What an able player would do here. */
Task taskFor(const kombat::Battle& battle, const kombat::district::BattleOrder& order);
/** The battle in the state in which it ended, or was stopped because it went on for too long. */
kombat::Battle fightItOut(const kombat::district::BattleOrder& order, Player player = Player::Able, int lastRound = 60);
