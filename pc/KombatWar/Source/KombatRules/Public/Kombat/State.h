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
#include "Kombat/Faults.h"
#include "Kombat/Kinds.h"
#include "Kombat/Map.h"
#include "Kombat/Orders.h"
#include "Kombat/Profiles.h"
#include "Kombat/Ranks.h"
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

struct Unit : Point {
    int id = 0;
    int side = 0;                      // 0 starts at the bottom of the map, 1 at the top
    KindId kind{};
    double face = 0, aim = 0;          // where the hull and the turret point: radians, clockwise from up the map
    double hp = 0;                     // of a vehicle or a drone; soldiers have their own
    double left = 0;                   // metres it can still move
    double points = 0;                 // action points of a single soldier, who pays for his metres with them too
    bool main = true, bonus = true;    // has its action and its bonus action
    bool moved = false, loud = false;  // loud: has given itself away by firing
    EnumArray<WeaponId, int> ammo;     // for weapons that have a limit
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
    bool isAllied = false;             // on the player's side, but the computer gives its orders

    int drones = 0;                    // that a team has left
    int pilot = 0;                     // of a drone: the id of its team
    std::optional<Point> guards;       // the computer keeps it near this place
    int band = 0;                      // number in Plan::bands, from 1
    bool isTarget = false;             // what the player has come for, see Leaving.h
    std::optional<int> uid;            // which unit of a campaign's army this is
};

struct Smoke : Point {
    double r = 0;
    int rounds = 0; // it still lasts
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
    int carrier = 0;                   // id of the unit that carries him
};

/** Where casualties are brought. */
struct CollectionPoint : Point {
    bool isRear = false;               // the commander's, by the friendly lines: whoever gets there is safe for good
};

/** One reason for a unit's place in the turn order. */
struct Reason {
    enum Cause : std::uint8_t { Sensors, Experience, SharpEyes, Roll, EyesOn, SharedSpot, Surprised, InSmoke, HighGround, Launched, Dismounted };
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
    bool holdsFire = false;            // expects nobody, and fires no snap shots until somebody is seen
    int band = 0;                      // number in Plan::bands, from 1
    bool isTarget = false;             // what the player has come for, see Leaving.h
};
/** Enemies who come onto the field at their end of the map when a round begins. */
struct Wave {
    int round = 0;
    std::vector<PlannedUnit> units;
};
/** A part of a map, in metres. */
struct Area {
    double left = 0, top = 0, right = 0, bottom = 0;
};
/** What a campaign lays down for a battle. */
struct Plan {
    MapId map{};
    std::size_t stage = 0;
    std::vector<std::string> absent;   // names that must not turn up
    Goal goal;
    std::array<std::vector<PlannedUnit>, 2> forces;
    std::vector<Wave> waves;           // of side 1
    std::vector<Band> bands;           // units that the computer leads together
    std::optional<Area> area;          // the part of the map that is fought over
    bool sideBySide = false;           // the whole of one side acts, then the whole of the other
    std::optional<Point> rearPoint;    // the commander's collection point
    int leaveFrom = 0;                 // round from which the player's people may go, or 0. See Leaving.h
    double breaksAt = 0;               // share of its units after whose loss side 1 falls back, or 0 if it never does
};

/** The PC version adds fire in the enemy's turn, armour that stops what it was built to stop, and crews who get hurt. */
enum class RuleSet : std::uint8_t { Phone, Pc };
enum class BattleSize : std::uint8_t { Skirmish, Full };
enum class Ending : std::uint8_t { Wiped, Goal, Time, Retreat, Broken, Away }; // Away: they did what they were sent for, and have left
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
    std::vector<Scar> scars;
    std::vector<Wreck> wrecks;
    std::vector<Fallen> fallen;
    std::vector<Escaped> escaped;
    std::vector<Casualty> casualties;
    std::list<Unit> away;              // the player's people who have left, see Leaving.h
    std::vector<CollectionPoint> collectionPoints;
    std::optional<Call> call;
    int nid = 1;                       // id of the next unit

    std::array<int, 2> hold{};         // rounds each side has held the goal
    std::vector<Order> orders;         // every order carried out so far
    std::optional<Verdict> over;
};

/** What a sight line passes: the land and the smoke on it. A battle can be used wherever this is asked for. */
struct Field {
    const Map& map;
    std::span<const Smoke> smokes;
    Field(const Battle& battle) : map(*battle.map), smokes(battle.smokes) {}
    Field(const Map& onMap, std::span<const Smoke> withSmokes) : map(onMap), smokes(withSmokes) {}
};

/** What a weapon is aimed at: a unit, or a spare point on the ground. */
struct Target : Point {
    const Unit* unit = nullptr;
    Target(const Unit& at) : Point(at), unit(&at) {}
    Target(Point at) : Point(at) {}
};

} // namespace kombat
