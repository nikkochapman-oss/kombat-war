#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

/** Asks for this every day until it comes. Returns the days it took on average, over many campaigns. */
int daysFor(Capability what, void (*change)(Campaign&)) {
    int days = 0;
    for (std::uint32_t seed = 1; seed <= 60; seed++) {
        Campaign campaign = quietCampaign(seed);
        change(campaign);
        for (int day = 0; day < 40; day++, days++) {
            decide(campaign, decision::Ask{what});
            const auto isHere = [&] { return isInNews(campaign, NewsKind::Delivered); };
            campaign.picture.news.clear();
            campaign.picture.day++;
            answerRequests(campaign);
            if (isHere()) break;
        }
    }
    return days / 60;
}

Campaign withPrisoner(PrisonerRank rank, PrisonerRole role, PrisonerNature nature, std::uint32_t seed = 1) {
    Campaign campaign = quietCampaign(seed);
    fight(campaign, {.kind = Raid, .target = HirkaKrynytsia}, {.isWon = true, .prisoners = {{rank, role, nature}}});
    return campaign;
}

/** How this stand ends, with an order from brigade. */
Campaign afterStand(HoldOrder order, const BattleResult& result, int attackers = 6) {
    Campaign campaign = quietCampaign();
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, attackers);
    CHECK(fight(campaign, {.kind = Hold, .target = RachyiBrid, .order = order}, result));
    return campaign;
}
bool isDeaf(const Campaign& campaign) { return campaign.truth.deafUntil > campaign.picture.day; }

} // namespace

TEST("requests take longer when we have a bad name, and when the crossroads are lost") {
    const int usual = daysFor(Capability::Rockets, [](Campaign&) {});
    CHECK(daysFor(Capability::Rockets, [](Campaign& campaign) { campaign.picture.standing = 0; }) > usual);
    CHECK(daysFor(Capability::Rockets, [](Campaign& campaign) { campaign.picture.holders[TryDorohy] = Holder::Them; }) > usual + 1);
}

TEST("if we ask for people three come at once, but no more than there is room for") {
    for (const auto& [dead, come] : {std::pair{8, 3}, std::pair{0, 3}, std::pair{-2, 1}}) {
        Campaign campaign = quietCampaign();
        for (int i = 0; i < -dead; i++) sendReplacement(campaign);
        for (int i = 0; i < dead; i++) send(campaign.picture, anyone(campaign, static_cast<std::size_t>(i) / 4), Whereabouts::Dead);
        const std::size_t before = headcountOf(campaign.picture);
        CHECK(decide(campaign, decision::Ask{Capability::People}));
        for (int day = 0; day < 60 && headcountOf(campaign.picture) == before; day++) {
            campaign.picture.day++;
            answerRequests(campaign);
        }
        CHECK(headcountOf(campaign.picture) == before + static_cast<std::size_t>(come));
    }
}

TEST("a good radio operator gets things a day sooner, and without one everything takes longer") {
    const auto withRadio = [](int xp, bool isThere) {
        Campaign campaign = quietCampaign();
        for (Person& person : campaign.picture.people) {
            person.speciality = Speciality::Rifle;
            person.traits.clear();
        }
        Person& operatorOfOurs = anyone(campaign);
        operatorOfOurs.speciality = Speciality::Radio;
        operatorOfOurs.xp = xp;
        if (!isThere) send(campaign.picture, operatorOfOurs, Whereabouts::InHospital);
        campaign.picture.holders[TryDorohy] = Holder::Them; // so that nothing comes on the same day
        decide(campaign, decision::Ask{Capability::Rockets});
        while (campaign.truth.deliveries.empty()) answerRequests(campaign); // the same dice for all of them
        return campaign.truth.deliveries[0].day - campaign.picture.day;
    };
    CHECK(withRadio(5, true) == 2 && withRadio(0, true) == 3 && withRadio(0, false) == 4);
}

