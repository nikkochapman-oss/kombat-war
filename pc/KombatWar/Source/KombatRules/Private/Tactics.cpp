// How a band fights. Once a round, everybody in it is told what to do. Where the ways come from is written in docs/PC_COMBAT.md.
#include "Commanding.h"

namespace kombat {
namespace {

// Defend
constexpr std::array<double, 6> HOLDS_UNTIL = {.3, .4, .5, .6, .7, .85}; // share of its people lost, by rank from conscripts to the elite
constexpr double WITHOUT_LEADER = .75;  // and the share of that when the leader is gone
constexpr double APART = 14;            // metres between people who fall back to the same place
constexpr double TAKEN_WITHIN = 30;     // an enemy this close to where somebody fell has taken his position
constexpr double OPENS_WITHIN = 150;    // metres at which they give their positions away, unless they are under fire already
constexpr double IN_REACH = 90;         // metres that good soldiers go to take it back

// Probe and assault
constexpr std::size_t PROBE_SIZE = 3;   // people who are sent forward together
constexpr int PATIENCE = 4;             // rounds that an assault waits for others to draw fire
constexpr int ENOUGH_SHOOTERS = 2;      // or until so many enemies have given themselves away
constexpr double TRAILS_BY = 80;        // metres behind them
constexpr double IN_CONTACT = 220, CLOSE_COMBAT = 60; // metres to an enemy
constexpr double LEAD = 50;             // metres that one half gets ahead before it covers the other
constexpr double RUSH = .7;             // factor on the fear of those who move while others fire
constexpr double ONWARD = 35;           // metres that are worth one point to an attacker, who must leave cover to get anywhere
constexpr double MARCHING = 20;         // the same for those who expect nobody
constexpr double IN_COLUMN = 15, WALKING_PACE = 45; // metres that men on foot keep behind a vehicle, and that it drives in a round so as not to lose them
constexpr double UNPREPARED = 60;       // metres within which people fire who meet their first enemy: a column that is ambushed, guards on a quiet night, or a vehicle in the round in which it arrives

// Search
constexpr double PLACES_APART = 30;     // metres between the places that are looked into
constexpr double LOOKS_INTO = 45;       // metres from which nobody who lies there is missed
constexpr double LYING = .4;            // height of a man who lies down, in metres

// Infiltrate
constexpr double UNSEEN = 1.4;          // weight of being noticed
constexpr double CREEPING = 25;         // metres that are worth one point to somebody who has time
constexpr double GATHERED_WITHIN = 30;  // metres
constexpr double ENOUGH_GATHERED = .6;  // share of those who are left
constexpr int HIDES_FOR = 9;            // rounds, and then they strike with whoever is there
constexpr double POINT_BLANK = 30;      // metres at which nobody hopes to stay unseen

} // namespace

std::vector<Point> allPlaces(const Battle& battle) {
    std::vector<Point> places;
    const Area area = areaOf(battle);
    for (double z = area.top + PLACES_APART / 2; z < area.bottom; z += PLACES_APART) {
        for (double x = area.left + PLACES_APART / 2; x < area.right; x += PLACES_APART) places.push_back({x, z});
    }
    return places;
}

bool isFound(const Situation& now, const Unit& unit) { return unit.pressure > 0 || unit.isHurt || isWatched(now, unit, POINT_BLANK); }

namespace {

/** Stages of an attack. For a band that defends, the number of places it has given up. */
enum : std::size_t { WAITING, ATTACKING, SEARCHING };

/** A band while its round is planned. */
struct Council {
    const Situation& now;
    const Band& band;
    BandLog& log;
    std::vector<const Unit*> people; // who is left, in the order in which they came
    std::map<int, Wish>& wishes;

