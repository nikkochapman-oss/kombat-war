// What a battle leaves behind: people, ground, prisoners, and what brigade makes of it.
#include "Internals.h"

namespace kombat::district {
namespace {

using enum OperationKind;

constexpr int FIGHT_TIRES = 25;                    // and a light wound as much again
constexpr int PRICE_OF_A_LIFE = 2;                 // standing lost with each of the dead
constexpr int TOO_MANY = 3;                        // enemies for each of ours who is still standing
constexpr int NEARLY_DONE = 75;                    // percent
constexpr int SAVED_A_LOST_PLACE = 10, DID_AS_ORDERED = 3, STAYED_FOR_NOTHING = 6; // standing, when brigade had written the place off
constexpr int FOUND_BY_SCROUNGER = 2;              // M72

bool isRisky(OperationKind kind) { return kind != Hold && kind != Reconnaissance && kind != BreakOut; }

const Fared* findFared(const BattleResult& result, int id) {
    const auto fared = std::ranges::find(result.people, id, &Fared::id);
    return fared == result.people.end() ? nullptr : &*fared;
}

bool isAboutThis(const Sortie& sortie, const BattleResult& result) {
    return std::ranges::all_of(result.people, [&](const Fared& fared) { return fared.id == sortie.operation.sought || std::ranges::find(sortie.people, fared.id) != sortie.people.end(); });
}

void makeFriends(Picture& picture, int saved, int by) {
    const Bond bond{std::min(saved, by), std::max(saved, by)};
    if (std::ranges::find(picture.bonds, bond) == picture.bonds.end()) picture.bonds.push_back(bond);
}

/** What became of one of our people. */
void bringHome(Campaign& campaign, const Fared& fared, PlaceId place, Fought& entry) {
    Picture& picture = campaign.picture;
    Person& person = personIn(picture, fared.id);
    if (fared.savedBy && fared.fate != Fate::Dead) makeFriends(picture, fared.id, *fared.savedBy);
    std::erase_if(person.traits, [&](TraitName trait) { return std::ranges::find(fared.lost, trait) != fared.lost.end(); });
    std::ranges::copy_if(fared.earned, std::back_inserter(person.traits), [&](TraitName trait) { return !has(person, trait); });
    switch (fared.fate) {
        case Fate::Unhurt: break;
        case Fate::LightWound:
            tire(person, FIGHT_TIRES);
            cheer(person, -4);
            break;
        case Fate::SeriousWound:
            sendToHospital(campaign, person, place);
            entry.wounded++;
            break;
        case Fate::Crippled:
            send(picture, person, Whereabouts::WentHome, place);
            entry.wounded++;
            break;
        case Fate::Dead:
            bury(picture, person, place);
            entry.dead++;
            break;
        case Fate::Missing:
            send(picture, person, Whereabouts::Missing, place);
            campaign.truth.leftBehind.push_back({fared.id, fared.isAlive});
            entry.leftBehind++;
            break;
    }
}

/** Somebody who was missing has been reached, dead or alive. */
void bringBack(Campaign& campaign, const Fared& fared, PlaceId place, Fought& entry) {
    if (fared.fate == Fate::Missing) return;
    Person& person = personIn(campaign.picture, fared.id);
    std::erase_if(campaign.truth.leftBehind, [&](const LeftBehind& lost) { return lost.person == fared.id; });
    send(campaign.picture, person, Whereabouts::Ready);
    bringHome(campaign, fared, place, entry);
    campaign.picture.news.push_back({.kind = person.whereabouts == Whereabouts::Dead ? NewsKind::FoundDead : NewsKind::CameBack, .person = fared.id});
}

/** Those who fought learn from it, tire, and take heart or lose it. */
void harden(Picture& picture, const Sortie& sortie, bool isWon) {
    const bool wasBig = isBig(sortie.operation.kind);
    for (const int id : sortie.people) {
        Person& person = personIn(picture, id);
        person.fights++;
        person.xp += isWon ? 2 : 1;
        tire(person, FIGHT_TIRES);
        cheer(person, isWon ? (wasBig ? 8 : 5) : -6);
    }
    Person& leader = personIn(picture, sortie.people.front());
    leader.leadership = std::min(100, leader.leadership + (isWon ? 4 : 2));
}

void postponeAttackFrom(Truth& truth, PlaceId place, int days) {
    if (truth.attack && truth.attack->from == place) truth.attack->day += days;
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
            for (const std::size_t team : sortie.teams) picture.teams[team].at = place;
            break;
        case Hold:
            repel(campaign);
            break;
        case Raid:
            wreck(truth.forces[place]);
            postponeAttackFrom(truth, place, 2);
            break;
        case Snatch:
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
            if (truth.attack) truth.attack->day += 3;
            break;
        case BreakOut:
            for (const std::size_t team : sortie.teams) picture.teams[team].at = refugeFrom(picture.holders, picture.teams[team].at);
            break;
        case Rescue: break;
    }
}

/** What the enemy has lost, whoever won. */
void weaken(Truth& truth, const Operation& operation, const BattleResult& result) {
    Force& force = operation.kind == Hold ? *truth.attack->underway : truth.forces[operation.target];
    force.soldiers = std::max(0, force.soldiers - result.soldiersLost);
    force.vehicles = std::max(0, force.vehicles - result.vehiclesLost);
}

int praiseFor(const Picture& picture, const Sortie& sortie, const BattleResult& result) {
    const OperationKind kind = sortie.operation.kind;
    if (kind == KillOrCapture && result.isWon) return result.target == TargetFate::Captured ? 8 : 4;
    int praise = isBig(kind) ? (result.isWon ? 5 : -3) : kind == Rescue ? (result.isWon ? 5 : -1) : (result.isWon ? 2 : -1);
    if (isRisky(kind) && has(personOf(picture, sortie.people.front()), TraitName::Gambler)) praise = praise * 2;
    return praise;
}

/** Brigade judges what the player chose, never what he could not do. */
int judge(const CallForHelp& call) {
    if (!call.wasPossible) return 0;
    if (call.wasAnswered) return 3;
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

/** Praise or blame for how the operation went, apart from the people it cost. */
void giveAccount(Campaign& campaign, const Sortie& sortie, const Fought& entry, const BattleResult& result) {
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
    if (operation.order == HoldOrder::AtAnyCost && result.isWithdrawn && !hadReason) disobey(campaign);
}

void unload(Campaign& campaign, const Sortie& sortie, const BattleResult& result) {
    Picture& picture = campaign.picture;
    for (std::size_t i = 0; i < COUNT_OF<Item>; i++) {
        int& left = picture.stores.values[i];
        left = std::max(0, left - result.used.values[i]);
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
    const auto isScrounger = [&](int id) { return has(personOf(picture, id), TraitName::Scrounger); };
    if (result.isWon && std::ranges::any_of(sortie.people, isScrounger)) picture.stores[Item::M72] += FOUND_BY_SCROUNGER;
}

} // namespace

bool settle(Campaign& campaign, const BattleResult& result) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    if (!picture.sortie || !isAboutThis(*picture.sortie, result)) return false;
    const Sortie sortie = *std::exchange(picture.sortie, std::nullopt);
    const Operation& operation = sortie.operation;
    picture.operations.clear();
    if (picture.tip && operation.kind == KillOrCapture) picture.tip.reset();

    Fought entry{picture.day, operation.kind, operation.target, result.isWon, sortie.isNight, result.isWithdrawn, static_cast<int>(sortie.people.size())};
    harden(picture, sortie, result.isWon);
    for (const int id : sortie.people) {
        if (const Fared* fared = findFared(result, id)) bringHome(campaign, *fared, operation.target, entry);
    }
    if (const Fared* found = operation.sought ? findFared(result, *operation.sought) : nullptr) bringBack(campaign, *found, operation.target, entry);

    impress(picture, -entry.dead * PRICE_OF_A_LIFE - entry.leftBehind);
    for (const CallForHelp& call : result.calls) {
        impress(picture, judge(call));
        entry.helped += call.wasPossible && call.wasAnswered;
    }
    unload(campaign, sortie, result);
    picture.diary.push_back(entry);

    truth.disturbed[operation.target] = picture.day;
    truth.decisive += isBig(operation.kind);
    weaken(truth, operation, result);
    if (operation.kind == Hold) picture.garrisons[operation.target].allies = std::max(0, picture.garrisons[operation.target].allies - result.alliesLost);
    giveAccount(campaign, sortie, entry, result);
    if (result.isWon) {
        succeed(campaign, sortie, result);
    } else if (operation.kind == Hold) {
        lose(campaign, operation.target, *truth.attack->underway);
        if (result.isWithdrawn && picture.day < truth.deafUntil) pushOn(campaign, operation.target);
    } else if (operation.isLast && !isSource(sortie.from)) {
        lose(campaign, sortie.from, truth.forces[operation.target]);
    }
    if (operation.isLast) conclude(campaign, result.isWon);
    return true;
}

} // namespace kombat::district
