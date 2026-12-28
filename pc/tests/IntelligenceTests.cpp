#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;

namespace {

constexpr Force STRONG{.soldiers = 20, .skill = 0, .vehicles = 2, .dug = 50};

/** In how many of 1000 reports a source is right about the strength. */
int rightAbout(int right) {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia] = STRONG;
    int count = 0;
    for (int i = 0; i < 1000; i++) {
        reportOn(campaign, HirkaKrynytsia, Source::Locals, right, campaign.picture.day);
        count += newestReport(campaign.picture, HirkaKrynytsia)->strength == Strength::Massed;
    }
    return count;
}

} // namespace

TEST("a report says how it was on that day, and stays as it is while the truth goes on") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia] = STRONG;
    CHECK(fight(campaign, {.kind = OperationKind::Reconnaissance, .target = HirkaKrynytsia}, {.isWon = true}));
    const Report report = *newestReport(campaign.picture, HirkaKrynytsia);
    CHECK(report.strength == Strength::Massed && report.hasVehicles && !report.hasDrones && report.works == Works::Trench && report.day == campaign.picture.day && report.source == Source::Scouts);
    campaign.truth.forces[HirkaKrynytsia] = {};
    campaign.picture.day += 4;
    CHECK(newestReport(campaign.picture, HirkaKrynytsia)->strength == Strength::Massed && newestReport(campaign.picture, HirkaKrynytsia)->day == campaign.picture.day - 4);
}

TEST("some sources are wrong more often than others, and none knows it") {
    CHECK(rightAbout(100) == 1000 && rightAbout(60) > 550 && rightAbout(60) < 650);
}

TEST("nobody speaks of old reports any more, or of places that are ours by now") {
    Campaign campaign = quietCampaign();
    reportOn(campaign, HirkaKrynytsia, Source::Locals, 100, campaign.picture.day - 11);
    reportOn(campaign, SokolynaMohyla, Source::Locals, 100, campaign.picture.day);
    campaign.picture.holders[SokolynaMohyla] = Holder::Us;
    campaign.picture.teams = {};
    campaign.picture.weather = Weather::Fog;
    listenAtDawn(campaign);
    CHECK(std::ranges::none_of(campaign.picture.reports, [&](const Report& report) { return report.place == SokolynaMohyla || report.day != campaign.picture.day; }));
}

TEST("nobody warns of an attack on a place any more that he has taken by now") {
    for (const Holder holder : {Holder::Us, Holder::Them}) {
        Campaign campaign = quietCampaign();
        campaign.picture.warnings.push_back({.day = campaign.picture.day, .source = Source::HighGround, .target = SovynyiHai});
        campaign.picture.holders[SovynyiHai] = holder;
        listenAtDawn(campaign);
        CHECK(std::ranges::any_of(campaign.picture.warnings, [](const Warning& warning) { return warning.target == SovynyiHai; }) == (holder == Holder::Us));
    }
}

TEST("what is known about an attack starts vague and gets sharper with every source") {
    Campaign campaign = quietCampaign();
    warn(campaign, Source::Locals);
    CHECK(campaign.picture.warnings.empty());
    campaign.truth.attack = Attack{SokolynaMohyla, SovynyiHai, campaign.picture.day + 3};
    warn(campaign, Source::Locals);
    CHECK(campaign.picture.warnings.size() == 1 && !campaign.picture.warnings[0].target && !campaign.picture.warnings[0].when);
    warn(campaign, Source::Brigade);
    CHECK(campaign.picture.warnings[1].target && !campaign.picture.warnings[1].when);
    warn(campaign, Source::Scouts);
    CHECK(campaign.picture.warnings[2].target && campaign.picture.warnings[2].when && campaign.picture.warnings[2].strength);
}

TEST("warnings are mostly right about the place, and a wrong one still makes sense") {
    int right = 0;
    for (std::uint32_t seed = 1; seed <= 300; seed++) {
        Campaign campaign = quietCampaign(seed);
        campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3};
        campaign.picture.holders[SokolynaMohyla] = Holder::Us;
        warn(campaign, Source::Scouts, 2);
        const PlaceId target = *campaign.picture.warnings[0].target;
        CHECK(areNeighbours(target, HirkaKrynytsia) && campaign.picture.holders[target] == Holder::Us);
        right += target == RachyiBrid;
    }
    CHECK(right > 240 && right < 300);
}

TEST("an attack is noticed more often from high ground, by scouts, and by a leader who reports early") {
    const auto noticed = [](void (*change)(Campaign&)) {
        int count = 0;
        for (std::uint32_t seed = 1; seed <= 200; seed++) {
            Campaign campaign = quietCampaign(seed);
            campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3};
            campaign.picture.weather = Weather::Clear;
            change(campaign);
            listenAtDawn(campaign);
            count += campaign.truth.attack->found > 0;
        }
        return count;
    };
    const int usual = noticed([](Campaign&) {});
    CHECK(noticed([](Campaign& campaign) { campaign.picture.holders[SokolynaMohyla] = Holder::Us; }) > usual + 20);
    CHECK(noticed([](Campaign& campaign) { campaign.picture.teams[0].scouts = HirkaKrynytsia; }) > usual + 20);
    CHECK(noticed([](Campaign& campaign) { personIn(campaign.picture, campaign.picture.commander).traits.push_back(TraitName::ReportsEarly); }) > usual + 15);
}

