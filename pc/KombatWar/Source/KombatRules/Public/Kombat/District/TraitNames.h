// The names of people's traits, and what a flaw pays for when the player makes his commander. What they do in a battle is not
// known here: the campaign only hands the names on. Traits that the battle has too (SoldierTrait) are saved under the same word,
// so fromKey(keyOf(name)) turns one into the other. This file is the one to swap if there is a single list one day.
#pragma once

#include <cstdint>

#include "Kombat/Api.h"
#include "Kombat/EnumArray.h"

namespace kombat::district {

enum class TraitName : std::uint8_t {
    // what somebody is good at
    CalmUnderFire, RangeWashout, RangeStar, Ox, Runner, EagleEyes, SticksLegend, EarForDrones, MineNose, Tourniquet, DragHim, Mule, Ghost, OldHand, DroneKid,
    GreaseMonkey, ClearVoice, LightSleeper, SteadyHands, Hunter, Scrounger, Smoker, BigBrother, NightOwl, Bulldozer, GoodLoader, MedicsHands, FieldEngineer, SharpEar,
    ForeignVolunteer, IronStomach, QuickHands, MapReader, CalmCaller, ThermalEye, EscapeArtist,
    // what counts only while somebody leads
    LeadsFromTheFront, SteadyVoice, KnowsHisPeople, HardButFair, BrigadesFavourite, Planner, Gambler, PennyPincher, HoldsGround, Pathfinder, ReportsEarly,
    // flaws
    Jumpy, Talker, GlassJaw, Hothead, Reckless, Freezes, BurnedOut, HeavySmoker, Superstitious, Rusty, LoneWolf, GunShy, TunnelVision, LooseLips, BadKnees, Homesick, WeakVoice, GloryHound
};

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 65> KEYS<district::TraitName> = {
    "calmUnderFire", "rangeWashout", "rangeStar", "ox", "runner", "eagleEyes", "sticksLegend", "earForDrones", "mineNose", "tourniquet", "dragHim", "mule", "ghost", "oldHand", "droneKid",
    "greaseMonkey", "clearVoice", "lightSleeper", "steadyHands", "hunter", "scrounger", "smoker", "bigBrother", "nightOwl", "bulldozer", "goodLoader", "medicsHands", "fieldEngineer", "sharpEar",
    "foreignVolunteer", "ironStomach", "quickHands", "mapReader", "calmCaller", "thermalEye", "escapeArtist",
    "leadsFromTheFront", "steadyVoice", "knowsHisPeople", "hardButFair", "brigadesFavourite", "planner", "gambler", "pennyPincher", "holdsGround", "pathfinder", "reportsEarly",
    "jumpy", "talker", "glassJaw", "hothead", "reckless", "freezes", "burnedOut", "heavySmoker", "superstitious", "rusty", "loneWolf", "gunShy", "tunnelVision", "looseLips", "badKnees", "homesick", "weakVoice", "gloryHound"};
static_assert(static_cast<std::size_t>(district::TraitName::GloryHound) + 1 == COUNT_OF<district::TraitName>);

} // namespace kombat

namespace kombat::district {

/** How much a flaw pays for: 1 for a mild one and 2 for a nasty one. 0 for everything that is no flaw. */
KOMBATRULES_API int flawWeight(TraitName trait);

} // namespace kombat::district
