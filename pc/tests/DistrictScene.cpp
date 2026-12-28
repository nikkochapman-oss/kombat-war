#include "DistrictScene.h"

namespace scene {

Campaign quietCampaign(std::uint32_t seed) {
    Campaign campaign = *newCampaign(seed, {School::Assault, {TraitName::Ox}, {}});
    campaign.truth.attack.reset();
    campaign.truth.nextPlan = campaign.picture.phaseBegan = campaign.picture.day + 1000;
    campaign.picture.operations.clear();
    campaign.picture.warnings.clear();
    campaign.picture.reports.clear();
    campaign.picture.tip.reset();
    return campaign;
}

void attackNow(Campaign& campaign, PlaceId from, PlaceId target, int soldiers) {
    campaign.truth.forces[from].soldiers = soldiers;
    campaign.truth.attack = Attack{from, target, campaign.picture.day, 0, Force{.soldiers = soldiers}};
}

bool begin(Campaign& campaign, const Operation& operation, std::size_t team) {
    campaign.picture.operations.push_back(operation);
    return decide(campaign, decision::Launch{.operation = campaign.picture.operations.size() - 1, .team = team});
}

bool fight(Campaign& campaign, const Operation& operation, const BattleResult& result, std::size_t team) { return begin(campaign, operation, team) && settle(campaign, result); }

Person& anyone(Campaign& campaign, std::size_t team) {
    const std::vector<int> members = membersOf(campaign.picture, team);
    return personIn(campaign.picture, *std::ranges::find_if(members, [&](int id) { return id != campaign.picture.commander; }));
}

bool isInNews(const Campaign& campaign, NewsKind kind) { return std::ranges::find(campaign.picture.news, kind, &News::kind) != campaign.picture.news.end(); }

BattleOrder orderFor(OperationKind kind, PlaceId place, const Force& enemy) {
    static const Campaign campaign = quietCampaign();
    BattleOrder order;
    order.kind = kind;
    order.place = place;
    order.phase = Phase::Drones;
    order.seed = 5;
    for (const int id : membersOf(campaign.picture, 0)) order.people.push_back(personOf(campaign.picture, id));
    order.stores = campaign.picture.stores;
    order.enemy = enemy;
    order.enemyWorks = worksOf(enemy.dug);
    order.isTargetThere = kind == OperationKind::KillOrCapture;
    return order;
}

std::string pictureOf(const Campaign& campaign) {
    Campaign seen;
    seen.picture = campaign.picture;
    return save(seen);
}

} // namespace scene
