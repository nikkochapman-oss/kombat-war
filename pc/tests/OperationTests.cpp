#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

constexpr Operation TAKE_HIRKA{.kind = Assault, .target = HirkaKrynytsia};
constexpr Operation HOLD_BRID{.kind = Hold, .target = RachyiBrid};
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

TEST("at a place we have just taken there is nothing left to raid or to look at, but elsewhere there is") {
    Campaign campaign = quietCampaign();
    campaign.picture.operations = {{.kind = Raid, .target = HirkaKrynytsia}, {.kind = Reconnaissance, .target = SokolynaMohyla}};
    CHECK(fight(campaign, TAKE_HIRKA, WON) && campaign.picture.operations.size() == 1 && campaign.picture.operations[0].target == SokolynaMohyla);
}

TEST("a lost assault costs him people but no ground, and the team is back where it set out") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].soldiers = 10;
    CHECK(fight(campaign, TAKE_HIRKA, {.soldiersLost = 4}));
    CHECK(campaign.picture.holders[HirkaKrynytsia] == Holder::Them && campaign.truth.forces[HirkaKrynytsia].soldiers == 6);
    CHECK(campaign.picture.teams[0].at == RachyiBrid);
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
    campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3};
    CHECK(fight(campaign, {.kind = Raid, .target = HirkaKrynytsia}, WON));
    CHECK(!campaign.truth.forces[HirkaKrynytsia].hasGuns && campaign.truth.forces[HirkaKrynytsia].drones == 2);
    CHECK(campaign.truth.attack->day == campaign.picture.day + 5);
}

TEST("where we have broken in he keeps more people at home for some days, and a look does not do that") {
    const auto sentAfter = [](OperationKind kind, int daysLater) {
        Campaign campaign = quietCampaign();
        for (const PlaceId place : {SokolynaMohyla, HirkaKrynytsia, ChornyiTerykon, HorilyiMlyn}) campaign.truth.forces[place] = {.soldiers = 12};
        CHECK(fight(campaign, {.kind = kind, .target = HirkaKrynytsia}, WON));
        campaign.picture.day += daysLater;
        campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day};
        beginAttack(campaign);
        return campaign.truth.attack->underway->soldiers;
    };
    CHECK(sentAfter(Reconnaissance, 1) == 9 && sentAfter(Raid, 1) == 6 && sentAfter(Snatch, 1) == 6 && sentAfter(Raid, 5) == 9);
    const auto gatheredAfter = [](OperationKind kind) {
        Campaign campaign = quietCampaign();
        for (const PlaceId place : {SokolynaMohyla, HirkaKrynytsia, ChornyiTerykon, HorilyiMlyn}) campaign.truth.forces[place] = {.soldiers = 12};
        CHECK(fight(campaign, {.kind = kind, .target = SokolynaMohyla}, WON, 1));
        planAttack(campaign, HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3);
        return campaign.truth.forces[HirkaKrynytsia].soldiers;
    };
    CHECK(gatheredAfter(Raid) < gatheredAfter(Reconnaissance));
}

TEST("without the important man his people there and next to it fight less well") {
    for (const TargetFate fate : {TargetFate::Killed, TargetFate::GotAway}) {
        Campaign campaign = quietCampaign();
        campaign.truth.officer = HirkaKrynytsia;
        for (Force& force : campaign.truth.forces.values) force.skill = kombat::REGULAR;
        campaign.truth.forces[HorilyiMlyn].skill = kombat::CONSCRIPT;
        CHECK(fight(campaign, {.kind = KillOrCapture, .target = HirkaKrynytsia}, {.isWon = true, .target = fate}));
        const int expected = fate == TargetFate::Killed ? kombat::RESERVIST : kombat::REGULAR;
        CHECK(campaign.truth.forces[HirkaKrynytsia].skill == expected && campaign.truth.forces[SokolynaMohyla].skill == expected);
        CHECK(campaign.truth.forces[DuboviKolodiazi].skill == kombat::REGULAR && campaign.truth.forces[HorilyiMlyn].skill == kombat::CONSCRIPT);
    }
}

