// Whole campaigns: how they begin, go on, differ, and end.
#include <map>
#include <set>

#include "DistrictPlayers.h"
#include "PaperBattle.h"
#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;

namespace {

constexpr std::array PLAYERS = {Campaigner::Careful, Campaigner::Greedy, Campaigner::Raider, Campaigner::Passive, Campaigner::Random};
constexpr int CAMPAIGNS = 12, LONGEST = 100;

/** Plays a campaign to its end, and looks at every morning. */
template <class Look> Campaign play(Campaigner player, std::uint32_t seed, Look look) {
    Campaign campaign = beginAs(player, seed);
    std::uint32_t rng = seed;
    for (int day = 0; day < LONGEST && !campaign.epilogue; day++) {
        look(campaign);
        if (!playDay(campaign, player, rng, fightOnPaper)) break;
    }
    return campaign;
}

bool isOurs(const Picture& picture, PlaceId place) { return picture.holders[place] == Holder::Us; }

/** The day before the last operation is announced, with so many places held. */
Campaign beforeTheEnd(std::span<const PlaceId> held) {
    Campaign campaign = quietCampaign();
    for (const PlaceId place : allPlaces()) {
        const bool isHeld = std::ranges::find(held, place) != held.end();
        campaign.picture.holders[place] = isHeld ? Holder::Us : Holder::Them;
        if (!isHeld) campaign.truth.forces[place] = {.soldiers = 10};
    }
    for (Team& team : campaign.picture.teams) team.at = HoncharnaSloboda;
    campaign.picture.headquarters = HoncharnaSloboda;
    campaign.picture.phase = Phase::SmallGroups;
    campaign.truth.decisive = 1000;
    return campaign;
}

} // namespace

TEST("whatever the player does, every morning offers a choice with a cheap operation, everything stays in order, and every campaign ends") {
    for (const Campaigner player : PLAYERS) {
        for (std::uint32_t seed = 1; seed <= CAMPAIGNS; seed++) {
            const Campaign campaign = play(player, seed, [](const Campaign& now) {
                const Picture& picture = now.picture;
                CHECK(picture.operations.size() >= 3 && std::ranges::count(picture.operations, OperationKind::Reconnaissance, &Operation::kind) == 1);
                CHECK(readyPeople(picture).size() >= 4);
                const std::size_t look = static_cast<std::size_t>(std::ranges::find(picture.operations, OperationKind::Reconnaissance, &Operation::kind) - picture.operations.begin());
                for (std::size_t team = 0; team < TEAMS; team++) {
                    if (hasCommander(picture) && !membersOf(picture, team).empty() && isSupplied(picture.holders, picture.teams[team].at)) CHECK(whyNot(picture, decision::Launch{.operation = look, .team = team}) == Objection::None);
                }
                int leftBehind = 0, notBack = 0;
                for (const Fought& fought : picture.diary) leftBehind += fought.leftBehind;
                for (const Person& person : picture.people) {
                    CHECK(person.age >= 18 || person.id == SERGEANT);
                    notBack += person.whereabouts == Whereabouts::Missing || person.whereabouts == Whereabouts::Captured;
                }
                CHECK(notBack <= leftBehind); // nobody is lost who was not left behind
                CHECK(isOurs(picture, picture.headquarters) && isSupplied(picture.holders, picture.headquarters));
                CHECK(isOurs(picture, HoncharnaSloboda) && !isOurs(picture, DuboviKolodiazi));
                for (std::size_t team = 0; team < TEAMS; team++) CHECK(isOurs(picture, picture.teams[team].at) && membersOf(picture, team).size() <= TEAM_SIZE);
                for (const PlaceId place : allPlaces()) CHECK(isOurs(picture, place) ? now.truth.forces[place].soldiers == 0 : picture.garrisons[place].allies == 0 && now.truth.forces[place].soldiers >= 0);
                for (const Operation& operation : picture.operations) CHECK(isOurs(picture, operation.target) == (operation.kind == OperationKind::Hold));
                CHECK(load(save(now)).has_value());
            });
            CHECK(campaign.epilogue && load(save(campaign)));
        }
    }
}

