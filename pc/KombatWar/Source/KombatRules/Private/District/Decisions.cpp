#include "Kombat/District/Decisions.h"

#include "Internals.h"

namespace kombat::district {
namespace {

constexpr std::size_t MOST_REQUESTS = 3;
constexpr int LEAVE = 3;                           // days
constexpr int MARCH_TIRES = 5;                     // for every road
constexpr int LEFT_IN_GOOD_ORDER = 10;             // percent of the stores, when headquarters moves in time
constexpr std::size_t MOST_QUESTIONERS = 2;

bool isTeam(std::size_t team) { return team < TEAMS; }
bool isPerson(const Picture& picture, int id) { return id >= 1 && id <= static_cast<int>(picture.people.size()); }
bool isReady(const Picture& picture, int id) { return personOf(picture, id).whereabouts == Whereabouts::Ready; }
bool contains(const std::vector<int>& list, int value) { return std::ranges::find(list, value) != list.end(); }

bool canGetAway(const Picture& picture, const Person& person) { return !person.team || isSupplied(picture.holders, picture.teams[*person.team].at); }

struct Checker {
    const Picture& picture;

    Objection operator()(const decision::March& march) const {
        if (!isTeam(march.team) || membersOf(picture, march.team).empty()) return Objection::NoSuchThing;
        const Team& team = picture.teams[march.team];
        if (team.hasActed) return Objection::TeamHasActed;
        const auto route = routeBetween(picture.holders, team.at, march.to);
        return route && !route->empty() ? Objection::None : Objection::NoWay;
    }
    Objection operator()(const decision::SetDuty& set) const {
        if (!isTeam(set.team)) return Objection::NoSuchThing;
        const PlaceId at = picture.teams[set.team].at;
        if (set.duty == Duty::Rest && !isSupplied(picture.holders, at)) return Objection::CutOff;
        const bool hasView = set.scouts && areNeighbours(at, *set.scouts) && picture.holders[*set.scouts] == Holder::Them;
        return set.duty == Duty::Scout && !hasView ? Objection::NotAtFront : Objection::None;
    }
    Objection operator()(const decision::Assign& assign) const {
        if (!isPerson(picture, assign.person) || (assign.team && !isTeam(*assign.team))) return Objection::NoSuchThing;
        if (!isReady(picture, assign.person)) return Objection::NotReady;
        const Person& person = personOf(picture, assign.person);
        if (person.team == assign.team) return Objection::NotNow;
        if (person.team && picture.teams[*person.team].hasActed) return Objection::TeamHasActed;
        if (!canGetAway(picture, person)) return Objection::CutOff;
        if (!assign.team) return Objection::None;
        if (picture.teams[*assign.team].hasActed) return Objection::TeamHasActed;
        if (membersOf(picture, *assign.team).size() >= TEAM_SIZE) return Objection::TeamIsFull;
        return isSupplied(picture.holders, picture.teams[*assign.team].at) ? Objection::None : Objection::CutOff;
    }
    Objection operator()(const decision::Promote& promote) const {
        if (!isPerson(picture, promote.person)) return Objection::NoSuchThing;
        if (!isReady(picture, promote.person)) return Objection::NotReady;
        const Person& person = personOf(picture, promote.person);
        if (person.grade == Grade::Lieutenant) return Objection::HighestGrade;
        const int needed = person.grade == Grade::Soldier ? SEASONED : VETERAN;
        return skillFor(person.xp) < needed ? Objection::NeedsExperience : Objection::None;
    }
    Objection operator()(const decision::Welcome& welcome) const {
        if (!isPerson(picture, welcome.person)) return Objection::NoSuchThing;
        if (personOf(picture, welcome.person).whereabouts != Whereabouts::Met) return Objection::NotReady;
        return headcountOf(picture) >= ROSTER ? Objection::CompanyIsFull : Objection::None;
    }
    Objection operator()(const decision::TurnAway& turnAway) const {
        if (!isPerson(picture, turnAway.person)) return Objection::NoSuchThing;
        return personOf(picture, turnAway.person).whereabouts == Whereabouts::Met ? Objection::None : Objection::NotReady;
    }
    Objection operator()(const decision::Appoint& appoint) const {
        if (!isPerson(picture, appoint.person)) return Objection::NoSuchThing;
        if (hasCommander(picture)) return Objection::HasCommander;
        return isReady(picture, appoint.person) ? Objection::None : Objection::NotReady;
    }
    Objection operator()(const decision::SendOnLeave& leave) const { return whyNotAway(leave.person); }
    Objection operator()(const decision::LetGo& letGo) const { return whyNotAway(letGo.person); }
    Objection operator()(const decision::MoveHeadquarters& move) const {
        if (move.to == picture.headquarters) return Objection::NotNow;
        return routeBetween(picture.holders, picture.headquarters, move.to) ? Objection::None : Objection::NoWay;
    }
    Objection operator()(const decision::HoldMemorial&) const {
        if (picture.hasFought || std::ranges::any_of(picture.teams, &Team::hasActed)) return Objection::NotNow;
        return picture.grief ? Objection::None : Objection::NothingToMourn;
    }
    Objection operator()(const decision::Ask& ask) const {
        if ((ask.what == Capability::HoldGround) != ask.where.has_value()) return Objection::NoSuchThing;
        if (std::ranges::any_of(picture.requests, [&](const Request& request) { return request.what == ask.what && request.where == ask.where; })) return Objection::AlreadyAsked;
        if (picture.requests.size() >= MOST_REQUESTS) return Objection::TooManyRequests;
        if (ask.what == Capability::People && headcountOf(picture) >= ROSTER) return Objection::CompanyIsFull;
        if (!ask.where) return Objection::None;
        if (picture.holders[*ask.where] == Holder::Them) return Objection::NoWay;
        return isSupplied(picture.holders, *ask.where) ? Objection::None : Objection::CutOff;
    }
    Objection operator()(const decision::Question& question) const {
        const auto captive = std::ranges::find(picture.captives, question.captive, &Captive::id);
        if (captive == picture.captives.end() || !isPerson(picture, question.by)) return Objection::NoSuchThing;
        if (captive->isDone) return Objection::SaysNoMore;
        if (captive->askedBy.size() >= MOST_QUESTIONERS || contains(captive->askedBy, question.by)) return Objection::AskedTwice;
        if (!isReady(picture, question.by)) return Objection::NotReady;
        return captive->askedBy.empty() && question.by != picture.commander ? Objection::CommanderFirst : Objection::None;
    }
    Objection operator()(const decision::HandOver& handOver) const {
        return std::ranges::find(picture.captives, handOver.captive, &Captive::id) == picture.captives.end() ? Objection::NoSuchThing : Objection::None;
    }
    Objection operator()(const decision::Launch& launch) const {
        if (picture.hasFought) return Objection::NotNow;
        if (launch.operation >= picture.operations.size() || !isTeam(launch.team)) return Objection::NoSuchThing;
        if (!hasCommander(picture)) return Objection::NeedsCommander;
        const Operation& operation = picture.operations[launch.operation];
        if (launch.support && (picture.phase != Phase::Armour || !isBig(operation.kind) || !isTeam(*launch.support) || launch.support == launch.team)) return Objection::NoSupport;
        for (const std::optional<std::size_t> team : {std::optional(launch.team), launch.support}) {
            if (!team) continue;
            if (picture.teams[*team].hasActed) return Objection::TeamHasActed;
            if (membersOf(picture, *team).empty()) return Objection::NobodyGoes;
            if (!startFor(picture, *team, operation)) return Objection::TooFar;
        }
        if (whoGoes(picture, launch).empty()) return Objection::NobodyGoes;
        if (launch.reporter && !picture.reporterLeaves) return Objection::NoReporter;
        if (!launch.vehicle) return Objection::None;
        const auto vehicle = std::ranges::find(picture.vehicles, *launch.vehicle, &Vehicle::id);
        if (vehicle == picture.vehicles.end()) return Objection::NoSuchThing;
        if (!isSupplied(picture.holders, picture.teams[launch.team].at)) return Objection::CutOff;
        return vehicle->condition < WORKS_FROM ? Objection::VehicleBroken : Objection::None;
    }

private:
    Objection whyNotAway(int id) const {
        if (!isPerson(picture, id)) return Objection::NoSuchThing;
        if (!isReady(picture, id)) return Objection::NotReady;
        if (id == picture.commander) return Objection::IsCommander;
        return canGetAway(picture, personOf(picture, id)) ? Objection::None : Objection::CutOff;
    }
};

struct Doer {
    Campaign& campaign;
    Picture& picture = campaign.picture;

