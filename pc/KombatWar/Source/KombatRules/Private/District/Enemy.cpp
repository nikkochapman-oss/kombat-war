// What the enemy does on the map. He knows his own troops and what the ground is worth, not where our teams are.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int MOST_SOLDIERS = 24;                 // at one place, and in one attack
constexpr int LEFT_TO_GUARD = 3;                  // soldiers who stay when the others attack
constexpr int TOO_FEW = 6;                        // to attack with
constexpr int FOR_THE_LAST_ATTACK = 40;           // soldiers he brings together, if he has them
constexpr int MOST_VEHICLES = 4, MOST_DRONES = 6; // in that attack
constexpr int QUIET_FOR = 2;                      // days without a fight before he digs again
constexpr int HOME_LOST = -10, HOME_FREE = 15;    // morale of those who grew up there
constexpr int WORKS_FACE_WRONG = 2;               // so whoever takes a place can use only half of them
constexpr int LEAVES_ALONE = 5;                   // days after which a place counts as left alone
constexpr int GETS_BETTER = 15;                   // percent chance a night there

/** How he fights in a phase of the war. */
struct Style {
    int soldiersLow = 0, soldiersHigh = 0;        // at a place, before its worth is counted
    int vehicles = 0, drones = 0, guns = 0;       // the most at a place, and the chance in percent that there is artillery
    int dug = 0;                                  // at most, in the beginning
    int growth = 0;                               // soldiers who come up every night, in the whole district
    int restLow = 0, restHigh = 0;                // days between two attacks
    std::array<int, 4> skills{};                  // how many of conscripts, reservists, regulars and seasoned soldiers
};
constexpr EnumArray<Phase, Style> STYLES = {{{
    {8, 12, 3, 0, 40, 15, 6, 1, 3, {40, 30, 25, 5}},
    {7, 11, 1, 2, 50, 110, 5, 1, 3, {40, 30, 20, 10}},
    {5, 9, 1, 3, 35, 110, 5, 1, 3, {45, 25, 15, 15}},
}}};

const Style& styleOf(const Campaign& campaign) { return STYLES[campaign.picture.phase]; }

bool isHis(const Campaign& campaign, PlaceId place) { return campaign.picture.holders[place] == Holder::Them; }
bool isHisAndSupplied(const Campaign& campaign, PlaceId place) { return isHis(campaign, place) && isSupplied(campaign.picture.holders, place); }

void addSoldiers(Force& force, int number) { force.soldiers = within(0, force.soldiers + number, std::max(MOST_SOLDIERS, force.soldiers)); }

/** Two forces become one. The better soldiers set the tone if there are more of them. */
void join(Force& force, const Force& other) {
    if (other.soldiers > force.soldiers) force.skill = other.skill;
    addSoldiers(force, other.soldiers);
    force.vehicles += other.vehicles;
    force.drones += other.drones;
    force.hasGuns |= other.hasGuns;
}

/** Without a way back nothing arrives, and people leave. */
void starve(Campaign& campaign) {
    for (const PlaceId place : allPlaces()) {
        if (!isHis(campaign, place) || isSupplied(campaign.picture.holders, place)) continue;
        Force& force = campaign.truth.forces[place];
        addSoldiers(force, -1 - force.soldiers / 6);
        force.drones = 0;
        force.hasGuns = false;
    }
}

/** New troops go where he plans something, and where nobody has bothered him for a while. The more places he is left alone at, the more of them come, and the better they get. */
void reinforce(Campaign& campaign) {
    Truth& truth = campaign.truth;
    std::vector<PlaceId> places;
    std::vector<int> weights;
    for (const PlaceId place : allPlaces()) {
        if (!isHisAndSupplied(campaign, place)) continue;
        places.push_back(place);
        weights.push_back(1 + within(0, campaign.picture.day - truth.disturbed[place], LEAVES_ALONE) + (truth.attack && truth.attack->from == place ? LEAVES_ALONE : 0));
    }
    const Style& style = styleOf(campaign);
    int growth = style.growth;
    for (const PlaceId place : places) {
        if (campaign.picture.day - truth.disturbed[place] < LEAVES_ALONE) continue;
        growth++;
        Force& force = truth.forces[place];
        if (force.skill < SEASONED && happens(truth.rng, GETS_BETTER)) force.skill++;
    }
    for (int i = 0; i < growth; i++) addSoldiers(truth.forces[places[pickByWeight(truth.rng, weights)]], 1);
    Force& lucky = truth.forces[places[pickByWeight(truth.rng, weights)]];
    if (lucky.drones < style.drones) lucky.drones++;
    else if (lucky.vehicles < style.vehicles) lucky.vehicles++;
    else lucky.hasGuns = true;
}

