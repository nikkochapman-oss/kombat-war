#include <numeric>

#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr std::array ALL_PROFILES = {ProfileId::Maneuver, ProfileId::Drones, ProfileId::Fires, ProfileId::Assault, ProfileId::Logistics};

Campaign fresh(ProfileId profile = ProfileId::Maneuver) { return newCampaign(1, profile); }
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
Member& memberOf(Campaign& campaign, KindId kind) { return *std::ranges::find(campaign.army, kind, &Member::kind); }
bool has(const Campaign& campaign, KindId kind) { return std::ranges::find(campaign.army, kind, &Member::kind) != campaign.army.end(); }

/** Ends turns until a round begins. */
void waitFor(Battle& battle, int round) {
    while (battle.turn < round && !battle.over) applyOrder(battle, order::End{});
}

} // namespace

TEST("damage, losses and experience come home, also from inside a vehicle") {
    Campaign campaign = fresh();
    Battle battle = marchNow(campaign);
    Unit &tank = own(battle, KindId::T64), &carrier = own(battle, KindId::Mtlb), &squad = own(battle, KindId::UaSquad);
    tank.hp = 40.4;
    tank.kills = 2;
    squad.men[0].hp = squad.men[1].hp = 0;
    transfer(battle.units, squad, carrier.riders);
    battle.over = Verdict{0, Ending::Time};
    CHECK(settle(campaign, battle) && !settle(campaign, battle));
    CHECK(campaign.army[0].hp == 40 && campaign.army[0].xp == 6);
    CHECK(campaign.army[2].crew.size() == 4 && campaign.report->promoted.size() == 1 && campaign.report->promoted[0].skill == SEASONED);
}

TEST("a crew that gets out of its tank takes over the next vehicle, with half of what it knew, but its parts are gone") {
    Campaign campaign = fresh();
    Member& tank = memberOf(campaign, KindId::T64);
    tank.xp = 8;
    tank.trait = Trait::Out;
    tank.fitted[Upgrade::Netting] = true;
    const std::vector<std::string> crew = tank.crew;
    Battle battle = marchNow(campaign);
    Action action;
    destroy(battle, own(battle, KindId::T64), action);
    battle.over = Verdict{0, Ending::Time};
    CHECK(settle(campaign, battle) && !has(campaign, KindId::T64) && nextCrew(campaign)->crew == crew);
    campaign.points = 50;
    CHECK(whyNoRecruit(campaign, KindId::T64) == Refusal::NotOnOffer);
    CHECK(recruit(campaign, KindId::Bohdana));
    const Member& gun = campaign.army.back();
    CHECK(gun.crew.size() == 5 && std::equal(crew.begin(), crew.end(), gun.crew.begin()) && gun.xp == 2 && gun.trait == Trait::Out && campaign.crews.empty());
    CHECK(!gun.fitted[Upgrade::Netting]);
}

TEST("repairs cost points and bring a unit back to full strength; new soldiers water down a squad's experience") {
    Campaign campaign = fresh();
    Member &tank = memberOf(campaign, KindId::T64), &squad = memberOf(campaign, KindId::UaSquad);
    CHECK(repairCost(campaign, tank) == 0 && !repair(campaign, tank.id));
    tank.hp = 50;
    squad.crew.resize(3);
    squad.xp = 16;
    campaign.points = repairCost(campaign, tank) + repairCost(campaign, squad);
    CHECK(repair(campaign, tank.id) && repair(campaign, squad.id));
    CHECK(tank.hp == kindOf(tank.kind).hp && squad.crew.size() == 6 && squad.xp == 14 && campaign.points == 0);
}

TEST("nothing can be bought without points, room, or during a battle") {
    Campaign campaign = fresh();
    campaign.points = 0;
    CHECK(whyNoRecruit(campaign, KindId::UaSquad) == Refusal::NotEnoughPoints && whyNoUpgrade(campaign, campaign.army[0], Upgrade::Netting) == Refusal::NotEnoughPoints);
    campaign.points = 500;
    while (campaign.army.size() < armyLimit(campaign)) CHECK(recruit(campaign, KindId::FpvTeam));
    CHECK(whyNoRecruit(campaign, KindId::FpvTeam) == Refusal::ArmyFull);
    CHECK(!march(campaign, mapOf(MapId::Town)) && march(campaign, mapOf(MapId::River)));
    const std::string before = textOf(campaign);
    CHECK(!recruit(campaign, KindId::FpvTeam) && !dismiss(campaign, 1) && !fit(campaign, 1, Upgrade::Netting) && !march(campaign, mapOf(MapId::River)));
    CHECK(textOf(campaign) == before);
}

TEST("parts are fitted once, to vehicles only, and go into battle with them") {
    Campaign campaign = fresh();
    campaign.points = 20;
    const int tank = memberOf(campaign, KindId::T64).id, squad = memberOf(campaign, KindId::UaSquad).id;
    CHECK(whyNoUpgrade(campaign, memberOf(campaign, KindId::T64), Upgrade::Cage) == Refusal::NotOnOffer);
    CHECK(fit(campaign, tank, Upgrade::Netting) && !fit(campaign, tank, Upgrade::Netting) && !fit(campaign, squad, Upgrade::Netting));
    CHECK(campaign.points == 20 - priceOf(campaign, Upgrade::Netting));
    Battle battle = marchNow(campaign);
    CHECK(own(battle, KindId::T64).fitted[Upgrade::Netting] && !own(battle, KindId::Mtlb).fitted[Upgrade::Netting]);
}

