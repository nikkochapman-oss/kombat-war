// The course of a campaign: its beginning, its days, its three phases, and the way to the last operation.
#include "Internals.h"

namespace kombat::district {
namespace {

/** When a phase begins, and how long it lasts. */
struct Chapter {
    Date earliest, latest;
    int decisive = 0;                              // fights for ground that end it, whoever wins them
    int longest = 0;                               // days after which it ends anyway
};
constexpr EnumArray<Phase, Chapter> CHAPTERS = {{{
    {{2022, 4, 10}, {2022, 7, 1}, 3, 4},
    {{2023, 6, 1}, {2024, 1, 15}, 2, 3},
    {{2025, 10, 1}, {2026, 8, 1}, 5, 6},
}}};

constexpr std::size_t AT_FIRST = 12;               // people the campaign begins with
constexpr std::size_t FEWEST_READY = 6;            // brigade always finds people when fewer than that can fight
constexpr int IS_REPLACED = 60;                    // percent a night, while there are fewer than at first
constexpr int MEETS_SOMEBODY = 6, WAITS_FOR_ANSWER = 3; // percent a night, and days
constexpr int FOUGHT_TOGETHER = 20, SAVED_HIM = 40; // trust from the first morning
constexpr int VETERAN_OF_KYIV = 7, NEWCOMER_KNOWS = 2; // experience at the start, at most for the newcomers
constexpr int COMMANDER_LEADS = 45;                // his leadership after the time that nobody saw
constexpr int ALLIES_AT_FRONT = 10, ALLIES_BEHIND = 4; // soldiers of brigade at the start
constexpr int TRENCHES_AT_FRONT = 40;              // days of work at the start
constexpr int AHEAD = 9;                           // places held, the depot left out, that make the last operation an assault
constexpr int LAST_WAITS_LOW = 1, LAST_WAITS_HIGH = 3; // days until the last operation can wait no longer
constexpr int USUAL_STANDING = 50;
constexpr int NIGHTS_BETWEEN_PHASES = 30;          // that brigade spends on the missing. Later it finds out no more
/** What is still worth telling when months have gone by. Who was shelled last night, or what was promised, is not. */
constexpr NewsKind STILL_NEWS[] = {NewsKind::PlaceLost, NewsKind::HeadquartersMoved, NewsKind::Joined, NewsKind::FoundDead, NewsKind::FoundCaptured, NewsKind::Exchanged, NewsKind::HeardRival};
constexpr Stores START_STORES = {{{12, 3, 2, 1, 3, 2, 0, 1, 6, 0}}};

int firstDayOf(std::uint32_t& rng, Phase phase) { return between(rng, dayOf(CHAPTERS[phase].earliest), dayOf(CHAPTERS[phase].latest)); }

// ── The beginning ──

/** Those of the first morning, and what became of them since. */
void gatherSurvivors(Campaign& campaign, std::span<const Fared> firstMorning) {
    Picture& picture = campaign.picture;
    picture.people.assign(firstMorningPeople().begin(), firstMorningPeople().end());
    for (Person& person : picture.people) {
        person.isFirst = true;
        person.xp = VETERAN_OF_KYIV;
        person.leadership = 20;
        person.fights = 1;
    }
    for (const Person& a : firstMorningPeople()) {
        for (const Person& b : firstMorningPeople()) {
            if (a.id < b.id) change(picture, a.id, b.id, FOUGHT_TOGETHER);
        }
    }
    for (const Fared& fared : firstMorning) {
        Person& person = personIn(picture, fared.id);
        if (fared.savedBy && fared.fate != Fate::Dead) change(picture, fared.id, *fared.savedBy, SAVED_HIM);
        if (fared.fate == Fate::Crippled) person.whereabouts = Whereabouts::WentHome;
        if (fared.fate == Fate::Dead) person.whereabouts = Whereabouts::Dead;
        if (fared.fate != Fate::Missing) continue; // other wounds have healed by now
        person.whereabouts = Whereabouts::Missing;
        campaign.truth.leftBehind.push_back({fared.id, fared.isAlive});
    }
}

void fillUp(Campaign& campaign) {
    Picture& picture = campaign.picture;
    while (headcountOf(picture) < AT_FIRST) {
        Person& person = introduce(campaign, newcomer(campaign.truth.rng, picture.people), Whereabouts::Ready);
        person.isFirst = true;
        person.xp = between(campaign.truth.rng, 0, NEWCOMER_KNOWS);
    }
}

/** The sergeant, or the next one who came through. */
void nameCommander(Picture& picture, const CommanderPlan& plan) {
    picture.commander = readyPeople(picture).front();
    picture.school = plan.school;
    Person& person = personIn(picture, picture.commander);
    for (const auto* chosen : {&plan.traits, &plan.flaws}) {
        for (const TraitName trait : *chosen) {
            if (!has(person, trait)) person.traits.push_back(trait);
        }
    }
    person.grade = Grade::Lieutenant;
    person.leadership = COMMANDER_LEADS;
}

void formTeams(Picture& picture) {
    const std::vector<int> ready = readyPeople(picture);
    for (std::size_t i = 0; i < ready.size(); i++) personIn(picture, ready[i]).team = i / TEAM_SIZE;
    for (Team& team : picture.teams) team.at = picture.headquarters;
    picture.teams[0].at = PlaceId::RachyiBrid;
}

void manPlaces(Campaign& campaign) {
    Picture& picture = campaign.picture;
    for (const PlaceId place : allPlaces()) {
        if (picture.holders[place] == Holder::Them) campaign.truth.forces[place] = freshForce(campaign.truth.rng, picture.phase, place);
        else picture.garrisons[place] = isAtFront(picture.holders, place) ? Garrison{ALLIES_AT_FRONT, TRENCHES_AT_FRONT} : Garrison{ALLIES_BEHIND};
        campaign.truth.disturbed[place] = picture.day;
    }
}

// ── Day by day ──

/** The attack that nobody of ours has answered. If brigade had ordered us to hold, and a team could have been there, it was the player's choice. */
bool leaveItToOthers(Campaign& campaign) {
    const Picture& picture = campaign.picture;
    const auto order = std::ranges::find(picture.operations, HoldOrder::AtAnyCost, &Operation::order);
    bool couldHaveGone = false;
    for (std::size_t i = 0; i < TEAMS && order != picture.operations.end(); i++) couldHaveGone |= !membersOf(picture, i).empty() && startFor(picture, i, *order).has_value();
    const PlaceId target = campaign.truth.attack->target;
    const bool isHeld = settleWithoutUs(campaign);
    if (!isHeld && couldHaveGone) disobey(campaign, target);
    return isHeld;
}

/** Trenches grow with the days and with the people who are there and have nothing else to do. */
void digIn(Picture& picture) {
    for (std::size_t i = 0; i < TEAMS; i++) {
        const Team& team = picture.teams[i];
        if (team.duty == Duty::Hold && !team.hasActed) picture.garrisons[team.at].dug += static_cast<int>(membersOf(picture, i).size()) * (has(picture, i, TeamTrait::BridgeHolders) ? 2 : 1);
    }
    for (Garrison& garrison : picture.garrisons.values) garrison.dug = std::min(WELL_DUG, garrison.dug + garrison.allies / 2);
}

/** Brigade fills the gaps that the player has not filled himself, but not while he can still say yes to somebody. And he meets people who might. */
void findPeople(Campaign& campaign) {
    Picture& picture = campaign.picture;
    std::uint32_t& rng = campaign.truth.rng;
    while (readyPeople(picture).size() < FEWEST_READY) sendReplacement(campaign);
    const bool hasFoundSomebody = std::ranges::find(picture.people, Whereabouts::Met, &Person::whereabouts) != picture.people.end();
    if (headcountOf(picture) < AT_FIRST && !hasFoundSomebody && happens(rng, IS_REPLACED)) sendReplacement(campaign);
    for (Person& person : picture.people) {
        if (person.whereabouts == Whereabouts::Met && picture.day - person.since > WAITS_FOR_ANSWER && happens(rng, 40)) send(picture, person, Whereabouts::WentAway);
    }
    if (happens(rng, MEETS_SOMEBODY)) meetSomebody(campaign, picture.teams[0].at);
}

void turnWeather(Campaign& campaign) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    picture.weather = truth.tomorrow;
    picture.isMuddy = isMuddyAfter(picture.weather, picture.isMuddy);
    truth.tomorrow = nextWeather(truth.rng, picture.weather, picture.day + 1);
    picture.forecast = forecastFor(truth.rng, truth.tomorrow, picture.day + 1);
}

void dawn(Campaign& campaign) {
    Picture& picture = campaign.picture;
    turnWeather(campaign);
    beginAttack(campaign);
    listenAtDawn(campaign);
    for (std::size_t i = 0; i < TEAMS; i++) {
        if (membersOf(picture, i).empty()) picture.teams[i] = {.at = picture.headquarters};
        picture.teams[i].hasActed = false;
    }
    picture.hasFought = false;
    offerOperations(campaign);
}

// ── Phases ──

bool isPhaseOver(const Campaign& campaign) {
    const Chapter& chapter = CHAPTERS[campaign.picture.phase];
    return campaign.truth.decisive >= chapter.decisive || campaign.picture.day - campaign.picture.phaseBegan >= chapter.longest;
}

/** A pocket does not last for months, on either side. */
void straightenFront(Campaign& campaign) {
    Holders& holders = campaign.picture.holders;
    const Holders before = holders;
    for (const PlaceId place : allPlaces()) {
        if (isSupplied(before, place)) continue;
        if (before[place] == Holder::Us) lose(campaign, place, {});
        else take(campaign, place);
    }
}

/** Whoever can be healed is healed, and what can be found out about the others has been. */
void letMonthsPass(Campaign& campaign) {
    Picture& picture = campaign.picture;
    for (const Captive& captive : picture.captives) picture.exchangeValue += exchangeValueOf(captive.rank);
    picture.captives.clear();
    campaign.truth.natures.clear();
    for (int i = 0; i < NIGHTS_BETWEEN_PHASES; i++) seekTheMissing(campaign);
    for (Person& person : picture.people) {
        if (person.whereabouts == Whereabouts::Met) send(picture, person, Whereabouts::WentAway);
        if (!isWithUs(person)) continue;
        if (person.whereabouts != Whereabouts::Ready) send(picture, person, Whereabouts::Ready);
        person.backOn = picture.day; // everybody has been home in between
        person.tiredness = 0;
        person.morale = (person.morale + 60) / 2;
    }
    recoverTogether(picture);
    picture.grief = 0;
    picture.standing = (picture.standing + USUAL_STANDING) / 2; // praise and blame fade
}

void beginPhase(Campaign& campaign, Phase phase) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    std::erase_if(picture.news, [](const News& news) { return std::ranges::find(STILL_NEWS, news.kind) == std::end(STILL_NEWS); });
    straightenFront(campaign);
    truth.attack.reset();
    truth.deliveries.clear();
    picture.requests.clear();
    picture.reports.clear();
    picture.warnings.clear();
    picture.tip.reset();
    picture.fireSupport.reset();
    picture.reporterLeaves.reset();
    picture.operations.clear();
    picture.phase = phase;
    picture.day = picture.phaseBegan = firstDayOf(truth.rng, phase);
    letMonthsPass(campaign);
    truth.decisive = 0;
    truth.nextPlan = picture.day;
    for (const PlaceId place : allPlaces()) {
        picture.garrisons[place].allies /= 2; // fewer of them with every phase
        if (picture.holders[place] == Holder::Them) truth.forces[place] = freshForce(truth.rng, phase, place);
        truth.disturbed[place] = picture.day;
    }
    truth.tomorrow = nextWeather(truth.rng, Weather::Clear, picture.day);
    picture.isMuddy = false;
    picture.news.push_back({.kind = NewsKind::PhaseBegan});
}

