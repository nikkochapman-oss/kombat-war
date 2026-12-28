#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

constexpr Operation RAID{.kind = Raid, .target = HirkaKrynytsia};

/** Fights the same raid again and again with a fresh team, and this is how it goes for one of them each time. */
void raid(Campaign& campaign, Fared fared, int times = 1) {
    for (int i = 0; i < times; i++) {
        campaign.picture.hasFought = campaign.picture.teams[0].hasActed = false;
        for (const int id : membersOf(campaign.picture, 0)) {
            personIn(campaign.picture, id).tiredness = 0;
            personIn(campaign.picture, id).morale = 60;
        }
        CHECK(fight(campaign, RAID, {.isWon = true, .people = {fared}}));
    }
}

/** A green newcomer of this age in the first team. Somebody may join in a battle, so tests keep his id and not the person. */
int rookie(Campaign& campaign, int age) {
    Person& person = anyone(campaign);
    person.age = age;
    person.xp = person.fights = 0;
    person.traits.clear();
    return person.id;
}

std::size_t flawsOf(const Person& person) { return static_cast<std::size_t>(std::ranges::count_if(person.traits, [](TraitName trait) { return flawWeight(trait) > 0; })); }

} // namespace

TEST("the survivors of the first morning come east with more experience, and the sergeant leads them") {
    const std::vector<Fared> morning = {{.id = BRIEFER, .fate = Fate::SeriousWound, .savedBy = 3}, {.id = 4, .fate = Fate::Dead}};
    const Campaign campaign = *newCampaign(3, {School::Fires, {TraitName::Planner, TraitName::Ox}, {TraitName::Talker}}, morning);
    const Picture& picture = campaign.picture;
    CHECK(picture.commander == SERGEANT && has(personOf(picture, SERGEANT), TraitName::Planner) && has(personOf(picture, SERGEANT), TraitName::Talker) && picture.school == School::Fires);
    CHECK(personOf(picture, BRIEFER).whereabouts == Whereabouts::Ready && personOf(picture, 4).whereabouts == Whereabouts::Dead && personOf(picture, 4).since == 0);
    CHECK(tieBetween(picture, BRIEFER, 3) == Tie::Trusts && tieBetween(picture, SERGEANT, 3) == Tie::None);
    CHECK(std::ranges::count_if(picture.people, isWithUs) == 12);
    for (const Person& person : picture.people) CHECK(person.isFirst && (person.id <= 4 ? person.xp > 5 : person.xp < 5));
}

TEST("if the sergeant did not come through, the next one takes his place, and an impossible story is no campaign") {
    const CommanderPlan plan{School::Assault, {TraitName::Ox}, {}};
    CHECK(newCampaign(3, plan, std::vector<Fared>{{.id = SERGEANT, .fate = Fate::Dead}})->picture.commander == BRIEFER);
    const std::vector<Fared> nobody = {{.id = 1, .fate = Fate::Dead}, {.id = 2, .fate = Fate::Crippled}, {.id = 3, .fate = Fate::Missing}, {.id = 4, .fate = Fate::Dead}};
    CHECK(newCampaign(3, plan, nobody)->picture.commander == 5);
    CHECK(!newCampaign(3, plan, std::vector<Fared>{{.id = 5}}) && !newCampaign(3, {School::Assault, {}, {}}));
}

TEST("light wounds do not keep anybody away, serious ones do for days, and crippled people go home") {
    Campaign campaign = quietCampaign();
    const std::vector<int> team = membersOf(campaign.picture, 0);
    CHECK(fight(campaign, RAID, {.people = {{.id = team[1], .fate = Fate::LightWound}, {.id = team[2], .fate = Fate::SeriousWound}, {.id = team[3], .fate = Fate::Crippled}, {.id = team[4], .fate = Fate::Dead}}}));
    const auto where = [&](std::size_t i) { return personOf(campaign.picture, team[i]).whereabouts; };
    CHECK(where(0) == Whereabouts::Ready && where(1) == Whereabouts::Ready && where(2) == Whereabouts::InHospital && where(3) == Whereabouts::WentHome && where(4) == Whereabouts::Dead);
    CHECK(personOf(campaign.picture, team[4]).lastSeen == HirkaKrynytsia && membersOf(campaign.picture, 0).size() == 3);
    const int back = personOf(campaign.picture, team[2]).backOn;
    CHECK(back >= campaign.picture.day + 5);
    while (campaign.picture.day < back - 1) CHECK(endDay(campaign) && where(2) == Whereabouts::InHospital);
    CHECK(endDay(campaign) && where(2) == Whereabouts::Ready);
}

