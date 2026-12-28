// Which fights are on offer, who can get there, and what goes into the battle.
#include "Internals.h"

namespace kombat::district {
namespace {

using enum OperationKind;

constexpr std::size_t CHOICES = 2;                 // operations of the player's own choosing on offer, besides the cheap one
constexpr int STAYS_OPEN = 70;                     // percent chance that an opportunity is still there the next day
constexpr int HAS_NEIGHBOUR = 35;                  // percent
constexpr int WORTH_THE_COST = 4;                  // brigade orders to hold a place at any cost only if it is worth that much
constexpr int GIVES_ORDER = 30;                    // percent
constexpr std::size_t IN_TIME = 2;                 // roads that a team can cover to help a place under attack
constexpr int CAN_BE_FOUND = 2;                    // days in which somebody left behind can still be reached
constexpr int FEWEST_ALONG = 4, MOST_ALONG = 6;    // soldiers of brigade from next door who storm a place with us. If there are fewer, brigade sends the rest
constexpr int MORE_FOR_THE_LAST = 7, MOST_BESIDE_US = 14; // of them who come in the last operation on top of that, and all there is room for
constexpr int FRESH = 5;                           // days that a report is good enough to plan a raid on

/** How often each of these is offered. */
struct Chance {
    OperationKind kind{};
    int weight = 0;
};
constexpr Chance CHANCES[] = {{Assault, 6}, {Raid, 4}, {Snatch, 3}, {Rescue, 1}};

bool isWorthARaid(const Picture& picture, PlaceId place) {
    const Report* report = newestReport(picture, place);
    return report && picture.day - report->day <= FRESH && (report->hasGuns || report->hasDrones || report->hasVehicles);
}

bool isOffered(const Picture& picture, OperationKind kind, PlaceId place) {
    return std::ranges::any_of(picture.operations, [&](const Operation& other) { return other.kind == kind && other.target == place; });
}

bool canBe(const Picture& picture, OperationKind kind, PlaceId place) {
    if (isOffered(picture, kind, place)) return false;
    if (kind == Assault) return !isSource(place);
    if (kind == Raid) return isWorthARaid(picture, place);
    return true;
}

std::optional<NeighbourKind> neighbourFor(Campaign& campaign) {
    if (campaign.picture.phase == Phase::Armour || !happens(campaign.truth.rng, HAS_NEIGHBOUR)) return std::nullopt;
    return static_cast<NeighbourKind>(between(campaign.truth.rng, 0, static_cast<int>(COUNT_OF<NeighbourKind>) - 1));
}

/** Something that is not on offer yet, of a kind that is not either. */
void offerChoice(Campaign& campaign, const std::vector<PlaceId>& places, const std::vector<Operation>& chosen) {
    std::vector<Operation> possible;
    std::vector<int> weights;
    for (const auto& [kind, weight] : CHANCES) {
        if (std::ranges::any_of(chosen, [&](const Operation& other) { return other.kind == kind; })) continue;
        for (const PlaceId place : places) {
            if (!canBe(campaign.picture, kind, place)) continue;
            possible.push_back({.kind = kind, .target = place});
            weights.push_back(weight);
        }
    }
    if (possible.empty()) return;
    Operation operation = possible[pickByWeight(campaign.truth.rng, weights)];
    operation.neighbour = neighbourFor(campaign);
    campaign.picture.operations.push_back(operation);
}

/** The place he is attacking, and what brigade has to say about it. */
void offerStand(Campaign& campaign) {
    Picture& picture = campaign.picture;
    Operation stand{.kind = Hold, .target = campaign.truth.attack->target, .neighbour = neighbourFor(campaign), .isLast = picture.last.has_value()};
    if (happens(campaign.truth.rng, GIVES_ORDER)) stand.order = placeOf(stand.target).worth >= WORTH_THE_COST || stand.isLast ? HoldOrder::AtAnyCost : HoldOrder::ThenLeave;
    picture.operations.push_back(stand);
}

/** A way out for every team in a pocket, through the first of the enemy's places on it. */
void offerWaysOut(Picture& picture) {
    for (std::size_t i = 0; i < TEAMS; i++) {
        const PlaceId at = picture.teams[i].at;
        if (membersOf(picture, i).empty() || isSupplied(picture.holders, at)) continue;
        const PlaceId refuge = refugeFrom(picture.holders, at);
        Holders open = picture.holders;
        for (const PlaceId place : allPlaces()) open[place] = Holder::Us;
        const std::vector<PlaceId> way = *routeBetween(open, at, refuge);
        const auto barrier = std::ranges::find_if(way, [&](PlaceId place) { return picture.holders[place] == Holder::Them; });
        picture.operations.push_back({.kind = BreakOut, .target = *barrier, .team = i});
    }
}

/** One for each place, whoever is missing there. */
void offerRescues(Picture& picture, const std::vector<PlaceId>& places) {
    for (const PlaceId place : places) {
        Operation rescue{.kind = Rescue, .target = place};
        for (const Person& person : picture.people) {
            if (person.whereabouts == Whereabouts::Missing && person.lastSeen == place && picture.day - person.since <= CAN_BE_FOUND) rescue.sought.push_back(person.id);
        }
        if (!rescue.sought.empty()) picture.operations.push_back(rescue);
    }
}

/** A look at the place that least is known about. */
void offerLook(Picture& picture, const std::vector<PlaceId>& places) {
    const auto lastSeen = [&](PlaceId place) {
        const Report* report = newestReport(picture, place);
        return report ? report->day : -1;
    };
    picture.operations.push_back({.kind = Reconnaissance, .target = *std::ranges::min_element(places, {}, lastSeen)});
}

/** What the enemy has there for this kind of fight. */
Force enemyFor(const Truth& truth, const Operation& operation) {
    if (operation.kind == Hold) return *truth.attack->underway;
    Force force = truth.forces[operation.target];
    if (operation.kind == BreakOut || operation.kind == Rescue) force.soldiers = (force.soldiers + 1) / 2; // most of them look the other way
    return force;
}

} // namespace

std::vector<PlaceId> inReach(const Holders& holders) {
    std::vector<PlaceId> places;
    for (const PlaceId place : allPlaces()) {
        const bool canGetThere = std::ranges::any_of(neighboursOf(place), [&](PlaceId next) { return holders[next] == Holder::Us && isSupplied(holders, next); });
        if (holders[place] == Holder::Them && canGetThere) places.push_back(place);
    }
    return places;
}

std::optional<PlaceId> startFor(const Picture& picture, std::size_t team, const Operation& operation) {
    const Holders& holders = picture.holders;
    const PlaceId at = picture.teams[team].at;
    if (operation.team && operation.team != team) return std::nullopt;
    if (operation.kind == Hold) {
        const auto route = routeBetween(holders, at, operation.target);
        const int leader = leaderOf(picture, team);
        const std::size_t reach = IN_TIME + (leader && has(personOf(picture, leader), TraitName::Pathfinder) ? 1 : 0);
        return route && route->size() <= reach ? std::optional(operation.target) : std::nullopt;
    }
    std::optional<PlaceId> start;
    std::size_t shortest = COUNT_OF<PlaceId>;
    for (const PlaceId next : neighboursOf(operation.target)) {
        const auto route = holders[next] == Holder::Us ? routeBetween(holders, at, next) : std::nullopt;
        if (!route || route->size() >= shortest) continue;
        shortest = route->size();
        start = next;
    }
    return start;
}

void offerOperations(Campaign& campaign) {
    Picture& picture = campaign.picture;
    const std::vector<PlaceId> places = inReach(picture.holders);
    const std::vector<Operation> before = std::exchange(picture.operations, {});
    if (campaign.truth.attack && campaign.truth.attack->underway) offerStand(campaign);
    if (picture.last && picture.last->kind == Assault) picture.operations.push_back(*picture.last);
    offerWaysOut(picture);
    offerRescues(picture, places);
    if (picture.tip && std::ranges::find(places, picture.tip->place) != places.end()) picture.operations.push_back({.kind = KillOrCapture, .target = picture.tip->place, .neighbour = neighbourFor(campaign)});

    std::vector<Operation> chosen;
    const auto choose = [&] { chosen.push_back(picture.operations.back()); };
    for (const Operation& old : before) {
        const bool isChoice = std::ranges::find(CHANCES, old.kind, &Chance::kind) != std::end(CHANCES) && old.sought.empty() && !old.isLast;
        if (!isChoice || std::ranges::find(places, old.target) == places.end() || !canBe(picture, old.kind, old.target) || !happens(campaign.truth.rng, STAYS_OPEN)) continue;
        picture.operations.push_back(old);
        choose();
    }
    while (chosen.size() < CHOICES) {
        const std::size_t number = picture.operations.size();
        offerChoice(campaign, places, chosen);
        if (picture.operations.size() == number) break;
        choose();
    }
    offerLook(picture, places);
}

std::optional<BattleOrder> battleOrderOf(const Campaign& campaign) {
    const Picture& picture = campaign.picture;
    if (!picture.sortie) return std::nullopt;
    const Sortie& sortie = *picture.sortie;
    const Operation& operation = sortie.operation;
    BattleOrder order;
    order.kind = operation.kind;
    order.place = operation.target;
    order.phase = picture.phase;
    order.isLast = operation.isLast;
    order.order = operation.order;
    order.seed = sortie.seed;
    order.weather = picture.weather;
    order.isMuddy = picture.isMuddy;
    order.isNight = sortie.isNight;
    for (const int id : sortie.people) {
        order.people.push_back(personOf(picture, id));
        for (const Secret& secret : campaign.truth.secrets) {
            if (secret.person == id) order.people.back().traits.push_back(secret.trait);
        }
        for (const int other : sortie.people) {
            const Tie tie = tieBetween(picture, id, other);
            if (id < other && tie != Tie::None) order.bonds.push_back({id, other, tie});
        }
    }
    order.teamTraits = picture.records[sortie.teams.front()].traits;
    if (sortie.people.front() == picture.commander) order.school = picture.school;
    if (isSupplied(picture.holders, sortie.from)) order.stores = picture.stores;
    else order.stores[Supply::Ammunition] = picture.teams[sortie.teams.front()].flownIn;
    order.fireSupport = picture.fireSupport;
    if (sortie.vehicle) order.vehicle = *std::ranges::find(picture.vehicles, *sortie.vehicle, &Vehicle::id);
    if (operation.kind == Hold) {
        order.allies = picture.garrisons[operation.target].allies;
        order.works = worksOf(picture.garrisons[operation.target].dug);
    }
    if (operation.kind == Assault) order.allies = within(FEWEST_ALONG, picture.garrisons[sortie.from].allies, MOST_ALONG);
    if (operation.isLast) order.allies = std::min(order.allies + MORE_FOR_THE_LAST, MOST_BESIDE_US);
    order.enemy = enemyFor(campaign.truth, operation);
    order.enemyWorks = worksOf(order.enemy.dug);
    order.neighbour = operation.neighbour;
    order.reporter = sortie.reporter;
    for (const int id : operation.sought) {
        const bool isAlive = std::ranges::any_of(campaign.truth.leftBehind, [&](const LeftBehind& lost) { return lost.person == id && lost.isAlive; });
        order.sought.push_back({id, personOf(picture, id).name, isAlive});
    }
    order.isTargetThere = operation.kind == KillOrCapture && campaign.truth.officer == operation.target;
    order.isExpected = isExpected(picture, sortie);
    return order;
}

} // namespace kombat::district
