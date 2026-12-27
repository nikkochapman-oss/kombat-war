#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

constexpr Operation TAKE_HIRKA{.kind = Assault, .target = HirkaKrynytsia};
constexpr Operation HOLD_BRID{.kind = Hold, .target = KovalskyiBrid};
const BattleResult WON{.isWon = true}, LOST{};

int soldiersIn(const Campaign& campaign) {
    int all = 0;
    for (const Force& force : campaign.truth.forces) all += force.soldiers;
    if (campaign.truth.attack && campaign.truth.attack->underway) all += campaign.truth.attack->underway->soldiers;
    return all;
}

} // namespace

TEST("a place that is taken is ours, the team stands in it, and what is left of the enemy falls back to the next of his places") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].soldiers = 10;
    const int before = soldiersIn(campaign);
    CHECK(fight(campaign, TAKE_HIRKA, {.isWon = true, .soldiersLost = 6}));
    CHECK(campaign.picture.holders[HirkaKrynytsia] == Holder::Us && campaign.picture.teams[0].at == HirkaKrynytsia);
    CHECK(campaign.truth.forces[HirkaKrynytsia].soldiers == 0 && soldiersIn(campaign) == before - 6);
}

TEST("a lost assault costs him people but no ground, and the team is back where it set out") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].soldiers = 10;
    CHECK(fight(campaign, TAKE_HIRKA, {.soldiersLost = 4}));
    CHECK(campaign.picture.holders[HirkaKrynytsia] == Holder::Them && campaign.truth.forces[HirkaKrynytsia].soldiers == 6);
    CHECK(campaign.picture.teams[0].at == KovalskyiBrid);
}

TEST("whoever takes a place finds half of its trenches useful") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].dug = 100;
    CHECK(begin(campaign, TAKE_HIRKA) && battleOrderOf(campaign)->enemyWorks == Works::Dugouts);
    CHECK(settle(campaign, WON) && campaign.picture.garrisons[HirkaKrynytsia].dug == 50);
}

TEST("a raid takes away his guns first, and puts off an attack from there") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia] = {.soldiers = 12, .drones = 2, .hasGuns = true};
    campaign.truth.attack = Attack{HirkaKrynytsia, KovalskyiBrid, campaign.picture.day + 3};
    CHECK(fight(campaign, {.kind = Raid, .target = HirkaKrynytsia}, WON));
    CHECK(!campaign.truth.forces[HirkaKrynytsia].hasGuns && campaign.truth.forces[HirkaKrynytsia].drones == 2);
    CHECK(campaign.truth.attack->day == campaign.picture.day + 5);
}

TEST("whoever attacks comes from a place on the map, and whoever falls is missing there") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].soldiers = 15;
    campaign.truth.attack = Attack{HirkaKrynytsia, KovalskyiBrid, campaign.picture.day};
    const int before = soldiersIn(campaign);
    beginAttack(campaign);
    CHECK(campaign.truth.attack->underway->soldiers == 12 && campaign.truth.forces[HirkaKrynytsia].soldiers == 3 && soldiersIn(campaign) == before);
    CHECK(fight(campaign, HOLD_BRID, {.isWon = true, .soldiersLost = 9}));
    CHECK(!campaign.truth.attack && campaign.truth.forces[HirkaKrynytsia].soldiers == 6 && soldiersIn(campaign) == before - 9);
    CHECK(campaign.picture.garrisons[KovalskyiBrid].stood == 1);
}

TEST("a lost stand loses the place, and the team falls back to where there is a way to the depot") {
    Campaign campaign = quietCampaign();
    attackNow(campaign, HirkaKrynytsia, KovalskyiBrid, 12);
    CHECK(fight(campaign, HOLD_BRID, {.soldiersLost = 5}));
    CHECK(campaign.picture.holders[KovalskyiBrid] == Holder::Them && campaign.truth.forces[KovalskyiBrid].soldiers == 7);
    const PlaceId refuge = campaign.picture.teams[0].at;
    CHECK(campaign.picture.holders[refuge] == Holder::Us && isSupplied(campaign.picture.holders, refuge));
}

