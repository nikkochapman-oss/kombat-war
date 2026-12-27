// The people of the company from day to day.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int REFUSES_BELOW = 20, WANTS_OUT_BELOW = 10;                      // morale
constexpr int BONUS_FOR_LEAVE_AFTER = 10;                                    // days before the homesick suffer
constexpr int SHORTEST_STAY = 5, LONGEST_STAY = 10;                          // days in hospital with a serious wound
constexpr int NEVER_RECOVERS = 25;                                           // percent, without a hospital of our own
constexpr int FRIEND_DIED = 20, TEAMMATE_DIED = 8, COMRADE_DIED = 4;         // morale lost
constexpr int MOVING_TIRES = 30, LEFT_IN_A_HURRY = 40;                       // tiredness, and percent of the stores
constexpr int EXHAUSTED = 80;                                                // tiredness that wears people down

/** Morale and tiredness that a night brings. */
struct Night {
    int morale = 0, tiredness = 0;
};
constexpr Night AT_HEADQUARTERS{3, -25}, RESTING{6, -30}, ON_DUTY{0, -10}, IN_A_POCKET{-8, 5};
constexpr int USUAL_MORALE = 50;

/** Those who have seen a lot, and those who are well led, get over it sooner. */
int shareOfGrief(const Picture& picture, const Person& person) {
    int share = has(person, TraitName::IronStomach) ? 50 : 100;
    const int leader = person.team ? leaderOf(picture, *person.team) : 0;
    const bool isWellLed = leader && leader != person.id && has(personOf(picture, leader), TraitName::HardButFair);
    const bool hearsHim = hasCommander(picture) && has(personOf(picture, picture.commander), TraitName::SteadyVoice);
    if (isWellLed || hearsHim) share = percentOf(65, share);
    return share;
}

Night nightFor(const Picture& picture, const Person& person) {
    if (!person.team) return AT_HEADQUARTERS;
    const Team& team = picture.teams[*person.team];
    if (!isSupplied(picture.holders, team.at)) return IN_A_POCKET;
    return team.duty == Duty::Rest && !team.hasActed ? RESTING : ON_DUTY;
}

void sleep(const Picture& picture, Person& person) {
    Night night = nightFor(picture, person);
    if (night.morale < 0) night.morale = -percentOf(shareOfGrief(picture, person), -night.morale);
    if (night.morale == 0) night.morale = person.morale < USUAL_MORALE ? 1 : person.morale > USUAL_MORALE ? -1 : 0;
    tire(person, night.tiredness);
    if (person.tiredness >= EXHAUSTED) night.morale -= 4;
    if (has(person, TraitName::Homesick) && picture.day - std::max(person.joinedOn, person.backOn) > BONUS_FOR_LEAVE_AFTER) night.morale -= 2;
    if (picture.grief > 1) night.morale -= 1; // nobody has said goodbye to them yet
    cheer(person, night.morale);
}

} // namespace

// ── Reading the picture ──

const Person& personOf(const Picture& picture, int id) { return picture.people[static_cast<std::size_t>(id) - 1]; }

std::vector<int> membersOf(const Picture& picture, std::size_t team) {
    std::vector<int> members;
    for (const Person& person : picture.people) {
        if (person.team == team) members.push_back(person.id);
    }
    return members;
}

bool hasCommander(const Picture& picture) { return personOf(picture, picture.commander).whereabouts == Whereabouts::Ready; }

int leaderOf(const Picture& picture, std::size_t team) {
    const std::vector<int> members = membersOf(picture, team);
    return members.empty() ? 0 : leaderAmong(picture, members);
}

bool refuses(const Person& person, OperationKind kind) {
    using enum OperationKind;
    const bool isRisky = kind == Assault || kind == Raid || kind == Snatch || kind == KillOrCapture;
    return isRisky && person.morale < REFUSES_BELOW;
}

bool wantsOut(const Person& person) { return person.whereabouts == Whereabouts::Ready && person.morale < WANTS_OUT_BELOW; }

// ── What happens to people ──

Person& personIn(Picture& picture, int id) { return picture.people[static_cast<std::size_t>(id) - 1]; }

void cheer(Person& person, int by) { person.morale = within(0, person.morale + by, 100); }
void tire(Person& person, int by) { person.tiredness = within(0, person.tiredness + by, 100); }

std::vector<int> readyPeople(const Picture& picture) {
    std::vector<int> ready;
    for (const Person& person : picture.people) {
        if (person.whereabouts == Whereabouts::Ready) ready.push_back(person.id);
    }
    return ready;
}

std::size_t strengthOf(const Picture& picture) { return static_cast<std::size_t>(std::ranges::count_if(picture.people, isWithUs)); }

int leaderAmong(const Picture& picture, std::span<const int> people) {
    return *std::ranges::max_element(people, {}, [&](int id) {
        const Person& person = personOf(picture, id);
        return std::tuple(id == picture.commander, person.grade, person.leadership);
    });
}

