#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

/** The first team fights this again and again, rested each time. */
void fightAgain(Campaign& campaign, OperationKind kind, const BattleResult& result, int times, bool isNight = false, int tiredness = 0) {
    for (int i = 0; i < times; i++) {
        campaign.picture.hasFought = campaign.picture.teams[0].hasActed = false;
        campaign.truth.forces[HirkaKrynytsia].soldiers = 20;
        for (const int id : membersOf(campaign.picture, 0)) {
            personIn(campaign.picture, id).tiredness = tiredness;
            personIn(campaign.picture, id).morale = 60;
        }
        campaign.picture.operations = {{.kind = kind, .target = HirkaKrynytsia}};
        CHECK(decide(campaign, decision::Launch{.isNight = isNight}) && settle(campaign, result));
    }
}
bool has(const Campaign& campaign, TeamTrait trait, std::size_t team = 0) { return kombat::district::has(campaign.picture, team, trait); }

/** The first team with this trait already. */
Campaign with(TeamTrait trait) {
    Campaign campaign = quietCampaign();
    campaign.picture.records[0].traits = {trait};
    return campaign;
}

} // namespace

TEST("four nights in a row or one perfect one, and the team owns the night, which then tires it less") {
    Campaign campaign = quietCampaign();
    fightAgain(campaign, Raid, {}, 3, true);
    fightAgain(campaign, Raid, {}, 1, false);
    fightAgain(campaign, Raid, {}, 3, true);
    CHECK(!has(campaign, TeamTrait::OwnsTheNight));
    const int before = anyone(campaign).tiredness;
    fightAgain(campaign, Raid, {}, 1, true);
    CHECK(has(campaign, TeamTrait::OwnsTheNight) && isInNews(campaign, NewsKind::TeamEarned) && !has(campaign, TeamTrait::OwnsTheNight, 1));
    CHECK(anyone(campaign).tiredness == before);
    fightAgain(campaign, Raid, {}, 1, true);
    CHECK(anyone(campaign).tiredness < before);

    Campaign perfect = quietCampaign(), nearly = perfect;
    fightAgain(perfect, Raid, {.isWon = true, .soldiersLost = 20}, 1, true);
    fightAgain(nearly, Raid, {.isWon = true, .soldiersLost = 19}, 1, true);
    CHECK(has(perfect, TeamTrait::OwnsTheNight) && !has(nearly, TeamTrait::OwnsTheNight));
}

TEST("three times unseen makes ghosts, and what they see on a watch is always right") {
    Campaign campaign = quietCampaign();
    fightAgain(campaign, Reconnaissance, {.isWon = true, .wasUnseen = true}, 2);
    fightAgain(campaign, Reconnaissance, {.isWon = true}, 1);
    fightAgain(campaign, Reconnaissance, {.isWon = true, .wasUnseen = true}, 2);
    CHECK(!has(campaign, TeamTrait::Ghosts));
    fightAgain(campaign, Reconnaissance, {.isWon = true, .wasUnseen = true}, 1);
    CHECK(has(campaign, TeamTrait::Ghosts));
    int reports = 0, right = 0;
    for (std::uint32_t seed = 1; seed <= 100; seed++) {
        campaign.truth.rng = seed;
        campaign.truth.forces[HirkaKrynytsia] = {.soldiers = 10, .hasGuns = true};
        campaign.picture.reports.clear();
        campaign.picture.teams[0] = {.at = RachyiBrid, .duty = Duty::Scout, .scouts = HirkaKrynytsia};
        listenAtDawn(campaign);
        const auto report = std::ranges::find(campaign.picture.reports, Source::Scouts, &Report::source);
        reports += report != campaign.picture.reports.end();
        right += report != campaign.picture.reports.end() && report->hasGuns && !report->hasDrones && report->strength == Strength::Held;
    }
    CHECK(reports == 100 && right == 100);
}