    /** People tire with every road, unless somebody knows the way. */
    void walk(std::size_t team, std::size_t roads) const {
        const bool isEasy = picture.school == School::Manoeuvre || has(personOf(picture, leaderOf(picture, team)), TraitName::Pathfinder);
        for (const int id : membersOf(picture, team)) tire(personIn(picture, id), static_cast<int>(roads) * (isEasy ? MARCH_TIRES / 2 : MARCH_TIRES));
    }

    void operator()(const decision::March& march) const {
        Team& team = picture.teams[march.team];
        walk(march.team, routeBetween(picture.holders, team.at, march.to)->size());
        team = {.at = march.to, .hasActed = true, .flownIn = team.flownIn};
    }
    void operator()(const decision::SetDuty& set) const {
        Team& team = picture.teams[set.team];
        team.duty = set.duty;
        team.scouts = set.duty == Duty::Scout ? set.scouts : std::nullopt;
    }
    void operator()(const decision::Assign& assign) const { personIn(picture, assign.person).team = assign.team; }
    void operator()(const decision::Promote& promote) const {
        Person& person = personIn(picture, promote.person);
        person.grade = person.grade == Grade::Soldier ? Grade::Sergeant : Grade::Lieutenant;
        cheer(person, 10);
    }
    void operator()(const decision::Welcome& welcome) const {
        Person& person = personIn(picture, welcome.person);
        send(picture, person, Whereabouts::Ready);
        person.joinedOn = picture.day;
    }
    void operator()(const decision::TurnAway& turnAway) const { send(picture, personIn(picture, turnAway.person), Whereabouts::WentAway); }
    void operator()(const decision::Appoint& appoint) const {
        picture.commander = appoint.person;
        picture.school = appoint.school;
        picture.commanders++;
        personIn(picture, appoint.person).grade = Grade::Lieutenant;
    }
    void operator()(const decision::SendOnLeave& leave) const {
        Person& person = personIn(picture, leave.person);
        send(picture, person, Whereabouts::OnLeave);
        person.backOn = picture.day + LEAVE;
        cheer(person, 40);
    }
    void operator()(const decision::LetGo& letGo) const { send(picture, personIn(picture, letGo.person), Whereabouts::Transferred); }
    void operator()(const decision::MoveHeadquarters& move) const { moveHeadquarters(campaign, move.to, LEFT_IN_GOOD_ORDER); }
    void operator()(const decision::HoldMemorial&) const {
        const int comfort = std::min(16, 4 + 4 * picture.grief);
        for (const int id : readyPeople(picture)) cheer(personIn(picture, id), comfort);
        for (Team& team : picture.teams) team.hasActed = true;
        picture.grief = 0;
        picture.hasFought = true;
    }
    void operator()(const decision::Ask& ask) const { picture.requests.push_back({campaign.truth.nid++, ask.what, ask.where, RequestState::Waiting, picture.day}); }
    void operator()(const decision::Question& asked) const {
        const auto at = std::ranges::find(picture.captives, asked.captive, &Captive::id);
        const PrisonerNature nature = campaign.truth.natures[static_cast<std::size_t>(at - picture.captives.begin())];
        at->askedBy.push_back(asked.by);
        at->isDone = talkTo(*at, nature, mannerOf(campaign, personOf(picture, asked.by)), asked.by) != Answer::Nothing;
        if (!at->isDone) at->seems = nature == PrisonerNature::Liar ? PrisonerNature::Tired : nature;
    }
    void operator()(const decision::HandOver& handOver) const {
        const auto at = std::ranges::find(picture.captives, handOver.captive, &Captive::id);
        const auto nature = campaign.truth.natures.begin() + (at - picture.captives.begin());
        const Captive captive = *at;
        picture.exchangeValue += exchangeValueOf(captive.rank);
        impress(picture, captive.rank == PrisonerRank::Officer ? 3 : 1);
        if (!captive.isDone) talkTo(captive, *nature, Manner::Usual, {});
        picture.captives.erase(at);
        campaign.truth.natures.erase(nature);
    }
    void operator()(const decision::Launch& launch) const {
        Sortie sortie;
        sortie.operation = picture.operations[launch.operation];
        sortie.people = whoGoes(picture, launch);
        sortie.from = *startFor(picture, launch.team, sortie.operation);
        sortie.isNight = launch.isNight;
        sortie.vehicle = launch.vehicle;
        sortie.reporter = launch.reporter;
        sortie.teams.push_back(launch.team);
        if (launch.support) sortie.teams.push_back(*launch.support);
        for (const std::size_t team : sortie.teams) {
            const PlaceId from = *startFor(picture, team, sortie.operation);
            walk(team, routeBetween(picture.holders, picture.teams[team].at, from)->size());
            picture.teams[team] = {.at = from, .hasActed = true, .flownIn = picture.teams[team].flownIn};
        }
        random(campaign.truth.rng);
        sortie.seed = campaign.truth.rng;
        picture.hasFought = true;
        picture.sortie = std::move(sortie);
    }

private:
    static NewsKind newsOf(Answer answer) {
        switch (answer) {
            case Answer::Nothing: return NewsKind::SaidNothing;
            case Answer::Talked: return NewsKind::Talked;
            case Answer::KnowsNothing: return NewsKind::KnewNothing;
            case Answer::ShutUp: break;
        }
        return NewsKind::ShutUp;
    }