/** Whoever is left in peace digs. */
void digIn(Campaign& campaign) {
    for (const PlaceId place : allPlaces()) {
        Force& force = campaign.truth.forces[place];
        const bool isQuiet = campaign.picture.day - campaign.truth.disturbed[place] >= QUIET_FOR;
        if (isHis(campaign, place) && isQuiet) force.dug = std::min(WELL_DUG, force.dug + force.soldiers);
    }
}

void thinkOfAnAttack(Campaign& campaign) {
    Truth& truth = campaign.truth;
    const Holders& holders = campaign.picture.holders;
    std::optional<std::pair<PlaceId, PlaceId>> best;
    int bestScore = 0;
    for (const PlaceId from : allPlaces()) {
        if (!isHisAndSupplied(campaign, from)) continue;
        for (const PlaceId target : neighboursOf(from)) {
            if (holders[target] != Holder::Us || isSource(target)) continue;
            const bool wasHis = placeOf(target).start == Holder::Them;
            const int score = placeOf(target).worth * 3 + truth.forces[from].soldiers + (wasHis ? 5 : 0) + between(truth.rng, 0, 10);
            if (score <= bestScore) continue;
            bestScore = score;
            best = {from, target};
        }
    }
    if (best) planAttack(campaign, best->first, best->second, campaign.picture.day + between(truth.rng, 2, 4));
}

/** Does the attack still make sense? Raids and lost ground can put an end to it. */
bool isPossible(const Campaign& campaign, const Attack& attack) { return isHis(campaign, attack.from) && !isHis(campaign, attack.target) && (campaign.picture.last || campaign.truth.forces[attack.from].soldiers >= TOO_FEW); }

} // namespace

Force freshForce(std::uint32_t& rng, Phase phase, PlaceId place) {
    const Style& style = STYLES[phase];
    Force force;
    force.soldiers = between(rng, style.soldiersLow, style.soldiersHigh) + placeOf(place).worth;
    force.skill = CONSCRIPT + static_cast<int>(pickByWeight(rng, style.skills));
    force.vehicles = between(rng, 0, style.vehicles);
    force.drones = between(rng, 0, style.drones);
    force.hasGuns = happens(rng, style.guns);
    force.dug = between(rng, 0, style.dug);
    return force;
}

int mightOf(const Force& force) {
    const int each = 10 + 2 * force.skill;
    return force.soldiers * each * (10 + 2 * static_cast<int>(worksOf(force.dug))) / 10 + force.vehicles * 25 + force.drones * 12 + (force.hasGuns ? 25 : 0);
}

void giveUpAttack(Campaign& campaign) {
    const Style& style = styleOf(campaign);
    campaign.truth.attack.reset();
    campaign.truth.nextPlan = campaign.picture.day + between(campaign.truth.rng, style.restLow, style.restHigh);
}

void take(Campaign& campaign, PlaceId place) {
    Truth& truth = campaign.truth;
    Holders& holders = campaign.picture.holders;
    const Force left = std::exchange(truth.forces[place], {});
    holders[place] = Holder::Us;
    campaign.picture.garrisons[place] = {.dug = left.dug / WORKS_FACE_WRONG};
    cheerLocals(campaign.picture, place, HOME_FREE);
    if (truth.attack && truth.attack->from == place) giveUpAttack(campaign);
    if (truth.officer == place) truth.officer = sourceOf(Holder::Them);
    for (const PlaceId next : neighboursOf(place)) {
        if (!isHisAndSupplied(campaign, next)) continue;
        join(truth.forces[next], left);
        return;
    }
}

void lose(Campaign& campaign, PlaceId place, Force attackers) {
    attackers.dug = campaign.picture.garrisons[place].dug / WORKS_FACE_WRONG;
    campaign.picture.holders[place] = Holder::Them;
    campaign.picture.garrisons[place] = {};
    campaign.truth.forces[place] = attackers;
    campaign.picture.news.push_back({.kind = NewsKind::PlaceLost, .place = place});
    cheerLocals(campaign.picture, place, HOME_LOST);
    fallBack(campaign, place);
    checkHeadquarters(campaign);
    giveUpAttack(campaign);
}

void repel(Campaign& campaign) {
    const Attack attack = *campaign.truth.attack;
    if (isHis(campaign, attack.from)) join(campaign.truth.forces[attack.from], *attack.underway);
    campaign.picture.garrisons[attack.target].stood++;
    giveUpAttack(campaign);
}

void planAttack(Campaign& campaign, PlaceId from, PlaceId target, int day) {
    Truth& truth = campaign.truth;
    for (const PlaceId near : neighboursOf(from)) {
        if (!isHisAndSupplied(campaign, near)) continue;
        const int number = std::min(truth.forces[near].soldiers / 3, MOST_SOLDIERS - truth.forces[from].soldiers);
        addSoldiers(truth.forces[near], -number);
        addSoldiers(truth.forces[from], number);
    }
    truth.attack = Attack{from, target, day, 0, {}};
}