TEST("without the hospital wounds take longer, and some people never come back") {
    int home = 0, longer = 0;
    for (std::uint32_t seed = 1; seed <= 60; seed++) {
        Campaign with = quietCampaign(seed), without = with;
        without.picture.holders[LypovaHreblia] = Holder::Them;
        const int id = anyone(with).id;
        for (Campaign* campaign : {&with, &without}) CHECK(fight(*campaign, RAID, {.people = {{.id = id, .fate = Fate::SeriousWound}}}));
        CHECK(personOf(with.picture, id).whereabouts == Whereabouts::InHospital);
        home += personOf(without.picture, id).whereabouts == Whereabouts::WentHome;
        longer += personOf(without.picture, id).backOn > personOf(with.picture, id).backOn;
    }
    CHECK(home > 5 && home < 30 && longer == 60);
}

TEST("fights tire people and rest helps, in body and mind") {
    Campaign campaign = quietCampaign();
    const int id = anyone(campaign).id;
    CHECK(fight(campaign, RAID, {}) && personOf(campaign.picture, id).tiredness > 0);
    CHECK(endDay(campaign) && decide(campaign, decision::SetDuty{0, Duty::Rest}));
    const Person before = personOf(campaign.picture, id);
    Campaign onDuty = campaign;
    CHECK(decide(onDuty, decision::SetDuty{0, Duty::Hold}) && endDay(onDuty) && endDay(campaign));
    CHECK(personOf(campaign.picture, id).morale > before.morale && personOf(campaign.picture, id).morale > personOf(onDuty.picture, id).morale && personOf(campaign.picture, id).tiredness < before.tiredness);
}

TEST("people lose heart in a pocket, less so if they have a strong stomach or a leader who is hard but fair") {
    const auto lossIn = [](TraitName own, TraitName ofLeader) {
        Campaign campaign = quietCampaign();
        campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
        campaign.picture.teams[0].at = SovynyiHai;
        Person& person = anyone(campaign);
        person.traits = {own};
        personIn(campaign.picture, campaign.picture.commander).traits = {ofLeader};
        passNight(campaign);
        return 60 - person.morale;
    };
    const int usual = lossIn(TraitName::Ox, TraitName::Ox);
    CHECK(usual > 0 && lossIn(TraitName::IronStomach, TraitName::Ox) < usual && lossIn(TraitName::Ox, TraitName::HardButFair) < usual);
}

TEST("somebody homesick needs leave sooner or later") {
    Campaign campaign = quietCampaign();
    Person& person = anyone(campaign);
    person.traits = {TraitName::Homesick};
    campaign.picture.day += 20;
    passNight(campaign);
    const int longAway = person.morale;
    person.backOn = campaign.picture.day;
    person.morale = 60;
    passNight(campaign);
    CHECK(longAway < person.morale);
    CHECK(decide(campaign, decision::SendOnLeave{person.id}) && person.whereabouts == Whereabouts::OnLeave && person.morale > 90);
}

TEST("somebody who grew up at a place takes it hard when it is lost, and is glad when it is free") {
    Campaign campaign = quietCampaign();
    const int id = anyone(campaign, 1).id, other = membersOf(campaign.picture, 1).back();
    personIn(campaign.picture, id).home = SovynyiHai;
    personIn(campaign.picture, other).home.reset();
    lose(campaign, SovynyiHai, {.soldiers = 5});
    const int sad = personOf(campaign.picture, id).morale;
    CHECK(sad < personOf(campaign.picture, other).morale);
    take(campaign, SovynyiHai);
    CHECK(personOf(campaign.picture, id).morale > personOf(campaign.picture, other).morale);
}

