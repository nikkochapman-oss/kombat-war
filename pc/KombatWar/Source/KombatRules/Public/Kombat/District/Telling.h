// What a view may say about numbers that the player never sees: how somebody is, how good he is, what brigade thinks of us.
// He reads it in words, so a view asks here and never shows the number itself.
#pragma once

#include "Kombat/District/Campaign.h"

namespace kombat::district {

enum class Mood : std::uint8_t { Broken, Low, Fair, Good };
enum class Rest : std::uint8_t { Fresh, Tired, WornOut };
enum class Experience : std::uint8_t { New, Seasoned, Veteran, Elite };
/** How somebody would do as a leader. */
enum class Leading : std::uint8_t { Untried, Learning, Good };
enum class VehicleState : std::uint8_t { Broken, Worn, Sound };
/** Brigade's soldiers at a place. */
enum class Company : std::uint8_t { Alone, FewRifles, Platoon };
/** How far a report can still be trusted. */
enum class Age : std::uint8_t { Fresh, Ageing, Old };

/** How old somebody is by now, or 0 if nobody knows. */
KOMBATRULES_API int yearsOf(const Person& person, int today);
KOMBATRULES_API Mood moodOf(const Person& person);
KOMBATRULES_API Rest restOf(const Person& person);
KOMBATRULES_API Experience experienceOf(const Person& person);
KOMBATRULES_API Leading leadingOf(const Person& person);
KOMBATRULES_API VehicleState stateOf(const Vehicle& vehicle);
KOMBATRULES_API Company companyAt(const Garrison& garrison);
KOMBATRULES_API Age ageOf(const Report& report, int today);
KOMBATRULES_API Opinion opinionOf(int standing);

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 4> KEYS<district::Mood> = {"broken", "low", "fair", "good"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Rest> = {"fresh", "tired", "wornOut"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::Experience> = {"new", "seasoned", "veteran", "elite"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Leading> = {"untried", "learning", "good"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::VehicleState> = {"broken", "worn", "sound"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Company> = {"alone", "fewRifles", "platoon"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Age> = {"fresh", "ageing", "old"};

} // namespace kombat
