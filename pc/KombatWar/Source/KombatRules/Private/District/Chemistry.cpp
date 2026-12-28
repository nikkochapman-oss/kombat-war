// What people become through each other: trust, what they learn, and what they carry of their dead.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int TRUSTS_FROM = 40, NOT_ON_SPEAKING_TERMS = -20;                  // trust
constexpr int SIDE_BY_SIDE = 8, WON_TOGETHER = 2, SAVED = 40, STOOD_BY_HIM = 10, NEARLY_SHOT_HIM = -20, LEFT_HIM = -30;
constexpr int YOUNG_UNTIL = 25, MOULDABLE_FOR = 6;                           // years, and battles
constexpr int WELL_TREATED = 50, TOO_TIRED = 50;                             // morale at least, and tiredness at most, to learn well
constexpr int TAKES_AFTER = 40, KEEPS_FLAW = 40;                             // percent
constexpr std::size_t MOST_TRAITS = 5;
constexpr int KNOWN_AFTER = 4;                                               // battles, after which nobody has a secret from the others
constexpr int SITS_DEEP = 3;                                                 // battles more in another job before that one is his
constexpr TraitName SCARS[] = {TraitName::Jumpy, TraitName::GunShy, TraitName::Freezes, TraitName::Reckless};
/** What somebody is and not what he does. Nobody takes that over from him. */
constexpr TraitName HIS_OWN[] = {TraitName::Ox, TraitName::RangeWashout, TraitName::OldHand, TraitName::DroneKid, TraitName::ForeignVolunteer, TraitName::GlassJaw, TraitName::BadKnees};

/** Experience from a battle that was won, and from one that was not. */
struct Lesson {
    int won = 0, lost = 0;
};
constexpr Lesson USUAL{2, 1}, GREEN{3, 1}, CARED_FOR{4, 1}, SHAPED{5, 2};    // the last three for somebody young: worn out, treated well, and led well on top of that

auto isPair(int a, int b) {
    return [=](const Trust& trust) { return trust.a == std::min(a, b) && trust.b == std::max(a, b); };
}

int trustBetween(const Picture& picture, int a, int b) {
    const auto pair = std::ranges::find_if(picture.trust, isPair(a, b));
    return pair == picture.trust.end() ? 0 : pair->value;
}

void learnTrait(Picture& picture, Person& person, TraitName trait) {
    if (has(person, trait) || person.traits.size() >= MOST_TRAITS) return;
    person.traits.push_back(trait);
    picture.news.push_back({.kind = NewsKind::Learned, .person = person.id, .trait = trait});
}

/** Now the player knows some of what was hidden in him. */
template <class Which> void reveal(Campaign& campaign, Person& person, Which isShown) {
    std::erase_if(campaign.truth.secrets, [&](const Secret& secret) {
        if (secret.person != person.id || !isShown(secret.trait)) return false;
        if (!has(person, secret.trait)) person.traits.push_back(secret.trait);
        return true;
    });
}

/** The one in this battle whom he looks up to: somebody with experience, and the closest of those. */
const Person* modelFor(const Picture& picture, const Person& person, const Sortie& sortie) {
    const Person* model = nullptr;
    for (const int id : sortie.people) {
        const Person& other = personOf(picture, id);
        if (id == person.id || skillFor(other.xp) < SEASONED) continue;
        if (!model || trustBetween(picture, person.id, id) > trustBetween(picture, person.id, model->id)) model = &other;
    }
    return model;
}

/** What the battle has shown, given and taken, by its own account. */
void takeOver(Campaign& campaign, Person& person, const Fared& fared) {
    reveal(campaign, person, [&](TraitName trait) { return std::ranges::find(fared.shown, trait) != fared.shown.end(); });
    const auto isLost = [&](TraitName trait) { return std::ranges::find(fared.lost, trait) != fared.lost.end(); };
    std::erase_if(person.traits, isLost);
    std::erase_if(campaign.truth.secrets, [&](const Secret& secret) { return secret.person == person.id && isLost(secret.trait); });
    for (const TraitName trait : fared.earned) learnTrait(campaign.picture, person, trait);
}

/** What somebody takes from a battle. Whether the kid becomes one of the best is up to those who look after him and the one who leads him. */
Lesson lessonFor(const Campaign& campaign, const Person& person, int leaderId) {
    if (!isMouldable(person)) return USUAL;
    if (person.morale < WELL_TREATED || person.tiredness > TOO_TIRED) return GREEN;
    const Person& leader = personOf(campaign.picture, leaderId);
    const bool isWellLed = leaderId != person.id && (leader.leadership >= LEADS_WELL || hasTrait(campaign, leader, TraitName::KnowsHisPeople));
    return isWellLed ? SHAPED : CARED_FOR;
}

