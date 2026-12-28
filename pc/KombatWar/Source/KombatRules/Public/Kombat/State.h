// The state of a battle: the counterpart of the plain object that bf/core/turns.js describes.
// It is a value. Copy it to keep a moment for undo, or to try something out.
#pragma once

#include <array>
#include <cstdint>
#include <list>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Kombat/Bands.h"
#include "Kombat/District/Ids.h"
#include "Kombat/Faults.h"
#include "Kombat/Kinds.h"
#include "Kombat/Map.h"
#include "Kombat/Orders.h"
#include "Kombat/Profiles.h"
#include "Kombat/Ranks.h"
#include "Kombat/Traits.h"
#include "Kombat/Upgrades.h"

namespace kombat {

/** A soldier. x and z are his offset from the middle of his squad. He stands while he has hp left. */
struct Soldier : Point {
    double hp = 100;
};

/** How badly one of a vehicle's crew is hurt. */
enum class Wound : std::uint8_t { None, Light, Serious, Dead };

/** The piece of ground that a unit has been told to cover: it fires at whoever moves through it, in the enemy's turn. */
struct Sector {
    WeaponId weapon{};
    double face = 0, half = 0;         // its middle, and how far it reaches to either side: radians
    double reach = 0;                  // metres
    int shots = 0;                     // how often it can still fire
    bool isFinal = false;              // a final protective line: a machine gun's narrow lane, held to the last
};

/** What his leader does for a soldier now, see Leaders.h. */
struct Guidance {
    int leader = 0;                    // his id, or 0 if there is none
    bool isNear = false;
    double grip = 0;                   // how much he softens what the soldier's traits cost him, 0 to 1
    Effects help;
};

/** Mortars or guns behind the edge of the map that answer a call, see Fires.h. */
struct Support {
    BatteryId battery{};
    int side = 0;
    int skill = REGULAR;               // of the crews
    int missions = 1;                  // how often they can be called in this battle
    int busyUntil = 0;                 // the first round in which they have time again
};
/** Where a gun is pointed, and by whose eyes. */
struct Laying {
    int observer = 0;                  // his id
    Point at, off;                     // the place that is meant, and how far from it the rounds fall
    Point gun;                         // where the mortar stood, for the one that is carried
};
/** Fire that has been called and falls once a round until it is over. */
struct FireMission {
    BatteryId battery{};
    bool isSmoke = false;
    int side = 0, crew = REGULAR;
    int due = 0;                       // the next round of the battle in which it falls
    int salvos = 0;                    // that are still to come
    Laying laying;
};

/** What a soldier takes along, see Kit.h. */
struct Kit {
    EnumArray<Item, bool> gear;
    EnumArray<WeaponId, int> ammo;     // spare magazines, or pieces of what has none. He can carry some for others
    std::vector<WeaponId> extras;      // weapons besides those of his kind: one that anybody can use, or that of another soldier
    std::optional<DroneLoad> drones;   // whoever does not fly them by trade can still try
};

/** When somebody was last moved by somebody else, and by whom. See Escorts.cpp. */
struct Escort {
    int round = 0, by = 0;             // by: id of a unit
    bool wasRide = false;              // in a vehicle
};

struct Unit : Point {
    int id = 0;
    int side = 0;                      // 0 starts at the bottom of the map, 1 at the top
    KindId kind{};
    RuleSet rules = RuleSet::Pc;       // those of the battle it is in
    double face = 0, aim = 0;          // where the hull and the turret point: radians, clockwise from up the map
    double hp = 0;                     // of a vehicle or a drone; soldiers have their own
    double left = 0;                   // metres it can still move
    double points = 0;                 // action points of a single soldier, who pays for his metres with them too
    double allotted = 0;               // those that his turn began with
    bool main = true, bonus = true;    // has its action and its bonus action
    bool moved = false, loud = false;  // loud: has given itself away by firing
    EnumArray<WeaponId, int> ammo;     // for weapons that have a limit; magazines for those that have some
    int acted = 0;                     // the last round it had a turn in
    int kills = 0;

    std::vector<std::string> crew;     // names, leader first; in a squad, name i is soldier i
    std::optional<Trait> trait;        // what the leader is good at. It is lost with him
    int skill = REGULAR;               // its rank, see Ranks.h
    Fittings fitted;                   // extra parts of a vehicle
    Boost boost;                       // from the player's commander
    bool relief = false;               // somebody has taken over from the first man of a team

    std::vector<Soldier> men;          // of a squad or team, else empty
    Shape shape = Shape::Cover;
    std::list<Unit> riders;            // the squad inside. It is not in Battle::units