TEST("only places that we could get at count as left alone, and more of his troops come for each of them") {
    const auto arrived = [](std::initializer_list<PlaceId> quiet) {
        Campaign campaign = quietCampaign();
        for (const PlaceId place : allPlaces()) campaign.truth.disturbed[place] = campaign.picture.day;
        for (const PlaceId place : quiet) campaign.truth.disturbed[place] = campaign.picture.day - 9;
        const int before = soldiersIn(campaign);
        plotAtNight(campaign);
        return soldiersIn(campaign) - before;
    };
    const int usual = arrived({});
    CHECK(usual > 0 && arrived({HorilyiMlyn, MokriKuty, KozachyiZymnyk}) == usual);
    CHECK(arrived({HirkaKrynytsia}) == usual + 2 && arrived({HirkaKrynytsia, SokolynaMohyla}) == usual + 4);
}

TEST("whoever attacks comes from a place on the map, and whoever falls is missing there") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia].soldiers = 15;
    campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day};
    const int before = soldiersIn(campaign);
    beginAttack(campaign);
    CHECK(campaign.truth.attack->underway->soldiers == 12 && campaign.truth.forces[HirkaKrynytsia].soldiers == 3 && soldiersIn(campaign) == before);
    CHECK(fight(campaign, HOLD_BRID, {.isWon = true, .soldiersLost = 9}));
    CHECK(!campaign.truth.attack && campaign.truth.forces[HirkaKrynytsia].soldiers == 6 && soldiersIn(campaign) == before - 9);
    CHECK(campaign.picture.garrisons[RachyiBrid].stood == 1);
}

TEST("a lost stand loses the place, and the team falls back to where there is a way to the depot") {
    Campaign campaign = quietCampaign();
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 12);
    CHECK(fight(campaign, HOLD_BRID, {.soldiersLost = 5}));
    CHECK(campaign.picture.holders[RachyiBrid] == Holder::Them && campaign.truth.forces[RachyiBrid].soldiers == 7);
    const PlaceId refuge = campaign.picture.teams[0].at;
    CHECK(campaign.picture.holders[refuge] == Holder::Us && isSupplied(campaign.picture.holders, refuge));
}

TEST("an attack that nobody answers takes an empty place at once, and the team there gets away without a fight") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[RachyiBrid].allies = 0;
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 12);
    CHECK(endDay(campaign) && campaign.picture.holders[RachyiBrid] == Holder::Them && isInNews(campaign, NewsKind::TeamFellBack));
    CHECK(membersOf(campaign.picture, 0).size() == 6 && campaign.picture.teams[0].at != RachyiBrid);
}

TEST("brigade's soldiers can hold a place without us") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[RachyiBrid] = {.allies = 40, .dug = 120};
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 1);
    CHECK(settleWithoutUs(campaign) && campaign.picture.holders[RachyiBrid] == Holder::Us && !campaign.truth.attack);
}

TEST("he gives up an attack when raids have left him too few soldiers") {
    Campaign campaign = quietCampaign();
    campaign.truth.attack = Attack{HirkaKrynytsia, RachyiBrid, campaign.picture.day + 5};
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
        campaign.truth.disturbed[SokolynaMohyla] = campaign.picture.day;
        campaign.truth.disturbed[HirkaKrynytsia] = campaign.picture.day - 10;
        for (int night = 0; night < 3; night++) plotAtNight(campaign);
        disturbed += campaign.truth.forces[SokolynaMohyla].soldiers;
        quiet += campaign.truth.forces[HirkaKrynytsia].soldiers;
    }
    CHECK(quiet > disturbed + 40);
}