TEST("an attack that nobody answers takes an empty place at once, and the team there gets away without a fight") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[KovalskyiBrid].allies = 0;
    attackNow(campaign, HirkaKrynytsia, KovalskyiBrid, 12);
    CHECK(endDay(campaign) && campaign.picture.holders[KovalskyiBrid] == Holder::Them && isInNews(campaign, NewsKind::TeamFellBack));
    CHECK(membersOf(campaign.picture, 0).size() == 6 && campaign.picture.teams[0].at != KovalskyiBrid);
}

TEST("brigade's soldiers can hold a place without us") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[KovalskyiBrid] = {.allies = 40, .dug = 120};
    attackNow(campaign, HirkaKrynytsia, KovalskyiBrid, 1);
    CHECK(settleWithoutUs(campaign) && campaign.picture.holders[KovalskyiBrid] == Holder::Us && !campaign.truth.attack);
}

TEST("he gives up an attack when raids have left him too few soldiers") {
    Campaign campaign = quietCampaign();
    campaign.truth.attack = Attack{HirkaKrynytsia, KovalskyiBrid, campaign.picture.day + 5};
    campaign.truth.forces[HirkaKrynytsia].soldiers = 0;
    for (const PlaceId place : allPlaces()) campaign.truth.disturbed[place] = campaign.picture.day - (place == HirkaKrynytsia ? 0 : 50);
    campaign.truth.forces[HirkaKrynytsia].soldiers = 0;
    plotAtNight(campaign);
    CHECK(!campaign.truth.attack);
}

TEST("new troops go where nobody has been looking") {
    int quiet = 0, disturbed = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign campaign = quietCampaign(seed);
        for (const PlaceId place : allPlaces()) campaign.truth.forces[place].soldiers = 5;
        campaign.truth.disturbed[OrlynaMohyla] = campaign.picture.day;
        campaign.truth.disturbed[HirkaKrynytsia] = campaign.picture.day - 10;
        for (int night = 0; night < 3; night++) plotAtNight(campaign);
        disturbed += campaign.truth.forces[OrlynaMohyla].soldiers;
        quiet += campaign.truth.forces[HirkaKrynytsia].soldiers;
    }
    CHECK(quiet > disturbed + 40);
}

TEST("an enemy who is cut off gets weaker every night") {
    Campaign campaign = quietCampaign();
    for (const PlaceId place : {HirkaKrynytsia, OrlynaMohyla, StepovaBrama}) campaign.picture.holders[place] = Holder::Us;
    campaign.truth.forces[ChornyiTerykon] = {.soldiers = 12, .drones = 2, .hasGuns = true};
    plotAtNight(campaign);
    CHECK(campaign.truth.forces[ChornyiTerykon].soldiers < 12 && !campaign.truth.forces[ChornyiTerykon].hasGuns && !campaign.truth.forces[ChornyiTerykon].drones);
}

TEST("a team in a pocket is offered a way out, gets nothing from the stores, and is safe once it is through") {
    Campaign campaign = quietCampaign();
    campaign.picture.teams[0].at = SovynyiHai;
    campaign.picture.holders[MedovaBalka] = campaign.picture.holders[KovalskyiBrid] = Holder::Them;
    offerOperations(campaign);
    const auto wayOut = std::ranges::find(campaign.picture.operations, BreakOut, &Operation::kind);
    CHECK(wayOut != campaign.picture.operations.end() && wayOut->team == 0 && startFor(campaign.picture, 0, *wayOut) == SovynyiHai && !startFor(campaign.picture, 1, *wayOut));
    const Operation operation = *wayOut;
    CHECK(begin(campaign, operation));
    CHECK(battleOrderOf(campaign)->stores.values == Stores{}.values);
    CHECK(settle(campaign, WON) && isSupplied(campaign.picture.holders, campaign.picture.teams[0].at));
}

