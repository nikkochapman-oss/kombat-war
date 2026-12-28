// What the files of the computer commander use of each other. It weighs everything in one currency: how much of whose worth is won or lost.
//
//   Tactics.cpp      how a band fights together: what each of its people is to do in this round
//   Flights.cpp      how drone pilots work together
//   Intents.cpp      what a unit is after that fights for itself: where it wants to be, and what danger it accepts for that
//   Appraisal.cpp    what a shot is worth, and how dangerous a place is
//   Spots.cpp        the best place within reach
//   Screens.cpp      smoke
//   Commander.cpp    turns all of that into orders, one at a time
//
// The computer knows only what its side sees or has seen, with one exception: a howitzer's shot is heard, so a drone that
// hunts them knows where one has fired, until it moves.
#pragma once

#include "Rules.h"

namespace kombat {

inline constexpr double RECKLESS = .12, CAREFUL = .9; // weight of the danger to the worst soldiers and to the best
inline constexpr double FAR_OFF = 40; // metres to its goal that are worth getting up for

/** What an order for one unit is weighed with. `foes` are the enemies in sight, and `known` their ids. `memory` holds those, and others seen lately. */
struct Situation {
    Battle& battle;
    const std::vector<const Unit*>& foes;
    const Known& known;
    const Memory& memory;
    const std::map<int, Wish>& wishes; // of those who fight in a band, by unit id
    int firstContact = 0;              // round in which this side first saw an enemy on the ground, or 0
    bool isEnemyLeaving = false;       // all that is known of him has drawn back
};

/** A weapon, what to aim it at, and what that is worth. */
struct Shot {
    double value = 0;
    Weapon weapon; // as it is fired, see inMode()
    Target target;
};

// ── Tactics.cpp ──

/** Tells everybody of `side` who fights in a band what to do in this round. */
void planBands(const Situation& now, int side, std::map<int, BandLog>& logs, std::map<int, Wish>& wishes);

/** Places all over the battlefield, for whoever has to search it. */
std::vector<Point> allPlaces(const Battle& battle);
/** Does he have to defend himself, because he is under fire or somebody stands in front of him? */
bool isFound(const Situation& now, const Unit& unit);

// ── Flights.cpp ──

/** Does a drone belong to a band of pilots who work together? */
bool isOfDroneTeam(const Battle& battle, const Unit& drone);
/** Tells the pilots of a band and their drones in the air what to do in this round. */
void planFlights(const Situation& now, const std::vector<const Unit*>& people, BandLog& log, std::map<int, Wish>& wishes);
/** The next thing that such a drone does. */
std::optional<Outcome> flyAsTold(const Situation& now, Unit& drone);

// ── Intents.cpp ──

/** What a unit wants that fights for itself. */
Wish ownWish(const Situation& now, const Unit& unit);
/** What its band wants of a unit, or what it wants itself. */
Wish wishFor(const Situation& now, const Unit& unit);

// ── Appraisal.cpp ──

double worthOf(const Unit& unit);
std::vector<const Unit*> onTheGround(const std::vector<const Unit*>& units);
/** Best weapon and target from where the unit stands, if anything is worth it. */
std::optional<Shot> bestShot(const Situation& now, const Unit& unit, WeaponSlot slot);
/** Best place to fire at only to keep heads down, for somebody with a machine gun: an enemy in sight, or where one was. */
std::optional<Point> targetToSuppress(const Situation& now, const Unit& unit, const Weapon& weapon);
/** What the unit's main weapon could do from here once it has its action back. */
double nextShotValue(const Situation& now, Unit& unit);
/** Share of `unit` that `foe`'s best weapon could destroy in one turn, given a clear shot. */
double menace(const Battle& battle, const Unit& foe, const Unit& unit);
/** The same for all enemies in sight who have a clear line to it. */
double dangerTo(const Situation& now, const Unit& unit);
/** Has an enemy on the ground, closer than this, a clear line to the unit? */
bool isWatched(const Situation& now, const Unit& unit, double within);
/** How many enemies could notice somebody there: those in sight or seen lately, and perhaps one who looks out from the goal. */
double eyesOn(const Situation& now, const Unit& unit);
/** The direction in which the fewest others watch, for somebody who has no enemy in sight. */
Point groundToWatch(const Situation& now, const Unit& unit);

// ── Spots.cpp ──

/** Best place within reach. Nothing if nowhere is clearly better than where the unit stands. */
std::optional<Point> pickSpot(const Situation& now, Unit& unit, const Reach& reach);
/** The next stretch towards a goal that lies behind something, such as a house: or a vehicle off the road in the mud, which finds hardly any place within its reach. Only for a band whom nobody threatens. */
std::optional<Point> wayRound(const Situation& now, const Unit& unit, const Wish& wish);

// ── Screens.cpp ──

/** Best smoke screen, unless the shots it would spoil are worth more than the danger it takes away. */
std::optional<Shot> smokePlan(const Situation& now, Unit& unit);

} // namespace kombat