void send(Picture& picture, Person& person, Whereabouts to, std::optional<PlaceId> lastSeen) {
    person.whereabouts = to;
    person.since = picture.day;
    person.team.reset();
    if (lastSeen) person.lastSeen = lastSeen;
}

void sendToHospital(Campaign& campaign, Person& person, PlaceId from) {
    Picture& picture = campaign.picture;
    const bool hasHospital = hasUseOf(picture.holders, Holder::Us, PlaceUse::Hospital);
    const int stay = between(campaign.truth.rng, SHORTEST_STAY, LONGEST_STAY);
    const bool recovers = hasHospital || !happens(campaign.truth.rng, NEVER_RECOVERS);
    send(picture, person, recovers ? Whereabouts::InHospital : Whereabouts::WentHome, from);
    person.backOn = picture.day + (hasHospital ? stay : stay * 2);
}

void bury(Picture& picture, Person& person, std::optional<PlaceId> place) {
    const std::optional<std::size_t> team = person.team;
    for (Person& other : picture.people) {
        if (other.id == person.id || !isWithUs(other)) continue;
        const bool isFriend = std::ranges::any_of(picture.bonds, [&](const Bond& bond) { return bond == Bond{std::min(person.id, other.id), std::max(person.id, other.id)}; });
        const int blow = isFriend ? FRIEND_DIED : team && other.team == team ? TEAMMATE_DIED : COMRADE_DIED;
        cheer(other, -percentOf(shareOfGrief(picture, other), blow));
    }
    send(picture, person, Whereabouts::Dead, place);
    picture.grief++;
}

void enlist(Campaign& campaign) {
    Picture& picture = campaign.picture;
    picture.people.push_back(newcomer(campaign.truth.rng, picture.people));
    picture.people.back().joinedOn = picture.people.back().since = picture.day;
    picture.news.push_back({.kind = NewsKind::Joined, .person = picture.people.back().id});
}

void passNight(Campaign& campaign) {
    Picture& picture = campaign.picture;
    const bool hasHospital = hasUseOf(picture.holders, Holder::Us, PlaceUse::Hospital);
    for (Person& person : picture.people) {
        if (person.whereabouts == Whereabouts::Ready) {
            sleep(picture, person);
        } else if (person.whereabouts == Whereabouts::InHospital || person.whereabouts == Whereabouts::OnLeave) {
            if (person.whereabouts == Whereabouts::InHospital && !hasHospital && picture.day % 2) person.backOn++; // moved from one cellar to the next
            if (person.backOn > picture.day) continue;
            send(picture, person, Whereabouts::Ready);
            person.tiredness = 0;
            picture.news.push_back({.kind = NewsKind::CameBack, .person = person.id});
        }
    }
}

PlaceId refugeFrom(const Holders& holders, PlaceId from) {
    EnumArray<PlaceId, bool> isSeen{};
    std::vector<PlaceId> reached = {from};
    isSeen[from] = true;
    for (std::size_t i = 0; i < reached.size(); i++) {
        const PlaceId at = reached[i];
        if (at != from && holders[at] == Holder::Us && isSupplied(holders, at)) return at;
        for (const PlaceId next : neighboursOf(at)) {
            if (!isSeen[next]) reached.push_back(next);
            isSeen[next] = true;
        }
    }
    return sourceOf(Holder::Us);
}

void moveHeadquarters(Campaign& campaign, PlaceId to, int left) {
    Picture& picture = campaign.picture;
    picture.headquarters = to;
    for (int& number : picture.stores.values) number -= percentOf(left, number);
    for (Person& person : picture.people) {
        if (isWithUs(person) && !person.team) tire(person, MOVING_TIRES);
    }
    picture.news.push_back({.kind = NewsKind::HeadquartersMoved, .place = to});
}

void checkHeadquarters(Campaign& campaign) {
    Picture& picture = campaign.picture;
    if (picture.holders[picture.headquarters] == Holder::Us && isSupplied(picture.holders, picture.headquarters)) return;
    moveHeadquarters(campaign, refugeFrom(picture.holders, picture.headquarters), LEFT_IN_A_HURRY);
    for (Person& person : picture.people) cheer(person, -4);
}

void fallBack(Campaign& campaign, PlaceId from) {
    Picture& picture = campaign.picture;
    const PlaceId refuge = refugeFrom(picture.holders, from);
    for (std::size_t i = 0; i < TEAMS; i++) {
        if (picture.teams[i].at != from) continue;
        picture.teams[i] = {.at = refuge, .hasActed = true};
        const std::vector<int> members = membersOf(picture, i);
        for (const int id : members) {
            tire(personIn(picture, id), 20);
            cheer(personIn(picture, id), -5);
        }
        if (!members.empty()) picture.news.push_back({.kind = NewsKind::TeamFellBack, .place = refuge, .count = static_cast<int>(i)});
    }
}

} // namespace kombat::district