TEST("where he is left alone his guns wear down whoever stands opposite, until we strike there") {
    for (const bool isLeftAlone : {true, false}) {
        Campaign campaign = quietCampaign();
        for (Force& force : campaign.truth.forces.values) force = {.soldiers = 5};
        campaign.truth.forces[HirkaKrynytsia].hasGuns = true;
        campaign.truth.forces[ChornyiTerykon].hasGuns = true;
        campaign.picture.garrisons[RachyiBrid] = {.allies = 10, .dug = 50};
        for (const PlaceId place : allPlaces()) campaign.truth.disturbed[place] = campaign.picture.day - 4;
        if (!isLeftAlone) CHECK(fight(campaign, {.kind = Reconnaissance, .target = HirkaKrynytsia}, WON));
        plotAtNight(campaign);
        const Garrison& garrison = campaign.picture.garrisons[RachyiBrid];
        CHECK((garrison.allies < 10 && garrison.dug < 50 && isInNews(campaign, NewsKind::AlliesShelled)) == isLeftAlone && garrison.allies > 5);
        CHECK(campaign.picture.garrisons[DovhiSady].allies < 10);
    }
}

TEST("he puts more into an attack where he is left alone, and most into the last one") {
    const auto gathered = [](bool isLeftAlone, bool isLast) {
        Campaign campaign = quietCampaign();
        for (const PlaceId place : allPlaces()) {
            if (campaign.picture.holders[place] == Holder::Them) campaign.truth.forces[place] = {.soldiers = 15, .drones = 1};
            campaign.truth.disturbed[place] = campaign.picture.day - (isLeftAlone ? 9 : 0);
        }
        const int before = soldiersIn(campaign);
        if (isLast) planLastAttack(campaign, campaign.picture.day + 3);
        else planAttack(campaign, HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3);
        CHECK(soldiersIn(campaign) == before);
        return campaign.truth.forces[campaign.truth.attack->from];
    };
    CHECK(gathered(true, false).drones == 3 && gathered(false, false).drones == 1 && gathered(true, false).soldiers == gathered(false, false).soldiers);
    CHECK(gathered(true, true).soldiers > gathered(false, true).soldiers && gathered(false, true).soldiers > gathered(true, false).soldiers);
}

TEST("an enemy who is cut off gets weaker every night") {
    Campaign campaign = quietCampaign();
    for (const PlaceId place : {HirkaKrynytsia, SokolynaMohyla, KozachyiZymnyk}) campaign.picture.holders[place] = Holder::Us;
    campaign.truth.forces[ChornyiTerykon] = {.soldiers = 12, .drones = 2, .hasGuns = true};
    plotAtNight(campaign);
    CHECK(campaign.truth.forces[ChornyiTerykon].soldiers < 12 && !campaign.truth.forces[ChornyiTerykon].hasGuns && !campaign.truth.forces[ChornyiTerykon].drones);
}

TEST("a team in a pocket is offered a way out, gets nothing from the stores, and is safe once it is through") {
    Campaign campaign = quietCampaign();
    campaign.picture.teams[0].at = SovynyiHai;
    campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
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
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 12);
    campaign.picture.teams[1].at = VilkhovaStantsiia;
    CHECK(startFor(campaign.picture, 1, HOLD_BRID) == RachyiBrid);
    campaign.picture.teams[1].at = MedovaBalka;
    campaign.picture.holders[SovynyiHai] = Holder::Them;
    CHECK(!startFor(campaign.picture, 1, HOLD_BRID));
    personIn(campaign.picture, leaderOf(campaign.picture, 1)).traits.push_back(TraitName::Pathfinder);
    CHECK(startFor(campaign.picture, 1, HOLD_BRID) == RachyiBrid);
}

