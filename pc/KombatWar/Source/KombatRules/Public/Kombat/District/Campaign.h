// The campaign on the district map. It has two halves: the picture, which is everything the player may see, and the truth.
// The design is in docs/PC_CAMPAIGN_MAP.md.
//
//   Campaign campaign = newCampaign(seed, plan, firstMorning);
//   while (!campaign.epilogue) {
//       decide(campaign, decision::March{team, place});           // as often as he likes, see Decisions.h
//       decide(campaign, decision::Launch{operation, team});      // one battle a day, or none
//       if (auto order = battleOrderOf(campaign)) settle(campaign, fightItOut(*order));
//       endDay(campaign);
//   }
//
// A view should take the Picture and nothing else. Then it cannot give anything away.
#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "Kombat/District/BattleContract.h"

namespace kombat::district {

inline constexpr std::size_t TEAMS = 3, TEAM_SIZE = 6;
inline constexpr std::size_t EARLY_GROUP = 8;   // how many can fight in the big battles of the first phase
inline constexpr std::size_t ROSTER = 15;       // people the player can choose to have. Nobody who comes back is turned away

struct Team {
    PlaceId at = sourceOf(Holder::Us);
    Duty duty{};
    std::optional<PlaceId> scouts{};   // the enemy's place it looks at
    bool hasActed = false;             // it marched or fought today
    int flownIn = 0;                   // crates of ammunition that drones have brought, while the team is cut off
};

/** What a team has been through together. */
struct TeamRecord {
    std::vector<TeamTrait> traits;
    int nights = 0, unseen = 0, weary = 0, broughtBack = 0; // fights in a row: at night, without being noticed, tired from the start, with everybody hurt brought out
    int dronesDown = 0;                // in all
};

/** What stands on a place of ours, apart from our teams. */
struct Garrison {
    int allies = 0;                    // soldiers of brigade
    int dug = 0;                       // see worksOf()
    int stood = 0;                     // how many attacks we have beaten off here since we took it
};

/** What the player was told about the enemy at a place. It says what somebody saw that day, or thought he saw. */
struct Report {
    PlaceId place{};
    int day = 0;
    Source source{};
    Strength strength{};
    Works works{};
    bool hasVehicles = false, hasDrones = false, hasGuns = false;
};
/** What he was told about an attack to come. The more is known, the more is filled in. */
struct Warning {
    int day = 0;
    Source source{};
    Region region{};
    std::optional<PlaceId> target{};
    std::optional<When> when{};
    std::optional<Strength> strength{};
};
/** An important man is said to be somewhere. */
struct Tip {
    PlaceId place{};
    int day = 0;
    Source source{};
};

/** A fight that is on offer today. */
struct Operation {
    OperationKind kind{};
    PlaceId target{};
    std::optional<std::size_t> team{}; // BreakOut: the one that is cut off
    std::optional<NeighbourKind> neighbour{};
    std::vector<int> sought{};         // Rescue: ids, see BattleOrder
    HoldOrder order{};
    bool isLast = false;
};
/** The battle that is being fought. */
struct Sortie {
    Operation operation;
    std::vector<int> people;           // the leader first
    std::vector<std::size_t> teams;
    PlaceId from{};                    // where they set out
    bool isNight = false;
    std::optional<int> vehicle{};
    std::optional<Closeness> reporter{};
    std::uint32_t seed = 0;
};

struct Request {
    int id = 0;
    Capability what{};
    std::optional<PlaceId> where{};    // HoldGround
    RequestState state{};
    int askedOn = 0;
};
/** Somebody we have taken prisoner and not yet handed over. */
struct Captive {
    int id = 0;
    PrisonerRank rank{};
    PrisonerRole role{};
    PlaceId takenAt{};
    int takenOn = 0;
    std::vector<int> askedBy{};        // ids of those of ours who have questioned him
    std::optional<PrisonerNature> seems{}; // what he is like, once somebody has got nowhere with him. A liar seems tired: the player is never told that he lies
    bool isDone = false;               // he has told what he knows, or will not say another word to anybody
};

/** The one who commands on the other side of the district. He turns up on our radio once in every phase of the war, and says too much. */
struct Rival {
    int meetings = 0;
    Habit expects{};                   // what he has learned about us by then, and is ready for
};

/** One line in the diary of the company. */
struct Fought {
    int day = 0;
    OperationKind kind{};
    PlaceId place{};
    bool isWon = false, isNight = false, isWithdrawn = false;
    int sent = 0, dead = 0, wounded = 0, leftBehind = 0;
    int helped = 0;                    // calls for help that were answered
};
struct News {
    NewsKind kind{};
    std::optional<PlaceId> place{};
    std::optional<int> person{};
    std::optional<Supply> item{};
    std::optional<TraitName> trait{};
    std::optional<Capability> request{}; // that brigade refused or could not keep its promise about
    int count = 0;
    std::optional<TeamTrait> together{}; // of the team with the number `count`
};

/** Everything that the player may see. */
struct Picture {
    int day = 0, phaseBegan = 0;       // see dateOf()
    Phase phase{};
    Weather weather{}, forecast{};     // today's, and what is expected of tomorrow
    bool isMuddy = false;

