// The campaign: linked battles with one Ukrainian army that is carried from each to the next. It is a story, not a match:
// the enemy has more units, in several waves, and most of them are worse. What tips the scales is an army that stays alive:
// crews get better with every battle, vehicles get extra parts, and the player's commander makes his mark.
//
// This part belongs to the PC version alone. The phone game has a smaller campaign of its own in bf/core/campaign.js.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/Profiles.h"
#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** Where a group of enemies starts. */
enum class Post : std::uint8_t { Home, Goal }; // at their end of the map, or dug in around the goal

/** Enemies who come together. */
struct Group {
    int round = 1;                     // in which they turn up; those who come later start at their end of the map
    Post post{};
    int skill = REGULAR;
    std::vector<KindId> kinds;
    std::vector<Upgrade> fitted{};     // parts that all their vehicles have
};
/** One of the battles. */
struct Mission {
    MapId map{};
    std::string_view name, text;
    Goal goal;
    std::vector<Group> enemy;
};
KOMBATRULES_API std::span<const Mission> missions();
/** How many enemies a mission has in all. */
KOMBATRULES_API std::size_t enemiesIn(const Mission& mission);

/** A unit of the army. */
struct Member {
    int id = 0;
    KindId kind{};
    double hp = 0;                     // of a vehicle
    std::vector<std::string> crew;     // names, leader first; for a squad those still standing
    std::optional<Trait> trait;
    int xp = 0;
    int drones = 0;                    // that a drone team has left
    Fittings fitted;
};
/** A crew that lost its vehicle and waits for another one. */
struct SpareCrew {
    std::vector<std::string> crew;
    std::optional<Trait> trait;
    int xp = 0;
};
/** Someone who was killed. */
struct Remembered {
    std::string name;
    std::string_view job;
    KindId kind{};
    std::size_t stage = 0;
};
struct Promotion {
    std::string name;
    KindId kind{};
    int skill = REGULAR;
};

enum class HunterFate : std::uint8_t { Dead, Escaped };

/** What the last battle brought, for the player to read. */
struct Report {
    std::size_t stage = 0;
    bool won = false;
    Ending why{};
    std::vector<KindId> lost, beaten;  // own units, and the enemy's that were destroyed or gave up
    std::vector<std::string> fallen, escaped;
    std::vector<Promotion> promoted;
    std::vector<std::string_view> perks; // of the commander that count from now on
    std::optional<HunterFate> hunter;  // if he was beaten in this battle
    int points = 0;
};

enum class CampaignResult : std::uint8_t { Won, Lost };

struct Campaign {
    std::uint32_t seed = 0;
    ProfileId profile{};               // the commander
    std::size_t stage = 0;             // number of the next battle in missions()
    std::uint32_t fights = 0;          // battles fought so far
    int losses = 0;                    // lost in a row
    int points = 0;                    // to spend at headquarters
    int nid = 1;                       // id of the next member
    std::vector<Member> army;
    std::vector<SpareCrew> crews;
    std::vector<Remembered> wall;      // everyone who was killed
    std::uint32_t named = 0;           // how many times names were drawn, so that new people get new ones
    bool hunter = true;                // false once Viktor Sorokin is dead
    std::vector<KindId> issued;        // every kind of vehicle the army ever had: each exists once
    std::optional<std::uint32_t> fighting; // seed of the battle being fought
    std::optional<Report> report;
    std::optional<CampaignResult> over;
};

KOMBATRULES_API Campaign newCampaign(std::uint32_t seed, ProfileId profile);
/** The battle that comes next. Its map is the one that march() needs. */
KOMBATRULES_API const Mission& missionOf(const Campaign& campaign);
/** The commander's perks that count by now. */
KOMBATRULES_API std::vector<Perk> perksOf(const Campaign& campaign);

// ── Recruits ──

/** Kinds on offer now. A vehicle that the army has, or had and lost, is not among them. */
KOMBATRULES_API std::vector<KindId> offers(const Campaign& campaign);
KOMBATRULES_API int priceOf(const Campaign& campaign, KindId kind);
/** How many units the army has room for. */
KOMBATRULES_API std::size_t armyLimit(const Campaign& campaign);
KOMBATRULES_API Refusal whyNoRecruit(const Campaign& campaign, KindId kind);
KOMBATRULES_API bool recruit(Campaign& campaign, KindId kind);
/** Send a unit away to make room. Nothing is paid back, and a vehicle does not return. */
KOMBATRULES_API bool dismiss(Campaign& campaign, int id);
/** The crew that gets the next vehicle, or null. */
KOMBATRULES_API const SpareCrew* nextCrew(const Campaign& campaign);

// ── The workshop ──

/** Share of its full strength that a unit of the army has, 0 to 1. */
KOMBATRULES_API double strengthOf(const Member& member);
/** Points to make up for all damage, losses and used drones. */
KOMBATRULES_API int repairCost(const Campaign& campaign, const Member& member);
/** Repair a vehicle, bring a squad back to full numbers, or give a drone team new drones. False if that is not possible. */
KOMBATRULES_API bool repair(Campaign& campaign, int id);
KOMBATRULES_API int priceOf(const Campaign& campaign, Upgrade upgrade);
KOMBATRULES_API Refusal whyNoUpgrade(const Campaign& campaign, const Member& member, Upgrade upgrade);
/** Fit a part to a vehicle. */
KOMBATRULES_API bool fit(Campaign& campaign, int id, Upgrade upgrade);

// ── Battle ──

KOMBATRULES_API bool canMarch(const Campaign& campaign);
/** Start the next battle, on the map of missionOf(). Nothing if there is nobody to send on the ground, or if it is another map. */
KOMBATRULES_API std::optional<Battle> march(Campaign& campaign, MapPtr map);
/** Take what is left of the army out of a finished battle. False, with nothing changed, if it is not the one being fought. */
KOMBATRULES_API bool settle(Campaign& campaign, const Battle& battle);

} // namespace kombat
