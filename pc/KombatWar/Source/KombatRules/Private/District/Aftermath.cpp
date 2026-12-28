// What a battle leaves behind: people, ground, prisoners, and what brigade makes of it.
#include "Internals.h"

namespace kombat::district {
namespace {

using enum OperationKind;

constexpr int FIGHT_TIRES = 35, NIGHT_IS_HOME = 20, WOUND_TIRES = 25; // NIGHT_IS_HOME: a night battle, for a team that owns the night
constexpr int PRICE_OF_A_LIFE = 3;                 // standing lost with each of the dead
constexpr int TOO_MANY = 3;                        // enemies for each of ours who is still standing
constexpr int NEARLY_DONE = 75;                    // percent
constexpr int SAVED_A_LOST_PLACE = 10, DID_AS_ORDERED = 3, STAYED_FOR_NOTHING = 6; // standing, when brigade had written the place off
constexpr int MEETS_SOMEBODY = 20;                 // percent, after an operation that went well
constexpr int FOUND_BY_SCROUNGER = 2;              // M72

const Fared* findFared(const BattleResult& result, int id) {
    const auto fared = std::ranges::find(result.people, id, &Fared::id);
    return fared == result.people.end() ? nullptr : &*fared;
}

bool isAboutThis(const Sortie& sortie, const BattleResult& result) {
    const auto wasThere = [&](int id) { return std::ranges::find(sortie.operation.sought, id) != sortie.operation.sought.end() || std::ranges::find(sortie.people, id) != sortie.people.end(); };
    return std::ranges::all_of(result.people, [&](const Fared& fared) { return wasThere(fared.id) && (!fared.savedBy || wasThere(*fared.savedBy)); })
        && std::ranges::all_of(result.incidents, [&](const Incident& incident) { return wasThere(incident.by) && wasThere(incident.to); });
}

/** What became of one of our people. */
void bringHome(Campaign& campaign, const Fared& fared, PlaceId place) {
    Picture& picture = campaign.picture;
    Person& person = personIn(picture, fared.id);
    switch (fared.fate) {
        case Fate::Unhurt: break;
        case Fate::LightWound:
            tire(person, WOUND_TIRES);
            cheer(person, -4);
            break;
        case Fate::SeriousWound:
            sendToHospital(campaign, person, place);
            break;
        case Fate::Crippled:
            send(picture, person, Whereabouts::WentHome, place);
            break;
        case Fate::Dead:
            bury(campaign, person, place, fared.isBroughtOut);
            break;
        case Fate::Missing:
            send(picture, person, Whereabouts::Missing, place);
            campaign.truth.leftBehind.push_back({fared.id, fared.isAlive});
            break;
    }
}

/** Somebody who was missing has been reached, dead or alive. If he is dead, he fell on the day he was lost. */
void bringBack(Campaign& campaign, const Fared& fared, PlaceId place) {
    if (fared.fate == Fate::Missing) return;
    Person& person = personIn(campaign.picture, fared.id);
    const bool isDead = fared.fate == Fate::Dead;
    const int lostOn = person.since;
    std::erase_if(campaign.truth.leftBehind, [&](const LeftBehind& lost) { return lost.person == fared.id; });
    send(campaign.picture, person, Whereabouts::Ready);
    bringHome(campaign, fared, place);
    if (isDead) person.since = lostOn;
    campaign.picture.news.push_back({.kind = isDead ? NewsKind::FoundDead : NewsKind::CameBack, .person = fared.id});
}

/** Those who fought tire, and take heart or lose it. */
void harden(Picture& picture, const Sortie& sortie, bool isWon) {
    const bool wasBig = isBig(sortie.operation.kind);
    for (const int id : sortie.people) {
        Person& person = personIn(picture, id);
        tire(person, sortie.isNight && has(picture, sortie.teams.front(), TeamTrait::OwnsTheNight) ? NIGHT_IS_HOME : FIGHT_TIRES);
        cheer(person, isWon ? (wasBig ? 8 : 5) : -6);
    }
    Person& leader = personIn(picture, sortie.people.front());
    leader.leadership = std::min(100, leader.leadership + (isWon ? 4 : 2));
}

/** He needs longer to get ready. Not so for the last attack, or it could be put off for ever. */
void postponeAttack(Campaign& campaign, int days) {
    if (!campaign.picture.last) campaign.truth.attack->day += days;
}

/** What a raid is for: the most dangerous thing he has there. */
void wreck(Force& force) {
    if (force.hasGuns) force.hasGuns = false;
    else if (force.drones) force.drones = 0;
    else force.vehicles = 0;
}

void succeed(Campaign& campaign, const Sortie& sortie, const BattleResult& result) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    const PlaceId place = sortie.operation.target;
    switch (sortie.operation.kind) {
        case Assault:
            take(campaign, place);
            std::erase_if(picture.operations, [&](const Operation& other) { return other.target == place; }); // nothing is left to do there
            for (const std::size_t team : sortie.teams) picture.teams[team].at = place;
            break;
        case Hold:
            repel(campaign);
            break;
        case Raid:
            wreck(truth.forces[place]);
            alarm(campaign, place);
            if (truth.attack && truth.attack->from == place) postponeAttack(campaign, 2);
            break;
        case Snatch:
            alarm(campaign, place);
            warn(campaign, Source::Battle); // papers and radios
            reportOn(campaign, place, Source::Battle, 100, picture.day);
            break;
        case Reconnaissance:
            reportOn(campaign, place, Source::Scouts, 100, picture.day);
            if (truth.attack && truth.attack->from == place) warn(campaign, Source::Scouts, 2);
            break;
        case KillOrCapture:
            if (result.target != TargetFate::Killed && result.target != TargetFate::Captured) break;
            truth.officer = sourceOf(Holder::Them); // another one takes over
            alarm(campaign, place);
            loseHeart(campaign, place);
            if (truth.attack) postponeAttack(campaign, 3);
            break;
        case BreakOut:
            for (const std::size_t team : sortie.teams) picture.teams[team].at = refugeFrom(picture.holders, picture.teams[team].at);
            break;
        case Rescue: break;
    }
}

/** What the enemy has lost, whoever won. Returns how many soldiers are left there. */
int weaken(Truth& truth, const Operation& operation, const BattleResult& result) {
    Force& force = operation.kind == Hold ? *truth.attack->underway : truth.forces[operation.target];
    force.soldiers = std::max(0, force.soldiers - result.soldiersLost);
    force.vehicles = std::max(0, force.vehicles - result.vehiclesLost);
    force.drones = std::max(0, force.drones - result.dronesLost);
    return force.soldiers;
}

int praiseFor(const Picture& picture, const Sortie& sortie, const BattleResult& result) {
    const OperationKind kind = sortie.operation.kind;
    if (kind == KillOrCapture && result.isWon) return result.target == TargetFate::Captured ? 6 : 3;
    int praise = isBig(kind) ? (result.isWon ? 4 : -4) : kind == Rescue ? (result.isWon ? 3 : -1) : (result.isWon ? 1 : -1);
    if (isRisky(kind) && has(personOf(picture, sortie.people.front()), TraitName::Gambler)) praise = praise * 2;
    return praise;
}

/** Brigade judges what the player chose, never what he could not do. */
int judge(const CallForHelp& call) {
    if (!call.wasPossible) return 0;
    if (call.wasAnswered) return 2;
    return call.wentWell ? -1 : -4;
}

/** Was it right to go? Too many were down, there were too many of him, it was as good as done, or there was nothing left to hold it for. */
bool hadReasonToGo(const Picture& picture, const Truth& truth, const Operation& operation, const Fought& entry, const BattleResult& result) {
    const int standing = entry.sent - entry.dead - entry.wounded - entry.leftBehind;
    const Force& enemy = operation.kind == Hold ? *truth.attack->underway : truth.forces[operation.target];
    const int friends = operation.kind == Hold ? picture.garrisons[operation.target].allies : 0;
    const bool isCutOff = operation.kind == Hold && !isSupplied(picture.holders, operation.target);
    return standing * 3 <= entry.sent * 2 || enemy.soldiers > (standing + friends) * TOO_MANY || result.done >= NEARLY_DONE || isCutOff;
}

/** Praise or blame for how the operation went, apart from the people it cost. False if we left a place that brigade wanted held, and had no reason to. */
bool giveAccount(Campaign& campaign, const Sortie& sortie, const Fought& entry, const BattleResult& result) {
    Picture& picture = campaign.picture;
    const Operation& operation = sortie.operation;
    const bool hadReason = result.isWithdrawn && hadReasonToGo(picture, campaign.truth, operation, entry, result);
    int account = hadReason ? 0 : praiseFor(picture, sortie, result);
    if (operation.order == HoldOrder::ThenLeave) {
        if (result.isWon) account = SAVED_A_LOST_PLACE;
        else if (result.isWithdrawn && result.done >= NEARLY_DONE) account = DID_AS_ORDERED;
        else if (!result.isWithdrawn) account = -STAYED_FOR_NOTHING;
    }
    impress(picture, account);
    return operation.order != HoldOrder::AtAnyCost || !result.isWithdrawn || hadReason;
}

void unload(Campaign& campaign, const Sortie& sortie, const BattleResult& result) {
    Picture& picture = campaign.picture;
    if (isSupplied(picture.holders, sortie.from)) {
        for (std::size_t i = 0; i < COUNT_OF<Supply>; i++) {
            int& left = picture.stores.values[i];
            left = std::max(0, left - result.used.values[i]);
        }
    } else {
        int& left = picture.teams[sortie.teams.front()].flownIn;
        left = std::max(0, left - result.used[Supply::Ammunition]);
    }
    picture.fireSupport.reset();
    if (sortie.vehicle) {
        const auto vehicle = std::ranges::find(picture.vehicles, *sortie.vehicle, &Vehicle::id);
        vehicle->condition = result.vehicleCondition;
        if (vehicle->condition <= 0) picture.vehicles.erase(vehicle);
    }
    for (const Vehicle& taken : result.taken) picture.vehicles.push_back({campaign.truth.nid++, taken.kind, taken.condition});
    for (const Prisoner& prisoner : result.prisoners) {
        picture.captives.push_back({campaign.truth.nid++, prisoner.rank, prisoner.role, sortie.operation.target, picture.day});
        campaign.truth.natures.push_back(prisoner.nature);
    }
    const auto isScrounger = [&](int id) { return hasTrait(campaign, personOf(picture, id), TraitName::Scrounger); };
    if (result.isWon && std::ranges::any_of(sortie.people, isScrounger)) picture.stores[Supply::M72] += FOUND_BY_SCROUNGER;
}

} // namespace