TEST("a usual campaign has 12 to 15 battles") {
    constexpr int MANY = 40;
    std::size_t battles = 0;
    for (const Campaigner player : {Campaigner::Careful, Campaigner::Greedy, Campaigner::Raider}) {
        for (std::uint32_t seed = 1; seed <= MANY; seed++) battles += play(player, seed, [](const Campaign&) {}).picture.diary.size();
    }
    CHECK(battles >= 12 * 3 * MANY && battles <= 15 * 3 * MANY);
}

TEST("the one who commands over there turns up on the radio three times in every campaign, whoever plays") {
    for (const Campaigner player : PLAYERS) {
        for (std::uint32_t seed = 1; seed <= CAMPAIGNS; seed++) {
            int heard = 0;
            const Campaign campaign = play(player, seed, [&](const Campaign& now) { heard += isInNews(now, NewsKind::HeardRival); });
            CHECK(heard == 3 && campaign.picture.rival.meetings == 3);
        }
    }
}

TEST("the same seed and the same decisions make the same campaign, and another seed another one") {
    const auto story = [](std::uint32_t seed) { return save(play(Campaigner::Careful, seed, [](const Campaign&) {})); };
    CHECK(story(5) == story(5) && story(5) != story(6));
}

TEST("a campaign that was saved and loaded goes on as if nothing had happened, also in the middle of a battle") {
    for (const Campaigner player : PLAYERS) {
        Campaign played = beginAs(player, 9), reloaded = played;
        std::uint32_t rng = 4, sameRng = 4;
        while (!played.epilogue) {
            CHECK(playDay(played, player, rng, fightOnPaper) && playDay(reloaded, player, sameRng, fightOnPaper));
            const std::optional<Campaign> loaded = load(save(reloaded));
            CHECK(loaded);
            if (!loaded) return;
            reloaded = *loaded;
        }
        CHECK(save(played) == save(reloaded));
    }
    Campaign fighting = quietCampaign();
    CHECK(begin(fighting, {.kind = OperationKind::Assault, .target = HirkaKrynytsia}));
    Campaign again = *load(save(fighting));
    CHECK(settle(fighting, {.isWon = true}) && settle(again, {.isWon = true}) && save(again) == save(fighting));
}

TEST("something that is not a saved campaign is turned down, wherever it breaks off") {
    const std::string whole = save(play(Campaigner::Greedy, 2, [](const Campaign&) {}));
    CHECK(load(whole) && !load("") && !load("kombat-district-0 " + whole.substr(18)) && !load(whole + "1 "));
    for (std::size_t size = 0; size < whole.size(); size += 7) CHECK(!load(std::string_view(whole).substr(0, size)));
    Campaign campaign = quietCampaign();
    personIn(campaign.picture, 3).team = 7;
    CHECK(!load(save(campaign)));
    campaign = quietCampaign();
    campaign.picture.commander = 99;
    CHECK(!load(save(campaign)));
    campaign = quietCampaign();
    campaign.picture.trust.push_back({1, 99, 50});
    CHECK(!load(save(campaign)));
    campaign = quietCampaign();
    CHECK(begin(campaign, {.kind = OperationKind::Assault, .target = HirkaKrynytsia}) && load(save(campaign)));
    campaign.picture.sortie->teams.clear();
    CHECK(!load(save(campaign)));
}

