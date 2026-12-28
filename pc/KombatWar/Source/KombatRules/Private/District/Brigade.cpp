// Brigade: what it thinks of us, what it sends, and what it finds out about those we lost.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int PATIENCE = 4;                        // days after which brigade says no
constexpr int DISOBEYED = 8, DEAF_FOR = 6;         // standing, and days
constexpr int COMPETES = 12;                       // percent less for every other request that is open
constexpr int GETS_ARTILLERY = 50;                 // standing needed for it
constexpr int SOLID_UNIT = 12, FEW_RIFLES = 5;     // soldiers sent to hold a place
constexpr int MOST_ALLIES = 14;                    // that a place has room for
constexpr int A_DRAFT = 3;                         // people sent at once, if there is room for them
constexpr int VOLUNTEERS_COME = 15;                // percent a night
constexpr int ONE_FLIGHT = 2;                      // crates that drones carry to a team in one night
constexpr int GETS_THROUGH = 65, GETS_THROUGH_BAD_WEATHER = 25; // percent
constexpr int LEARNS_MORE = 12;                    // percent a night, about somebody who was left behind
constexpr int EXCHANGE_ANYWAY = 1, PER_VALUE = 3, AT_BEST = 30; // percent chance of an exchange
constexpr int EXCHANGE_COSTS = 2;                  // of the value of the prisoners we handed over
constexpr int COMES_BACK_WEAK = 8;                 // days in hospital after captivity

/** What lies on the shelf for a request: how many, how often compared with the others, and what it takes to get it. */
struct Shelf {
    Supply item{};
    int number = 0, weight = 0;
    int standing = 0;                              // at least
    Phase from{};                                  // nor any earlier in the war
};
constexpr Shelf ROCKETS[] = {{Supply::Rpg7, 3, 6}, {Supply::M72, 5, 3}, {Supply::Javelin, 1, 1, 60}};
constexpr Shelf DRONES[] = {{Supply::HomeMadeFpv, 4, 5}, {Supply::RadioFpv, 4, 4}, {Supply::FibreFpv, 2, 3, 50, Phase::SmallGroups}};
constexpr Shelf MORTAR_ROUNDS[] = {{Supply::Mortar60Rounds, 8, 1}};
constexpr Shelf JAMMING[] = {{Supply::Jammer, 1, 1}};
constexpr Shelf AMMUNITION[] = {{Supply::Ammunition, 8, 1}};

std::span<const Shelf> shelvesFor(Capability what) {
    switch (what) {
        case Capability::Rockets: return ROCKETS;
        case Capability::Drones: return DRONES;
        case Capability::MortarRounds: return MORTAR_ROUNDS;
        case Capability::Jamming: return JAMMING;
        default: return AMMUNITION;
    }
}

bool leadsBrigadesWay(const Picture& picture, TraitName trait) { return hasCommander(picture) && has(personOf(picture, picture.commander), trait); }

/** A place is reached only if there is a way, everything else goes to headquarters. */
bool canArrive(const Picture& picture, const Request& request) { return !request.where || (picture.holders[*request.where] == Holder::Us && isSupplied(picture.holders, *request.where)); }

/** Days that the radio adds: one less with a good operator, one more if we have none who can be reached. */
int delayByRadio(const Picture& picture) {
    int delay = 1;
    for (const Person& person : picture.people) {
        const bool canTalk = person.speciality == Speciality::Radio && person.whereabouts == Whereabouts::Ready && (!person.team || isSupplied(picture.holders, picture.teams[*person.team].at));
        if (canTalk) delay = std::min(delay, skillFor(person.xp) >= SEASONED || has(person, TraitName::ClearVoice) ? -1 : 0);
    }
    return delay;
}

int daysUnderway(const Picture& picture) {
    int days = 1 + delayByRadio(picture);
    if (!hasUseOf(picture.holders, Holder::Us, PlaceUse::Crossroads)) days += 2;
    if (!hasUseOf(picture.holders, Holder::Us, PlaceUse::RailStop)) days++;
    if (picture.school == School::Logistics) days--;
    return std::max(0, days);
}