TEST("drones bring a team in a pocket a little ammunition at night, more surely in good weather, and what gets there helps") {
    int arrived[2] = {};
    for (const bool isClear : {false, true}) {
        for (std::uint32_t seed = 1; seed <= 60; seed++) {
            Campaign campaign = quietCampaign(seed);
            campaign.picture.teams[0].at = SovynyiHai;
            campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
            campaign.picture.weather = isClear ? Weather::Clear : Weather::RainAndWind;
            const int stored = campaign.picture.stores[Supply::Ammunition];
            flySuppliesIn(campaign);
            const int crates = campaign.picture.teams[0].flownIn;
            CHECK(campaign.picture.stores[Supply::Ammunition] < stored && isInNews(campaign, crates ? NewsKind::FlownIn : NewsKind::ShotDown));
            CHECK(!campaign.picture.teams[1].flownIn);
            arrived[isClear] += crates > 0;
            const int morale = anyone(campaign).morale;
            passNight(campaign);
            CHECK(morale - anyone(campaign).morale == (crates ? 4 : 8));
        }
    }
    CHECK(arrived[true] > arrived[false] + 10 && arrived[false] > 0 && arrived[true] < 60);
}

TEST("a team in a pocket fights with what was flown in, uses that up, and gives the rest back once there is a way") {
    Campaign campaign = quietCampaign();
    campaign.picture.teams[0].at = SovynyiHai;
    campaign.picture.teams[0].flownIn = 4;
    campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
    const Stores before = campaign.picture.stores;
    CHECK(begin(campaign, {.kind = Raid, .target = SokolynaMohyla}) && battleOrderOf(campaign)->stores[Supply::Ammunition] == 4 && battleOrderOf(campaign)->stores[Supply::Rpg7] == 0);
    BattleResult result;
    result.used[Supply::Ammunition] = 3;
    CHECK(settle(campaign, result) && campaign.picture.teams[0].flownIn == 1 && campaign.picture.stores.values == before.values);
    campaign.picture.holders = startHolders();
    flySuppliesIn(campaign);
    CHECK(!campaign.picture.teams[0].flownIn && campaign.picture.stores[Supply::Ammunition] == before[Supply::Ammunition] + 1);
}

TEST("brigade sends what is on the shelf: fibre drones only late in the war, a Javelin only to those it trusts") {
    int fibre = 0, javelins = 0;
    for (std::uint32_t seed = 1; seed <= 80; seed++) {
        Campaign campaign = quietCampaign(seed);
        campaign.picture.standing = 55;
        const Stores before = campaign.picture.stores;
        for (const Capability what : {Capability::Drones, Capability::Rockets}) decide(campaign, decision::Ask{what});
        for (int day = 0; day < 12; day++) {
            campaign.picture.day++;
            answerRequests(campaign);
        }
        fibre += campaign.picture.stores[Supply::FibreFpv] - before[Supply::FibreFpv];
        javelins += campaign.picture.stores[Supply::Javelin] - before[Supply::Javelin];
    }
    CHECK(fibre == 0 && javelins == 0);
}

TEST("brigade looks at three requests at a time, at each only once, and says which one it has refused") {
    Campaign campaign = quietCampaign();
    CHECK(decide(campaign, decision::Ask{Capability::Rockets}) && whyNot(campaign.picture, decision::Ask{Capability::Rockets}) == Objection::AlreadyAsked);
    CHECK(decide(campaign, decision::Ask{Capability::Drones}) && decide(campaign, decision::Ask{Capability::HoldGround, SovynyiHai}));
    CHECK(whyNot(campaign.picture, decision::Ask{Capability::Vehicle}) == Objection::TooManyRequests);
    campaign.truth.deafUntil = campaign.picture.day + 10;
    campaign.picture.day += 5;
    answerRequests(campaign);
    CHECK(campaign.picture.requests.empty() && std::ranges::count(campaign.picture.news, NewsKind::RequestRefused, &News::kind) == 3 && campaign.picture.news[0].request == Capability::Rockets);
}

TEST("somebody comes to hold a place, but not where there is no way, and brigade cannot keep a promise if the way is lost") {
    Campaign campaign = quietCampaign();
    campaign.picture.standing = 100;
    campaign.picture.garrisons[SovynyiHai].allies = 0;
    for (Person& person : campaign.picture.people) person.speciality = Speciality::Rifle; // without a radio operator it takes long enough to be cut off
    CHECK(decide(campaign, decision::Ask{Capability::HoldGround, SovynyiHai}));
    while (campaign.picture.requests[0].state == RequestState::Waiting) answerRequests(campaign);
    Campaign cutOff = campaign;
    for (int day = 0; day < 5; day++) {
        campaign.picture.day++;
        answerRequests(campaign);
    }
    CHECK(campaign.picture.garrisons[SovynyiHai].allies > 0);
    cutOff.picture.holders[MedovaBalka] = cutOff.picture.holders[RachyiBrid] = Holder::Them;
    CHECK(whyNot(cutOff.picture, decision::Ask{Capability::HoldGround, SovynyiHai}) == Objection::AlreadyAsked);
    for (int day = 0; day < 5; day++) {
        cutOff.picture.day++;
        answerRequests(cutOff);
    }
    CHECK(cutOff.picture.garrisons[SovynyiHai].allies == 0 && isInNews(cutOff, NewsKind::PromiseBroken));
    CHECK(whyNot(cutOff.picture, decision::Ask{Capability::HoldGround, SovynyiHai}) == Objection::CutOff);
}