TEST("whoever holds the same place twice becomes a bridge holder and digs twice as fast") {
    Campaign campaign = quietCampaign();
    for (int i = 0; i < 2; i++) {
        CHECK(!has(campaign, TeamTrait::BridgeHolders));
        campaign.picture.hasFought = campaign.picture.teams[0].hasActed = false;
        attackNow(campaign, HirkaKrynytsia, RachyiBrid, 8);
        CHECK(fight(campaign, {.kind = Hold, .target = RachyiBrid}, {.isWon = true}));
    }
    CHECK(has(campaign, TeamTrait::BridgeHolders));
    const auto dugIn = [](Campaign now) {
        now.picture.garrisons[RachyiBrid] = {};
        endDay(now);
        return now.picture.garrisons[RachyiBrid].dug;
    };
    CHECK(dugIn(with(TeamTrait::BridgeHolders)) == 2 * dugIn(quietCampaign()));
}

TEST("drone hunters keep his drones off the place where they stand, but not his guns") {
    Campaign earned = quietCampaign();
    fightAgain(earned, Raid, {.dronesLost = 2}, 3);
    CHECK(has(earned, TeamTrait::DroneHunters));
    for (const bool hasGuns : {false, true}) {
        Campaign campaign = with(TeamTrait::DroneHunters);
        campaign.truth.forces[HirkaKrynytsia] = {.soldiers = 5, .drones = 3, .hasGuns = hasGuns};
        campaign.truth.disturbed[HirkaKrynytsia] = campaign.picture.day - 9;
        campaign.picture.garrisons[RachyiBrid].allies = 10;
        plotAtNight(campaign);
        CHECK((campaign.picture.garrisons[RachyiBrid].allies < 10) == hasGuns);
    }
}

TEST("a team that brings everybody out takes losses less hard, until somebody is left behind") {
    Campaign campaign = quietCampaign();
    const int id = membersOf(campaign.picture, 0)[1], other = membersOf(campaign.picture, 0)[2];
    for (int i = 0; i < 3; i++) {
        CHECK(!has(campaign, TeamTrait::NobodyLeftBehind));
        fightAgain(campaign, Raid, {.people = {{.id = id, .fate = Fate::SeriousWound}}}, 1);
        fightAgain(campaign, Raid, {}, 1); // a fight without casualties changes nothing
        send(campaign.picture, personIn(campaign.picture, id), Whereabouts::Ready);
        personIn(campaign.picture, id).team = 0;
    }
    CHECK(has(campaign, TeamTrait::NobodyLeftBehind));
    const auto griefOf = [&](Campaign now) {
        personIn(now.picture, other).morale = 60;
        personIn(now.picture, other).traits.clear();
        bury(now, personIn(now.picture, id), {}, false);
        return 60 - personOf(now.picture, other).morale;
    };
    Campaign without = campaign;
    without.picture.records[0].traits.clear();
    CHECK(griefOf(campaign) < griefOf(without));
    fightAgain(campaign, Raid, {.people = {{.id = id, .fate = Fate::Missing}}}, 1);
    CHECK(!has(campaign, TeamTrait::NobodyLeftBehind) && isInNews(campaign, NewsKind::TeamLost));
}

TEST("too many fights without rest wear a team thin, and a real rest helps") {
    Campaign campaign = quietCampaign();
    fightAgain(campaign, Raid, {}, 2, false, 60);
    CHECK(!has(campaign, TeamTrait::WornThin));
    fightAgain(campaign, Raid, {}, 1, false, 60);
    CHECK(has(campaign, TeamTrait::WornThin));
    Campaign fine = campaign;
    fine.picture.records[0].traits.clear();
    for (Campaign* one : {&campaign, &fine}) passNight(*one);
    CHECK(anyone(campaign).morale < anyone(fine).morale && has(campaign, TeamTrait::WornThin));
    for (const int id : membersOf(campaign.picture, 0)) personIn(campaign.picture, id).tiredness = 0;
    passNight(campaign);
    CHECK(!has(campaign, TeamTrait::WornThin));
}

TEST("the battle knows what the team has earned, and a team that is gone takes it along") {
    Campaign campaign = with(TeamTrait::Ghosts);
    Campaign fighting = campaign;
    CHECK(begin(fighting, {.kind = Raid, .target = HirkaKrynytsia}) && battleOrderOf(fighting)->teamTraits == std::vector{TeamTrait::Ghosts});
    for (const int id : membersOf(campaign.picture, 0)) personIn(campaign.picture, id).team.reset();
    passNight(campaign);
    CHECK(!has(campaign, TeamTrait::Ghosts));
}
