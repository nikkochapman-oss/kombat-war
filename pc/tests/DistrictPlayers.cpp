#include "DistrictPlayers.h"

#include <algorithm>

#include "District/Dice.h"

using namespace kombat;
using namespace kombat::district;

namespace {

using enum OperationKind;

/** What a player likes, and when he thinks that people have had enough. */
struct Style {
    EnumArray<OperationKind, int> likes{};         // 0 for never
    int restsFrom = 100;                           // tiredness of a team on average
    int fearsStrength = 0;                         // what each step of a reported strength takes off
    bool goesAtNight = false;
    Closeness reporterGoes{};
    std::vector<Capability> asksFor;
    CommanderPlan commander;
};
//   the numbers: assault, hold, raid, snatch, reconnaissance, kill or capture, break out, rescue
const Style& styleOf(Campaigner player) {
    using enum Capability;
    using enum TraitName;
    static const std::array<Style, 5> STYLES = {{
        {{{{50, 60, 45, 30, 35, 40, 90, 50}}}, 45, 14, true, Closeness::Near, {HoldGround, Drones, FireSupport}, {School::Fires, {Planner, HardButFair}, {Talker}}},
        {{{{90, 40, 30, 10, 5, 30, 80, 10}}}, 90, 2, false, Closeness::Front, {Rockets, Capability::FireSupport, Capability::Vehicle}, {School::Assault, {LeadsFromTheFront, Gambler}, {Hothead}}},
        {{{{0, 25, 80, 70, 45, 90, 90, 60}}}, 55, 6, true, Closeness::Near, {Drones, Jamming, MortarRounds}, {School::Manoeuvre, {Pathfinder}, {}}},
        {{{{0, 50, 0, 0, 0, 0, 60, 0}}}, 30, 0, false, Closeness::Back, {HoldGround, People, Ammunition}, {School::Logistics, {SteadyVoice}, {}}},
        {{}, 100, 0, false, Closeness::Back, {}, {School::Drones, {Ox}, {}}},
    }};
    return STYLES[static_cast<std::size_t>(player)];
}

int tirednessOf(const Picture& picture, std::size_t team) {
    const std::vector<int> members = membersOf(picture, team);
    int all = 0;
    for (const int id : members) all += personOf(picture, id).tiredness;
    return members.empty() ? 100 : all / static_cast<int>(members.size());
}

std::vector<int> peopleWho(const Picture& picture, Whereabouts whereabouts, bool hasTeam) {
    std::vector<int> people;
    for (const Person& person : picture.people) {
        if (person.whereabouts == whereabouts && person.team.has_value() == hasTeam) people.push_back(person.id);
    }
    return people;
}

void nameCommander(Campaign& campaign, School school) {
    const Picture& picture = campaign.picture;
    const auto readiness = [](const Person& person) { return person.whereabouts == Whereabouts::Ready ? person.leadership : -1; };
    if (!hasCommander(picture)) decide(campaign, decision::Appoint{std::ranges::max_element(picture.people, {}, readiness)->id, school});
}

/** Every team wants somebody for each of these jobs before it takes a second one. */
constexpr std::array JOBS = {Speciality::MachineGun, Speciality::Drones, Speciality::Medic, Speciality::Rockets};

/** Whoever does a job that his team has twice goes to a team that has nobody for it, and somebody without a special job takes his place. */
void mixTeams(Campaign& campaign) {
    const Picture& picture = campaign.picture;
    const auto thoseWith = [&](std::size_t team, auto isMeant) {
        std::vector<int> people = membersOf(picture, team);
        std::erase_if(people, [&](int id) { return !isMeant(personOf(picture, id)); });
        return people;
    };
    const auto isPlain = [](const Person& person) { return std::ranges::find(JOBS, person.speciality) == JOBS.end(); };
    for (std::size_t to = 0; to < TEAMS; to++) {
        for (const Speciality job : JOBS) {
            const auto does = [&](const Person& person) { return person.speciality == job; };
            const std::vector<int> spare = thoseWith(to, [&](const Person& person) { return isPlain(person) && person.id != picture.commander; });
            if (membersOf(picture, to).empty() || spare.empty() || !thoseWith(to, does).empty()) continue;
            for (std::size_t from = to + 1; from < TEAMS; from++) { // the first team comes first
                const std::vector<int> candidates = thoseWith(from, does);
                if (candidates.empty() || !decide(campaign, decision::Assign{spare.front(), {}})) continue;
                if (decide(campaign, decision::Assign{candidates.front(), to})) decide(campaign, decision::Assign{spare.front(), from});
                else decide(campaign, decision::Assign{spare.front(), to});
                break;
            }
        }
    }
}

/** What every player does who is not a fool: welcome new people, fill the teams, hand over prisoners, praise where it is due. */
void keepHouse(Campaign& campaign) {
    const Picture& picture = campaign.picture;
    for (const int id : peopleWho(picture, Whereabouts::Met, false)) decide(campaign, decision::Welcome{id});
    for (const int id : peopleWho(picture, Whereabouts::Ready, false)) {
        for (std::size_t team = 0; team < TEAMS && !personOf(picture, id).team; team++) decide(campaign, decision::Assign{id, team});
    }
    mixTeams(campaign);
    while (!picture.captives.empty()) decide(campaign, decision::HandOver{picture.captives.front().id});
    for (const Person& person : picture.people) decide(campaign, decision::Promote{person.id});
}

void lookAfterPeople(Campaign& campaign) {
    const Picture& picture = campaign.picture;
    if (picture.grief >= 2) decide(campaign, decision::HoldMemorial{});
    for (const int id : peopleWho(picture, Whereabouts::Ready, true)) {
        if (personOf(picture, id).morale < 25) decide(campaign, decision::SendOnLeave{id});
    }
}

constexpr std::size_t SHORT_OF_PEOPLE = 12;

void askBrigade(Campaign& campaign, const Style& style) {
    const Picture& picture = campaign.picture;
    if (peopleWho(picture, Whereabouts::Ready, true).size() < SHORT_OF_PEOPLE) decide(campaign, decision::Ask{Capability::People, {}});
    for (const Capability what : style.asksFor) {
        std::optional<PlaceId> weakest;
        for (const PlaceId place : allPlaces()) {
            if (what != Capability::HoldGround || picture.holders[place] == Holder::Them || !isAtFront(picture.holders, place)) continue;
            if (!weakest || picture.garrisons[place].allies < picture.garrisons[*weakest].allies) weakest = place;
        }
        decide(campaign, decision::Ask{what, weakest});
    }
}

constexpr std::size_t FEWEST_PEOPLE = 4;           // without whom nobody looks for a fight
constexpr int WORN_OUT = 60;                       // tiredness of somebody who is not asked to help another team

/** Who could go if this team does: its own people, and then the freshest from teams that have not acted. */
std::vector<int> readyPeopleIn(const Picture& picture, std::size_t team) {
    std::vector<int> people = membersOf(picture, team), others;
    for (std::size_t other = 0; other < TEAMS; other++) {
        if (other == team || picture.teams[other].hasActed || !isSupplied(picture.holders, picture.teams[other].at)) continue;
        std::ranges::copy_if(membersOf(picture, other), std::back_inserter(others), [&](int id) { return personOf(picture, id).tiredness < WORN_OUT; });
    }
    std::ranges::stable_sort(others, {}, [&](int id) { return personOf(picture, id).tiredness; });
    const bool canJoin = !people.empty() && isSupplied(picture.holders, picture.teams[team].at);
    for (const int id : others) {
        if (canJoin && people.size() < TEAM_SIZE) people.push_back(id);
    }
    return people;
}

/** How much he wants to do this with that team, or 0. */
int appealOf(const Picture& picture, const Style& style, std::size_t team, const Operation& operation) {
    const int tired = tirednessOf(picture, team);
    if (operation.isLast) return 200 - tired;
    const bool canWait = operation.kind != Hold && operation.kind != BreakOut;
    if (canWait && readyPeopleIn(picture, team).size() < FEWEST_PEOPLE) return 0;
    int appeal = style.likes[operation.kind];
    if (!appeal || (canWait && tired >= style.restsFrom)) return 0;
    const Report* report = newestReport(picture, operation.target);
    if (isBig(operation.kind)) appeal -= style.fearsStrength * (report ? static_cast<int>(report->strength) : 1);
    return std::max(1, appeal - tired / 4);
}

/** The whole launch, with whatever else can come along. */
decision::Launch withEverything(const Picture& picture, decision::Launch launch) {
    for (std::size_t other = 0; other < TEAMS; other++) {
        decision::Launch bigger = launch;
        bigger.support = other;
        if (!launch.support && whyNot(picture, bigger) == Objection::None) launch = bigger;
    }
    for (const Vehicle& vehicle : picture.vehicles) {
        decision::Launch stronger = launch;
        stronger.vehicle = vehicle.id;
        if (!launch.vehicle && whyNot(picture, stronger) == Objection::None) launch = stronger;
    }
    return launch;
}

void launchBest(Campaign& campaign, const Style& style) {
    const Picture& picture = campaign.picture;
    std::optional<decision::Launch> best;
    int bestAppeal = 0;
    for (std::size_t i = 0; i < picture.operations.size(); i++) {
        for (std::size_t team = 0; team < TEAMS; team++) {
            decision::Launch launch{.operation = i, .team = team, .isNight = style.goesAtNight};
            if (picture.reporterLeaves) launch.reporter = style.reporterGoes;
            const int appeal = appealOf(picture, style, team, picture.operations[i]);
            if (appeal <= bestAppeal || whyNot(picture, launch) != Objection::None) continue;
            best = launch;
            bestAppeal = appeal;
        }
    }
    if (!best) return;
    for (const int id : readyPeopleIn(picture, best->team)) decide(campaign, decision::Assign{id, best->team});
    decide(campaign, withEverything(picture, *best));
}

/** Teams that are not fighting rest, or stand where he is expected and look out. */
void postTeams(Campaign& campaign, const Style& style) {
    const Picture& picture = campaign.picture;
    for (std::size_t team = 0; team < TEAMS; team++) {
        if (picture.teams[team].hasActed || membersOf(picture, team).empty()) continue;
        if (picture.last && picture.last->kind == Hold && decide(campaign, decision::March{team, picture.last->target})) continue; // whoever is not there in time misses it
        if (tirednessOf(picture, team) >= style.restsFrom / 2) {
            decide(campaign, decision::SetDuty{team, Duty::Rest});
            continue;
        }
        decide(campaign, decision::SetDuty{team, Duty::Hold});
        for (const Warning& warning : picture.warnings) {
            if (warning.target && decide(campaign, decision::March{team, *warning.target})) break;
        }
        for (const PlaceId place : neighboursOf(picture.teams[team].at)) decide(campaign, decision::SetDuty{team, Duty::Scout, place});
    }
}

/** Decides whatever comes to mind, much of it impossible. */
void doAnything(Campaign& campaign, std::uint32_t& rng) {
    const int id = between(rng, 0, static_cast<int>(campaign.picture.people.size()) + 1);
    const auto team = static_cast<std::size_t>(between(rng, 0, static_cast<int>(TEAMS))), operation = static_cast<std::size_t>(between(rng, 0, 6));
    const PlaceId place = pick(rng, allPlaces());
    std::optional<PlaceId> maybePlace;
    if (happens(rng, 50)) maybePlace = place;
    std::optional<std::size_t> maybeTeam;
    if (happens(rng, 80)) maybeTeam = team;
    const std::vector<Decision> ideas = {
        decision::March{team, place}, decision::SetDuty{team, static_cast<Duty>(between(rng, 0, 2)), maybePlace}, decision::Assign{id, maybeTeam}, decision::Assign{id, maybeTeam}, decision::Promote{id},
        decision::Welcome{id}, decision::TurnAway{id}, decision::Appoint{id, static_cast<School>(between(rng, 0, 4))}, decision::SendOnLeave{id}, decision::LetGo{id}, decision::MoveHeadquarters{place}, decision::HoldMemorial{},
        decision::Ask{static_cast<Capability>(between(rng, 0, 8)), maybePlace}, decision::HandOver{between(rng, 0, 60)}, decision::Launch{.operation = operation, .team = team, .isNight = happens(rng, 50), .staying = {id}}};
    decide(campaign, pick(rng, ideas));
}

} // namespace

Campaign beginAs(Campaigner player, std::uint32_t seed) { return *newCampaign(seed, styleOf(player).commander); }

bool playDay(Campaign& campaign, Campaigner player, std::uint32_t& rng, const Fight& fight) {
    const Style& style = styleOf(player);
    if (player == Campaigner::Random) {
        for (int i = 0; i < 25; i++) doAnything(campaign, rng);
    } else {
        nameCommander(campaign, style.commander.school);
        keepHouse(campaign);
        if (player != Campaigner::Greedy) lookAfterPeople(campaign);
        askBrigade(campaign, style);
        launchBest(campaign, style);
    }
    if (const std::optional<BattleOrder> order = battleOrderOf(campaign)) settle(campaign, fight(*order));
    if (player != Campaigner::Random) postTeams(campaign, style);
    nameCommander(campaign, style.commander.school); // he may have fallen
    return campaign.epilogue || endDay(campaign);
}
