// What the player is told. A report is made from the truth once, can be wrong from the start, and stays as it is while the
// truth goes on.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int REPORT_LASTS = 10, WARNING_LASTS = 5, TIP_LASTS = 4;            // days until nobody speaks of it any more
constexpr int WEAK = 60, HELD = 130, STRONG = 220;                            // might up to which a place seems weak, held and strong
constexpr int RIGHT_REGION = 85, RIGHT_TARGET = 80, RIGHT_TIME = 65;          // percent
constexpr int FALSE_ALARM = 5, RUMOUR_OF_OFFICER = 6, RIGHT_BED = 70;
constexpr int LETS_SLIP = 35, FINDS_THE_TONE = 15;                            // percent, when a prisoner is questioned
constexpr int NOTICED_ANYWAY = 12, FROM_HIGH_GROUND = 25, BY_SCOUTS = 25, BY_GOOD_LEADER = 20; // chance a day that an attack is noticed

/** How often a source has something to say, and how often it is right. In percent. */
struct Voice {
    Source source{};
    int speaks = 0, right = 0;
};
constexpr Voice LOCALS{Source::Locals, 30, 60}, BRIGADE{Source::Brigade, 25, 70}, DRONES{Source::Drones, 60, 85}, HIGH_GROUND{Source::HighGround, 70, 85}, SCOUTS{Source::Scouts, 90, 90}, GHOSTS{Source::Scouts, 100, 100};

/** One step more or less than it is. */
template <class Scale> Scale misjudged(std::uint32_t& rng, Scale real) {
    const int off = happens(rng, 50) ? 1 : -1, level = static_cast<int>(real), top = static_cast<int>(COUNT_OF<Scale>) - 1;
    return static_cast<Scale>(level + off < 0 || level + off > top ? level - off : level + off);
}

/** The enemy's places next to ours. */
std::vector<PlaceId> facingUs(const Holders& holders) {
    std::vector<PlaceId> places;
    for (const PlaceId place : allPlaces()) {
        if (holders[place] == Holder::Them && isAtFront(holders, place)) places.push_back(place);
    }
    return places;
}

void hear(Campaign& campaign, Voice voice, const std::vector<PlaceId>& places) {
    std::uint32_t& rng = campaign.truth.rng;
    if (!places.empty() && happens(rng, voice.speaks)) reportOn(campaign, pick(rng, places), voice.source, voice.right, campaign.picture.day);
}

std::vector<PlaceId> hisNeighboursOf(const Holders& holders, PlaceId place) {
    std::vector<PlaceId> places;
    std::ranges::copy_if(neighboursOf(place), std::back_inserter(places), [&](PlaceId next) { return holders[next] == Holder::Them; });
    return places;
}

bool hasPilot(const Picture& picture, std::size_t team) {
    return std::ranges::any_of(membersOf(picture, team), [&](int id) { return personOf(picture, id).speciality == Speciality::Drones; });
}

bool leadsWith(const Campaign& campaign, std::size_t team, TraitName trait) {
    const int leader = leaderOf(campaign.picture, team);
    return leader && hasTrait(campaign, personOf(campaign.picture, leader), trait);
}

/** Has he had more than he can take from this one? A frightened man and an officer do not let anybody shout at them. */
bool shutsUp(const Captive& captive, PrisonerNature nature, Manner manner) { return manner == Manner::Hothead && (nature == PrisonerNature::Frightened || captive.rank == PrisonerRank::Officer); }

/** The chance in percent that he talks. The more he knows, the less he says. */
int willingness(const Captive& captive, PrisonerNature nature, Manner manner) {
    if (nature == PrisonerNature::Silent) return manner == Manner::Hothead ? LETS_SLIP : 0;
    const bool isFrightened = nature == PrisonerNature::Frightened, isSpecialist = captive.role != PrisonerRole::Rifle;
    int talks = (isFrightened ? 85 : 65) - static_cast<int>(captive.rank) * 8 - (isSpecialist ? 10 : 0);
    if (manner == Manner::Hothead && nature == PrisonerNature::Tired) talks /= 2;
    if (manner == Manner::Calm || (manner == Manner::Talker && isFrightened)) talks += FINDS_THE_TONE;
    return talks;
}