bool settle(Campaign& campaign, const BattleResult& result) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    if (!picture.sortie || !isAboutThis(*picture.sortie, result)) return false;
    const Sortie sortie = *std::exchange(picture.sortie, std::nullopt);
    const Operation& operation = sortie.operation;
    std::erase_if(picture.operations, [&](const Operation& other) { return other.kind == operation.kind && other.target == operation.target; });
    if (picture.tip && operation.kind == KillOrCapture) picture.tip.reset();

    Fought entry{picture.day, operation.kind, operation.target, result.isWon, sortie.isNight, result.isWithdrawn, static_cast<int>(sortie.people.size())};
    const int tiredBefore = tirednessOf(picture, sortie.people);
    drawCloser(campaign, sortie, result);
    teach(campaign, sortie, result);
    harden(picture, sortie, result.isWon);
    for (const int id : sortie.people) {
        const Fared* fared = findFared(result, id);
        if (!fared) continue;
        bringHome(campaign, *fared, operation.target);
        entry.dead += fared->fate == Fate::Dead;
        entry.wounded += fared->fate == Fate::SeriousWound || fared->fate == Fate::Crippled;
        entry.leftBehind += fared->fate == Fate::Missing;
    }
    for (const int id : operation.sought) {
        if (const Fared* found = findFared(result, id)) bringBack(campaign, *found, operation.target);
    }

    impress(picture, -entry.dead * PRICE_OF_A_LIFE - entry.leftBehind);
    for (const CallForHelp& call : result.calls) {
        impress(picture, judge(call));
        entry.helped += call.wasPossible && call.wasAnswered;
    }
    unload(campaign, sortie, result);
    picture.diary.push_back(entry);

    truth.disturbed[operation.target] = picture.day;
    truth.decisive += isBig(operation.kind);
    earnTogether(campaign, sortie, result, {tiredBefore, weaken(truth, operation, result)});
    if (isBig(operation.kind)) { // brigade's soldiers were from the place that we held, or from the one where we set out
        int& allies = picture.garrisons[sortie.from].allies;
        allies = std::max(0, allies - result.alliesLost);
    }
    if (sortie.reporter) writeStory(campaign, *sortie.reporter, result);
    const bool isAccepted = giveAccount(campaign, sortie, entry, result);
    if (result.isWon) {
        succeed(campaign, sortie, result);
        if (happens(truth.rng, MEETS_SOMEBODY)) meetSomebody(campaign, operation.target);
    } else if (operation.kind == Hold) {
        lose(campaign, operation.target, *truth.attack->underway);
        if (!isAccepted) disobey(campaign, operation.target);
    } else if (operation.isLast && !isSource(sortie.from)) {
        lose(campaign, sortie.from, std::exchange(truth.forces[operation.target], {})); // they come after us
    }
    if (operation.isLast) conclude(campaign, result.isWon);
    return true;
}

} // namespace kombat::district