TEST("guns behind the map fire for one operation, whether they are called or not") {
    Campaign campaign = quietCampaign();
    campaign.picture.standing = 100;
    CHECK(decide(campaign, decision::Ask{Capability::FireSupport}));
    while (!campaign.picture.fireSupport) answerRequests(campaign);
    CHECK(campaign.picture.fireSupport->calls >= 1 && begin(campaign, {.kind = Raid, .target = HirkaKrynytsia}));
    CHECK(battleOrderOf(campaign)->fireSupport.has_value() && settle(campaign, {}) && !campaign.picture.fireSupport);
}

TEST("every prisoner counts for an exchange and for our name, whether he talks or not") {
    using enum PrisonerRank;
    for (const PrisonerRank rank : {Conscript, Soldier, Sergeant, Officer}) {
        Campaign campaign = withPrisoner(rank, PrisonerRole::Rifle, PrisonerNature::Silent);
        const int standing = campaign.picture.standing;
        CHECK(decide(campaign, decision::HandOver{campaign.picture.captives[0].id}));
        CHECK(campaign.picture.exchangeValue > 0 && campaign.picture.standing > standing && campaign.picture.captives.empty() && isInNews(campaign, NewsKind::SaidNothing));
    }
}

TEST("what a prisoner says depends on who he is: a conscript nothing, a sergeant where others are, an officer what is planned") {
    int conscripts = 0, sergeants = 0, officers = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        for (const PrisonerRank rank : {PrisonerRank::Conscript, PrisonerRank::Sergeant, PrisonerRank::Officer}) {
            Campaign campaign = withPrisoner(rank, PrisonerRole::Rifle, PrisonerNature::Frightened, seed);
            campaign.truth.attack = Attack{SokolynaMohyla, SovynyiHai, campaign.picture.day + 3};
            campaign.picture.reports.clear();
            decide(campaign, decision::HandOver{campaign.picture.captives[0].id});
            const bool saidPlace = !campaign.picture.reports.empty(), saidPlan = !campaign.picture.warnings.empty() && campaign.picture.warnings[0].target;
            if (rank == PrisonerRank::Conscript) conscripts += saidPlace || saidPlan;
            if (rank == PrisonerRank::Sergeant) sergeants += saidPlace && !saidPlan;
            if (rank == PrisonerRank::Officer) officers += saidPlan;
        }
    }
    CHECK(conscripts == 0 && sergeants > 20 && officers > 15);
}

TEST("who asks a prisoner matters: calm suits the frightened one, a hothead shuts him up but can get under the skin of a silent one") {
    const auto askedBy = [](TraitName trait, PrisonerNature nature, PrisonerRank rank, NewsKind kind) {
        int count = 0;
        for (std::uint32_t seed = 1; seed <= 100; seed++) {
            Campaign campaign = withPrisoner(rank, PrisonerRole::Rifle, nature, seed);
            const int commander = campaign.picture.commander;
            personIn(campaign.picture, commander).traits = {trait};
            CHECK(decide(campaign, decision::Question{campaign.picture.captives[0].id, commander}));
            count += isInNews(campaign, kind);
        }
        return count;
    };
    using enum PrisonerNature;
    constexpr PrisonerRank SERGEANT_OF_HIS = PrisonerRank::Sergeant;
    const int usual = askedBy(TraitName::Ox, Frightened, SERGEANT_OF_HIS, NewsKind::Talked);
    CHECK(askedBy(TraitName::CalmUnderFire, Frightened, SERGEANT_OF_HIS, NewsKind::Talked) > usual && askedBy(TraitName::Talker, Frightened, SERGEANT_OF_HIS, NewsKind::Talked) > usual);
    CHECK(askedBy(TraitName::Hothead, Frightened, SERGEANT_OF_HIS, NewsKind::ShutUp) == 100 && askedBy(TraitName::Hothead, Tired, PrisonerRank::Officer, NewsKind::ShutUp) == 100);
    CHECK(askedBy(TraitName::CalmUnderFire, Silent, SERGEANT_OF_HIS, NewsKind::Talked) == 0 && askedBy(TraitName::Hothead, Silent, SERGEANT_OF_HIS, NewsKind::Talked) > 15);
    CHECK(askedBy(TraitName::Hothead, Tired, SERGEANT_OF_HIS, NewsKind::Talked) < askedBy(TraitName::Ox, Tired, SERGEANT_OF_HIS, NewsKind::Talked));
}

