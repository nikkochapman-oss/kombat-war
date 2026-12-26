// Firing: who can be hit, how hard, and what a blast does. The counterpart of bf/core/combat.js.
#pragma once

#include <optional>
#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

KOMBATRULES_API Refusal whyNoWeapon(const Unit& unit, const Weapon& weapon);
KOMBATRULES_API Refusal whyNoShot(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target);

/** Share of fire that the ground stops, 0 to 1. For a squad it is the average over everyone standing. */
KOMBATRULES_API double coverOf(const Map& map, const Unit& unit);

enum class Plate : std::uint8_t { Front, Side, Rear, Roof };

/** Somebody in a blast, and how many soldiers or how much hull damage he is expected to lose. */
struct Harm {
    const Unit* unit = nullptr;
    double amount = 0;
};

/** What a shot should do. */
struct Expected {
    Refusal why{};                     // may it be fired?
    std::optional<double> p;           // chance to hit a unit
    double men = 0;                    // soldiers it should put down, for a weapon without a blast
    double dmg = 0;                    // hull damage of one hit
    int shots = 0;                     // rounds fired at a vehicle
    double kill = 0;                   // chance that it sets off the ammunition of the vehicle
    double inside = 0;                 // people in the vehicle that it should hit
    std::optional<Plate> plate;        // the armour that is hit
    std::size_t inView = 0;            // how many men of a squad can be hit
    std::size_t shooters = 0;          // how many men of the firing squad have a clear line
    std::vector<Harm> foes, own;       // everyone in the blast
};
struct Forecast : Expected {
    std::optional<int> spotter;        // id of the nearest teammate who sees the target when the firing unit does not
    std::optional<int> corrector;      // id of the spotter drone that makes artillery more accurate
    bool guarded = false;              // anti-air weapons cover the target of a diving drone
};
KOMBATRULES_API Forecast forecast(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target);

/** Middles of the clouds that a smoke weapon would lay when aimed at a point. */
KOMBATRULES_API std::vector<Point> cloudSpots(Point from, const Weapon& weapon, Point target);

} // namespace kombat