    /** One of ours talks to him, or somebody at brigade. */
    Answer talkTo(const Captive& captive, PrisonerNature nature, Manner manner, std::optional<int> by) const {
        const Answer answer = question(campaign, captive, nature, manner);
        picture.news.push_back({.kind = newsOf(answer), .person = by, .count = captive.id});
        return answer;
    }
};

} // namespace

std::vector<int> whoGoes(const Picture& picture, const decision::Launch& launch) {
    std::vector<int> group;
    if (launch.operation >= picture.operations.size()) return group;
    const OperationKind kind = picture.operations[launch.operation].kind;
    for (const std::optional<std::size_t> team : {std::optional(launch.team), launch.support}) {
        if (!team) continue;
        for (const int id : membersOf(picture, *team)) {
            if (group.size() < EARLY_GROUP && !contains(launch.staying, id) && !refuses(personOf(picture, id), kind)) group.push_back(id);
        }
    }
    if (!group.empty()) std::iter_swap(group.begin(), std::ranges::find(group, leaderAmong(picture, group)));
    return group;
}

std::string_view describe(Objection objection) {
    switch (objection) {
        case Objection::None: return "";
        case Objection::NotNow: return "Not now.";
        case Objection::NoSuchThing: return "That does not exist.";
        case Objection::NotReady: return "Not here, or not well enough.";
        case Objection::TeamHasActed: return "This team has done enough for today.";
        case Objection::TeamIsFull: return "A team has room for six.";
        case Objection::CutOff: return "Nobody gets in or out there.";
        case Objection::NoWay: return "There is no way over our own ground.";
        case Objection::TooFar: return "Too far away to be there in time.";
        case Objection::NotAtFront: return "The enemy cannot be seen from here.";
        case Objection::NobodyGoes: return "Nobody is able or willing to go.";
        case Objection::HasCommander: return "There is a commander already.";
        case Objection::NeedsCommander: return "Name a commander first.";
        case Objection::NeedsExperience: return "Not enough experience yet.";
        case Objection::HighestGrade: return "There is no higher grade here.";
        case Objection::IsCommander: return "The commander stays with his people.";
        case Objection::NothingToMourn: return "There is nobody to say goodbye to.";
        case Objection::AlreadyAsked: return "Brigade has this request already.";
        case Objection::TooManyRequests: return "Three requests at a time are all brigade will look at.";
        case Objection::CompanyIsFull: return "The company has no room for more people.";
        case Objection::NoSupport: return "Only the big battles of the first phase have room for two teams.";
        case Objection::VehicleBroken: return "It has to be repaired first.";
        case Objection::SaysNoMore: return "He has nothing more to say.";
        case Objection::CommanderFirst: return "The commander talks to him first.";
        case Objection::NoReporter: return "There is no reporter here.";
        case Objection::AskedTwice: return "Asking him again will not help.";
    }
    return "";
}

Objection whyNot(const Picture& picture, const Decision& decision) { return picture.sortie ? Objection::NotNow : std::visit(Checker{picture}, decision); }

bool decide(Campaign& campaign, const Decision& decision) {
    if (campaign.epilogue || whyNot(campaign.picture, decision) != Objection::None) return false;
    std::visit(Doer{campaign}, decision);
    return true;
}

} // namespace kombat::district