void deliverItems(Campaign& campaign, Capability what) {
    Picture& picture = campaign.picture;
    std::vector<Shelf> shelves;
    std::vector<int> weights;
    for (const Shelf& shelf : shelvesFor(what)) {
        if (picture.standing < shelf.standing || picture.phase < shelf.from) continue;
        shelves.push_back(shelf);
        weights.push_back(shelf.weight);
    }
    const Shelf& sent = shelves[pickByWeight(campaign.truth.rng, weights)];
    picture.stores[sent.item] += sent.number;
    if (what == Capability::MortarRounds && !picture.stores[Supply::Mortar60]) picture.stores[Supply::Mortar60] = 1;
    picture.news.push_back({.kind = NewsKind::Delivered, .item = sent.item, .count = sent.number});
}

void deliver(Campaign& campaign, const Request& request) {
    Picture& picture = campaign.picture;
    std::uint32_t& rng = campaign.truth.rng;
    switch (request.what) {
        case Capability::Vehicle:
            picture.vehicles.push_back({campaign.truth.nid++, happens(rng, 50) ? KindId::Mtlb : KindId::Btr, between(rng, 50, 90)});
            picture.news.push_back({.kind = NewsKind::VehicleArrived});
            break;
        case Capability::FireSupport:
            if (picture.standing >= GETS_ARTILLERY && happens(rng, 50)) picture.fireSupport = FireSupport{Guns::Artillery, between(rng, 1, 2)};
            else picture.fireSupport = FireSupport{Guns::Mortars82, between(rng, 2, 4)};
            picture.news.push_back({.kind = NewsKind::GunsPromised, .count = picture.fireSupport->calls});
            break;
        case Capability::People:
            for (int i = 0; i < A_DRAFT && headcountOf(picture) < ROSTER; i++) sendReplacement(campaign);
            break;
        case Capability::HoldGround: {
            const int soldiers = happens(rng, 20 + picture.standing / 2) ? SOLID_UNIT : FEW_RIFLES;
            int& allies = picture.garrisons[*request.where].allies;
            allies = std::min(MOST_ALLIES, allies + soldiers);
            picture.news.push_back({.kind = NewsKind::AlliesArrived, .place = request.where, .count = soldiers});
            break;
        }
        default: deliverItems(campaign, request.what);
    }
    impress(picture, -1); // a favour is a favour
    for (Person& person : picture.people) cheer(person, 2); // brigade keeps its word
}

bool isRefused(const Picture& picture, const Request& request) { return request.state == RequestState::Waiting && picture.day - request.askedOn > PATIENCE; }

} // namespace

void impress(Picture& picture, int by) { picture.standing = within(0, picture.standing + by, 100); }

void disobey(Campaign& campaign, PlaceId lost) {
    impress(campaign.picture, -DISOBEYED);
    campaign.truth.deafUntil = campaign.picture.day + DEAF_FOR;
    pushOn(campaign, lost);
}

int exchangeValueOf(PrisonerRank rank) { return rank == PrisonerRank::Officer ? 4 : rank == PrisonerRank::Sergeant ? 2 : 1; }

void answerRequests(Campaign& campaign) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    const int others = static_cast<int>(picture.requests.size()) - 1;
    const int chance = 15 + picture.standing / 2 - others * COMPETES + (leadsBrigadesWay(picture, TraitName::BrigadesFavourite) ? 20 : 0);
    std::vector<int> done;
    for (Request& request : picture.requests) {
        if (request.state == RequestState::Waiting) {
            if (picture.day < truth.deafUntil || !canArrive(picture, request) || !happens(truth.rng, chance)) continue;
            request.state = RequestState::OnItsWay;
            truth.deliveries.push_back({request.id, picture.day + (request.what == Capability::FireSupport ? 0 : daysUnderway(picture))}); // guns need no road
        }
        const Delivery& delivery = *std::ranges::find(truth.deliveries, request.id, &Delivery::request);
        if (delivery.day > picture.day) continue;
        done.push_back(request.id);
        if (canArrive(picture, request)) {
            deliver(campaign, request);
        } else {
            for (Person& person : picture.people) cheer(person, -2);
            picture.news.push_back({.kind = NewsKind::PromiseBroken, .place = request.where, .request = request.what});
        }
    }
    const auto isDone = [&](int id) { return std::ranges::find(done, id) != done.end(); };
    for (const Request& request : picture.requests) {
        if (isRefused(picture, request)) picture.news.push_back({.kind = NewsKind::RequestRefused, .place = request.where, .request = request.what});
    }
    std::erase_if(picture.requests, [&](const Request& request) { return isDone(request.id) || isRefused(picture, request); });
    std::erase_if(truth.deliveries, [&](const Delivery& delivery) { return isDone(delivery.request); });
}