/** Somebody young takes after his model, the good and the bad, and a bad day leaves its mark. */
void shape(Campaign& campaign, Person& person, const Sortie& sortie, bool wasOverwhelmed) {
    std::uint32_t& rng = campaign.truth.rng;
    if (wasOverwhelmed) {
        if (happens(rng, KEEPS_FLAW)) learnTrait(campaign.picture, person, pick(rng, SCARS));
        return;
    }
    const Person* model = modelFor(campaign.picture, person, sortie);
    if (!model) return;
    std::vector<TraitName> habits = model->traits;
    std::erase_if(habits, [](TraitName trait) { return std::ranges::find(HIS_OWN, trait) != std::end(HIS_OWN); });
    if (!habits.empty() && happens(rng, TAKES_AFTER)) learnTrait(campaign.picture, person, pick(rng, habits));
}

/** He becomes what he is used for. */
void practise(Person& person, Speciality job) {
    person.practice[job]++;
    if (person.practice[job] >= person.practice[person.speciality] + SITS_DEEP) person.speciality = job;
}

} // namespace

bool isMouldable(const Person& person) { return person.age && person.age < YOUNG_UNTIL && person.fights < MOULDABLE_FOR; }

Tie tieBetween(const Picture& picture, int a, int b) {
    const int trust = trustBetween(picture, a, b);
    return trust >= TRUSTS_FROM ? Tie::Trusts : trust <= NOT_ON_SPEAKING_TERMS ? Tie::DoesNotGetOn : Tie::None;
}

void change(Picture& picture, int a, int b, int by) {
    if (a == b || !by) return;
    auto pair = std::ranges::find_if(picture.trust, isPair(a, b));
    if (pair == picture.trust.end()) pair = picture.trust.insert(pair, {std::min(a, b), std::max(a, b), 0});
    pair->value = within(-100, pair->value + by, 100);
}

void drawCloser(Campaign& campaign, const Sortie& sortie, const BattleResult& result) {
    Picture& picture = campaign.picture;
    for (const int a : sortie.people) {
        for (const int b : sortie.people) {
            if (a < b) change(picture, a, b, SIDE_BY_SIDE + (result.isWon ? WON_TOGETHER : 0));
        }
    }
    for (const Fared& fared : result.people) {
        if (fared.savedBy && fared.fate != Fate::Dead) change(picture, fared.id, *fared.savedBy, SAVED);
        if (fared.fate != Fate::Missing) continue;
        for (const int other : sortie.people) change(picture, fared.id, other, LEFT_HIM);
    }
    for (const Incident& incident : result.incidents) change(picture, incident.by, incident.to, incident.isGood ? STOOD_BY_HIM : NEARLY_SHOT_HIM);
}

void teach(Campaign& campaign, const Sortie& sortie, const BattleResult& result) {
    Picture& picture = campaign.picture;
    for (const int id : sortie.people) {
        Person& person = personIn(picture, id);
        const auto entry = std::ranges::find(result.people, id, &Fared::id);
        const Fared fared = entry == result.people.end() ? Fared{.id = id} : *entry;
        if (fared.fate == Fate::Dead || fared.fate == Fate::Missing) {
            person.fights++;
            continue;
        }
        const Lesson lesson = lessonFor(campaign, person, sortie.people.front());
        takeOver(campaign, person, fared);
        practise(person, fared.usedAs.value_or(person.speciality));
        if (isMouldable(person)) shape(campaign, person, sortie, fared.wasOverwhelmed || fared.fate == Fate::SeriousWound);
        person.xp += result.isWon ? lesson.won : lesson.lost;
        person.fights++;
        if (person.fights >= KNOWN_AFTER) reveal(campaign, person, [](TraitName) { return true; });
    }
}

void takeMemento(Picture& picture, int dead) {
    int best = 0;
    for (const Person& person : picture.people) {
        const bool hasOne = std::ranges::any_of(picture.mementoes, [&](const Memento& memento) { return memento.carriedBy == person.id; });
        if (!isWithUs(person) || hasOne || tieBetween(picture, dead, person.id) != Tie::Trusts) continue;
        if (!best || trustBetween(picture, dead, person.id) > trustBetween(picture, dead, best)) best = person.id;
    }
    if (!best) return;
    picture.mementoes.push_back({dead, best});
    picture.news.push_back({.kind = NewsKind::TookMemento, .person = best});
}

} // namespace kombat::district
