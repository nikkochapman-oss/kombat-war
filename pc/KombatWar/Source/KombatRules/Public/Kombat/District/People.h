// The people of the company: who they are, how they are doing, and where they are. The player's commander is one of them.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/District/Places.h"
#include "Kombat/District/TraitNames.h"

namespace kombat::district {

struct Person {
    int id = 0;
    std::string key;                   // under which his words are found. Empty for somebody who was not written by hand
    std::string name, trade;           // what he did before the war
    int age = 0;                       // on the day he joined, 18 at least. 0 for the player's own man, who can be anybody
    bool isWoman = false;
    std::optional<PlaceId> home;       // if he grew up in the district
    Speciality speciality{};
    EnumArray<Speciality, int> practice{}; // battles in which he did this job
    std::vector<TraitName> traits;     // that the player knows of. The others are in the truth
    Grade grade{};
    int xp = 0;                        // see skillFor() in Ranks.h
    int leadership = 0;                // 0 to 100, grows with every battle he leads
    int morale = 60, tiredness = 0;    // 0 to 100
    Whereabouts whereabouts = Whereabouts::Ready;
    int since = 0;                     // the day that began
    int backOn = 0;                    // the day he comes back, from hospital or leave
    std::optional<PlaceId> lastSeen;   // where he was hit, lost or met
    std::optional<std::size_t> team;   // without one he waits at headquarters
    int joinedOn = 0;
    int fights = 0;
    bool isFirst = false;              // of the people the campaign began with
};
KOMBATRULES_API bool has(const Person& person, TraitName trait);
/** Does he still belong to the company? Everybody else is remembered. */
KOMBATRULES_API bool isWithUs(const Person& person);

/** Somebody young who has not fought much. He learns fast, takes after those beside him, and breaks more easily. */
KOMBATRULES_API bool isMouldable(const Person& person);

/** What two people have been through together. The player reads it in what they say and do, and never sees a number. */
struct Trust {
    int a = 0, b = 0;                  // ids, the lower one first
    int value = 0;                     // -100 to 100
};
/** He carries the rifle or the patch of a friend who died. */
struct Memento {
    int of = 0, carriedBy = 0;         // ids
};

// ── The first morning ──

/** Those who can play the battle north of Kyiv before the campaign, with their ids. The first is the player's own man. */
KOMBATRULES_API std::span<const Person> firstMorningPeople();
inline constexpr int SERGEANT = 1, BRIEFER = 2; // ids in that list. The briefer is hit there, whatever the player does

// ── The commander ──

/** What the player chooses for the sergeant when he becomes the commander. */
struct CommanderPlan {
    School school{};
    std::vector<TraitName> traits, flaws;
};
enum class CommanderFault : std::uint8_t { None, NoTrait, TooManyTraits, FlawAmongTraits, NotFromHere, NoFlaw, ChosenTwice, FlawsDoNotPay };
/** One trait is free, a second costs one point of flaws and a third two more. */
KOMBATRULES_API CommanderFault whyNoCommander(const CommanderPlan& plan);

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 8> KEYS<district::CommanderFault> = {"none", "noTrait", "tooManyTraits", "flawAmongTraits", "notFromHere", "noFlaw", "chosenTwice", "flawsDoNotPay"};

} // namespace kombat