TEST("only a team that is close enough can help a place under attack, and somebody who knows the way gets further") {
    Campaign campaign = quietCampaign();
    attackNow(campaign, HirkaKrynytsia, KovalskyiBrid, 12);
    campaign.picture.teams[1].at = VilkhovaStantsiia;
    CHECK(startFor(campaign.picture, 1, HOLD_BRID) == KovalskyiBrid);
    campaign.picture.teams[1].at = MedovaBalka;
    campaign.picture.holders[SovynyiHai] = Holder::Them;
    CHECK(!startFor(campaign.picture, 1, HOLD_BRID));
    personIn(campaign.picture, leaderOf(campaign.picture, 1)).traits.push_back(TraitName::Pathfinder);
    CHECK(startFor(campaign.picture, 1, HOLD_BRID) == KovalskyiBrid);
}

TEST("somebody left behind can be fetched while he is still there, dead or alive") {
    for (const bool isAlive : {true, false}) {
        Campaign campaign = quietCampaign();
        const int lost = anyone(campaign).id;
        CHECK(fight(campaign, TAKE_HIRKA, {.people = {{.id = lost, .fate = Fate::Missing, .isAlive = isAlive}}}));
        CHECK(personOf(campaign.picture, lost).whereabouts == Whereabouts::Missing);
        campaign.picture.hasFought = false;
        offerOperations(campaign);
        const auto rescue = std::ranges::find(campaign.picture.operations, lost, &Operation::sought);
        CHECK(rescue != campaign.picture.operations.end() && rescue->kind == Rescue && rescue->target == HirkaKrynytsia);
        const Operation operation = *rescue;
        CHECK(begin(campaign, operation, 1) && battleOrderOf(campaign)->isSoughtAlive == isAlive);
        CHECK(settle(campaign, {.isWon = true, .people = {{.id = lost, .fate = isAlive ? Fate::SeriousWound : Fate::Dead}}}));
        CHECK(personOf(campaign.picture, lost).whereabouts == (isAlive ? Whereabouts::InHospital : Whereabouts::Dead) && campaign.truth.leftBehind.empty());
    }
}

TEST("a tip about an important man can be wrong, and without him there is nothing to win") {
    Campaign campaign = quietCampaign();
    campaign.truth.officer = NoviKuchuhury;
    campaign.picture.tip = Tip{HirkaKrynytsia, campaign.picture.day, Source::Locals};
    offerOperations(campaign);
    const auto hunt = std::ranges::find(campaign.picture.operations, KillOrCapture, &Operation::kind);
    CHECK(hunt != campaign.picture.operations.end() && hunt->target == HirkaKrynytsia);
    const Operation operation = *hunt;
    CHECK(begin(campaign, operation) && !battleOrderOf(campaign)->isTargetThere);
    CHECK(settle(campaign, LOST) && !campaign.picture.tip);
}

TEST("an important man is worth more alive than dead, and his going throws a planned attack back") {
    int gains[2] = {};
    for (const bool isAlive : {false, true}) {
        Campaign campaign = quietCampaign();
        campaign.truth.officer = HirkaKrynytsia;
        campaign.truth.attack = Attack{OrlynaMohyla, SovynyiHai, campaign.picture.day + 2};
        CHECK(fight(campaign, {.kind = KillOrCapture, .target = HirkaKrynytsia}, {.isWon = true, .target = isAlive ? TargetFate::Captured : TargetFate::Killed}));
        CHECK(campaign.truth.attack->day == campaign.picture.day + 5 && campaign.truth.officer != HirkaKrynytsia);
        gains[isAlive] = campaign.picture.standing - 50;
    }
    CHECK(gains[true] > gains[false] && gains[false] > 0);
}