TEST("with very low morale somebody refuses a risky operation, but not to defend his place, and asks to leave") {
    Campaign campaign = quietCampaign();
    Person& person = anyone(campaign);
    person.morale = 5;
    CHECK(refuses(person, Assault) && refuses(person, KillOrCapture) && !refuses(person, Hold) && !refuses(person, Reconnaissance) && wantsOut(person));
    CHECK(begin(campaign, RAID) && std::ranges::find(campaign.picture.sortie->people, person.id) == campaign.picture.sortie->people.end());
    CHECK(settle(campaign, {}) && decide(campaign, decision::LetGo{person.id}) && person.whereabouts == Whereabouts::Transferred && !person.team);
}

TEST("a death hurts his friends most, and saying goodbye helps") {
    Campaign campaign = quietCampaign();
    const std::vector<int> team = membersOf(campaign.picture, 0);
    change(campaign.picture, team[1], team[2], 80);
    CHECK(whyNot(campaign.picture, decision::HoldMemorial{}) == Objection::NothingToMourn);
    CHECK(fight(campaign, RAID, {.people = {{.id = team[1], .fate = Fate::Dead}}}));
    const Person friendOfHis = personOf(campaign.picture, team[2]), other = personOf(campaign.picture, team[3]);
    CHECK(friendOfHis.morale < other.morale && campaign.picture.grief == 1);
    CHECK(whyNot(campaign.picture, decision::HoldMemorial{}) == Objection::NotNow && endDay(campaign));
    const int before = personOf(campaign.picture, team[2]).morale;
    CHECK(decide(campaign, decision::HoldMemorial{}) && personOf(campaign.picture, team[2]).morale > before && campaign.picture.grief == 0);
}

TEST("his best friend keeps something of a dead man, if he was brought out") {
    for (const bool isBroughtOut : {true, false}) {
        Campaign campaign = quietCampaign();
        const std::vector<int> team = membersOf(campaign.picture, 0);
        change(campaign.picture, team[1], team[2], 50);
        change(campaign.picture, team[1], team[3], 80);
        CHECK(fight(campaign, RAID, {.people = {{.id = team[1], .fate = Fate::Dead, .isBroughtOut = isBroughtOut}}}));
        CHECK(campaign.picture.mementoes.size() == (isBroughtOut ? 1u : 0u));
        if (isBroughtOut) CHECK(campaign.picture.mementoes[0].of == team[1] && campaign.picture.mementoes[0].carriedBy == team[3]);
    }
}

TEST("people who fight side by side come to trust each other, and the battle is told") {
    Campaign campaign = quietCampaign();
    const std::vector<int> team = membersOf(campaign.picture, 0);
    CHECK(tieBetween(campaign.picture, team[4], team[5]) == Tie::None);
    raid(campaign, {.id = team[1]}, 6);
    CHECK(tieBetween(campaign.picture, team[4], team[5]) == Tie::Trusts && tieBetween(campaign.picture, team[5], membersOf(campaign.picture, 1)[0]) == Tie::None);
    campaign.picture.hasFought = campaign.picture.teams[0].hasActed = false;
    CHECK(begin(campaign, RAID));
    CHECK(std::ranges::any_of(battleOrderOf(campaign)->bonds, [&](const Bond& bond) { return bond.a == team[4] && bond.b == team[5] && bond.tie == Tie::Trusts; }));
}

TEST("one rescue makes friends, nearly being shot by somebody does the opposite, and being left behind is not forgiven") {
    Campaign campaign = quietCampaign();
    const std::vector<int> team = membersOf(campaign.picture, 0);
    CHECK(fight(campaign, RAID, {.isWon = true, .people = {{.id = team[1], .fate = Fate::SeriousWound, .savedBy = team[2]}, {.id = team[5], .fate = Fate::Missing}}, .incidents = {{team[3], team[4], false}, {team[3], team[4], false}}}));
    CHECK(tieBetween(campaign.picture, team[1], team[2]) == Tie::Trusts && tieBetween(campaign.picture, team[4], team[3]) == Tie::DoesNotGetOn);
    CHECK(tieBetween(campaign.picture, team[5], team[1]) == Tie::DoesNotGetOn);
}

