// What only this person does. A trait is a row in Traits.cpp: what it gives, what it costs, and what he does by himself when
// he comes under fire. Every one has two sides. The rules ask for a trait by name in the few places where a number is not
// enough. On his own turn the player can always order everything, whatever the traits.
// A soldier carries any number of them. The crews of vehicles have a Trait of their own, see Crews.h.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

#include "Kombat/Api.h"
#include "Kombat/EnumArray.h"

namespace kombat {

struct Battle;
struct Unit;

enum class SoldierTrait : std::uint8_t {
    CalmUnderFire, RangeWashout, RangeStar, Ox, Runner, EagleEyes, SticksLegend, EarForDrones, OldHand, Tourniquet, DragHim, Hunter, FieldEngineer, Mule, QuickHands, ForwardObserver, ClearVoice, MortarMan,
    Jumpy, Hothead, Reckless, Freezes, GlassJaw, TunnelVision, LoneWolf,
    LeadsFromTheFront, SteadyVoice, KnowsHisPeople, HardButFair,
};
template <> inline constexpr std::array<std::string_view, 29> KEYS<SoldierTrait> = {
    "calmUnderFire", "rangeWashout", "rangeStar", "ox", "runner", "eagleEyes", "sticksLegend", "earForDrones", "oldHand", "tourniquet", "dragHim", "hunter", "fieldEngineer", "mule", "quickHands", "forwardObserver", "clearVoice", "mortarMan",
    "jumpy", "hothead", "reckless", "freezes", "glassJaw", "tunnelVision", "loneWolf",
    "leadsFromTheFront", "steadyVoice", "knowsHisPeople", "hardButFair",
};

/** Which ones somebody has. traitsIn() lists them. */
using Traits = EnumArray<SoldierTrait, bool>;
constexpr Traits traitsOf(std::initializer_list<SoldierTrait> list) {
    Traits traits;
    for (const SoldierTrait trait : list) traits[trait] = true;
    return traits;
}

/** What somebody does by himself in the moment when he comes under fire, before anybody can tell him what to do. */
enum class Instinct : std::uint8_t { HitTheDeck, GetDown, StayUp, FireBack, FireWildly, Freeze }; // GetDown: behind the cover he has
template <> inline constexpr std::array<std::string_view, 6> KEYS<Instinct> = {"hitTheDeck", "getDown", "stayUp", "fireBack", "fireWildly", "freeze"};

/** Factors on what a soldier does, so 1 changes nothing. */
struct Effects {
    double pace = 1;                   // how far he walks
    double laden = 1;                  // how far he walks with a casualty, on top of that
    double near = 1, far = 1;          // his aim up to 30 m, and from 100 m
    double moving = 1;                 // his aim after he has walked
    double watching = 1;               // his aim when he covers a sector
    double exposed = 1;                // how easily he is hit
    double fromAbove = 1;              // how easily a drone hits him
    double shock = 1;                  // the pressure that fire puts on him
    double grief = 1;                  // the pressure when a friend goes down. Below 0 it clears his head
    double recovery = 1;               // how much of it he forgets before his next turn
    double rushed = 1;                 // how much of all that pressure slows him down
    double view = 1;                   // how far to either side he notices somebody crossing his front
    double nose = 1;                   // how far off he finds somebody who is hidden
    double hears = 1;                  // how far off he hears a drone
    double light = 1, deadly = 1;      // share of his light and of his deadly wounds that stay what they are. The rest are serious
    double digs = 1;                   // how fast
    double observes = 1;               // how near to a place his first rounds fall when he calls fire on it, and how quickly he corrects
    double carries = 1;                // how much weight he does not feel
    double fumbles = 1;                // how long he takes to reload
    double listens = 1;                // how much a leader does for him
    Effects operator*(const Effects& other) const;
    bool operator==(const Effects& other) const = default;
};
/** What a trait of somebody who leads does for the others. */
struct Leading {
    bool isLeading = false;            // counts for how good a leader he is
    Effects near{}, byRadio{};         // for those beside him, and for the rest
    double grip = 0;                   // how much more he softens what their own traits cost them. Below 0: less
};
struct TraitKind {
    std::string_view name, tip;
    Effects gift{}, cost{};
    std::optional<Instinct> instinct{};
    Leading leading{};
};
KOMBATRULES_API const TraitKind& detailsOf(SoldierTrait trait);

/** What somebody of the player's group did in a battle. The campaign reads it to decide which traits he earns or loses. */
struct ServiceRecord {
    int uid = 0;
    int shots = 0, kills = 0, killsNear = 0, killsFar = 0; // near: up to 30 m, far: from 100 m
    int droneKills = 0;                // with a drone that he flew
    int dronesDowned = 0;
    int roundsUnderFire = 0, roundsPinned = 0;
    int answers = 0;                   // times that he fired back out of an ambush
    int wounds = 0;
    int firesCalled = 0;               // from guns behind the map
    int treated = 0, broughtIn = 0;    // casualties whose bleeding he stopped, and whom he brought to a collection point or off the map
    double metres = 0;                 // on foot
};
/** Null for anybody who is not one of the player's own soldiers. */
KOMBATRULES_API const ServiceRecord* serviceOf(const Battle& battle, int uid);

} // namespace kombat