    Holders holders;
    EnumArray<PlaceId, Garrison> garrisons;
    PlaceId headquarters = PlaceId::TryDorohy; // where our people live and the stores lie. It moves when the place is lost or cut off

    std::vector<Person> people;        // everybody who ever belonged to the company or could have. Number i has the id i + 1
    std::vector<Trust> trust;          // a pair that is not here stands at 0
    std::vector<Memento> mementoes;
    std::array<Team, TEAMS> teams;
    std::array<TeamRecord, TEAMS> records; // of these teams
    int commander = 0;                 // his id
    School school{};                   // what he is best at
    int commanders = 1;                // how many there have been
    int grief = 0;                     // dead we have not said goodbye to

    std::vector<Report> reports;
    std::vector<Warning> warnings;
    std::optional<Tip> tip{};

    std::vector<Operation> operations;
    std::optional<Operation> last{};   // the big one, once brigade has spoken of it
    std::optional<Sortie> sortie{};
    bool hasFought = false;            // today

    int standing = 50;                 // with brigade, 0 to 100
    std::vector<Request> requests;
    Stores stores;
    std::optional<FireSupport> fireSupport{}; // for the next operation, whether we call or not
    std::vector<Vehicle> vehicles;
    std::vector<Captive> captives;
    int exchangeValue = 0;             // of the prisoners we have handed over

