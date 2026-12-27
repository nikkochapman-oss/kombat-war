#include "Kombat/District/Telling.h"

#include "Internals.h"

namespace kombat::district {
namespace {

/** The place of a number on a scale: how many of the limits it has reached. */
template <class Word> Word wordFor(int number, std::initializer_list<int> limits) {
    return static_cast<Word>(std::ranges::count_if(limits, [&](int limit) { return number >= limit; }));
}

} // namespace

int yearsOf(const Person& person, int today) { return person.age ? person.age + dateOf(today).year - dateOf(person.joinedOn).year : 0; }
Mood moodOf(const Person& person) { return wordFor<Mood>(person.morale, {REFUSES_BELOW, 40, 65}); }
Rest restOf(const Person& person) { return wordFor<Rest>(person.tiredness, {35, 70}); }
Experience experienceOf(const Person& person) { return static_cast<Experience>(skillFor(person.xp)); }
Leading leadingOf(const Person& person) { return wordFor<Leading>(person.leadership, {25, LEADS_WELL}); }
VehicleState stateOf(const Vehicle& vehicle) { return wordFor<VehicleState>(vehicle.condition, {WORKS_FROM, 75}); }
Company companyAt(const Garrison& garrison) { return wordFor<Company>(garrison.allies, {1, 7}); }
Age ageOf(const Report& report, int today) { return wordFor<Age>(today - report.day, {2, 5}); }
Opinion opinionOf(int standing) { return static_cast<Opinion>(3 - static_cast<int>(wordFor<Opinion>(standing, {20, 45, 70}))); } // the best word stands first

} // namespace kombat::district
