// The end of the campaign, put together from what really happened in it.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int STANDS_OUT = 45;
constexpr std::size_t MOST_FAMOUS_FOR = 3, MOST_FRIENDS = 3;

Opinion opinionOf(int standing) { return standing >= 70 ? Opinion::Trusted : standing >= 45 ? Opinion::Respected : standing >= 20 ? Opinion::Doubted : Opinion::WrittenOff; }

/** How strongly something stands out. From STANDS_OUT on people speak of it. */
struct Claim {
    Fame fame{};
    int strength = 0;
};

std::vector<Fame> fameOf(const Picture& picture) {
    using enum OperationKind;
    EnumArray<OperationKind, int> won{};
    int nights = 0, dead = 0, wounded = 0, leftBehind = 0, helped = 0, stood = 0;
    const int fights = static_cast<int>(picture.diary.size());
    for (const Fought& fought : picture.diary) {
        won[fought.kind] += fought.isWon;
        nights += fought.isWon && fought.isNight;
        dead += fought.dead;
        wounded += fought.wounded;
        leftBehind += fought.leftBehind;
        helped += fought.helped;
    }
    for (const Garrison& garrison : picture.garrisons) stood = std::max(stood, garrison.stood);
    const auto shareOf = [&](int number) { return fights ? number * 100 / fights : 0; };
    std::vector<Claim> claims = {
        {Fame::GroundHolders, shareOf(won[Hold]) + stood * 12},
        {Fame::Stormers, shareOf(won[Assault]) * 2},
        {Fame::Raiders, shareOf(won[Raid] + won[Snatch])},
        {Fame::Watchers, shareOf(won[Reconnaissance]) * 2},
        {Fame::ManHunters, shareOf(won[KillOrCapture]) * 5},
        {Fame::NightFighters, shareOf(nights) * 7 / 10},
        {Fame::GoodNeighbours, shareOf(helped + won[Rescue]) * 2},
        {Fame::NobodyLeftBehind, leftBehind ? 0 : wounded * 7},
        {Fame::PaidInBlood, shareOf(dead) * 2},
        {Fame::KeptTheirHeadsDown, fights < 10 ? 100 - fights * 8 : 0},
    };
    std::ranges::stable_sort(claims, std::ranges::greater(), &Claim::strength);
    std::vector<Fame> fame;
    for (const auto& [what, strength] : claims) {
        if (strength >= STANDS_OUT && fame.size() < MOST_FAMOUS_FOR) fame.push_back(what);
    }
    if (fame.empty()) fame.push_back(claims.front().fame);
    return fame;
}

std::vector<Bond> friendsIn(const Picture& picture) {
    std::vector<Trust> pairs = picture.trust;
    const auto lives = [&](int id) { return personOf(picture, id).whereabouts != Whereabouts::Dead; };
    std::erase_if(pairs, [&](const Trust& pair) { return tieBetween(picture, pair.a, pair.b) != Tie::Trusts || !lives(pair.a) || !lives(pair.b); });
    std::ranges::stable_sort(pairs, std::ranges::greater(), &Trust::value);
    std::vector<Bond> friends;
    for (const Trust& pair : pairs) {
        if (friends.size() < MOST_FRIENDS) friends.push_back({pair.a, pair.b, Tie::Trusts});
    }
    return friends;
}

std::optional<PlaceId> heartOf(const Picture& picture) {
    EnumArray<PlaceId, int> fights{};
    for (const Fought& fought : picture.diary) fights[fought.place]++;
    const PlaceId most = *std::ranges::max_element(allPlaces(), {}, [&](PlaceId place) { return fights[place]; });
    return fights[most] ? std::optional(most) : std::nullopt;
}

} // namespace

void conclude(Campaign& campaign, bool isWon) {
    const Picture& picture = campaign.picture;
    Epilogue epilogue;
    epilogue.day = picture.day;
    epilogue.front = isWon ? FrontEnd::Holds : FrontEnd::FightingRetreat;
    epilogue.last = *picture.last;
    for (const PlaceId place : allPlaces()) {
        const bool isOurs = picture.holders[place] == Holder::Us, wasOurs = placeOf(place).start == Holder::Us;
        if (isOurs) epilogue.held.push_back(place);
        if (isOurs && !wasOurs) epilogue.won.push_back(place);
        if (!isOurs && wasOurs) epilogue.lost.push_back(place);
    }
    epilogue.heart = heartOf(picture);
    epilogue.opinion = opinionOf(picture.standing);
    epilogue.knownFor = fameOf(picture);
    epilogue.commander = picture.commander;
    epilogue.commanders = picture.commanders;
    for (const Person& person : picture.people) {
        if (person.isFirst) epilogue.firstPeople.push_back(person.id);
        if (person.whereabouts == Whereabouts::Dead) epilogue.dead.push_back(person.id);
    }
    std::ranges::stable_sort(epilogue.dead, {}, [&](int id) { return personOf(picture, id).since; });
    epilogue.friends = friendsIn(picture);
    epilogue.mementoes = picture.mementoes;
    campaign.epilogue = std::move(epilogue);
}

} // namespace kombat::district