/** The best place he has left that we can get at. */
std::optional<PlaceId> prize(const Holders& holders) {
    std::optional<PlaceId> best;
    for (const PlaceId place : inReach(holders)) {
        if (!isSource(place) && (!best || placeOf(place).worth > placeOf(*best).worth)) best = place;
    }
    return best;
}

/** What the last operation is depends on how things stand: his best place, or ours. */
void announceLast(Campaign& campaign) {
    Picture& picture = campaign.picture;
    giveUpAttack(campaign);
    const int held = static_cast<int>(std::ranges::count(picture.holders, Holder::Us)) - 1;
    const std::optional<PlaceId> target = prize(picture.holders);
    campaign.truth.lastDay = picture.day + between(campaign.truth.rng, LAST_WAITS_LOW, LAST_WAITS_HIGH);
    if (held >= AHEAD && target) picture.last = Operation{.kind = OperationKind::Assault, .target = *target, .isLast = true};
    else picture.last = Operation{.kind = OperationKind::Hold, .target = planLastAttack(campaign, campaign.truth.lastDay), .isLast = true};
    picture.news.push_back({.kind = NewsKind::LastOperation, .place = picture.last->target});
}

/** If we wait too long he comes himself. If his attack has fallen apart, he puts together another one. */
void keepLastGoing(Campaign& campaign) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    const bool waitedTooLong = picture.last->kind == OperationKind::Assault && picture.day >= truth.lastDay;
    const bool hasFallenApart = picture.last->kind == OperationKind::Hold && !truth.attack;
    if (waitedTooLong || hasFallenApart) picture.last = Operation{.kind = OperationKind::Hold, .target = planLastAttack(campaign, std::max(picture.day, truth.lastDay)), .isLast = true};
}

