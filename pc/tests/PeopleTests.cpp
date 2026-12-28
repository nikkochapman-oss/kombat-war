#include <set>

#include "District/Recruits.h"
#include "Testing.h"

using namespace kombat::district;
using enum TraitName;

namespace {

CommanderFault faultOf(std::vector<TraitName> traits, std::vector<TraitName> flaws = {}) { return whyNoCommander({School::Assault, std::move(traits), std::move(flaws)}); }

} // namespace

TEST("a commander's first trait is free, the second costs one point of flaws and the third two more") {
    using enum CommanderFault;
    CHECK(faultOf({Planner}) == None && faultOf({}) == NoTrait);
    CHECK(faultOf({Planner, Ox}) == FlawsDoNotPay && faultOf({Planner, Ox}, {Talker}) == None);
    CHECK(faultOf({Planner, Ox, Runner}, {Talker, BadKnees}) == FlawsDoNotPay);
    CHECK(faultOf({Planner, Ox, Runner}, {Talker, BadKnees, Homesick}) == None && faultOf({Planner, Ox, Runner}, {Talker, Hothead}) == None);
}

TEST("a commander cannot pay twice with one flaw, or mix up traits and flaws") {
    using enum CommanderFault;
    CHECK(faultOf({Planner, Ox}, {Talker, Talker}) == ChosenTwice && faultOf({Ox, Ox}, {Talker}) == ChosenTwice);
    CHECK(faultOf({Jumpy}) == FlawAmongTraits && faultOf({Planner, Ox}, {Runner}) == NoFlaw && faultOf({ForeignVolunteer}) == NotFromHere);
    CHECK(faultOf({Planner, Ox, Runner, Ghost}, {Hothead, GlassJaw, WeakVoice}) == TooManyTraits);
}

TEST("the first morning is played by four people, led by a sergeant who has no traits yet") {
    const std::span<const Person> people = firstMorningPeople();
    CHECK(people.size() == 4);
    CHECK(people[0].id == SERGEANT && people[0].grade == Grade::Sergeant && people[0].traits.empty());
    CHECK(people[1].id == BRIEFER && has(people[1], Talker));
}

TEST("people who join are never the same twice, those written by hand come first, and everybody is at least 18") {
    std::uint32_t rng = 7;
    std::vector<Person> people(firstMorningPeople().begin(), firstMorningPeople().end());
    while (people.size() < 200) people.push_back(newcomer(rng, people));
    std::set<std::string> names;
    for (const Person& person : people) CHECK(names.insert(person.name).second && (person.age >= 18 || person.id == SERGEANT));
    CHECK(std::ranges::find(people, "ryan", &Person::key) < people.begin() + 20 && people[20].key.empty());
}

TEST("nobody new has the first name of somebody who is with us") {
    std::uint32_t rng = 3;
    for (int company = 0; company < 40; company++) {
        std::vector<Person> people;
        std::set<std::string> firstNames;
        while (people.size() < 18) people.push_back(stranger(rng, people));
        for (const Person& person : people) CHECK(firstNames.insert(person.name.substr(0, person.name.find(' '))).second);
    }
}

TEST("the dice give the same people with every compiler") {
    std::uint32_t rng = 11;
    CHECK(stranger(rng, {}).name == "Oleh Ostapchuk");
}
