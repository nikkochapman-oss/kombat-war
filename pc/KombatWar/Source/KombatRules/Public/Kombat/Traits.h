// What only this person does. A trait is a row of numbers in Traits.cpp, and the rules ask for it by name in the few places
// where a number is not enough. A soldier carries any number of them. The crews of vehicles have a Trait of their own, see Crews.h.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string_view>

#include "Kombat/Api.h"
#include "Kombat/EnumArray.h"

namespace kombat {

struct Battle;
struct Unit;

enum class SoldierTrait : std::uint8_t {
    CalmUnderFire, RangeWashout, RangeStar, Ox, Runner, EagleEyes, SticksLegend, OldHand, Tourniquet, DragHim, Hunter,
    Jumpy, Hothead, Freezes, GlassJaw, TunnelVision,
};
template <> inline constexpr std::array<std::string_view, 16> KEYS<SoldierTrait> = {
    "calmUnderFire", "rangeWashout", "rangeStar", "ox", "runner", "eagleEyes", "sticksLegend", "oldHand", "tourniquet", "dragHim", "hunter",
    "jumpy", "hothead", "freezes", "glassJaw", "tunnelVision",
};

/** Which ones somebody has. */
using Traits = EnumArray<SoldierTrait, bool>;
constexpr Traits traitsOf(std::initializer_list<SoldierTrait> list) {
    Traits traits;
    for (const SoldierTrait trait : list) traits[trait] = true;
    return traits;
}

struct TraitKind {
    std::string_view name, tip;
    bool isFlaw = false;
    // Factors, so 1 changes nothing.
    double pace = 1;                   // how far he walks
    double laden = 1;                  // how far he walks with a casualty, on top of that
    double near = 1, far = 1;          // his aim up to 30 m, and from 100 m
    double exposed = 1;                // how easily he is hit
    double shock = 1;                  // the pressure that fire puts on him
    double rushed = 1;                 // how much of that pressure slows him down
    double view = 1;                   // how far to either side he notices somebody crossing his front
    double luck = 1;                   // share of his light wounds that stay light
};
KOMBATRULES_API const TraitKind& detailsOf(SoldierTrait trait);

/** What somebody of the player's group did in a battle. The campaign reads it to decide which traits he earns or loses. */
struct ServiceRecord {
    int uid = 0;
    int shots = 0, kills = 0, killsNear = 0, killsFar = 0; // near: up to 30 m, far: from 100 m
    int droneKills = 0;                // with a drone that he flew
    int roundsUnderFire = 0, roundsPinned = 0;
    int answers = 0;                   // times that he fired back out of an ambush
    int wounds = 0;
    int treated = 0, broughtIn = 0;    // casualties whose bleeding he stopped, and whom he carried to a collection point
    double metres = 0;                 // on foot
};
/** Null for anybody who is not one of the player's own soldiers. */
KOMBATRULES_API const ServiceRecord* serviceOf(const Battle& battle, int uid);

} // namespace kombat