TEST("a vehicle comes along if it works, wears, and is ours if we took it from him") {
    Campaign campaign = quietCampaign();
    campaign.picture.vehicles = {{1, KindId::Mtlb, 80}, {2, KindId::Btr, 10}};
    campaign.picture.operations = {TAKE_HIRKA};
    CHECK(whyNot(campaign.picture, decision::Launch{.vehicle = 2}) == Objection::VehicleBroken && whyNot(campaign.picture, decision::Launch{.vehicle = 3}) == Objection::NoSuchThing);
    CHECK(decide(campaign, decision::Launch{.vehicle = 1}) && battleOrderOf(campaign)->vehicle->kind == KindId::Mtlb);
    CHECK(settle(campaign, {.vehicleCondition = 55, .taken = {{0, KindId::T64, 30}}}));
    CHECK(campaign.picture.vehicles.size() == 3 && campaign.picture.vehicles[0].condition == 55 && campaign.picture.vehicles[2].kind == KindId::T64 && campaign.picture.vehicles[2].condition == 30);
}

TEST("the big battles of the first phase have room for two teams and eight people, later ones for one team") {
    Campaign campaign = quietCampaign();
    campaign.picture.teams[1].at = KovalskyiBrid;
    campaign.picture.operations = {TAKE_HIRKA, {.kind = Raid, .target = HirkaKrynytsia}};
    CHECK(whyNot(campaign.picture, decision::Launch{.operation = 1, .support = 1}) == Objection::NoSupport);
    campaign.picture.phase = Phase::Drones;
    CHECK(whyNot(campaign.picture, decision::Launch{.support = 1}) == Objection::NoSupport);
    campaign.picture.phase = Phase::Armour;
    CHECK(whyNot(campaign.picture, decision::Launch{.support = 2}) == Objection::NobodyGoes && whyNot(campaign.picture, decision::Launch{.team = 2, .support = 1}) == Objection::NobodyGoes);
    CHECK(decide(campaign, decision::Launch{.support = 1}));
    const BattleOrder order = *battleOrderOf(campaign);
    CHECK(order.people.size() == EARLY_GROUP && order.people[0].id == campaign.picture.commander);
}

TEST("the leader goes first, and whoever is told to stay does not go") {
    Campaign campaign = quietCampaign();
    campaign.picture.operations = {TAKE_HIRKA};
    const int commander = campaign.picture.commander, other = anyone(campaign).id;
    personIn(campaign.picture, other).grade = Grade::Sergeant;
    CHECK(decide(campaign, decision::Launch{.staying = {commander}}));
    const BattleOrder order = *battleOrderOf(campaign);
    CHECK(order.people.size() == 5 && order.people[0].id == other && std::ranges::find(order.people, commander, &Person::id) == order.people.end());
}

TEST("the battle is told the weather, the hour and the ground") {
    Campaign campaign = quietCampaign();
    campaign.picture.weather = Weather::Fog;
    campaign.picture.isMuddy = true;
    campaign.picture.operations = {TAKE_HIRKA};
    CHECK(!battleOrderOf(campaign) && decide(campaign, decision::Launch{.isNight = true}));
    const BattleOrder order = *battleOrderOf(campaign);
    CHECK(order.weather == Weather::Fog && order.isMuddy && order.isNight && order.place == HirkaKrynytsia && order.phase == Phase::Armour);
}

TEST("a result about somebody who was not there changes nothing") {
    Campaign campaign = quietCampaign();
    CHECK(!settle(campaign, WON) && begin(campaign, TAKE_HIRKA));
    const std::string before = save(campaign);
    CHECK(!settle(campaign, {.isWon = true, .people = {{.id = membersOf(campaign.picture, 1)[0]}}}) && save(campaign) == before);
    CHECK(!endDay(campaign) && save(campaign) == before);
    CHECK(settle(campaign, WON));
}

TEST("only one battle can be fought in a day") {
    Campaign campaign = quietCampaign();
    CHECK(fight(campaign, TAKE_HIRKA, LOST) && !begin(campaign, {.kind = Reconnaissance, .target = OrlynaMohyla}, 1));
    CHECK(endDay(campaign) && begin(campaign, {.kind = Reconnaissance, .target = OrlynaMohyla}, 1));
}