TEST("somebody left behind can be fetched while he is still there, dead or alive") {
    for (const bool isAlive : {true, false}) {
        Campaign campaign = quietCampaign();
        const int lost = anyone(campaign).id;
        CHECK(fight(campaign, TAKE_HIRKA, {.people = {{.id = lost, .fate = Fate::Missing, .isAlive = isAlive}}}));
        CHECK(personOf(campaign.picture, lost).whereabouts == Whereabouts::Missing);
        campaign.picture.hasFought = false;
        offerOperations(campaign);
        const auto rescue = std::ranges::find(campaign.picture.operations, std::vector{lost}, &Operation::sought);
        CHECK(rescue != campaign.picture.operations.end() && rescue->kind == Rescue && rescue->target == HirkaKrynytsia);
        const Operation operation = *rescue;
        CHECK(begin(campaign, operation, 1) && battleOrderOf(campaign)->sought.size() == 1 && battleOrderOf(campaign)->sought[0].isAlive == isAlive && battleOrderOf(campaign)->sought[0].name == personOf(campaign.picture, lost).name);
        CHECK(settle(campaign, {.isWon = true, .people = {{.id = lost, .fate = isAlive ? Fate::SeriousWound : Fate::Dead}}}));
        CHECK(personOf(campaign.picture, lost).whereabouts == (isAlive ? Whereabouts::InHospital : Whereabouts::Dead) && campaign.truth.leftBehind.empty());
    }
}

TEST("a whole team that was left behind is one rescue, and those who were not found can be fetched the next time") {
    Campaign campaign = quietCampaign();
    const std::vector<int> team = membersOf(campaign.picture, 0);
    BattleResult result;
    for (const int id : team) result.people.push_back({.id = id, .fate = Fate::Missing});
    CHECK(team.size() == TEAM_SIZE && fight(campaign, TAKE_HIRKA, result));
    CHECK(decide(campaign, decision::Appoint{membersOf(campaign.picture, 1).front(), School::Assault})); // the commander is among them
    const auto rescues = [&] {
        campaign.picture.hasFought = false;
        offerOperations(campaign);
        std::vector<Operation> found;
        std::ranges::copy_if(campaign.picture.operations, std::back_inserter(found), [](const Operation& operation) { return operation.kind == Rescue && !operation.sought.empty(); });
        return found;
    };
    CHECK(rescues().size() == 1 && rescues()[0].sought == team);
    CHECK(fight(campaign, rescues()[0], {.isWon = true, .people = {{.id = team[2], .fate = Fate::SeriousWound}, {.id = team[4], .fate = Fate::Dead}}}, 1));
    CHECK(personOf(campaign.picture, team[2]).whereabouts == Whereabouts::InHospital && personOf(campaign.picture, team[4]).whereabouts == Whereabouts::Dead && campaign.truth.leftBehind.size() == 4);
    campaign.picture.teams[1].hasActed = false;
    CHECK(rescues().size() == 1 && (rescues()[0].sought == std::vector{team[0], team[1], team[3], team[5]}));
}

TEST("a tip about an important man can be wrong, and without him there is nothing to win") {
    Campaign campaign = quietCampaign();
    campaign.truth.officer = MokriKuty;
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
        campaign.truth.attack = Attack{SokolynaMohyla, SovynyiHai, campaign.picture.day + 2};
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
    campaign.picture.teams[1].at = RachyiBrid;
    campaign.picture.operations = {TAKE_HIRKA, {.kind = Raid, .target = HirkaKrynytsia}};
    CHECK(whyNot(campaign.picture, decision::Launch{.operation = 1, .support = 1}) == Objection::NoSupport);
    campaign.picture.phase = Phase::Drones;
    CHECK(whyNot(campaign.picture, decision::Launch{.support = 1}) == Objection::NoSupport);
    campaign.picture.phase = Phase::Armour;
    CHECK(whyNot(campaign.picture, decision::Launch{.support = 2}) == Objection::NobodyGoes && whyNot(campaign.picture, decision::Launch{.team = 2, .support = 1}) == Objection::NobodyGoes);
    const std::vector<int> named = whoGoes(campaign.picture, {.support = 1});
    CHECK(decide(campaign, decision::Launch{.support = 1}));
    const BattleOrder order = *battleOrderOf(campaign);
    CHECK(order.people.size() == EARLY_GROUP && order.people[0].id == campaign.picture.commander && named == campaign.picture.sortie->people);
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
    const int here = membersOf(campaign.picture, 0)[0], elsewhere = membersOf(campaign.picture, 1)[0];
    CHECK(!settle(campaign, {.isWon = true, .people = {{.id = elsewhere}}}) && save(campaign) == before);
    CHECK(!settle(campaign, {.isWon = true, .people = {{.id = here, .savedBy = 99}}}) && !settle(campaign, {.isWon = true, .incidents = {{here, 99, true}}}) && save(campaign) == before);
    CHECK(!endDay(campaign) && save(campaign) == before);
    CHECK(settle(campaign, WON));
}