TEST("the commander talks to a prisoner first, and whoever comes after a failure knows what sort of man he is, but not that he lies") {
    Campaign campaign = withPrisoner(PrisonerRank::Officer, PrisonerRole::Staff, PrisonerNature::Silent);
    const int captive = campaign.picture.captives[0].id, other = membersOf(campaign.picture, 0)[1];
    personIn(campaign.picture, campaign.picture.commander).traits = {TraitName::Ox};
    CHECK(whyNot(campaign.picture, decision::Question{captive, other}) == Objection::CommanderFirst && !campaign.picture.captives[0].seems);
    CHECK(decide(campaign, decision::Question{captive, campaign.picture.commander}) && whyNot(campaign.picture, decision::Question{captive, other}) == Objection::None);
    CHECK(campaign.picture.captives[0].seems == PrisonerNature::Silent);
    int asTired = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign lied = withPrisoner(PrisonerRank::Sergeant, PrisonerRole::Rifle, PrisonerNature::Liar, seed);
        decide(lied, decision::Question{lied.picture.captives[0].id, lied.picture.commander});
        asTired += lied.picture.captives[0].seems == PrisonerNature::Tired;
        CHECK(lied.picture.captives[0].seems != PrisonerNature::Liar);
    }
    CHECK(asTired > 0);
}

TEST("a conscript who is willing to talk knows nothing we can use, and nobody has to try a second time") {
    int toldAll = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign campaign = withPrisoner(PrisonerRank::Conscript, PrisonerRole::Rifle, PrisonerNature::Frightened, seed);
        personIn(campaign.picture, campaign.picture.commander).traits = {TraitName::Ox};
        CHECK(decide(campaign, decision::Question{campaign.picture.captives[0].id, campaign.picture.commander}) && !isInNews(campaign, NewsKind::Talked));
        CHECK(campaign.picture.captives[0].isDone == isInNews(campaign, NewsKind::KnewNothing));
        toldAll += campaign.picture.captives[0].isDone;
    }
    CHECK(toldAll > 20);
}

TEST("a second one of ours can try with a prisoner, but nobody twice, and whoever has shut up says nothing at brigade either") {
    Campaign campaign = withPrisoner(PrisonerRank::Sergeant, PrisonerRole::Rifle, PrisonerNature::Silent);
    const int captive = campaign.picture.captives[0].id;
    const std::vector<int> team = membersOf(campaign.picture, 0);
    for (const int id : team) personIn(campaign.picture, id).traits = {TraitName::Ox};
    CHECK(decide(campaign, decision::Question{captive, team[0]}) && whyNot(campaign.picture, decision::Question{captive, team[0]}) == Objection::AskedTwice);
    CHECK(decide(campaign, decision::Question{captive, team[1]}) && whyNot(campaign.picture, decision::Question{captive, team[2]}) == Objection::AskedTwice);
    for (std::uint32_t seed = 1; seed <= 30; seed++) {
        Campaign shouted = withPrisoner(PrisonerRank::Officer, PrisonerRole::Staff, PrisonerNature::Tired, seed);
        const int hothead = shouted.picture.commander;
        personIn(shouted.picture, hothead).traits = {TraitName::Hothead};
        const int officer = shouted.picture.captives[0].id;
        CHECK(decide(shouted, decision::Question{officer, hothead}) && whyNot(shouted.picture, decision::Question{officer, team[1]}) == Objection::SaysNoMore);
        CHECK(decide(shouted, decision::HandOver{officer}) && !shouted.picture.tip && shouted.picture.exchangeValue > 0);
    }
}