TEST("nobody learns from the battle in which he fell or was left behind") {
    for (const Fate fate : {Fate::Unhurt, Fate::Dead, Fate::Missing}) {
        Campaign campaign = quietCampaign();
        const int id = rookie(campaign, 19), before = personOf(campaign.picture, id).xp;
        CHECK(fight(campaign, RAID, {.isWon = true, .people = {{.id = id, .fate = fate}}}));
        CHECK((personOf(campaign.picture, id).xp > before) == (fate == Fate::Unhurt) && personOf(campaign.picture, id).fights == 1);
    }
}

TEST("somebody young can be among the best after five good battles if he is led well, and nobody else can") {
    const auto skillAfterFive = [](int age, int leadership, TraitName ofLeader) {
        Campaign campaign = quietCampaign();
        const int id = rookie(campaign, age);
        Person& leader = personIn(campaign.picture, campaign.picture.commander);
        leader.leadership = leadership;
        leader.traits = {ofLeader};
        raid(campaign, {.id = id}, 5);
        return kombat::skillFor(personOf(campaign.picture, id).xp);
    };
    CHECK(skillAfterFive(19, 80, TraitName::Ox) == kombat::ELITE && skillAfterFive(19, 0, TraitName::KnowsHisPeople) == kombat::ELITE);
    CHECK(skillAfterFive(19, 0, TraitName::Ox) == kombat::VETERAN && skillAfterFive(40, 80, TraitName::Ox) < kombat::VETERAN);
}

TEST("somebody young learns less when he is worn out") {
    Campaign campaign = quietCampaign();
    const int young = rookie(campaign, 19);
    personIn(campaign.picture, young).morale = 20;
    CHECK(fight(campaign, RAID, {.isWon = true}));
    CHECK(personOf(campaign.picture, young).xp == 3);
}

TEST("somebody young takes after the one he trusts, the good and the bad, and a bad day can leave a mark") {
    int takesAfter = 0, marked = 0, wrongModel = 0, tookWhatHeIs = 0;
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        Campaign campaign = quietCampaign(seed), bad = campaign;
        const int young = rookie(campaign, 20);
        const std::vector<int> team = membersOf(campaign.picture, 0);
        const int model = *std::ranges::find_if(team, [&](int id) { return id != young && id != campaign.picture.commander; });
        for (const int id : team) {
            if (id != young) personIn(campaign.picture, id).traits = {TraitName::Bulldozer};
        }
        personIn(campaign.picture, model).traits = {TraitName::Hunter, TraitName::ForeignVolunteer, TraitName::Hothead, TraitName::BadKnees};
        personIn(campaign.picture, model).xp = 12;
        change(campaign.picture, young, model, 60);
        raid(campaign, {.id = young}, 5);
        const Person& grown = personOf(campaign.picture, young);
        takesAfter += has(grown, TraitName::Hunter) || has(grown, TraitName::Hothead);
        wrongModel += has(grown, TraitName::Bulldozer);
        tookWhatHeIs += has(grown, TraitName::ForeignVolunteer) || has(grown, TraitName::BadKnees);
        const int unlucky = rookie(bad, 20);
        raid(bad, {.id = unlucky, .wasOverwhelmed = true}, 2);
        marked += flawsOf(personOf(bad.picture, unlucky)) > 0;
    }
    CHECK(takesAfter > 25 && wrongModel == 0 && tookWhatHeIs == 0 && marked > 10 && marked < 40);
}

TEST("people become what they are used for") {
    Campaign campaign = quietCampaign();
    const int id = anyone(campaign).id;
    personIn(campaign.picture, id).speciality = Speciality::Rifle;
    raid(campaign, {.id = id, .usedAs = Speciality::Rifle}, 2);
    raid(campaign, {.id = id, .usedAs = Speciality::Drones}, 4);
    CHECK(personOf(campaign.picture, id).speciality == Speciality::Rifle);
    raid(campaign, {.id = id, .usedAs = Speciality::Drones});
    CHECK(personOf(campaign.picture, id).speciality == Speciality::Drones);
}