TEST("small drones bring no reports in fog") {
    const auto reports = [](Weather weather) {
        int count = 0;
        for (std::uint32_t seed = 1; seed <= 100; seed++) {
            Campaign campaign = quietCampaign(seed);
            anyone(campaign).speciality = Speciality::Drones;
            campaign.picture.weather = weather;
            listenAtDawn(campaign);
            count += static_cast<int>(std::ranges::count(campaign.picture.reports, Source::Drones, &Report::source));
        }
        return count;
    };
    CHECK(reports(Weather::Fog) == 0 && reports(Weather::Clear) > 30);
}

TEST("a team can scout only what it can see") {
    Campaign campaign = quietCampaign();
    CHECK(decide(campaign, decision::SetDuty{0, Duty::Scout, HirkaKrynytsia}) && campaign.picture.teams[0].scouts == HirkaKrynytsia);
    CHECK(whyNot(campaign.picture, decision::SetDuty{0, Duty::Scout, KozachyiZymnyk}) == Objection::NotAtFront && whyNot(campaign.picture, decision::SetDuty{0, Duty::Scout}) == Objection::NotAtFront);
    CHECK(decide(campaign, decision::SetDuty{0, Duty::Hold}) && !campaign.picture.teams[0].scouts);
}

TEST("a raid on his guns is offered only where somebody has seen something, right or wrong") {
    Campaign campaign = quietCampaign();
    for (const PlaceId place : allPlaces()) campaign.truth.forces[place].hasGuns = campaign.picture.holders[place] == Holder::Them;
    const auto offers = [&] {
        int count = 0;
        for (int i = 0; i < 200; i++) {
            campaign.picture.operations.clear();
            offerOperations(campaign);
            count += static_cast<int>(std::ranges::count(campaign.picture.operations, OperationKind::Raid, &Operation::kind));
        }
        return count;
    };
    CHECK(offers() == 0);
    campaign.picture.reports.push_back({.place = HirkaKrynytsia, .day = campaign.picture.day, .hasGuns = true});
    CHECK(offers() > 20);
}

TEST("a source that is often wrong is wrong about the trenches as well") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia] = STRONG;
    int right = 0;
    for (int i = 0; i < 1000; i++) {
        reportOn(campaign, HirkaKrynytsia, Source::Locals, 60, campaign.picture.day);
        right += newestReport(campaign.picture, HirkaKrynytsia)->works == Works::Trench;
    }
    CHECK(right > 550 && right < 650);
}

TEST("a team does not report on a place that has become ours, and nobody warns of an attack that everybody sees") {
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign campaign = quietCampaign(seed);
        campaign.picture.teams[0].duty = Duty::Scout;
        campaign.picture.teams[0].scouts = HirkaKrynytsia;
        campaign.picture.holders[HirkaKrynytsia] = Holder::Us;
        attackNow(campaign, SokolynaMohyla, SovynyiHai, 12);
        listenAtDawn(campaign);
        warn(campaign, Source::Prisoner, 3);
        CHECK(!newestReport(campaign.picture, HirkaKrynytsia) && campaign.picture.warnings.empty());
    }
}

TEST("nothing that the player sees depends on a truth he has not found out: not the operations, not a refusal, not the fate of the missing") {
    for (std::uint32_t seed = 1; seed <= 20; seed++) {
        Campaign campaign = quietCampaign(seed), other = campaign;
        for (const PlaceId place : allPlaces()) {
            if (campaign.picture.holders[place] == Holder::Them) other.truth.forces[place] = {.soldiers = 24, .skill = 3, .vehicles = 4, .drones = 6, .hasGuns = true, .dug = 120};
        }
        other.truth.officer = HirkaKrynytsia;
        other.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day + 1};
        const int lost = anyone(campaign).id;
        const std::string seen = pictureOf(campaign);
        for (Campaign* one : {&campaign, &other}) {
            one->picture.tip = Tip{HirkaKrynytsia, one->picture.day, Source::Locals};
            offerOperations(*one);
        }
        CHECK(pictureOf(campaign) == pictureOf(other) && pictureOf(campaign) != seen);
        for (const bool isAlive : {true, false}) {
            Campaign& one = isAlive ? campaign : other;
            CHECK(fight(one, {.kind = OperationKind::Reconnaissance, .target = SokolynaMohyla}, {.people = {{.id = lost, .fate = Fate::Missing, .isAlive = isAlive}}}));
        }
        CHECK(pictureOf(campaign) == pictureOf(other));
    }
}