    void begin(std::size_t stage) const {
        log.stage = stage;
        log.since = now.battle.turn;
    }
    int roundsInStage() const { return now.battle.turn - log.since; }
};

// ── What a band knows ──

bool isLed(const Council& council) { return council.people.front()->id == council.log.people.front().id; }

int rankOf(const std::vector<const Unit*>& people) {
    double sum = 0;
    for (const Unit* unit : people) sum += unit->skill;
    return static_cast<int>(math::round(sum / static_cast<double>(people.size())));
}

double averageGap(const std::vector<const Unit*>& people, Point at) {
    double sum = 0;
    for (const Unit* unit : people) sum += gap(*unit, at);
    return sum / static_cast<double>(people.size());
}

/** The enemy whose last known place is nearest to a point. */
const Sighting* nearestSighting(const Memory& memory, Point at, double within) {
    const Sighting* nearest = nullptr;
    for (const auto& [id, sighting] : memory) {
        if (gap(sighting, at) < (nearest ? gap(*nearest, at) : within)) nearest = &sighting;
    }
    return nearest;
}

/** Can he keep the enemy's heads down while others move? */
bool isGunner(const Unit& unit) { return !isSoldier(unit) || weaponOf(kindOf(unit), WeaponId::Pk); }

bool isGood(const Council& council) { return rankOf(council.people) >= SEASONED; }

void attack(const Council& council, Point objective);

// ── Defend ──

Point beside(Point place, std::size_t index, std::size_t count) { return {place.x + (static_cast<double>(index) - static_cast<double>(count - 1) / 2) * APART, place.z}; }

bool mustFallBack(const Council& council) {
    const auto& [now, band, log, people, wishes] = council;
    if (log.stage >= band.places.size()) return false;
    const double nerve = HOLDS_UNTIL.at(static_cast<std::size_t>(rankOf(people) - CONSCRIPT)) * (isLed(council) ? 1 : WITHOUT_LEADER);
    const double lost = 1 - static_cast<double>(people.size()) / static_cast<double>(log.people.size());
    return lost >= nerve + (1 - nerve) * static_cast<double>(log.stage) / static_cast<double>(band.places.size() + 1);
}

/** An enemy in the place of somebody who has fallen, if he is not too strong to be thrown out. */
const Sighting* intruder(const Council& council) {
    const Memory& memory = council.now.memory;
    for (const BandLog::Member& member : council.log.people) {
        if (std::ranges::find(council.people, member.id, &Unit::id) != council.people.end() || averageGap(council.people, member) > IN_REACH) continue;
        const auto strength = static_cast<std::size_t>(std::ranges::count_if(memory, [&](const auto& entry) { return gap(entry.second, member) < TAKEN_WITHIN; }));
        if (strength > 0 && strength < council.people.size()) return nearestSighting(memory, member, TAKEN_WITHIN);
    }
    return nullptr;
}

void defend(const Council& council) {
    const auto& [now, band, log, people, wishes] = council;
    if (now.isEnemyLeaving && isGood(council)) return attack(council, now.battle.goal); // not without a parting shot
    if (mustFallBack(council)) council.begin(log.stage + 1);
    const bool isExpecting = now.firstContact > 0 && now.firstContact < now.battle.turn;
    const bool isFallingBack = log.stage > 0 && council.roundsInStage() == 0;
    const Sighting* target = isGood(council) && !isFallingBack ? intruder(council) : nullptr;
    for (std::size_t i = 0; i < people.size(); i++) {
        const Unit& unit = *people[i];
        Wish wish = ownWish(now, unit);
        wish.prize = 0;
        wish.sharesGround = true;
        const bool isUncalled = unit.isAllied && !now.battle.call; // the battle is the player's, so even a tank waits for the enemy or for a call
        if ((isSoldier(unit) || isUncalled) && unit.pressure == 0) wish.opensWithin = isExpecting ? OPENS_WITHIN : UNPREPARED;
        wish.suppresses = isGunner(unit) && (isFallingBack || target);
        wish.stays = isGunner(unit) && isFallingBack; // the machine guns leave last
        wish.order = wish.suppresses ? 0 : 1;
        if (log.stage > 0) wish.goal = beside(band.places[log.stage - 1], i, people.size());
        else if (!unit.guards) wish.goal = *std::ranges::find(log.people, unit.id, &BandLog::Member::id);
        if (target && !isGunner(unit)) {
            wish.goal = *target;
            wish.fear *= RUSH;
        }
        wishes[unit.id] = wish;
    }
}

// ── Probe ──

/** A few at a time, straight on. The next ones go a round later. */
void probe(const Council& council) {
    const std::size_t sent = PROBE_SIZE * static_cast<std::size_t>(council.roundsInStage() + 1);
    for (std::size_t i = 0; i < council.people.size(); i++) {
        Wish wish = ownWish(council.now, *council.people[i]);
        wish.fear = RECKLESS;
        wish.stride = MARCHING;
        wish.stays = i >= sent;
        council.wishes[council.people[i]->id] = wish;
    }
}

// ── Assault ──

std::vector<const Unit*> peopleOf(const Battle& battle, int side, int number) {
    std::vector<const Unit*> people;
    for (const Unit& unit : battle.units) {
        if (unit.side == side && isFighting(unit) && unit.band == number && !kindOf(unit).air) people.push_back(&unit);
    }
    return people;
}

bool canWait(const Council& council, const std::vector<const Unit*>& vanguard) {
    const auto shooters = std::ranges::count_if(council.now.memory, [&](const auto& entry) { return entry.second.shots > 0; });
    return !vanguard.empty() && council.roundsInStage() < PATIENCE && shooters < ENOUGH_SHOOTERS;
}

/** Keeps out of sight behind those who go first. */
void trail(const Council& council, const std::vector<const Unit*>& vanguard) {
    for (const Unit* unit : council.people) {
        Wish wish = ownWish(council.now, *unit);
        wish.goal = **std::ranges::min_element(vanguard, {}, [&](const Unit* other) { return gap(*other, *unit); });
        wish.standOff = TRAILS_BY;
        wish.prize = 0;
        wish.fear = CAREFUL;
        wish.stealth = UNSEEN / 2;
        council.wishes[unit->id] = wish;
    }
}

/** Two parts of a band that take turns: one covers while the other moves. */
struct Halves {
    std::vector<const Unit*> cover, movers;
};
/** Those with machine guns, or else the first half, cover. */
Halves halvesOf(const std::vector<const Unit*>& people) {
    const auto gunners = static_cast<std::size_t>(std::ranges::count_if(people, [](const Unit* unit) { return isGunner(*unit); }));
    const bool isMixed = gunners > 0 && gunners < people.size();
    Halves halves;
    for (std::size_t i = 0; i < people.size(); i++) (isMixed ? isGunner(*people[i]) : i < people.size() / 2) ? halves.cover.push_back(people[i]) : halves.movers.push_back(people[i]);
    return halves;
}
/** When those who move are well ahead, they change over. */
void changeOver(Halves& halves, Point objective) {
    if (!halves.cover.empty() && averageGap(halves.movers, objective) + LEAD < averageGap(halves.cover, objective)) std::swap(halves.cover, halves.movers);
}

/**
 * Those with machine guns, or half of the band, fire while the others move. When the others are well ahead, they change over.
 * If the enemy leaves, good soldiers go after him. The others take the ground and stay there.
 */
void attack(const Council& council, Point objective) {
    const auto& [now, band, log, people, wishes] = council;
    const Sighting* contact = nullptr;
    for (const Unit* unit : people) {
        if (!contact) contact = nearestSighting(now.memory, *unit, IN_CONTACT);
    }
    if (contact && now.isEnemyLeaving) {
        if (isGood(council)) objective = *contact;
        else contact = nullptr;
    }
    const bool goesTogether = contact && isLed(council) && people.size() > 1;
    Halves halves = halvesOf(people);
    if (goesTogether) changeOver(halves, objective);

    for (const Unit* unit : people) {
        Wish wish = ownWish(now, *unit);
        wish.goal = objective;
        wish.stride = contact ? ONWARD : MARCHING;
        if (gap(objective, now.battle.goal) > 1) wish.prize = 0;
        if (goesTogether) {
            const bool covers = std::ranges::find(halves.cover, unit) != halves.cover.end();
            wish.suppresses = covers;
            wish.stays = covers && isWatched(now, *unit, IN_CONTACT);
            wish.screens = !covers;
            wish.order = covers ? 0 : 1;
            if (!covers) wish.fear *= RUSH;
            if (const Sighting* foe = nearestSighting(now.memory, *unit, CLOSE_COMBAT); foe && !covers) wish.goal = *foe;
        }
        wishes[unit->id] = wish;
    }
}

Point objectiveOf(const Council& council) { return council.band.places.empty() ? Point(council.now.battle.goal) : council.band.places.front(); }

void assault(const Council& council) {
    if (council.log.stage == WAITING) {
        const std::vector<const Unit*> vanguard = council.band.behind ? peopleOf(council.now.battle, council.people.front()->side, council.band.behind) : std::vector<const Unit*>{};
        if (canWait(council, vanguard)) return trail(council, vanguard);
        council.begin(ATTACKING);
    }
    attack(council, objectiveOf(council));
}

// ── Column ──

void march(const Council& council) {
    const auto& [now, band, log, people, wishes] = council;
    if (now.firstContact > 0 || people.size() < log.people.size()) log.stage = ATTACKING;
    if (log.stage == ATTACKING) return attack(council, objectiveOf(council));
    const auto lead = std::ranges::find_if(people, [](const Unit* unit) { return !isSoldier(*unit); });
    const Unit& first = lead == people.end() ? *people.front() : **lead;
    const Point objective = objectiveOf(council);
    const double pace = std::min(1.0, WALKING_PACE / std::max(1.0, gap(first, objective)));
    const Point next = {first.x + (objective.x - first.x) * pace, first.z + (objective.z - first.z) * pace};
    for (const Unit* unit : people) {
        Wish wish = ownWish(now, *unit);
        wish.goal = unit == &first ? next : Point(first);
        wish.standOff = unit == &first ? 0 : IN_COLUMN;
        wish.stride = MARCHING;
        wish.opensWithin = UNPREPARED;
        wish.prize = 0;
        wish.order = unit == &first ? 0 : 1;
        wishes[unit->id] = wish;
    }
}

// ── Search ──

/** Has one of them reached the place that the battle is about, and has his side held it for longer than would win it? Then the last of the enemy must be hiding somewhere. */
bool isSearching(const Council& council) {
    const Battle& battle = council.now.battle;
    const auto side = static_cast<std::size_t>(council.people.front()->side);
    const bool isAttacker = council.band.places.empty() && (council.band.way == Way::Probe || council.band.way == Way::Assault || council.band.way == Way::Column);
    if (!isAttacker || council.log.stage == SEARCHING) return isAttacker;
    return battle.hold[side] > battle.goal.win[side] && std::ranges::any_of(council.people, [&](const Unit* unit) { return gap(*unit, battle.goal) < battle.goal.r; });
}

/** The place nearest on foot into which nobody has looked yet. After the last one it begins again. */
std::optional<Point> nextPlace(const Council& council, const Unit& first) {
    const Battle& battle = council.now.battle;
    std::vector<Point>& places = council.log.unsearched;
    const auto hasLooked = [&](Point place) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == first.side && isFighting(unit) && gap(unit, place) < LOOKS_INTO && clear(battle, unit, eyeOf(unit), place, LYING); });
    };
    const Reach reach = flood(battle, first, MW + MH);
    const auto cannotBeSearched = [&](Point place) { return reach.cost[cellAt(place)] >= NO_WAY || hasLooked(place); };
    if (std::erase_if(places, cannotBeSearched); places.empty()) {
        places = allPlaces(battle);
        std::erase_if(places, cannotBeSearched);
    }
    const auto nearest = std::ranges::min_element(places, {}, [&](Point place) { return reach.cost[cellAt(place)]; });
    return nearest == places.end() ? std::nullopt : std::optional(*nearest);
}