TEST("traits can be earned and lost in a battle") {
    Campaign campaign = quietCampaign();
    const int id = anyone(campaign).id;
    personIn(campaign.picture, id).traits = {TraitName::Jumpy};
    raid(campaign, {.id = id, .earned = {TraitName::NightOwl}, .lost = {TraitName::Jumpy}});
    CHECK(personOf(campaign.picture, id).traits == std::vector{TraitName::NightOwl});
}

TEST("nobody knows the one whom brigade sends, but the battle does, and in time everybody does") {
    Campaign campaign = quietCampaign();
    CHECK(decide(campaign, decision::LetGo{anyone(campaign).id}));
    sendReplacement(campaign);
    const int id = campaign.picture.people.back().id;
    CHECK(personOf(campaign.picture, id).traits.empty() && !campaign.truth.secrets.empty() && isInNews(campaign, NewsKind::Joined));
    const TraitName secret = campaign.truth.secrets[0].trait;
    CHECK(decide(campaign, decision::Assign{id, 0}) && begin(campaign, RAID));
    const BattleOrder order = *battleOrderOf(campaign);
    CHECK(has(*std::ranges::find(order.people, id, &Person::id), secret) && !has(personOf(campaign.picture, id), secret));
    CHECK(settle(campaign, {.people = {{.id = id, .shown = {secret}}}}) && has(personOf(campaign.picture, id), secret));
    raid(campaign, {.id = id}, 3);
    CHECK(std::ranges::find(campaign.truth.secrets, id, &Secret::person) == campaign.truth.secrets.end());
}

TEST("brigade sends nobody while the player can still say yes to somebody he has met") {
    Campaign campaign = quietCampaign();
    decide(campaign, decision::LetGo{anyone(campaign).id});
    meetSomebody(campaign, SovynyiHai);
    for (int day = 0; day < 40; day++) {
        campaign.picture.people.back().since = campaign.picture.day; // he waits
        CHECK(endDay(campaign) && !isInNews(campaign, NewsKind::Joined));
        if (campaign.picture.people.back().whereabouts != Whereabouts::Met) meetSomebody(campaign, SovynyiHai);
    }
    CHECK(headcountOf(campaign.picture) == 11);
}

TEST("whoever comes in a dead man's place has to earn it, and a few fights together change that") {
    Campaign campaign = quietCampaign();
    const int fallen = anyone(campaign).id;
    CHECK(fight(campaign, RAID, {.people = {{.id = fallen, .fate = Fate::Dead}}}));
    const int comrade = anyone(campaign).id;
    sendReplacement(campaign);
    const int id = campaign.picture.people.back().id;
    CHECK(tieBetween(campaign.picture, id, comrade) == Tie::DoesNotGetOn);
    campaign.picture.teams[0].hasActed = false;
    CHECK(decide(campaign, decision::Assign{id, 0}));
    raid(campaign, {.id = id});
    CHECK(tieBetween(campaign.picture, id, comrade) == Tie::None);
    raid(campaign, {.id = id}, 6);
    CHECK(tieBetween(campaign.picture, id, comrade) == Tie::Trusts);
}

TEST("somebody we meet joins only if the player wants him, and does not wait for ever") {
    Campaign campaign = quietCampaign();
    meetSomebody(campaign, SovynyiHai);
    meetSomebody(campaign, SovynyiHai);
    meetSomebody(campaign, SovynyiHai);
    const int first = static_cast<int>(campaign.picture.people.size()) - 2;
    CHECK(headcountOf(campaign.picture) == 12 && decide(campaign, decision::Welcome{first}) && headcountOf(campaign.picture) == 13);
    CHECK(decide(campaign, decision::TurnAway{first + 1}) && !decide(campaign, decision::Welcome{first + 1}));
    CHECK(personOf(campaign.picture, first + 2).traits.size() <= 1);
    for (int day = 0; day < 15; day++) endDay(campaign);
    CHECK(personOf(campaign.picture, first + 2).whereabouts == Whereabouts::WentAway);
}

