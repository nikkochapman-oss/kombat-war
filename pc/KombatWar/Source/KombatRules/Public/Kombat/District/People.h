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
    bool isWoman = false;
    std::optional<PlaceId> home;       // if he grew up in the district
    Speciality speciality{};
    std::vector<TraitName> traits;
    Grade grade{};
    int xp = 0;                        // see skillFor() in Ranks.h
    int leadership = 0;                // 0 to 100, grows with every battle he leads
    int morale = 60, tiredness = 0;    // 0 to 100
    Whereabouts whereabouts{};
    int since = 0;                     // the day that began
    int backOn = 0;                    // the day he comes back, from hospital or leave
    std::optional<PlaceId> lastSeen;   // where he was hit or lost
    std::optional<std::size_t> team;   // without one he waits at headquarters
    int joinedOn = 0;
    int fights = 0;
    bool isFirst = false;              // of the people the campaign began with
};
KOMBATRULES_API bool has(const Person& person, TraitName trait);
/** Does he still belong to the company? Everybody else is remembered. */
KOMBATRULES_API bool isWithUs(const Person& person);

/** One of them pulled the other out, and since then they look after each other. */
struct Bond {
    int a = 0, b = 0;
    bool operator==(const Bond&) const = default;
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
enum class CommanderFault : std::uint8_t { None, NoTrait, TooManyTraits, FlawAmongTraits, NoFlaw, ChosenTwice, FlawsDoNotPay };
/** One trait is free, a second costs one point of flaws and a third two more. */
KOMBATRULES_API CommanderFault whyNoCommander(const CommanderPlan& plan);

} // namespace kombat::district