    // Only by the rules of the PC version, see RuleSet.
    std::vector<Wound> wounds;         // of each of a vehicle's crew, in the order of `crew`
    std::vector<std::size_t> seats;    // who does each of the kind's jobs: a number in `crew`
    Faults faults;                     // what is broken
    std::array<bool, 4> bare{};        // plates whose reactive armour has gone off, by Plate
    std::optional<Sector> sector;
    bool snap = true;                  // can still fire a snap shot before its next turn
    bool reloading = false;            // its gun is empty until its next turn
    bool holdsFire = false;            // fires no snap shots, so as not to give itself away

    // Of a single soldier, see Soldiers.h.
    Posture posture{};
    double pressure = 0;               // from fire that passes close, 0 to 100
    bool isHurt = false;               // lightly, and still fighting
    int carrying = 0;                  // the id of a casualty
    std::vector<int> prisoners;        // ids of those he looks after, see Prisoners.h
    bool waits = false;                // cannot move in this turn, since somebody with him has come as far as he can
    Traits traits;                     // his own, and in a drone those of its pilot
    EnumArray<Item, bool> gear;
    std::vector<WeaponId> extras;      // weapons besides those of his kind
    std::optional<Laying> laying;      // of the mortar that he carries
    bool isJamming = false;            // his jammer runs
    int plates = 0;                    // hits that his plates can still take
    EnumArray<WeaponId, int> loaded;   // rounds in a weapon that has a magazine
    bool leads = false;                // is a leader
    std::vector<int> friends;          // uids of the people who are closest to him
    std::vector<int> grudges;          // and of those with whom he does not get on, see Pairs.h
    Guidance guidance;                 // worked out again whenever somebody moves, falls or begins his turn
    int wild = 0;                      // turns for which he is off the leash
    bool hasGivenUp = false;           // out of the fight, see Prisoners.h
    district::PrisonerNature nature{}; // how he does it, and what he does when he is asked later. The player is never told
    Escort escort;                     // of somebody who has given up
    bool hasBeenShotAt = false;        // in this battle
    bool hasWaited = false;            // neither moved nor fired in his last turn
    bool hasLeftTracks = false;        // in the snow, see Weather.h
    bool isAllied = false;             // on the player's side, but the computer gives its orders
    bool drives = false, guns = false; // has learned to drive a vehicle, and to fire its gun
    std::optional<std::size_t> seat;   // of somebody who works in a vehicle that has been taken: a number in its `wounds`

    // Of a vehicle that belongs to nobody, see ParkedVehicles.h.
    bool isParked = false;             // nobody sits in it
    bool isTaken = false;              // single soldiers do, and they are its riders
    bool isIdentified = false;         // the allies have been told

