// The calendar and the weather, which is the same for both sides. The forecast can be wrong.
#pragma once

#include <cstdint>

#include "Kombat/Api.h"
#include "Kombat/District/Ids.h"

namespace kombat::district {

struct Date {
    int year = 0, month = 0, day = 0; // the first month and the first day are 1
    constexpr bool operator==(const Date&) const = default;
};

/** Days are counted from the first morning of the war, 24 February 2022, which is day 0. */
KOMBATRULES_API Date dateOf(int day);
KOMBATRULES_API int dayOf(Date date);

/** Can the small drones that look around fly in this without much risk? */
constexpr bool isFlyingWeather(Weather weather) { return weather == Weather::Clear || weather == Weather::Heat; }

/** The weather of a day, after that of the day before. No heat in January and no snow in July. */
Weather nextWeather(std::uint32_t& rng, Weather before, int day);
/** What people expect of a day that will have this weather. */
Weather forecastFor(std::uint32_t& rng, Weather real, int day);
/** Is there mud on the ground after a day with this weather? */
bool isMuddyAfter(Weather weather, bool wasMuddy);

} // namespace kombat::district