    Rival rival;
    std::optional<int> reporterLeaves{}; // a war reporter is with us until this day, and would like to come along
    int stories = 0;                   // about us that people have read
    std::vector<Fought> diary;
    std::vector<News> news;            // of last night
};

/** The enemy gathers at one place to take another. */
struct Attack {
    PlaceId from{}, target{};
    int day = 0;                       // when he means to go
    int found = 0;                     // how often somebody of ours has noticed something
    std::optional<Force> underway{};   // those who went, once it has begun
};
/** Something about somebody that the player has not found out. */
struct Secret {
    int person = 0;
    TraitName trait{};
};
/** Somebody who was left behind. */
struct LeftBehind {
    int person = 0;
    bool isAlive = false;
};
struct Delivery {
    int request = 0;
    int day = 0;
};

/** What the player must not see. */
struct Truth {
    std::uint32_t rng = 0;
    Weather tomorrow{};
    EnumArray<PlaceId, Force> forces;
    EnumArray<PlaceId, int> disturbed; // the last day we struck there
    EnumArray<PlaceId, int> wary;      // the day until which he keeps more people at home, because we broke in there
    std::optional<Attack> attack{};
    int deafUntil = 0;                 // the day from which brigade listens to requests again
    int nextPlan = 0;                  // the day from which he thinks of another attack
    int decisive = 0;                  // fights for ground in this phase, whoever won them
    int lastDay = 0;                   // when the last operation can wait no longer
    PlaceId officer = sourceOf(Holder::Them); // where the important man sleeps
    std::vector<Secret> secrets;
    std::vector<LeftBehind> leftBehind;
    std::vector<PrisonerNature> natures; // of the captives, in their order
    std::vector<Delivery> deliveries;  // of requests that are on their way
    int nid = 1;                       // id of the next request, vehicle or captive
};

/** How things stand in the end. Facts, for others to put into words. */
struct Epilogue {
    int day = 0;
    FrontEnd front{};
    Operation last;
    bool wereThere = false;            // one of our teams fought in it, and not only brigade's soldiers
    std::vector<PlaceId> held, won, lost; // now, and compared with the beginning
    std::optional<PlaceId> heart{};    // the place that was fought over most
    Opinion opinion{};
    std::vector<Fame> knownFor;        // up to three, the strongest first
    int commander = 0, commanders = 0; // the last one's id, and how many there were
    std::vector<int> firstPeople;      // their ids. Everything about them is in the picture
    std::vector<int> dead;             // in the order they fell
    std::vector<Bond> friends;         // those who trust each other most, without the dead and those left behind. Nobody is named twice
    std::vector<Memento> mementoes;    // who carries what of whom, if he can still be seen with it
    bool isWrittenUp = false;          // a reporter has told people about them
};

struct Campaign {
    Picture picture;
    Truth truth;
    std::optional<Epilogue> epilogue{};
};

/** Who takes the sergeant's place if he did not come through the first morning is up to his friends: the next one who did. */
KOMBATRULES_API std::optional<Campaign> newCampaign(std::uint32_t seed, const CommanderPlan& commander, std::span<const Fared> firstMorning = {});

/** What the battle needs that is being fought, or nothing. */
KOMBATRULES_API std::optional<BattleOrder> battleOrderOf(const Campaign& campaign);
/** Takes in what came of it. False, with nothing changed, if there is no battle or somebody in the result was not in it. */
KOMBATRULES_API bool settle(Campaign& campaign, const BattleResult& result);
/** The night, and the next dawn. False during a battle, after the end, or while there is no commander and somebody who could be. */
KOMBATRULES_API bool endDay(Campaign& campaign);

// ── Reading the picture ──

KOMBATRULES_API const Person& personOf(const Picture& picture, int id);
/** Ids of a team's people who are ready. */
KOMBATRULES_API std::vector<int> membersOf(const Picture& picture, std::size_t team);
/** The commander, if he is with the team and well. Otherwise whoever has the highest grade, and then the most leadership. 0 if there is nobody. */
KOMBATRULES_API int leaderOf(const Picture& picture, std::size_t team);
KOMBATRULES_API bool hasCommander(const Picture& picture);
KOMBATRULES_API bool has(const Picture& picture, std::size_t team, TeamTrait trait);
/** How two people stand to each other. */
KOMBATRULES_API Tie tieBetween(const Picture& picture, int a, int b);
/** Morale so low that he does not go on a risky operation. */
KOMBATRULES_API bool refuses(const Person& person, OperationKind kind);
/** Morale so low that he asks to be transferred. */
KOMBATRULES_API bool wantsOut(const Person& person);
/** The newest report about a place, or null. */
KOMBATRULES_API const Report* newestReport(const Picture& picture, PlaceId place);
/** Where this team would set out for an operation, or nothing if it cannot get there. */
KOMBATRULES_API std::optional<PlaceId> startFor(const Picture& picture, std::size_t team, const Operation& operation);
/** A fight for ground, against everybody he has there. */
constexpr bool isBig(OperationKind kind) { return kind == OperationKind::Assault || kind == OperationKind::Hold; }
/** An attack of our own choosing, on ground that he holds. */
constexpr bool isRisky(OperationKind kind) { return kind == OperationKind::Assault || kind == OperationKind::Raid || kind == OperationKind::Snatch || kind == OperationKind::KillOrCapture; }

} // namespace kombat::district