/** Good soldiers go by halves, and one half always covers the other. The others are sent three at a time, straight on. Whoever does not go keeps watch where he is. */
void search(const Council& council) {
    const auto& [now, band, log, people, wishes] = council;
    if (log.stage != SEARCHING) council.begin(SEARCHING);
    for (const Unit* unit : people) {
        if (const Sighting* found = nearestSighting(now.memory, *unit, IN_CONTACT)) return attack(council, *found);
    }
    Halves halves = halvesOf(people);
    const std::optional<Point> place = nextPlace(council, *halves.movers.front());
    if (place && isGood(council)) changeOver(halves, *place);
    if (!isGood(council) && halves.movers.size() > PROBE_SIZE) halves.movers.resize(PROBE_SIZE);
    for (const Unit* unit : people) {
        Wish wish = ownWish(now, *unit);
        wish.goal = place.value_or(*unit);
        wish.prize = 0;
        wish.stride = MARCHING;
        wish.stays = std::ranges::find(halves.movers, unit) == halves.movers.end();
        wish.sharesGround = wish.stays;
        wish.order = wish.stays ? 0 : 1;
        wishes[unit->id] = wish;
    }
}

// ── Infiltrate ──

void infiltrate(const Council& council) {
    const auto& [now, band, log, people, wishes] = council;
    const Point meeting = band.places.front();
    const auto gathered = std::ranges::count_if(people, [&](const Unit* unit) { return gap(*unit, meeting) < GATHERED_WITHIN; });
    const bool isReady = static_cast<double>(gathered) >= ENOUGH_GATHERED * static_cast<double>(people.size()) || council.roundsInStage() >= HIDES_FOR;
    if (log.stage == WAITING && isReady) council.begin(ATTACKING);
    if (log.stage == ATTACKING) return attack(council, now.battle.goal);
    for (const Unit* unit : people) {
        Wish wish = ownWish(now, *unit);
        wish.goal = meeting;
        wish.standOff = GATHERED_WITHIN / 2;
        wish.prize = 0;
        wish.fear = CAREFUL;
        wish.stealth = UNSEEN;
        wish.stride = CREEPING;
        wish.isQuiet = !isFound(now, *unit);
        wishes[unit->id] = wish;
    }
}