TEST("a drone pilot tells about his own trade: where the other drones are") {
    int told = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign campaign = withPrisoner(PrisonerRank::Soldier, PrisonerRole::DronePilot, PrisonerNature::Frightened, seed);
        for (Force& force : campaign.truth.forces.values) force.drones = 0;
        campaign.truth.forces[ChornyiTerykon].drones = 3;
        campaign.picture.reports.clear();
        CHECK(decide(campaign, decision::HandOver{campaign.picture.captives[0].id}));
        for (const Report& report : campaign.picture.reports) CHECK(report.place == ChornyiTerykon && report.source == Source::Prisoner);
        told += !campaign.picture.reports.empty();
    }
    CHECK(told > 15 && told < 40);
}

TEST("prisoners we hand over bring our own people back sooner") {
    int without = 0, with = 0;
    for (std::uint32_t seed = 1; seed <= 100; seed++) {
        for (const int value : {0, 8}) {
            Campaign campaign = quietCampaign(seed);
            const int id = anyone(campaign).id;
            fight(campaign, {.kind = Raid, .target = HirkaKrynytsia}, {.people = {{.id = id, .fate = Fate::Missing}}});
            campaign.picture.exchangeValue = value;
            for (int night = 0; night < 8; night++) seekTheMissing(campaign);
            (value ? with : without) += personOf(campaign.picture, id).whereabouts == Whereabouts::InHospital;
        }
    }
    CHECK(with > without + 40);
}

TEST("whoever is left behind is missing at first, and what became of him is found out later") {
    for (const bool isAlive : {true, false}) {
        Campaign campaign = quietCampaign();
        const int id = anyone(campaign).id, day = campaign.picture.day;
        CHECK(fight(campaign, {.kind = Raid, .target = HirkaKrynytsia}, {.people = {{.id = id, .fate = Fate::Missing, .isAlive = isAlive}}}));
        CHECK(personOf(campaign.picture, id).whereabouts == Whereabouts::Missing);
        campaign.picture.day += 9;
        while (personOf(campaign.picture, id).whereabouts == Whereabouts::Missing) seekTheMissing(campaign);
        const Person& person = personOf(campaign.picture, id);
        CHECK(isAlive ? person.whereabouts != Whereabouts::Dead : person.whereabouts == Whereabouts::Dead && person.since == day);
    }
}

TEST("a call for help that could not be answered never counts against us") {
    const auto standingAfter = [](CallForHelp call) {
        Campaign campaign = quietCampaign();
        fight(campaign, {.kind = Raid, .target = HirkaKrynytsia, .neighbour = NeighbourKind::Platoon}, {.isWon = true, .calls = {call}});
        return campaign.picture.standing;
    };
    const int usual = standingAfter({.wasPossible = false, .wasAnswered = false, .wentWell = true});
    CHECK(standingAfter({.wasPossible = false, .wasAnswered = false, .wentWell = false}) == usual);
    CHECK(standingAfter({.wasPossible = true, .wasAnswered = true, .wentWell = false}) > usual);
    CHECK(standingAfter({.wasPossible = true, .wasAnswered = false, .wentWell = false}) < standingAfter({.wasPossible = true, .wasAnswered = false, .wentWell = true}));
    CHECK(standingAfter({.wasPossible = true, .wasAnswered = false, .wentWell = true}) < usual);
}

TEST("leaving a place that brigade wanted held at any cost has consequences, unless there was a reason to go") {
    Campaign ranAway = afterStand(HoldOrder::AtAnyCost, {.isWithdrawn = true, .done = 10});
    CHECK(isDeaf(ranAway) && ranAway.truth.attack && ranAway.truth.attack->from == RachyiBrid && !ranAway.epilogue);
    CHECK(decide(ranAway, decision::Ask{Capability::Ammunition}));
    for (int i = 0; i < 50; i++) answerRequests(ranAway);
    CHECK(ranAway.picture.requests[0].state == RequestState::Waiting);

    CHECK(!isDeaf(afterStand(HoldOrder::AtAnyCost, {.isWithdrawn = true, .done = 90})));
    CHECK(!isDeaf(afterStand(HoldOrder::AtAnyCost, {.isWithdrawn = true, .done = 10}, 60)));
    CHECK(!isDeaf(afterStand(HoldOrder::AtAnyCost, {.isWithdrawn = true, .done = 10, .people = {{.id = 1, .fate = Fate::SeriousWound}, {.id = 2, .fate = Fate::SeriousWound}}})));
    CHECK(!isDeaf(afterStand(HoldOrder::AtAnyCost, {.done = 10})) && !isDeaf(afterStand(HoldOrder::None, {.isWithdrawn = true, .done = 10})));
}

