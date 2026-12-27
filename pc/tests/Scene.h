// Small battles for the tests, like scene() and field in tests/core/load.js.
#pragma once

#include "Kombat/Campaign.h"
#include "Maps.h"
#include "Rules.h"

struct Placed {
    int side = 0;
    kombat::KindId kind{};
    double x = 0, z = 0, face = 0;
};

/** A battle on the river map with only the given units, where all of side 0 acts first. */
kombat::Battle scene(std::initializer_list<Placed> list);

/** The units of a battle by number, in the order in which they were given. */
kombat::Unit& unitAt(kombat::Battle& battle, std::size_t number);

/** Somebody of this kind for a plan. */
kombat::PlannedUnit planned(kombat::Point at, kombat::KindId kind);

/** The left end of a flat, open strip 200 m long. */
kombat::Point openField();

const kombat::Weapon& weapon(kombat::KindId kind, kombat::WeaponId id);

/** Fights a battle to its end, computer against computer. */
void playOut(kombat::Battle& battle);

/** The whole state as text, to see whether something has changed. */
std::string textOf(const kombat::Battle& battle);
std::string textOf(const kombat::Campaign& campaign);

inline bool isNear(double actual, double expected, double tolerance = .005) { return std::abs(actual - expected) < tolerance; }
