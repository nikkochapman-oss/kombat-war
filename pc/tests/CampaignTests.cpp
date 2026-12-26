#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

Battle marchNow(Campaign& campaign) { return *march(campaign, mapOf(missionOf(campaign).map)); }

/** Fights the next battle on paper: the given side wins. */
void fight(Campaign& campaign, int winner) {
    Battle battle = marchNow(campaign);
    battle.over = Verdict{winner, Ending::Time};
    CHECK(settle(campaign, battle));
}

Unit& own(Battle& battle, KindId kind) {
    return *std::ranges::find_if(battle.units, [&](const Unit& unit) { return unit.side == 0 && unit.kind == kind; });
}

bool has(const Campaign& campaign, KindId kind) { return std::ranges::find(campaign.army, kind, &Member::kind) != campaign.army.end(); }

} // namespace

TEST("damage, losses and experience come home, also from inside a vehicle") {
    Campaign campaign = newCampaign(1);
    Battle battle = marchNow(campaign);
    Unit &tank = own(battle, KindId::T64), &carrier = own(battle, KindId::Mtlb), &squad = own(battle, KindId::UaSquad);
    tank.hp = 40.4;
    tank.kills = 2;
    squad.men[0].hp = squad.men[1].hp = 0;
    transfer(battle.units, squad, carrier.riders);
    battle.over = Verdict{0, Ending::Time};
    CHECK(settle(campaign, battle) && !settle(campaign, battle));
    CHECK(campaign.army[0].hp == 40 && campaign.army[0].xp == XP.survived + XP.won + 2 * XP.kill);
    CHECK(campaign.army[2].crew.size() == 4 && campaign.report->promoted.size() == 1);
}

TEST("a crew that gets out of its tank takes over the next vehicle, with half of what it knew") {
    Campaign campaign = newCampaign(1);
    campaign.army[0].xp = 8;
    campaign.army[0].trait = Trait::Out;
    const std::vector<std::string> crew = campaign.army[0].crew;
    Battle battle = marchNow(campaign);
    Action action;
    destroy(battle, own(battle, KindId::T64), action);
    battle.over = Verdict{0, Ending::Time};
    CHECK(settle(campaign, battle) && !has(campaign, KindId::T64) && nextCrew(campaign)->crew == crew);
    campaign.points = 50;
    CHECK(whyNoRecruit(campaign, KindId::T64) == Refusal::NotOnOffer);
    CHECK(recruit(campaign, KindId::Bohdana));
    const Member& gun = campaign.army.back();
    CHECK(gun.crew.size() == 4 && std::equal(crew.begin(), crew.end(), gun.crew.begin()) && gun.xp == 3 && gun.trait == Trait::Out && campaign.crews.empty());
}

TEST("repairs cost points and bring a unit back to full strength") {
    Campaign campaign = newCampaign(1);
    Member &tank = campaign.army[0], &squad = campaign.army[2];
    CHECK(repairCost(tank) == 0 && !repair(campaign, tank.id));
    tank.hp = 50;
    squad.crew.resize(3);
    campaign.points = repairCost(tank) + repairCost(squad);
    CHECK(repair(campaign, tank.id) && repair(campaign, squad.id));
    CHECK(tank.hp == kindOf(tank.kind).hp && squad.crew.size() == 6 && campaign.points == 0);
}

TEST("nothing can be bought without points, room, or during a battle") {
    Campaign campaign = newCampaign(1);
    campaign.points = 0;
    CHECK(whyNoRecruit(campaign, KindId::UaSquad) == Refusal::NotEnoughPoints);
    campaign.points = 500;
    while (campaign.army.size() < ARMY_LIMIT) CHECK(recruit(campaign, KindId::FpvTeam));
    CHECK(whyNoRecruit(campaign, KindId::FpvTeam) == Refusal::ArmyFull);
    CHECK(!march(campaign, mapOf(MapId::Town)) && march(campaign, mapOf(MapId::River)));
    const std::string before = textOf(campaign);
    CHECK(!recruit(campaign, KindId::FpvTeam) && !dismiss(campaign, 1) && !march(campaign, mapOf(MapId::River)));
    CHECK(textOf(campaign) == before);
}

TEST("a lost battle is fought again, two in a row end the campaign, and winning all of them wins it") {
    Campaign unlucky = newCampaign(1);
    fight(unlucky, 1);
    CHECK(unlucky.stage == 0 && !unlucky.over);
    fight(unlucky, 1);
    CHECK(unlucky.over == CampaignResult::Lost && !canMarch(unlucky));
    Campaign lucky = newCampaign(1);
    while (!lucky.over) fight(lucky, 0);
    CHECK(lucky.over == CampaignResult::Won && lucky.stage == missions().size());
}

TEST("retreating saves the army but loses the battle") {
    Campaign campaign = newCampaign(1);
    Battle battle = marchNow(campaign);
    CHECK(applyOrder(battle, order::Retreat{}) && !applyOrder(battle, order::Retreat{}));
    CHECK(settle(campaign, battle) && campaign.army.size() == START.army.size() && campaign.losses == 1 && campaign.report->why == Ending::Retreat);
    Battle single = newBattle(mapOf(MapId::River), Faction::UA, 1);
    CHECK(!applyOrder(single, order::Retreat{}));
}