TEST("only one battle can be fought in a day") {
    Campaign campaign = quietCampaign();
    CHECK(fight(campaign, TAKE_HIRKA, LOST) && !begin(campaign, {.kind = Reconnaissance, .target = SokolynaMohyla}, 1));
    CHECK(endDay(campaign) && begin(campaign, {.kind = Reconnaissance, .target = SokolynaMohyla}, 1));
}

TEST("an attack that is under way goes on when the place it came from is taken behind its back") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[RachyiBrid].allies = 0;
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 12);
    campaign.truth.forces[HirkaKrynytsia].soldiers = 3;
    CHECK(fight(campaign, TAKE_HIRKA, WON) && campaign.truth.attack);
    CHECK(endDay(campaign) && campaign.picture.holders[RachyiBrid] == Holder::Them && campaign.picture.holders[HirkaKrynytsia] == Holder::Us && campaign.truth.forces[RachyiBrid].soldiers > 0);
}

TEST("whoever gathers for an attack is missing where he came from, and nobody is lost on the way") {
    Campaign campaign = quietCampaign();
    for (const PlaceId place : {SokolynaMohyla, HirkaKrynytsia, ChornyiTerykon, HorilyiMlyn}) campaign.truth.forces[place].soldiers = 20;
    for (const int there : {8, 38}) {
        campaign.truth.forces[HirkaKrynytsia].soldiers = there;
        const int before = soldiersIn(campaign);
        planAttack(campaign, HirkaKrynytsia, RachyiBrid, campaign.picture.day + 3);
        CHECK(soldiersIn(campaign) == before && campaign.truth.forces[HirkaKrynytsia].soldiers >= there);
    }
}

TEST("a drone team that is hit in a battle is gone") {
    Campaign campaign = quietCampaign();
    campaign.truth.forces[HirkaKrynytsia] = {.soldiers = 12, .drones = 3};
    CHECK(fight(campaign, TAKE_HIRKA, {.dronesLost = 2}) && campaign.truth.forces[HirkaKrynytsia].drones == 1);
}

TEST("the battle knows what the commander is best at, if he is there") {
    for (const std::size_t team : {0u, 1u}) {
        Campaign campaign = quietCampaign();
        CHECK(begin(campaign, TAKE_HIRKA, team) && battleOrderOf(campaign)->school == (team == 0 ? std::optional(School::Assault) : std::nullopt));
    }
}

TEST("whoever brings a dead man home is not blamed for his death, and he fell on the day he was lost") {
    Campaign campaign = quietCampaign();
    const int lost = anyone(campaign).id, lostOn = campaign.picture.day;
    CHECK(fight(campaign, TAKE_HIRKA, {.people = {{.id = lost, .fate = Fate::Missing, .isAlive = false}}}) && endDay(campaign));
    const int standing = campaign.picture.standing;
    CHECK(fight(campaign, {.kind = Rescue, .target = HirkaKrynytsia, .sought = {lost}}, {.isWon = true, .people = {{.id = lost, .fate = Fate::Dead}}}, 1));
    CHECK(campaign.picture.standing > standing && personOf(campaign.picture, lost).since == lostOn && campaign.picture.diary.back().dead == 0);
}
