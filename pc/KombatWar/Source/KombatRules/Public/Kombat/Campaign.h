// The campaign: linked battles with one Ukrainian army that is carried from each to the next. The counterpart of bf/core/campaign.js.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** One of the battles. */
struct Mission {
    MapId map{};
    std::string_view name, text, goalName;
    double x = 0, z = 0, r = 0;        // the goal
    std::array<int, 2> win{};          // as in Goal
    int limit = 0;
    std::optional<int> holder{};
    int skill = 0;                     // of the enemy
    std::span<const KindId> enemy;
};
/** What headquarters offers, after how many battles won. */
struct Recruit {
    KindId kind{};
    std::size_t from = 0;
};
struct Rank {
    std::string_view name;
    int xp = 0;
};
KOMBATRULES_API std::span<const Mission> missions();
KOMBATRULES_API std::span<const Recruit> recruits();
KOMBATRULES_API std::span<const Rank> ranks();

/** A unit of the army. */
struct Member {
    int id = 0;
    KindId kind{};
    double hp = 0;                     // of a vehicle
    std::vector<std::string> crew;     // names, leader first; for a squad those still standing
    std::optional<Trait> trait;
    int xp = 0;
    int drones = 0;                    // that a drone team has left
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
    std::size_t rank = 0;
};

enum class HunterFate : std::uint8_t { Dead, Escaped };

/** What the last battle brought, for the player to read. */
struct Report {
    std::size_t stage = 0;
    bool won = false;
    Ending why{};
    std::vector<KindId> lost, destroyed; // own units and the enemy's
    std::vector<std::string> fallen, escaped;
    std::vector<Promotion> promoted;
    std::optional<HunterFate> hunter;  // if he was beaten in this battle
    int points = 0;
};

enum class CampaignResult : std::uint8_t { Won, Lost };

struct Campaign {
    std::uint32_t seed = 0;
    std::size_t stage = 0;             // number of the next battle in missions()
    std::uint32_t fights = 0;          // battles fought so far
    int losses = 0;                    // lost in a row
    int points = 0;                    // to spend on recruits and repairs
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

KOMBATRULES_API Campaign newCampaign(std::uint32_t seed);
/** The battle that comes next. Its map is the one that march() needs. */
KOMBATRULES_API const Mission& missionOf(const Campaign& campaign);

/** Kinds on offer now. A vehicle that the army has, or had and lost, is not among them. */
KOMBATRULES_API std::vector<KindId> offers(const Campaign& campaign);
KOMBATRULES_API Refusal whyNoRecruit(const Campaign& campaign, KindId kind);
KOMBATRULES_API bool recruit(Campaign& campaign, KindId kind);

/** Share of its full strength that a unit of the army has, 0 to 1. */
KOMBATRULES_API double strengthOf(const Member& member);
/** Points to make up for all damage, losses and used drones. */
KOMBATRULES_API int repairCost(const Member& member);
/** Repair a vehicle, bring a squad back to full numbers, or give a drone team new drones. False if that is not possible. */
KOMBATRULES_API bool repair(Campaign& campaign, int id);
/** Send a unit away to make room. Nothing is paid back, and a vehicle does not return. */
KOMBATRULES_API bool dismiss(Campaign& campaign, int id);

/** The crew that gets the next vehicle, or null. */
KOMBATRULES_API const SpareCrew* nextCrew(const Campaign& campaign);
/** Number of a rank in ranks(). */
KOMBATRULES_API std::size_t rankOf(int xp);

KOMBATRULES_API bool canMarch(const Campaign& campaign);
/** Start the next battle, on the map of missionOf(). Nothing if there is nobody to send on the ground, or if it is another map. */
KOMBATRULES_API std::optional<Battle> march(Campaign& campaign, MapPtr map);
/** Take what is left of the army out of a finished battle. False, with nothing changed, if it is not the one being fought. */
KOMBATRULES_API bool settle(Campaign& campaign, const Battle& battle);

} // namespace kombat