PlaceId planLastAttack(Campaign& campaign, int day) {
    const Holders& holders = campaign.picture.holders;
    std::optional<PlaceId> target; // the best that we have left, headquarters only if there is nothing else
    for (const PlaceId place : allPlaces()) {
        if (holders[place] != Holder::Us || !isAtFront(holders, place) || !isSupplied(holders, place)) continue;
        if (!target || isSource(*target) || (!isSource(place) && placeOf(place).worth > placeOf(*target).worth)) target = place;
    }
    std::vector<PlaceId> around;
    std::ranges::copy_if(neighboursOf(*target), std::back_inserter(around), [&](PlaceId place) { return isHis(campaign, place); });
    const PlaceId from = *std::ranges::max_element(around, {}, [&](PlaceId place) { return campaign.truth.forces[place].soldiers; });
    planAttack(campaign, from, *target, day);
    Force& force = campaign.truth.forces[from];
    for (const PlaceId place : allPlaces()) { // whatever he still has, and no more than that
        if (place == from || !isHisAndSupplied(campaign, place)) continue;
        Force& other = campaign.truth.forces[place];
        const int number = within(0, other.soldiers - LEFT_TO_GUARD, FOR_THE_LAST_ATTACK - force.soldiers);
        other.soldiers -= number;
        force.soldiers += number;
        force.vehicles += std::exchange(other.vehicles, 0);
        force.drones += std::exchange(other.drones, 0);
        force.hasGuns |= other.hasGuns;
        if (number) force.skill = std::max(force.skill, other.skill);
    }
    force.vehicles = std::min(force.vehicles, MOST_VEHICLES);
    force.drones = std::min(force.drones, MOST_DRONES);
    return *target;
}

void plotAtNight(Campaign& campaign) {
    Truth& truth = campaign.truth;
    starve(campaign);
    reinforce(campaign);
    digIn(campaign);
    if (truth.attack && !isPossible(campaign, *truth.attack)) giveUpAttack(campaign);
    if (!truth.attack && !campaign.picture.last && campaign.picture.day >= truth.nextPlan) thinkOfAnAttack(campaign);
    std::vector<PlaceId> beds;
    for (const PlaceId near : neighboursOf(truth.officer)) {
        if (isHisAndSupplied(campaign, near)) beds.push_back(near);
    }
    if (!beds.empty() && happens(truth.rng, 25)) truth.officer = pick(truth.rng, beds);
}

void beginAttack(Campaign& campaign) {
    std::optional<Attack>& attack = campaign.truth.attack;
    const Picture& picture = campaign.picture;
    if (!attack) return;
    const bool slipsThroughFog = picture.phase == Phase::SmallGroups && picture.weather == Weather::Fog;
    if (picture.day < attack->day - (slipsThroughFog ? 1 : 0)) return;
    Force& home = campaign.truth.forces[attack->from];
    attack->underway = home;
    attack->underway->soldiers = std::max(1, home.soldiers - LEFT_TO_GUARD);
    attack->underway->dug = 0;
    home.soldiers -= std::min(home.soldiers, attack->underway->soldiers);
    home.vehicles = home.drones = 0;
    campaign.truth.disturbed[attack->from] = picture.day;
}

void pushOn(Campaign& campaign, PlaceId from) {
    std::optional<PlaceId> target;
    for (const PlaceId next : neighboursOf(from)) {
        if (isHis(campaign, next) || isSource(next)) continue;
        if (!target || placeOf(next).worth > placeOf(*target).worth) target = next;
    }
    if (target) planAttack(campaign, from, *target, campaign.picture.day + 2);
}

bool settleWithoutUs(Campaign& campaign) {
    const Attack attack = *campaign.truth.attack;
    Garrison& garrison = campaign.picture.garrisons[attack.target];
    const int attackers = mightOf(*attack.underway), defenders = garrison.allies * (15 + 3 * static_cast<int>(worksOf(garrison.dug)));
    campaign.truth.decisive++;
    if (happens(campaign.truth.rng, defenders * 100 / (attackers + defenders))) {
        garrison.allies -= garrison.allies / 4;
        addSoldiers(*campaign.truth.attack->underway, -attack.underway->soldiers / 3);
        repel(campaign);
        campaign.picture.news.push_back({.kind = NewsKind::AlliesHeld, .place = attack.target});
        return true;
    }
    Force victors = *attack.underway;
    addSoldiers(victors, -garrison.allies / 3);
    lose(campaign, attack.target, victors);
    return false;
}

} // namespace kombat::district