TEST("losses are made good in time, by people who know less, and a beaten company always gets somebody at once") {
    Campaign campaign = quietCampaign();
    for (const int id : readyPeople(campaign.picture)) {
        if (id != campaign.picture.commander) send(campaign.picture, personIn(campaign.picture, id), Whereabouts::Dead);
    }
    campaign.picture.standing = 0;
    CHECK(endDay(campaign) && readyPeople(campaign.picture).size() >= 6);
    for (const int id : readyPeople(campaign.picture)) CHECK(id == campaign.picture.commander || personOf(campaign.picture, id).xp == 0);
    for (int day = 0; day < 60 && headcountOf(campaign.picture) < 12; day++) endDay(campaign);
    CHECK(headcountOf(campaign.picture) == 12);
}

TEST("without a commander there is no operation and no next day, and whoever follows him can become better than he was") {
    Campaign campaign = quietCampaign();
    const int old = campaign.picture.commander, next = anyone(campaign).id;
    CHECK(whyNot(campaign.picture, decision::Appoint{next, School::Drones}) == Objection::HasCommander);
    CHECK(fight(campaign, RAID, {.people = {{.id = old, .fate = Fate::SeriousWound}}}));
    CHECK(!endDay(campaign) && decide(campaign, decision::Appoint{next, School::Drones}) && campaign.picture.commanders == 2);
    CHECK(personOf(campaign.picture, next).leadership < personOf(campaign.picture, old).leadership && leaderOf(campaign.picture, 0) == next);
    raid(campaign, {.id = next}, 20);
    CHECK(personOf(campaign.picture, next).leadership > personOf(campaign.picture, old).leadership && endDay(campaign));
}

TEST("promotion needs experience, and the highest grade leads a team without the commander") {
    Campaign campaign = quietCampaign();
    Person& person = anyone(campaign, 1);
    person.xp = 0;
    CHECK(whyNot(campaign.picture, decision::Promote{person.id}) == Objection::NeedsExperience);
    person.xp = 5;
    CHECK(decide(campaign, decision::Promote{person.id}) && person.grade == Grade::Sergeant && leaderOf(campaign.picture, 1) == person.id);
    CHECK(whyNot(campaign.picture, decision::Promote{person.id}) == Objection::NeedsExperience);
    person.xp = 12;
    CHECK(decide(campaign, decision::Promote{person.id}) && whyNot(campaign.picture, decision::Promote{person.id}) == Objection::HighestGrade);
}

TEST("teams march over our own ground, once a day, and somebody who knows the way tires less") {
    Campaign campaign = quietCampaign();
    CHECK(whyNot(campaign.picture, decision::March{0, HirkaKrynytsia}) == Objection::NoWay && whyNot(campaign.picture, decision::March{2, SovynyiHai}) == Objection::NoSuchThing);
    Campaign easy = campaign;
    personIn(easy.picture, easy.picture.commander).traits.push_back(TraitName::Pathfinder);
    for (Campaign* one : {&campaign, &easy}) CHECK(decide(*one, decision::March{0, VilkhovaStantsiia}) && one->picture.teams[0].at == VilkhovaStantsiia);
    CHECK(anyone(easy).tiredness < anyone(campaign).tiredness && whyNot(campaign.picture, decision::March{0, SovynyiHai}) == Objection::TeamHasActed);
}

TEST("a team has room for six, and nobody gets into a pocket or out of it") {
    Campaign campaign = quietCampaign();
    const int id = anyone(campaign).id;
    CHECK(whyNot(campaign.picture, decision::Assign{id, 1}) == Objection::TeamIsFull && decide(campaign, decision::Assign{id, 2}) && campaign.picture.teams[2].at == campaign.picture.headquarters);
    campaign.picture.teams[0].at = SovynyiHai;
    campaign.picture.holders[MedovaBalka] = campaign.picture.holders[RachyiBrid] = Holder::Them;
    CHECK(whyNot(campaign.picture, decision::Assign{id, 0}) == Objection::CutOff && whyNot(campaign.picture, decision::Assign{anyone(campaign).id, 2}) == Objection::CutOff);
    CHECK(whyNot(campaign.picture, decision::SendOnLeave{anyone(campaign).id}) == Objection::CutOff && whyNot(campaign.picture, decision::SetDuty{0, Duty::Rest}) == Objection::CutOff);
}