void supplyAtNight(Campaign& campaign) {
    Picture& picture = campaign.picture;
    std::uint32_t& rng = campaign.truth.rng;
    picture.stores[Supply::Ammunition] += 1 + (hasUseOf(picture.holders, Holder::Us, PlaceUse::RailStop) ? 1 : 0) + (leadsBrigadesWay(picture, TraitName::PennyPincher) ? 1 : 0);
    if (hasUseOf(picture.holders, Holder::Us, PlaceUse::DroneWorkshop) && picture.day % 2 == 0) picture.stores[Supply::HomeMadeFpv]++;
    const int repaired = hasUseOf(picture.holders, Holder::Us, PlaceUse::RepairYard) ? 10 : 3;
    for (Vehicle& vehicle : picture.vehicles) vehicle.condition = std::min(100, vehicle.condition + repaired);
    if (happens(rng, VOLUNTEERS_COME)) {
        const int drones = between(rng, 1, 3);
        picture.stores[Supply::HomeMadeFpv] += drones;
        for (Person& person : picture.people) cheer(person, 4);
        picture.news.push_back({.kind = NewsKind::VolunteersCame, .item = Supply::HomeMadeFpv, .count = drones});
    }
}

void flySuppliesIn(Campaign& campaign) {
    Picture& picture = campaign.picture;
    for (std::size_t i = 0; i < TEAMS; i++) {
        Team& team = picture.teams[i];
        if (isSupplied(picture.holders, team.at)) {
            picture.stores[Supply::Ammunition] += std::exchange(team.flownIn, 0); // what is left goes back
            continue;
        }
        if (membersOf(picture, i).empty() || !picture.stores[Supply::Ammunition]) continue;
        const int crates = std::min(ONE_FLIGHT, picture.stores[Supply::Ammunition]);
        const bool getsThrough = happens(campaign.truth.rng, isFlyingWeather(picture.weather) ? GETS_THROUGH : GETS_THROUGH_BAD_WEATHER);
        picture.stores[Supply::Ammunition] -= crates;
        if (getsThrough) team.flownIn += crates;
        picture.news.push_back({.kind = getsThrough ? NewsKind::FlownIn : NewsKind::ShotDown, .place = team.at, .count = static_cast<int>(i)});
    }
}

void seekTheMissing(Campaign& campaign) {
    Picture& picture = campaign.picture;
    Truth& truth = campaign.truth;
    std::vector<int> found;
    for (const auto& [id, isAlive] : truth.leftBehind) {
        Person& person = personIn(picture, id);
        if (person.whereabouts == Whereabouts::Missing && happens(truth.rng, LEARNS_MORE)) {
            if (isAlive) {
                person.whereabouts = Whereabouts::Captured;
            } else {
                const int fell = person.since;
                bury(campaign, person, person.lastSeen, false);
                person.since = fell;
                found.push_back(id);
            }
            picture.news.push_back({.kind = isAlive ? NewsKind::FoundCaptured : NewsKind::FoundDead, .person = id});
        }
        if (!isAlive || !happens(truth.rng, std::min(EXCHANGE_ANYWAY + PER_VALUE * picture.exchangeValue, AT_BEST))) continue;
        picture.exchangeValue = std::max(0, picture.exchangeValue - EXCHANGE_COSTS);
        send(picture, person, Whereabouts::InHospital);
        person.backOn = picture.day + COMES_BACK_WEAK;
        found.push_back(id);
        for (Person& other : picture.people) cheer(other, 8);
        picture.news.push_back({.kind = NewsKind::Exchanged, .person = id});
    }
    std::erase_if(truth.leftBehind, [&](const LeftBehind& lost) { return std::ranges::find(found, lost.person) != found.end(); });
}

} // namespace kombat::district
