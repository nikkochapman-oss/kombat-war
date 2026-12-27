#include "DistrictScene.h"
#include "Kombat/District/Telling.h"
#include "Testing.h"

using namespace scene;

TEST("what the player reads about somebody changes where the rules change, and never shows a number") {
    Person person;
    person.morale = 19;
    CHECK(moodOf(person) == Mood::Broken && refuses(person, OperationKind::Raid));
    person.morale = 20;
    CHECK(moodOf(person) == Mood::Low && !refuses(person, OperationKind::Raid));
    person.morale = 100;
    CHECK(moodOf(person) == Mood::Good && restOf(person) == Rest::Fresh && experienceOf(person) == Experience::New && leadingOf(person) == Leading::Untried);
    person.tiredness = 100;
    person.xp = 22;
    person.leadership = 65;
    CHECK(restOf(person) == Rest::WornOut && experienceOf(person) == Experience::Elite && leadingOf(person) == Leading::Good);
}

TEST("a vehicle that is called broken cannot come along") {
    Campaign campaign = quietCampaign();
    campaign.picture.operations = {{.kind = OperationKind::Raid, .target = PlaceId::HirkaKrynytsia}};
    for (const int condition : {39, 40}) {
        campaign.picture.vehicles = {{1, KindId::Mtlb, condition}};
        const bool isBroken = stateOf(campaign.picture.vehicles[0]) == VehicleState::Broken;
        CHECK(isBroken == (whyNot(campaign.picture, decision::Launch{.vehicle = 1}) == Objection::VehicleBroken) && isBroken == (condition == 39));
    }
}

TEST("words for brigade's opinion, for who holds a place, and for how old a report is") {
    CHECK(opinionOf(0) == Opinion::WrittenOff && opinionOf(20) == Opinion::Doubted && opinionOf(45) == Opinion::Respected && opinionOf(70) == Opinion::Trusted);
    CHECK(companyAt({}) == Company::Alone && companyAt({.allies = 5}) == Company::FewRifles && companyAt({.allies = 12}) == Company::Platoon);
    CHECK(ageOf({.day = 9}, 10) == Age::Fresh && ageOf({.day = 8}, 10) == Age::Ageing && ageOf({.day = 5}, 10) == Age::Old);
}

TEST("people get older while the war goes on, and nobody knows how old the player's own man is") {
    Person person;
    CHECK(yearsOf(person, dayOf({2026, 2, 1})) == 0);
    person.age = 21;
    person.joinedOn = dayOf({2022, 5, 1});
    CHECK(yearsOf(person, person.joinedOn) == 21 && yearsOf(person, dayOf({2026, 2, 1})) == 25);
}
