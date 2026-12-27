// How a drone team fights. One of them looks from above, all the time. The others launch only when he, or anybody else, has found
// something worth a drone. An attack takes three rounds: up, close to the place, and down on whoever can still be seen there. That
// is how long the other side has to hear it, hide, or shoot.
#include "Commanding.h"

namespace kombat {
namespace {

constexpr double WATCHES_FROM = 150;    // metres that the one who looks keeps from the people whom he watches
constexpr double LOOKS_INTO = 110;      // metres from which a place is searched well enough from above
constexpr double WAITS_AT = 100;        // metres from the target at which an attack drone waits for a round
constexpr double SEARCHES_AT = 60;      // and from where it looks for somebody who has gone out of sight
constexpr double GROUP = 15;            // metres within which people make one target
constexpr int FRESH = 1;                // rounds after which nobody launches at an old sighting any more
constexpr int LURKS = 3;                // rounds that it stays over a place where nobody shows himself
constexpr int PAUSE = 3;                 // rounds between the end of one attack and the next launch: a drone has to be made ready, and a warhead fitted
constexpr double HARDLY_ANY = 5;         // metres that are not worth a move
constexpr double WORTH_A_DRONE = .2, WORTH_THE_LAST = .4; // people whom a strike has to put down on average, and for the last one of a pilot

/** A place this many metres from another one, on the side of `towards`. */
Point shortOf(Point place, Point towards, double metres) {
    const double distance = std::max(1.0, gap(place, towards)), share = std::min(1.0, metres / distance);
    return {place.x + (towards.x - place.x) * share, place.z + (towards.z - place.z) * share};
}

const Sighting* sightingNear(const Memory& memory, Point at, double within) {
    const Sighting* nearest = nullptr;
    for (const auto& [id, sighting] : memory) {
        if (gap(sighting, at) < (nearest ? gap(*nearest, at) : within)) nearest = &sighting;
    }
    return nearest;
}

/** Where the one who looks should be: in sight of the people he knows of, or over the next place that nobody has looked at. */
Point lookoutFor(const Situation& now, const Unit& drone, const Unit& pilot, BandLog& log) {
    const Battle& battle = now.battle;
    if (const Sighting* known = sightingNear(now.memory, drone, MW + MH)) return shortOf(*known, drone, WATCHES_FROM);
    const auto hasLooked = [&](Point place) { return gap(drone, place) < LOOKS_INTO && clear(battle, drone, eyeOf(drone), place, 1); };
    if (std::erase_if(log.unsearched, hasLooked); log.unsearched.empty()) {
        log.unsearched = allPlaces(battle);
        std::erase_if(log.unsearched, hasLooked);
    }
    const auto next = std::ranges::min_element(log.unsearched, {}, [&](Point place) { return gap(place, battle.goal) + gap(place, drone) / 2; });
    return next == log.unsearched.end() ? Point(drone) : shortOf(*next, pilot, LOOKS_INTO * .8);
}

/** The people most worth a drone whom somebody has just seen, and after whom no other one is. */
const Sighting* quarryFor(const Situation& now, const BandLog& log) {
    const Sighting* best = nullptr;
    double most = 0;
    for (const auto& [id, sighting] : now.memory) {
        const bool isHunted = std::ranges::any_of(log.flights, [&](const auto& flight) { return gap(flight.second.quarry, sighting) < GROUP; });
        if (isHunted || now.battle.turn - sighting.turn > FRESH) continue;
        const auto together = std::ranges::count_if(now.memory, [&](const auto& other) { return gap(other.second, sighting) < GROUP; });
        const double worth = static_cast<double>(together) + .5 * sighting.shots;
        if (worth <= most) continue;
        most = worth;
        best = &sighting;
    }
    return best;
}

/** What an attack drone does that has been in the air since an earlier round. */
Wish attackWish(const Situation& now, const Unit& pilot, BandLog::Flight& flight) {
    const int rounds = now.battle.turn - flight.since;
    if (const Sighting* seen = sightingNear(now.memory, flight.quarry, WAITS_AT)) flight.quarry = *seen;
    Wish wish;
    wish.goal = shortOf(flight.quarry, pilot, rounds > 1 ? SEARCHES_AT : WAITS_AT);
    wish.strikes = rounds > 1;
    wish.strikesFor = pilot.drones > 0 ? WORTH_A_DRONE : WORTH_THE_LAST;
    wish.goesHome = rounds > LURKS;
    return wish;
}

/** An enemy, and how many people a drone would put down on average if it dived on him. */
struct Strike {
    const Unit* target = nullptr;
    double promise = 0;
};
Strike bestStrike(const Situation& now, const Unit& drone) {
    const Weapon& warhead = kindOf(drone).weapons[0];
    Strike best;
    for (const Unit* foe : now.foes) {
        const Expected expected = expectedResult(now.battle, drone, warhead, *foe, &now.known);
        if (kindOf(*foe).air || expected.why != Refusal::Allowed) continue;
        double promise = 0;
        for (const Harm& harm : expected.foes) promise += *expected.p * harm.amount;
        for (const Harm& harm : expected.own) promise -= harm.amount;
        if (promise > best.promise) best = {foe, promise};
    }
    return best;
}

} // namespace

bool isOfDroneTeam(const Battle& battle, const Unit& drone) {
    const Unit* pilot = pilotOf(battle, drone);
    return pilot && battle.plan && pilot->band > 0 && battle.plan->bands[static_cast<std::size_t>(pilot->band - 1)].way == Way::Fly;
}

void planFlights(const Situation& now, const std::vector<const Unit*>& people, BandLog& log, std::map<int, Wish>& wishes) {
    for (const Unit* pilot : people) {
        const Unit* drone = droneOf(now.battle, *pilot);
        const bool isLookout = pilot->flies && kindOf(*pilot->flies).weapons.empty();
        if (drone) wishes[drone->id] = isLookout ? Wish{.goal = lookoutFor(now, *drone, *pilot, log)} : attackWish(now, *pilot, log.flights[pilot->id]);
        else if (log.flights.erase(pilot->id)) log.readyIn[pilot->id] = now.battle.turn + PAUSE - 1; // it has struck in the last round, or come home

        const Sighting* quarry = drone || isLookout || log.readyIn[pilot->id] > now.battle.turn ? nullptr : quarryFor(now, log);
        if (quarry) log.flights[pilot->id] = {*quarry, now.battle.turn};
        Wish wish = ownWish(now, *pilot);
        wish.stays = true;
        wish.isQuiet = !isFound(now, *pilot);
        wish.launches = isLookout || quarry;
        wishes[pilot->id] = wish;
    }
}

std::optional<Outcome> flyAsTold(const Situation& now, Unit& drone) {
    const auto told = now.wishes.find(drone.id);
    if (told == now.wishes.end()) return std::nullopt; // it has only just taken off
    const Wish& wish = told->second;
    if (wish.strikes) {
        const auto [target, promise] = bestStrike(now, drone);
        if (promise > wish.strikesFor) return doFire(now.battle, drone, kindOf(drone).weapons[0], *target);
    }
    if (wish.goesHome) {
        if (auto outcome = doRecall(now.battle, drone)) return outcome;
    }
    const Point next = shortOf(drone, wish.goal, drone.left * .95);
    return drone.moved || gap(drone, next) < HARDLY_ANY ? std::nullopt : doMove(now.battle, drone, next);
}

} // namespace kombat
