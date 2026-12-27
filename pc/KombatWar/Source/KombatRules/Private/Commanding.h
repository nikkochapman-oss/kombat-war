// What the files of the computer commander use of each other. It weighs everything in one currency: how much of whose worth is won or lost.
//
//   Intents.cpp      what each unit is after: where it wants to be, and what danger it accepts for that
//   Appraisal.cpp    what a shot is worth, and how dangerous a place is
//   Spots.cpp        the best place within reach
//   Screens.cpp      smoke
//   Commander.cpp    turns all of that into orders, one at a time
//
// The computer knows only what its side can see, with one exception: a howitzer that fired gives away roughly where it is.
#pragma once

#include "Rules.h"

namespace kombat {

/** What an order for one unit is weighed with. `foes` are the enemies in sight, and `known` their ids. */
struct Situation {
    Battle& battle;
    const std::vector<const Unit*>& foes;
    const Known& known;
};

/** A weapon, what to aim it at, and what that is worth. */
struct Shot {
    double value = 0;
    Weapon weapon; // as it is fired, see inMode()
    Target target;
};

// ── Intents.cpp ──

/** What the computer wants of a unit's next place. */
struct Wish {
    Point goal;
    double prize = 0; // for standing at the battle's goal
    double fear = 0;  // weight of the danger there
    bool wary = false;
};
Wish wishFor(const Situation& now, const Unit& unit);
/** The place a unit is drawn towards. */
Point destination(const Battle& battle, const Unit& unit);

// ── Appraisal.cpp ──

double worthOf(const Unit& unit);
std::vector<const Unit*> onTheGround(const std::vector<const Unit*>& units);
/** Best weapon and target from where the unit stands, if anything is worth it. */
std::optional<Shot> bestShot(const Situation& now, const Unit& unit, WeaponSlot slot);
/** What the unit's main weapon could do from here once it has its action back. */
double nextShotValue(const Situation& now, Unit& unit);
/** Share of `unit` that `foe`'s best weapon could destroy in one turn, given a clear shot. */
double menace(const Battle& battle, const Unit& foe, const Unit& unit);
/** The same for all enemies in sight who have a clear line to it. */
double dangerTo(const Situation& now, const Unit& unit);
/** Has an enemy on the ground, closer than this, a clear line to the unit? */
bool isWatched(const Situation& now, const Unit& unit, double within);

// ── Spots.cpp ──

/** Best place within reach. Nothing if nowhere is clearly better than where the unit stands. */
std::optional<Point> pickSpot(const Situation& now, Unit& unit, const Reach& reach);

// ── Screens.cpp ──

/** Best smoke screen, unless the shots it would spoil are worth more than the danger it takes away. */
std::optional<Shot> smokePlan(const Situation& now, Unit& unit);

} // namespace kombat
