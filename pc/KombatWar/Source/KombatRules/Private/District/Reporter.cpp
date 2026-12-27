// The war reporter. What people read about us comes back as equipment and gifts, and whoever lets a civilian get hurt is blamed.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int COMES = 10, STAYS = 3;               // percent a night, and days
constexpr int SEES_ENOUGH = 65;                    // percent, from near by. From the front it is always enough
constexpr int PRAISE = 3, BLAME = 12;              // standing
constexpr int PROPER_DRONES = 4, ROCKETS = 3;      // equipment for a clean win
constexpr int FEWEST_GIFTS = 3, MOST_GIFTS = 6;    // drones that ordinary people pay for
constexpr int COMFORT = 3;                         // morale, when people write to us

void bring(Picture& picture, NewsKind kind, Supply item, int number) {
    picture.stories++;
    picture.stores[item] += number;
    picture.news.push_back({.kind = kind, .item = item, .count = number});
}

} // namespace

void expectReporter(Campaign& campaign) {
    Picture& picture = campaign.picture;
    if (picture.reporterLeaves == picture.day) picture.reporterLeaves.reset();
    if (picture.reporterLeaves || !happens(campaign.truth.rng, COMES)) return;
    picture.reporterLeaves = picture.day + STAYS;
    picture.news.push_back({.kind = NewsKind::ReporterCame});
}

void writeStory(Campaign& campaign, Closeness closeness, const BattleResult& result) {
    Picture& picture = campaign.picture;
    picture.reporterLeaves.reset(); // hurt, or in a hurry to write it down
    if (result.isReporterHurt) {
        impress(picture, -BLAME);
        picture.news.push_back({.kind = NewsKind::ReporterHurt});
        return;
    }
    const Fought& entry = picture.diary.back();
    const int gone = entry.dead + entry.leftBehind;
    const bool isClean = result.isWon && !gone, isBrutal = gone >= 2 || (gone + entry.wounded) * 2 >= entry.sent;
    const bool hasSeenIt = closeness == Closeness::Front || (closeness == Closeness::Near && happens(campaign.truth.rng, SEES_ENOUGH));
    if (hasSeenIt && isBrutal) {
        bring(picture, NewsKind::StoryOfSympathy, Supply::HomeMadeFpv, between(campaign.truth.rng, FEWEST_GIFTS, MOST_GIFTS));
        for (const int id : readyPeople(picture)) cheer(personIn(picture, id), COMFORT);
    } else if (hasSeenIt && isClean) {
        impress(picture, PRAISE);
        if (result.used[Supply::HomeMadeFpv]) bring(picture, NewsKind::StoryOfPraise, Supply::RadioFpv, PROPER_DRONES); // people saw what they fly with
        else bring(picture, NewsKind::StoryOfPraise, Supply::M72, ROCKETS);
    } else {
        picture.news.push_back({.kind = NewsKind::NoStory});
    }
}

} // namespace kombat::district