TEST("the war changes after a few fights for ground, months pass, and what was cut off is gone") {
    Campaign campaign = quietCampaign();
    campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
    campaign.picture.teams[0].at = SovynyiHai;
    personIn(campaign.picture, membersOf(campaign.picture, 1)[0]).tiredness = 90;
    meetSomebody(campaign, LypovaHreblia);
    const int met = campaign.picture.people.back().id, day = campaign.picture.day;
    campaign.truth.decisive = 4;
    campaign.picture.fireSupport = FireSupport{Guns::Artillery, 2};
    campaign.picture.captives = {{.id = 1, .rank = PrisonerRank::Sergeant}};
    campaign.truth.natures = {PrisonerNature::Silent};
    CHECK(endDay(campaign) && campaign.picture.phase == Phase::Drones && campaign.picture.day > day + 200 && isInNews(campaign, NewsKind::PhaseBegan));
    CHECK(personOf(campaign.picture, met).whereabouts == Whereabouts::WentAway && !campaign.picture.fireSupport && campaign.picture.captives.empty() && campaign.picture.exchangeValue == 2);
    CHECK(!isOurs(campaign.picture, SovynyiHai) && isSupplied(campaign.picture.holders, campaign.picture.teams[0].at));
    for (const Person& person : campaign.picture.people) CHECK(person.whereabouts != Whereabouts::InHospital && person.tiredness == 0);
}

TEST("after months have gone by nobody speaks of what was shelled or promised the night before") {
    int phases = 0;
    for (const Campaigner player : {Campaigner::Careful, Campaigner::Passive}) {
        for (std::uint32_t seed = 1; seed <= CAMPAIGNS; seed++) {
            play(player, seed, [&](const Campaign& now) {
                if (!isInNews(now, NewsKind::PhaseBegan)) return;
                phases++;
                CHECK(!isInNews(now, NewsKind::AlliesShelled) && !isInNews(now, NewsKind::Delivered) && !isInNews(now, NewsKind::ReporterCame));
            });
        }
    }
    CHECK(phases == 2 * 2 * CAMPAIGNS);
}

TEST("a phase ends by itself if nobody fights for anything") {
    Campaign campaign = quietCampaign();
    campaign.picture.phaseBegan = campaign.picture.day;
    for (int day = 0; day < 6; day++) endDay(campaign);
    CHECK(campaign.picture.phase == Phase::Drones);
}

TEST("the last operation is his best place if we hold much, ours if we do not, and the depot if there is nothing else") {
    std::vector<PlaceId> much, some = {HoncharnaSloboda, LypovaHreblia, SovynyiHai, MedovaBalka};
    for (const PlaceId place : allPlaces()) {
        if (place <= SokolynaMohyla) much.push_back(place);
    }
    Campaign ahead = beforeTheEnd(much), behind = beforeTheEnd(some), beaten = beforeTheEnd(std::array{HoncharnaSloboda});
    for (Campaign* campaign : {&ahead, &behind, &beaten}) CHECK(endDay(*campaign) && campaign->picture.last && isInNews(*campaign, NewsKind::LastOperation));
    CHECK(ahead.picture.last->kind == OperationKind::Assault && !isOurs(ahead.picture, ahead.picture.last->target));
    CHECK(behind.picture.last->kind == OperationKind::Hold && behind.picture.last->target == LypovaHreblia);
    CHECK(beaten.picture.last->kind == OperationKind::Hold && beaten.picture.last->target == HoncharnaSloboda);
}

TEST("even with every place in our hands the war is not won: he comes back once more") {
    std::vector<PlaceId> all(allPlaces().begin(), allPlaces().end());
    std::erase(all, DuboviKolodiazi);
    Campaign campaign = beforeTheEnd(all);
    CHECK(endDay(campaign) && campaign.picture.last && campaign.picture.last->kind == OperationKind::Hold && !campaign.epilogue);
}

TEST("if the last assault waits too long, he comes himself, and an attack that nobody answers ends the campaign too") {
    std::vector<PlaceId> much;
    for (const PlaceId place : allPlaces()) {
        if (place <= SokolynaMohyla) much.push_back(place);
    }
    Campaign campaign = beforeTheEnd(much);
    CHECK(endDay(campaign) && campaign.picture.last->kind == OperationKind::Assault);
    bool hasTurned = false;
    for (int day = 0; day < 12 && !campaign.epilogue; day++) {
        hasTurned |= campaign.picture.last->kind == OperationKind::Hold;
        endDay(campaign);
    }
    CHECK(hasTurned && campaign.epilogue && campaign.epilogue->last.kind == OperationKind::Hold && !endDay(campaign) && !decide(campaign, decision::March{0, LypovaHreblia}));
}