/** Whoever has a view of what is going on says so, and the more there are, the likelier the attack is noticed. */
void watchForAttack(Campaign& campaign) {
    const Picture& picture = campaign.picture;
    std::uint32_t& rng = campaign.truth.rng;
    if (!campaign.truth.attack) {
        if (happens(rng, FALSE_ALARM)) campaign.picture.warnings.push_back({.day = picture.day, .source = Source::Locals, .region = static_cast<Region>(between(rng, 0, 2))});
        return;
    }
    const Attack& attack = *campaign.truth.attack;
    if (attack.underway) return; // now everybody knows
    if (happens(rng, NOTICED_ANYWAY)) warn(campaign, Source::Brigade);
    const auto canSeeIt = [&](PlaceId place) { return areNeighbours(place, attack.from) || areNeighbours(place, attack.target); };
    const bool isSeenFromAbove = std::ranges::any_of(allPlaces(), [&](PlaceId place) { return picture.holders[place] == Holder::Us && placeOf(place).use == PlaceUse::HighGround && canSeeIt(place); });
    if (isSeenFromAbove && picture.weather != Weather::Fog && happens(rng, FROM_HIGH_GROUND)) warn(campaign, Source::HighGround);
    for (std::size_t i = 0; i < TEAMS; i++) {
        if (membersOf(picture, i).empty()) continue;
        const Team& team = picture.teams[i];
        if (team.scouts == attack.from && happens(rng, BY_SCOUTS)) warn(campaign, Source::Scouts);
        if (canSeeIt(team.at) && leadsWith(campaign, i, TraitName::ReportsEarly) && happens(rng, BY_GOOD_LEADER)) warn(campaign, Source::Scouts);
    }
}

void forgetOldNews(Picture& picture) {
    std::erase_if(picture.reports, [&](const Report& report) { return picture.day - report.day > REPORT_LASTS || picture.holders[report.place] == Holder::Us; });
    std::erase_if(picture.warnings, [&](const Warning& warning) { return picture.day - warning.day > WARNING_LASTS || (warning.target && picture.holders[*warning.target] == Holder::Them); });
    if (picture.tip && (picture.day - picture.tip->day > TIP_LASTS || picture.holders[picture.tip->place] == Holder::Us)) picture.tip.reset();
}

void tipOff(Campaign& campaign, Source source, int right) {
    std::uint32_t& rng = campaign.truth.rng;
    const std::vector<PlaceId> places = facingUs(campaign.picture.holders);
    const bool isInReach = std::ranges::find(places, campaign.truth.officer) != places.end();
    if (places.empty()) return;
    campaign.picture.tip = Tip{isInReach && happens(rng, right) ? campaign.truth.officer : pick(rng, places), campaign.picture.day, source};
}

} // namespace

Strength strengthOf(const Force& force) {
    const int might = mightOf(force);
    return might <= WEAK ? Strength::Weak : might <= HELD ? Strength::Held : might <= STRONG ? Strength::Strong : Strength::Massed;
}

const Report* newestReport(const Picture& picture, PlaceId place) {
    const Report* newest = nullptr;
    for (const Report& report : picture.reports) {
        if (report.place == place && (!newest || report.day >= newest->day)) newest = &report;
    }
    return newest;
}

void reportOn(Campaign& campaign, PlaceId place, Source source, int right, int day) {
    std::uint32_t& rng = campaign.truth.rng;
    const Force& force = campaign.truth.forces[place];
    const auto seen = [&](bool isThere) { return happens(rng, right) ? isThere : !isThere; };
    Report report{place, day, source, strengthOf(force), worksOf(force.dug), seen(force.vehicles > 0), seen(force.drones > 0), seen(force.hasGuns)};
    if (!happens(rng, right)) report.strength = misjudged(rng, report.strength);
    if (!happens(rng, right)) report.works = misjudged(rng, report.works);
    std::vector<Report>& reports = campaign.picture.reports;
    std::erase_if(reports, [&](const Report& old) { return old.place == place && old.source == source; });
    reports.push_back(report);
}

