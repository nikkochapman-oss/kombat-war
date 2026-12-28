// Where the campaign meets the battle: what goes into one, and what comes out. Neither side knows more of the other.
#pragma once

#include <optional>
#include <vector>

#include "Kombat/District/People.h"
#include "Kombat/Soldiers.h"

namespace kombat::district {

/** What the enemy has at a place. */
struct Force {
    int soldiers = 0;
    int skill = RESERVIST;             // see Ranks.h
    int vehicles = 0, drones = 0;
    bool hasGuns = false;              // artillery that can reach the place
    int dug = 0;                       // days of work in the ground, one for each man and day
};

/** What so many days of work come to. */
constexpr Works worksOf(int dug) { return dug >= 100 ? Works::Dugouts : dug >= 40 ? Works::Trench : dug >= 10 ? Works::Scrapes : Works::None; }

using Stores = EnumArray<Supply, int>;

/** What brigade spares for one operation. */
struct FireSupport {
    Guns guns{};
    int calls = 0;                     // how often they fire for us
};

struct Vehicle {
    int id = 0;
    KindId kind{};
    int condition = 100;               // 0 to 100
};

/** Two people who trust each other cover each other sooner. Two who do not get on do the opposite. */
struct Bond {
    int a = 0, b = 0;                  // ids, the lower one first
    Tie tie{};
};

/** One of our people who is missing out there. */
struct Sought {
    int id = 0;
    std::string name;
    bool isAlive = false;              // the player is not told
};

/** What a battle needs to know. */
struct BattleOrder {
    OperationKind kind{};
    PlaceId place{};
    Phase phase{};
    bool isLast = false;               // the big one that ends the campaign
    HoldOrder order{};                 // from brigade, for Hold
    std::uint32_t seed = 0;            // of the battle's dice
    Weather weather{};
    bool isMuddy = false, isNight = false;
    std::vector<Person> people;        // the leader first. What counts are name, speciality, traits, experience, leadership, morale and tiredness
    std::optional<School> school;      // what the player's commander is best at, if he goes along. Then he is the leader
    std::vector<Bond> bonds;           // between these people
    std::vector<TeamTrait> teamTraits; // of the leader's team
    Stores stores;                     // what they can take along, the 60 mm mortar and its rounds among it
    std::optional<FireSupport> fireSupport;
    std::optional<Vehicle> vehicle;    // the player stages it where he likes
    int allies = 0;                    // soldiers of brigade who hold this place already, or who storm it with us
    Works works{};                     // our own, for Hold: starting positions, dugouts with a roof
    Force enemy;
    Works enemyWorks{};
    std::optional<NeighbourKind> neighbour;
    std::optional<Closeness> reporter; // a war reporter comes along. He is a civilian
    std::vector<Sought> sought;        // Rescue: who of ours is missing here. If it is nobody, it is a drone crew of brigade
    bool isTargetThere = false;        // KillOrCapture: the tip was right
    bool isExpected = false;           // the enemy has learned that we like to do just this, and is ready for it
};

/** How somebody came out of it. */
struct Fared {
    int id = 0;
    Fate fate{};                       // Missing means that he was left behind
    bool isAlive = true;               // of somebody missing. The player is not told
    std::optional<int> savedBy{};      // who got him out
    bool isBroughtOut = true;          // of somebody dead
    std::optional<Speciality> usedAs{}; // the job he did. Without one it was his own
    bool wasOverwhelmed = false;       // pinned for long, or alone among too many
    std::vector<TraitName> shown{};    // traits that anybody could see in what he did
    std::vector<TraitName> earned{}, lost{};
};

struct Prisoner {
    PrisonerRank rank{};
    PrisonerRole role{};
    PrisonerNature nature{};
};

/** Something between two of our people that neither will forget. Who saved whom is in Fared. */
struct Incident {
    int by = 0, to = 0;                // ids
    bool isGood = false;               // covered him when it mattered, or nearly shot him
};

/** A neighbour asked the player for help on the radio. */
struct CallForHelp {
    bool wasPossible = false;          // could the player have helped?
    bool wasAnswered = false;          // and did he?
    bool wentWell = false;             // for the neighbour, in the end
};

/** What comes out of a battle. */
struct BattleResult {
    bool isWon = false;                // the operation did what it was for. For Hold: the attack is beaten off
    bool isWithdrawn = false;          // the player broke it off, and his people left the map. Whoever did not get off it is Missing
    bool wasUnseen = false;            // nobody noticed them before they wanted it
    int done = 0;                      // how much of the task was done by then, in percent. For Hold: of the time
    std::vector<Fared> people{};       // whoever is not named came back unhurt and did nothing special. A rescued man is on the list as well
    std::vector<Incident> incidents{};
    int soldiersLost = 0, vehiclesLost = 0, dronesLost = 0; // by the enemy, prisoners included
    int alliesLost = 0;                // of brigade's soldiers
    Stores used{};
    int vehicleCondition = 0;          // of the vehicle that came along, 0 if it is lost
    std::vector<Vehicle> taken{};      // from the enemy and brought home; ids do not matter
    std::vector<Prisoner> prisoners{}; // brought home
    std::vector<CallForHelp> calls{};
    bool isReporterHurt = false;
    TargetFate target{};               // KillOrCapture. Captured alive he is among the prisoners too
};

} // namespace kombat::district