// ── Withdraw ──

/** To where the plan says, or whoever is beaten to where he came from. */
void withdraw(const Council& council) {
    for (const Unit* unit : council.people) {
        Wish wish = ownWish(council.now, *unit);
        wish.goal = council.band.way == Way::Withdraw ? council.band.places.front() : *std::ranges::find(council.log.people, unit->id, &BandLog::Member::id);
        wish.prize = 0;
        wish.stride = MARCHING;
        wish.suppresses = isGunner(*unit);
        wish.screens = true;
        wish.order = wish.suppresses ? 0 : 1;
        council.wishes[unit->id] = wish;
    }
}

// ── Follow ──

constexpr double NEAR_ENOUGH = 8; // metres from the place behind them where he wants to be

void follow(const Council& council) {
    const std::list<Unit>& units = council.now.battle.units;
    const auto ahead = std::ranges::find_if(units, isOurs);
    const double edge = areaOf(council.now.battle).bottom;
    for (const Unit* unit : council.people) {
        Wish wish = ownWish(council.now, *unit);
        wish.goal = ahead == units.end() ? Point(*unit) : Point{ahead->x, std::min(ahead->z + council.band.apart, edge)};
        wish.standOff = NEAR_ENOUGH;
        wish.prize = 0;
        wish.fear = CAREFUL;
        council.wishes[unit->id] = wish;
    }
}