    int drones = 0;                    // that a team has left
    std::optional<KindId> flies;       // of which kind
    int pilot = 0;                     // of a drone: the id of its team
    std::optional<Point> guards;       // the computer keeps it near this place
    int band = 0;                      // number in Plan::bands, from 1
    int follows = 0;                   // id of the first of his band
    bool isTarget = false;             // what the player has come for, see Leaving.h
    bool isUnarmed = false;            // a civilian, such as a war reporter
    std::optional<int> uid;            // which unit of a campaign's army this is
};

inline const UnitKind& kindOf(const Unit& unit) { return kindOf(unit.kind, unit.rules); }

/** Places that people have dug, from the least shelter to the most. See Works.h. */
enum class WorkKind : std::uint8_t { Scrape, Trench, Dugout };
template <> inline constexpr std::array<std::string_view, 3> KEYS<WorkKind> = {"scrape", "trench", "dugout"};
struct Work : Point {
    WorkKind kind{};
    double face = 0;                   // where the entrance of a dugout looks: radians
    double left = 0;                   // action points until a scrape is finished
};

struct Smoke : Point {
    double r = 0;
    int rounds = 0; // it still lasts
};
/** Where somebody was when he heard a drone take off, and in which direction it was. */
struct Bearing : Point {
    int side = 0, round = 0;           // of whoever heard it
    double face = 0, half = 0;         // the middle, and how far it may be to either side: radians
    double reach = 0;                  // metres
};
/** The fibre of a drone, on the ground between where it ended and its pilot. */
struct Thread {
    Point end, pilot;
    int side = 0;                      // whose drone it was
    std::vector<bool> found;           // pieces that the other side has seen, from the end, see Listening.h
};
/** A shell crater, for the picture only. */
struct Scar : Point {
    double r = 0;
};
struct Wreck : Point {
    KindId kind{};
    double face = 0;
};

struct Goal : Place {
    std::array<int, 2> win{};          // rounds of holding it alone that win for each side; 0 means that side cannot win that way
    int limit = 0;                     // the last round
    std::optional<int> holder;         // who wins then. Without one, the side that has done better
};

struct Fallen {
    int side = 0;
    KindId kind{};
    std::string name;
    std::string_view job;
};
/** A crew that got out of its destroyed vehicle. */
struct Escaped {
    int side = 0;
    std::optional<int> uid;
    std::vector<std::string> crew;
    std::optional<Trait> trait;
};

enum class Severity : std::uint8_t { Light, Serious, Crippling, Deadly };
/** One of the player's people who is down. */
struct Casualty : Point {
    int id = 0;                        // the same as the unit had
    int uid = 0;
    KindId kind{};
    std::string name;
    Severity severity{};               // a view must not show it before the battle is over, except that somebody has died
    int rounds = 0;                    // until he bleeds to death
    bool isStable = false, isSafe = false; // the bleeding has stopped; he is at the point in the rear, and nothing can happen to him
    bool isCollected = false;          // lies at a forward collection point
    int carrier = 0;                   // id of the unit that carries him, or of the vehicle that he lies in
    Escort escort{};
};

/** Something that one of the player's people has done for another, or to him. Each thing is noted once for each pair. See Pairs.h. */
struct Shared {
    enum What : std::uint8_t { Treated, BroughtIn, Covered, NearlyHit }; // Covered: put an enemy out of the fight who was close to him while he could not defend himself
    What what{};
    int by = 0, to = 0;                // uids
    bool operator==(const Shared&) const = default;
};

/** Where casualties are brought. */
struct CollectionPoint : Point {
    bool isRear = false;               // the commander's, by the friendly lines: whoever gets there is safe for good
};

/** One reason for a unit's place in the turn order. */
struct Reason {
    enum Cause : std::uint8_t { Sensors, Experience, SharpEyes, Roll, EyesOn, SharedSpot, Surprised, InSmoke, HighGround, Launched, Dismounted, Manned };
    Cause cause{};
    int points = 0;                    // 0 for a unit that joined a group
};
struct Entry {
    int id = 0, side = 0, score = 0;
    std::vector<Reason> why;
};

/** A unit that a campaign sends into battle. */
struct PlannedUnit : Point {
    KindId kind{};
    int skill = REGULAR;
    Fittings fitted;
    Boost boost;
    bool isAllied = false;
    /** What a unit of the player's army brings along. The enemy's units are new. */
    struct Veteran {
        int id = 0;
        double hp = 0;
        std::vector<std::string> crew;
        std::optional<Trait> trait;
        int drones = 0;
    };
    std::optional<Veteran> veteran{};
    bool isGuard = false;              // stays near the place where it starts
    Traits traits{};                   // of a single soldier
    bool leads = false;                // has been made a leader. A squad leader always is one
    std::vector<int> friends{}, grudges{};
    bool drives = false, guns = false; // see Unit
    std::optional<Kit> kit{};          // that somebody chose for him, instead of what his kind usually has
    bool holdsFire = false;            // expects nobody, and fires no snap shots until somebody is seen
    int band = 0;                      // number in Plan::bands, from 1
    bool isTarget = false;             // what the player has come for, see Leaving.h
    bool isUnarmed = false;            // a civilian
};
/** Enemies who come onto the field at their end of the map when a round begins. */
struct Wave {
    int round = 0;
    std::vector<PlannedUnit> units;
    bool isAnswerToQuiet = false;      // stays away if the player has attacked by then: he who is left alone uses the time
};
/** A part of a map, in metres. */
struct Area {
    double left = 0, top = 0, right = 0, bottom = 0;
};
/**
 * What the player's people are sent for if it is neither the ground nor a marked target, see Leaving.h.
 * Look: find out what is at the goal. Search: go there, for somebody who may not be there. Fetch: bring back Plan::sought.
 */
enum class Errand : std::uint8_t { Look, Search, Fetch };
/** The weather and the ground, which are the same for both sides. See Weather.h. */
struct Conditions {
    district::Weather weather{};
    bool isMuddy = false;              // from the rain of the days before
};
/** The one hit of the game that is decided beforehand, in the first mission. Nobody else is ever doomed, and he is not either. */
struct ScriptedHit {
    int round = 0;                     // it comes when this one begins, from the second on
    int uid = 0;                       // of somebody of the player's group
    std::vector<PlannedUnit> windows;  // enemies who might fire. The first one does whose window nobody of ours is near and who sees him. The others never appear
};
/** What a campaign lays down for a battle. */
struct Plan {
    MapId map{};
    std::size_t stage = 0;
    std::vector<std::string> absent;   // names that must not turn up
    Goal goal;
    std::array<std::vector<PlannedUnit>, 2> forces;
    std::vector<PlannedUnit> parked;   // vehicles that belong to nobody, as they lie on the map
    std::vector<Wave> waves;           // of side 1
    std::vector<Band> bands;           // units that the computer leads together
    std::optional<Area> area;          // the part of the map that is fought over
    bool sideBySide = false;           // the whole of one side acts, then the whole of the other
    std::optional<Point> rearPoint;    // the commander's collection point
    std::vector<Work> works;           // trenches and dugouts besides those of the map
    std::vector<Support> support;
    Conditions conditions;
    double satelliteTrust = 1;         // share of its aim that a shell steered by satellite keeps: about .06 from August 2023 on, when both sides jammed them
    int leaveFrom = 0;                 // round from which the player's people may go, or 0. See Leaving.h
    std::optional<Errand> errand;
    std::vector<Casualty> sought;      // those who have been lying out there since before the battle
    std::optional<ScriptedHit> scriptedHit;
    double breaksAt = 0;               // share of its units after whose loss side 1 falls back, or 0 if it never does
    int fewestToHold = 1;              // people of side 0 who must still be able to fight, or a round on the goal does not count for them
    bool restsOnDrones = false;        // side 1 falls back as soon as it has no attack drone left, or nobody to fly it
};

enum class BattleSize : std::uint8_t { Skirmish, Full };
enum class Ending : std::uint8_t { Wiped, Goal, Time, Retreat, Broken, Away }; // Retreat: the player has broken it off. Away: they did what they were sent for, and have left
struct Verdict {
    int winner = 0;
    Ending why{};
};

struct Battle {
    MapPtr map;
    RuleSet rules = RuleSet::Pc;
    BattleSize size = BattleSize::Full;
    std::optional<Plan> plan;          // in a campaign
    Goal goal;
    std::uint32_t seed = 0, rng = 0;   // where the dice started and where they are now
    std::array<Faction, 2> sides{};
    bool setup = false;                // the player is still placing his units