TEST("the last operation decides whether the front holds, and a failed assault costs the ground it came from") {
    for (const bool isWon : {true, false}) {
        std::vector<PlaceId> much;
        for (const PlaceId place : allPlaces()) {
            if (place <= SokolynaMohyla) much.push_back(place);
        }
        Campaign campaign = beforeTheEnd(much);
        CHECK(endDay(campaign));
        const Operation last = *campaign.picture.last;
        CHECK(begin(campaign, last) && battleOrderOf(campaign)->isLast);
        const PlaceId from = campaign.picture.sortie->from;
        CHECK(settle(campaign, {.isWon = isWon, .isWithdrawn = !isWon}));
        CHECK(campaign.epilogue && campaign.epilogue->front == (isWon ? FrontEnd::Holds : FrontEnd::FightingRetreat));
        CHECK(isOurs(campaign.picture, last.target) == isWon && isOurs(campaign.picture, from) == isWon);
    }
}

TEST("when even the depot is lost, the campaign is over but not broken") {
    Campaign campaign = beforeTheEnd(std::array{HoncharnaSloboda});
    CHECK(endDay(campaign));
    while (!campaign.epilogue && !campaign.truth.attack->underway) CHECK(endDay(campaign));
    CHECK(begin(campaign, *campaign.picture.last) && settle(campaign, {}));
    CHECK(campaign.epilogue && campaign.epilogue->front == FrontEnd::FightingRetreat && campaign.epilogue->held.empty() && load(save(campaign)));
}

TEST("the epilogue tells what really happened: places, first people, the dead in the order they fell, and friends") {
    Campaign campaign = quietCampaign();
    Picture& picture = campaign.picture;
    const std::vector<int> team = membersOf(picture, 0);
    change(picture, team[1], team[2], 90);
    change(picture, team[3], team[4], 60);
    picture.day += 5;
    bury(campaign, personIn(picture, team[2]), HirkaKrynytsia, true);
    picture.day += 2;
    bury(campaign, personIn(picture, team[1]), SovynyiHai, false);
    picture.holders[HirkaKrynytsia] = Holder::Us;
    picture.holders[DovhiSady] = Holder::Them;
    picture.standing = 80;
    for (int i = 0; i < 6; i++) picture.diary.push_back({.kind = OperationKind::Raid, .place = SokolynaMohyla, .isWon = true});
    picture.last = Operation{.kind = OperationKind::Assault, .target = KozachyiZymnyk, .isLast = true};
    conclude(campaign, true);
    const Epilogue& end = *campaign.epilogue;
    CHECK(end.won == std::vector{HirkaKrynytsia} && end.lost == std::vector{DovhiSady} && end.heart == SokolynaMohyla && end.opinion == Opinion::Trusted && end.knownFor[0] == Fame::Raiders);
    CHECK(end.firstPeople.size() == 12 && end.dead == (std::vector{team[2], team[1]}) && end.mementoes.empty()); // the one who carried something fell as well
    CHECK(end.friends.size() == 1 && end.friends[0].a == std::min(team[3], team[4]));
}