// ── Everybody ──

constexpr int CALLED = 0; // number of the band of allies who follow a call

/** What the player has called his allies to do. */
Band bandFor(const Call& call) { return {call.kind == Call::Push ? Way::Assault : Way::Defend, {call.at}}; }

void fight(const Council& council) {
    if (council.people.front()->side == 1 && hasBroken(council.now.battle)) return withdraw(council);
    if (isSearching(council)) return search(council);
    switch (council.band.way) {
        case Way::Straight: return;
        case Way::Defend: return defend(council);
        case Way::Assault: return assault(council);
        case Way::Column: return march(council);
        case Way::Probe: return probe(council);
        case Way::Infiltrate: return infiltrate(council);
        case Way::Fly: return planFlights(council.now, council.people, council.log, council.wishes);
        case Way::Withdraw: return withdraw(council);
        case Way::Follow: return follow(council);
    }
}

/** Who fights in which band, by its number. */
std::map<int, std::vector<const Unit*>> musterBands(const Battle& battle, int side) {
    std::map<int, std::vector<const Unit*>> bands;
    for (const Unit& unit : battle.units) {
        if (unit.side != side || !isFighting(unit) || kindOf(unit).air) continue;
        if (unit.isAllied && !unit.isUnarmed && battle.call) bands[CALLED].push_back(&unit);
        else if (unit.band) bands[unit.band].push_back(&unit);
    }
    return bands;
}

} // namespace

void planBands(const Situation& now, int side, std::map<int, BandLog>& logs, std::map<int, Wish>& wishes) {
    const Battle& battle = now.battle;
    for (auto& [number, people] : musterBands(battle, side)) {
        const Band band = number == CALLED ? bandFor(*battle.call) : battle.plan->bands[static_cast<std::size_t>(number - 1)];
        BandLog& log = logs[number];
        if (log.plannedFor == battle.turn) continue;
        if (number == CALLED) log.stage = 1; // to the place at once, with nobody left behind to cover
        const bool isNew = number != CALLED && log.plannedFor == 0;
        if (isNew) log.since = battle.turn;
        log.plannedFor = battle.turn;
        for (const Unit* unit : people) {
            if (std::ranges::find(log.people, unit->id, &BandLog::Member::id) == log.people.end()) log.people.push_back({*unit, unit->id});
        }
        const Council council{now, band, log, std::move(people), wishes};
        fight(council);
        for (const Unit* unit : council.people) {
            if (isNew && !isSoldier(*unit) && band.way != Way::Straight) wishes[unit->id].opensWithin = UNPREPARED;
        }
    }
}

} // namespace kombat