    int turn = 1;                      // round number
    int side = 0;                      // whose group is acting
    std::vector<Entry> order;          // this round's turn order
    std::size_t at = 0;                // where the acting group starts in it

    std::list<Unit> units;             // living ones on the field. A list, so that a unit stays where it is in memory when others come and go
    std::vector<Smoke> smokes;
    std::vector<Work> works;
    std::vector<Support> support;
    Conditions conditions;
    std::vector<FireMission> missions; // that are on their way
    std::vector<Bearing> bearings;     // the oldest first
    std::vector<Thread> threads;
    std::vector<Scar> scars;
    std::vector<Wreck> wrecks;
    std::vector<Fallen> fallen;
    std::vector<Escaped> escaped;
    std::vector<Casualty> casualties;
    std::list<Unit> away;              // the player's people who have left, see Leaving.h
    std::vector<CollectionPoint> collectionPoints;
    std::vector<ServiceRecord> service; // what each of the player's own soldiers has done
    std::vector<Shared> shared;        // and what they have done for each other
    std::optional<Call> call;
    int nid = 1;                       // id of the next unit

    std::array<int, 2> hold{};         // rounds each side has held the goal
    int shooter = 0;                   // id of the enemy who has fired the scripted hit
    int errandRounds = 0;              // in which they were where their errand is done, see Leaving.h
    bool isBrokenOff = false;          // the player has told his people to get out
    bool isNoticed = false;            // the enemy has seen them before they struck
    int running = 0;                   // id of the soldier off the leash who is acting at this moment, against anybody's orders
    std::vector<Order> orders;         // every order carried out so far
    std::optional<Verdict> over;
};

/** What a sight line passes: the land, the smoke on it, what people have dug, and the air. A battle can be used wherever this is asked for, and then knows who helps whom to see. */
struct Field {
    const Map& map;
    std::span<const Smoke> smokes;
    std::span<const Work> works{};
    const std::list<Unit>* units = nullptr;
    Conditions conditions{};
    Field(const Battle& battle) : map(*battle.map), smokes(battle.smokes), works(battle.works), units(&battle.units), conditions(battle.conditions) {}
    Field(const Map& onMap, std::span<const Smoke> withSmokes) : map(onMap), smokes(withSmokes) {}
};

/** What a weapon is aimed at: a unit, or a spare point on the ground. */
struct Target : Point {
    const Unit* unit = nullptr;
    Target(const Unit& at) : Point(at), unit(&at) {}
    Target(Point at) : Point(at) {}
};

} // namespace kombat