TEST("the epilogue names nobody twice among the friends, says nothing of the kind about those who are gone, and nobody is known for what he did once") {
    Campaign campaign = quietCampaign();
    Picture& picture = campaign.picture;
    const std::vector<int> team = membersOf(picture, 0);
    change(picture, team[0], team[1], 90);
    change(picture, team[0], team[2], 80);
    change(picture, team[2], team[3], 60);
    change(picture, team[4], team[5], 100);
    picture.mementoes = {{team[4], team[5]}, {team[5], team[0]}};
    bury(campaign, personIn(picture, team[4]), HirkaKrynytsia, false);
    send(picture, personIn(picture, team[5]), Whereabouts::Missing, HirkaKrynytsia);
    picture.diary = {{.kind = OperationKind::Assault, .place = HirkaKrynytsia, .isWon = true, .dead = 1}, {.kind = OperationKind::Rescue, .place = HirkaKrynytsia, .isWon = true}};
    picture.last = Operation{.kind = OperationKind::Hold, .target = RachyiBrid, .isLast = true};
    conclude(campaign, true);
    const Epilogue& end = *campaign.epilogue;
    CHECK(end.friends.size() == 2 && end.friends[0].b == team[1] && end.friends[1].a == team[2] && end.friends[1].b == team[3]);
    CHECK(end.mementoes.size() == 1 && end.mementoes[0].carriedBy == team[0]);
    CHECK(end.knownFor == std::vector{Fame::KeptTheirHeadsDown});
}

TEST("the epilogue knows whether any of us were there in the last battle") {
    for (const bool wereThere : {true, false}) {
        Campaign campaign = beforeTheEnd(std::array{HoncharnaSloboda, TryDorohy});
        CHECK(endDay(campaign));
        while (!campaign.epilogue && !campaign.truth.attack->underway) CHECK(endDay(campaign));
        CHECK(wereThere ? begin(campaign, *campaign.picture.last) && settle(campaign, {}) : endDay(campaign));
        CHECK(campaign.epilogue && campaign.epilogue->wereThere == wereThere);
    }
}

TEST("campaigns end differently, for one player and even more so between two") {
    std::map<Campaigner, std::set<std::string>> endings;
    for (const Campaigner player : {Campaigner::Careful, Campaigner::Raider, Campaigner::Passive}) {
        for (std::uint32_t seed = 1; seed <= CAMPAIGNS; seed++) {
            const Epilogue end = *play(player, seed, [](const Campaign&) {}).epilogue;
            std::string words = std::string(kombat::keyOf(end.front)) + std::string(kombat::keyOf(end.last.target)) + std::string(kombat::keyOf(end.opinion));
            for (const Fame fame : end.knownFor) words += kombat::keyOf(fame);
            endings[player].insert(words);
        }
        CHECK(endings[player].size() > CAMPAIGNS / 3);
    }
    for (const std::string& ending : endings[Campaigner::Careful]) CHECK(!endings[Campaigner::Passive].contains(ending));
}

TEST("a campaign has about as many operations as the plan says, few in the opening and most in the war as it is now") {
    std::size_t fights = 0;
    int before = 0, now = 0; // days
    for (std::uint32_t seed = 1; seed <= CAMPAIGNS; seed++) {
        kombat::EnumArray<Phase, int> days{};
        fights += play(Campaigner::Careful, seed, [&](const Campaign& campaign) { days[campaign.picture.phase]++; }).picture.diary.size();
        CHECK(days[Phase::Armour] <= 4);
        before += days[Phase::Armour] + days[Phase::Drones];
        now += days[Phase::SmallGroups];
    }
    CHECK(now >= before - CAMPAIGNS); // the longest of the three by far, in the long run
    CHECK(fights >= 12 * CAMPAIGNS && fights <= 15 * CAMPAIGNS);
}

TEST("whoever only waits holds the front less often than whoever goes out and looks") {
    const auto holdsWith = [](Campaigner player) {
        int holds = 0;
        for (std::uint32_t seed = 1; seed <= 100; seed++) holds += play(player, seed, [](const Campaign&) {}).epilogue->front == FrontEnd::Holds;
        return holds;
    };
    CHECK(holdsWith(Campaigner::Careful) + holdsWith(Campaigner::Greedy) + holdsWith(Campaigner::Raider) > 3 * (holdsWith(Campaigner::Passive) + 5));
}