TEST("a lost battle is fought again, two in a row end the campaign, and winning all of them wins it") {
    Campaign unlucky = fresh();
    fight(unlucky, 1);
    CHECK(unlucky.stage == 0 && !unlucky.over);
    fight(unlucky, 1);
    CHECK(unlucky.over == CampaignResult::Lost && !canMarch(unlucky));
    for (const ProfileId profile : ALL_PROFILES) {
        Campaign lucky = fresh(profile);
        while (!lucky.over) fight(lucky, 0);
        CHECK(lucky.over == CampaignResult::Won && lucky.stage == missions().size());
    }
}

TEST("retreating saves the army but loses the battle") {
    Campaign campaign = fresh();
    const std::size_t size = campaign.army.size();
    Battle battle = marchNow(campaign);
    CHECK(applyOrder(battle, order::Retreat{}) && !applyOrder(battle, order::Retreat{}));
    CHECK(settle(campaign, battle) && campaign.army.size() == size && campaign.losses == 1 && campaign.report->why == Ending::Retreat);
    Battle single = newBattle(mapOf(MapId::River), Faction::UA, 1);
    CHECK(!applyOrder(single, order::Retreat{}));
}

TEST("enemies come in waves, most of them are poor troops, and there are more than an army has room for from the fourth battle on") {
    const std::size_t room = armyLimit(fresh());
    std::size_t number = 0;
    for (const Mission& mission : missions()) {
        CHECK(++number < 4 || enemiesIn(mission) > room);
        const auto waves = std::ranges::count_if(mission.enemy, [](const Group& group) { return group.round > 1; });
        const auto poor = std::accumulate(mission.enemy.begin(), mission.enemy.end(), std::size_t{0}, [](std::size_t sum, const Group& group) { return sum + (group.skill < REGULAR ? group.kinds.size() : 0); });
        CHECK(waves > 0 && poor * 2 > enemiesIn(mission));
    }
}

TEST("every enemy of every battle finds dry ground to stand on, apart from the others, and the diggers are at the goal") {
    Campaign campaign = fresh();
    while (!campaign.over) {
        Battle battle = marchNow(campaign);
        const Mission& mission = missionOf(campaign);
        std::size_t dugIn = 0;
        for (const Group& group : mission.enemy) dugIn += group.post == Post::Goal ? group.kinds.size() : 0;
        std::size_t atGoal = 0;
        for (const Unit& unit : battle.units) {
            const Ground under = battle.map->kindAt(unit);
            CHECK(under != Ground::Water && under != Ground::House && under != Ground::Obstacle);
            CHECK(std::ranges::none_of(battle.units, [&](const Unit& other) { return &other != &unit && gap(other, unit) < 8; }));
            atGoal += unit.side == 1 && gap(unit, battle.goal) < battle.goal.r * 1.6;
        }
        CHECK(atGoal == dugIn);
        battle.over = Verdict{0, Ending::Time};
        CHECK(settle(campaign, battle));
    }
}

TEST("a wave comes on when its round begins, with names of its own, and a battle is not won while one is on the way") {
    Campaign campaign = fresh();
    Battle battle = marchNow(campaign);
    const auto enemies = [&] { return std::ranges::count(battle.units, 1, &Unit::side); };
    CHECK(enemies() == 4);
    std::erase_if(battle.units, [](const Unit& unit) { return unit.side == 1; });
    checkVictory(battle);
    CHECK(!battle.over);
    waitFor(battle, 4);
    CHECK(enemies() == 2 && std::ranges::all_of(battle.units, [](const Unit& unit) { return !unit.crew.empty(); }));
    std::erase_if(battle.units, [](const Unit& unit) { return unit.side == 1; });
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 0 && battle.over->why == Ending::Wiped);
}

TEST("a campaign battle replays from its orders, waves and all") {
    Campaign campaign = fresh(ProfileId::Drones);
    const Battle start = marchNow(campaign);
    Battle played = start, again = start;
    playOut(played);
    CHECK(replay(again, played.orders) && textOf(again) == textOf(played));
}

TEST("each commander brings a unit, and his perks count from their stage on") {
    for (const ProfileId profile : ALL_PROFILES) {
        Campaign campaign = fresh(profile);
        CHECK(campaign.army.back().kind == profileOf(profile).brings && perksOf(campaign).size() == 1);
        fight(campaign, 0);
        CHECK(campaign.report->perks.empty());
        fight(campaign, 0);
        CHECK(perksOf(campaign).size() == 2 && campaign.report->perks.size() == 1);
    }
}

TEST("commanders change what their arm can do, and leave the others alone") {
    Campaign armour = fresh(ProfileId::Maneuver), flyers = fresh(ProfileId::Drones), guns = fresh(ProfileId::Fires), stores = fresh(ProfileId::Logistics);
    Battle fast = marchNow(armour), buzzing = marchNow(flyers), loud = marchNow(guns);
    Unit tank = own(fast, KindId::T64), walker = own(fast, KindId::UaSquad);
    tank.trait.reset();
    walker.trait.reset();
    CHECK(moveOf(tank) == std::round(kindOf(KindId::T64).move * 1.15) && moveOf(walker) == kindOf(KindId::UaSquad).move);
    CHECK(own(buzzing, KindId::FpvTeam).drones == kindOf(KindId::FpvTeam).drones->count + 1);
    CHECK(own(loud, KindId::Bohdana).ammo[WeaponId::He155] == weapon(KindId::Bohdana, WeaponId::He155).ammo + 1);
    Member& hurt = memberOf(stores, KindId::T64);
    hurt.hp = 10;
    CHECK(repairCost(stores, hurt) < repairCost(fresh(), hurt));
    stores.stage = 2;
    CHECK(armyLimit(stores) == armyLimit(armour) + 2);
}