TEST("an old quarrel with brigade does not make a good reason to leave a bad one") {
    Campaign campaign = quietCampaign();
    campaign.truth.deafUntil = campaign.picture.day + 3;
    attackNow(campaign, HirkaKrynytsia, RachyiBrid, 6);
    CHECK(fight(campaign, {.kind = Hold, .target = RachyiBrid, .order = HoldOrder::ThenLeave}, {.isWithdrawn = true, .done = 100}) && !campaign.truth.attack);
}

TEST("brigade may order us to hold for a time and then leave: doing so is right, staying and winning is remembered, staying and losing too") {
    const Campaign asOrdered = afterStand(HoldOrder::ThenLeave, {.isWithdrawn = true, .done = 100}), stayedAndWon = afterStand(HoldOrder::ThenLeave, {.isWon = true, .soldiersLost = 6}), stayedAndLost = afterStand(HoldOrder::ThenLeave, {.done = 100});
    CHECK(asOrdered.picture.standing > 50 && stayedAndWon.picture.standing > asOrdered.picture.standing && stayedAndLost.picture.standing < 50);
    CHECK(asOrdered.picture.holders[RachyiBrid] == Holder::Them && stayedAndWon.picture.holders[RachyiBrid] == Holder::Us);
}

TEST("an order to hold at any cost cannot be slept through, if somebody could have gone") {
    for (const bool isNear : {true, false}) {
        Campaign campaign = quietCampaign();
        campaign.picture.garrisons[SovynyiHai].allies = 0;
        campaign.picture.teams[0].at = campaign.picture.teams[1].at = isNear ? SovynyiHai : DovhiSady;
        campaign.picture.holders[RachyiBrid] = Holder::Them;
        attackNow(campaign, SokolynaMohyla, SovynyiHai, 12);
        campaign.picture.operations.push_back({.kind = Hold, .target = SovynyiHai, .order = HoldOrder::AtAnyCost});
        const int day = campaign.picture.day;
        CHECK(fight(campaign, {.kind = Raid, .target = ChornyiTerykon}, {}, 1)); // fighting somewhere else is no excuse
        CHECK(endDay(campaign) && campaign.picture.holders[SovynyiHai] == Holder::Them && (campaign.truth.deafUntil > day) == isNear);
        if (isNear) CHECK(campaign.truth.attack && campaign.truth.attack->from == SovynyiHai && campaign.truth.attack->day == day + 2);
    }
}

TEST("headquarters packs up when its place is lost or cut off, and leaves more behind than when it moves in time") {
    Campaign campaign = quietCampaign(), early = campaign;
    campaign.picture.stores[Supply::Ammunition] = early.picture.stores[Supply::Ammunition] = 100;
    CHECK(campaign.picture.headquarters == TryDorohy);
    lose(campaign, TryDorohy, {.soldiers = 10});
    CHECK(campaign.picture.headquarters != TryDorohy && isSupplied(campaign.picture.holders, campaign.picture.headquarters) && isInNews(campaign, NewsKind::HeadquartersMoved));
    CHECK(decide(early, decision::MoveHeadquarters{LypovaHreblia}) && early.picture.headquarters == LypovaHreblia);
    CHECK(early.picture.stores[Supply::Ammunition] > campaign.picture.stores[Supply::Ammunition] && campaign.picture.stores[Supply::Ammunition] > 0);
}

TEST("trenches grow with the days and with the people who are there") {
    Campaign campaign = quietCampaign();
    for (Garrison& garrison : campaign.picture.garrisons.values) garrison = {};
    campaign.picture.garrisons[LypovaHreblia].allies = 10;
    CHECK(endDay(campaign) && campaign.picture.garrisons[RachyiBrid].dug == 6 && campaign.picture.garrisons[LypovaHreblia].dug == 5 && campaign.picture.garrisons[SovynyiHai].dug == 0);
    CHECK(worksOf(0) == Works::None && worksOf(10) == Works::Scrapes && worksOf(40) == Works::Trench && worksOf(100) == Works::Dugouts);
}
