#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

/** The reporter came along on a raid, and it ended like this. */
Campaign afterRaid(Closeness closeness, const BattleResult& result, std::uint32_t seed = 1) {
    Campaign campaign = quietCampaign(seed);
    campaign.picture.reporterLeaves = campaign.picture.day + 2;
    campaign.picture.operations = {{.kind = Raid, .target = HirkaKrynytsia}};
    CHECK(decide(campaign, decision::Launch{.reporter = closeness}) && battleOrderOf(campaign)->reporter == closeness);
    CHECK(settle(campaign, result) && !campaign.picture.reporterLeaves);
    return campaign;
}

BattleResult bloody() {
    const std::vector<int> team = membersOf(quietCampaign().picture, 0);
    return {.isWon = true, .people = {{.id = team[1], .fate = Fate::Dead}, {.id = team[2], .fate = Fate::Dead}}};
}

} // namespace

TEST("a reporter turns up now and then, waits a few days, and only then can somebody take him along") {
    Campaign campaign = quietCampaign();
    campaign.picture.operations = {{.kind = Raid, .target = HirkaKrynytsia}};
    CHECK(whyNot(campaign.picture, decision::Launch{.reporter = Closeness::Near}) == Objection::NoReporter && whyNot(campaign.picture, decision::Launch{}) == Objection::None);
    int came = 0, there = 0;
    for (int day = 0; day < 300; day++) {
        campaign.picture.news.clear();
        campaign.picture.day++;
        expectReporter(campaign);
        came += isInNews(campaign, NewsKind::ReporterCame);
        there += campaign.picture.reporterLeaves.has_value();
    }
    CHECK(came > 10 && came < 40 && there >= 3 * (came - 1) && there <= 3 * came);
}

TEST("a clean win brings praise and equipment, and proper drones to those who fly home-made ones") {
    BattleResult result{.isWon = true};
    const Campaign rockets = afterRaid(Closeness::Front, result), unseen = afterRaid(Closeness::Back, result);
    CHECK(isInNews(rockets, NewsKind::StoryOfPraise) && isInNews(unseen, NewsKind::NoStory) && rockets.picture.standing > unseen.picture.standing);
    CHECK(rockets.picture.stores[Supply::M72] > unseen.picture.stores[Supply::M72] && rockets.picture.stories == 1 && unseen.picture.stories == 0);
    result.used[Supply::HomeMadeFpv] = 1;
    CHECK(afterRaid(Closeness::Front, result).picture.stores[Supply::RadioFpv] > unseen.picture.stores[Supply::RadioFpv]);
}

TEST("a brutal fight brings gifts and letters") {
    Campaign seen = afterRaid(Closeness::Front, bloody()), unseen = afterRaid(Closeness::Back, bloody());
    CHECK(isInNews(seen, NewsKind::StoryOfSympathy) && seen.picture.stores[Supply::HomeMadeFpv] > unseen.picture.stores[Supply::HomeMadeFpv]);
    CHECK(anyone(seen).morale > anyone(unseen).morale);
}

TEST("from near by he sometimes misses the story, and an ordinary bad day is none") {
    int stories = 0;
    for (std::uint32_t seed = 1; seed <= 60; seed++) stories += afterRaid(Closeness::Near, {.isWon = true}, seed).picture.stories;
    CHECK(stories > 25 && stories < 55 && afterRaid(Closeness::Front, {}).picture.stories == 0);
}

TEST("if the reporter is hurt, brigade blames us and nothing is written") {
    const Campaign hurt = afterRaid(Closeness::Front, {.isWon = true, .isReporterHurt = true}), fine = afterRaid(Closeness::Back, {.isWon = true});
    CHECK(isInNews(hurt, NewsKind::ReporterHurt) && hurt.picture.standing + 10 < fine.picture.standing && hurt.picture.stories == 0);
}