void turnPage(Campaign& campaign) {
    Picture& picture = campaign.picture;
    const bool isOver = isPhaseOver(campaign);
    if (!picture.last) hearRival(campaign, isOver);
    if (picture.last) keepLastGoing(campaign);
    else if (!isOver) return;
    else if (picture.phase == Phase::SmallGroups) announceLast(campaign);
    else beginPhase(campaign, static_cast<Phase>(static_cast<int>(picture.phase) + 1));
}

bool isFirstMorning(std::span<const Fared> firstMorning) {
    const int number = static_cast<int>(firstMorningPeople().size());
    const auto isOneOfThem = [&](int id) { return id >= 1 && id <= number; };
    return std::ranges::all_of(firstMorning, [&](const Fared& fared) { return isOneOfThem(fared.id) && (!fared.savedBy || isOneOfThem(*fared.savedBy)); });
}

} // namespace

std::optional<Campaign> newCampaign(std::uint32_t seed, const CommanderPlan& commander, std::span<const Fared> firstMorning) {
    if (whyNoCommander(commander) != CommanderFault::None || !isFirstMorning(firstMorning)) return std::nullopt;
    Campaign campaign;
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    truth.rng = seed;
    picture.day = picture.phaseBegan = firstDayOf(truth.rng, Phase::Armour);
    picture.holders = startHolders();
    picture.stores = START_STORES;
    gatherSurvivors(campaign, firstMorning);
    fillUp(campaign);
    nameCommander(picture, commander);
    formTeams(picture);
    manPlaces(campaign);
    truth.nextPlan = picture.day + 1;
    truth.tomorrow = nextWeather(truth.rng, Weather::Clear, picture.day);
    picture.news.clear();
    dawn(campaign);
    return campaign;
}

bool endDay(Campaign& campaign) {
    Picture& picture = campaign.picture;
    if (campaign.epilogue || picture.sortie) return false;
    if (!hasCommander(picture) && !readyPeople(picture).empty()) return false;
    picture.news.clear();
    if (campaign.truth.attack && campaign.truth.attack->underway) {
        const bool isHeld = leaveItToOthers(campaign);
        if (picture.last) {
            conclude(campaign, isHeld);
            return true;
        }
    }
    digIn(picture);
    picture.day++;
    flySuppliesIn(campaign);
    passNight(campaign);
    seekTheMissing(campaign);
    answerRequests(campaign);
    supplyAtNight(campaign);
    plotAtNight(campaign);
    findPeople(campaign);
    expectReporter(campaign);
    turnPage(campaign);
    dawn(campaign);
    return true;
}

} // namespace kombat::district