void warn(Campaign& campaign, Source source, int steps) {
    if (!campaign.truth.attack || campaign.truth.attack->underway) return;
    std::uint32_t& rng = campaign.truth.rng;
    Attack& attack = *campaign.truth.attack;
    attack.found += steps;
    Warning warning{.day = campaign.picture.day, .source = source, .region = placeOf(attack.target).region};
    if (attack.found == 1) {
        if (!happens(rng, RIGHT_REGION)) warning.region = static_cast<Region>(between(rng, 0, 2));
    } else {
        std::vector<PlaceId> threatened; // a wrong guess is still a place that he could go for
        std::ranges::copy_if(neighboursOf(attack.from), std::back_inserter(threatened), [&](PlaceId place) { return campaign.picture.holders[place] == Holder::Us; });
        warning.target = happens(rng, RIGHT_TARGET) || threatened.empty() ? attack.target : pick(rng, threatened);
        warning.region = placeOf(*warning.target).region;
    }
    if (attack.found > 2) {
        const int days = attack.day - campaign.picture.day + (happens(rng, RIGHT_TIME) ? 0 : between(rng, -2, 2));
        warning.when = days <= 1 ? When::Soon : days <= 3 ? When::InAFewDays : When::Later;
        warning.strength = strengthOf(campaign.truth.forces[attack.from]);
    }
    std::erase_if(campaign.picture.warnings, [&](const Warning& old) { return old.source == source; });
    campaign.picture.warnings.push_back(warning);
}

void listenAtDawn(Campaign& campaign) {
    Picture& picture = campaign.picture;
    forgetOldNews(picture);
    const std::vector<PlaceId> facing = facingUs(picture.holders);
    hear(campaign, LOCALS, facing);
    hear(campaign, BRIGADE, facing);
    for (const PlaceId place : allPlaces()) {
        const bool isLookout = picture.holders[place] == Holder::Us && placeOf(place).use == PlaceUse::HighGround;
        if (isLookout && picture.weather != Weather::Fog) hear(campaign, HIGH_GROUND, hisNeighboursOf(picture.holders, place));
    }
    for (std::size_t i = 0; i < TEAMS; i++) {
        if (membersOf(picture, i).empty()) continue;
        const Team& team = picture.teams[i];
        if (hasPilot(picture, i) && isFlyingWeather(picture.weather)) hear(campaign, DRONES, hisNeighboursOf(picture.holders, team.at));
        if (team.duty == Duty::Scout && team.scouts && picture.holders[*team.scouts] == Holder::Them && !team.hasActed) hear(campaign, has(picture, i, TeamTrait::Ghosts) ? GHOSTS : SCOUTS, {*team.scouts});
    }
    watchForAttack(campaign);
    if (happens(campaign.truth.rng, RUMOUR_OF_OFFICER)) tipOff(campaign, Source::Locals, RIGHT_BED);
}

Manner mannerOf(const Campaign& campaign, const Person& person) {
    const auto hasOne = [&](std::initializer_list<TraitName> traits) { return std::ranges::any_of(traits, [&](TraitName trait) { return hasTrait(campaign, person, trait); }); };
    if (hasOne({TraitName::Hothead})) return Manner::Hothead;
    if (hasOne({TraitName::CalmUnderFire, TraitName::SteadyVoice, TraitName::KnowsHisPeople})) return Manner::Calm;
    return hasOne({TraitName::Talker}) ? Manner::Talker : Manner::Usual;
}

Answer question(Campaign& campaign, const Captive& captive, PrisonerNature nature, Manner manner) {
    using enum PrisonerRank;
    std::uint32_t& rng = campaign.truth.rng;
    const Holders& holders = campaign.picture.holders;
    if (shutsUp(captive, nature, manner)) return Answer::ShutUp;
    if (!happens(rng, willingness(captive, nature, manner))) return Answer::Nothing;
    if (captive.rank == Conscript) return Answer::KnowsNothing; // only the men he came with, and that fight is over
    const int age = campaign.picture.day - captive.takenOn, right = nature == PrisonerNature::Liar ? 10 : within(30, 90 - age * 10, 90);
    if (captive.rank == Officer && campaign.truth.attack && !campaign.truth.attack->underway && nature != PrisonerNature::Liar) {
        warn(campaign, Source::Prisoner, 2);
        return Answer::Talked;
    }
    if (captive.rank == Officer || captive.role == PrisonerRole::Staff) {
        tipOff(campaign, Source::Prisoner, right);
        return Answer::Talked;
    }
    std::vector<PlaceId> known; // a specialist knows where the others of his trade are, everybody else the next places
    for (const PlaceId place : facingUs(holders)) {
        const Force& force = campaign.truth.forces[place];
        const bool isNear = place == captive.takenAt || areNeighbours(place, captive.takenAt);
        if (captive.role == PrisonerRole::DronePilot ? force.drones > 0 : captive.role == PrisonerRole::Gunner ? force.hasGuns : isNear) known.push_back(place);
    }
    if (known.empty()) return Answer::KnowsNothing;
    reportOn(campaign, pick(rng, known), Source::Prisoner, right, captive.takenOn);
    return Answer::Talked;
}

} // namespace kombat::district
