#include "Kombat/District/Climate.h"

#include "Dice.h"

namespace kombat::district {
namespace {

constexpr Date FIRST_MORNING{2022, 2, 24};
constexpr std::array<int, 12> DAYS_BEFORE_MONTH{0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};

/** Days since the first day of the year 1. Not for years that a century ends without a leap day, like 2100. */
constexpr int daysUntil(Date date) {
    const bool isAfterLeapDay = date.year % 4 == 0 && date.month > 2;
    return (date.year - 1) * 365 + (date.year - 1) / 4 + DAYS_BEFORE_MONTH[static_cast<std::size_t>(date.month - 1)] + isAfterLeapDay + date.day - 1;
}

constexpr int STAYS = 45;              // percent chance that the weather does not change overnight
constexpr int FORECAST_IS_RIGHT = 75;  // percent

/** How often each kind of weather comes in each quarter of the year, beginning with December. In the order of Weather. */
constexpr std::array<std::array<int, 5>, 4> SEASONS = {{{35, 25, 10, 30, 0}, {50, 15, 35, 0, 0}, {50, 5, 15, 0, 30}, {40, 25, 35, 0, 0}}};

const std::array<int, 5>& seasonOf(int day) { return SEASONS[static_cast<std::size_t>(dateOf(day).month % 12 / 3)]; }

Weather usualWeather(std::uint32_t& rng, int day) { return static_cast<Weather>(pickByWeight(rng, seasonOf(day))); }

} // namespace

Date dateOf(int day) {
    Date date{FIRST_MORNING.year + day / 366, 12, 1}; // too early or right: no year is longer
    while (dayOf({date.year + 1, 1, 1}) <= day) date.year++;
    while (dayOf(date) > day) date.month--;
    date.day += day - dayOf(date);
    return date;
}

int dayOf(Date date) { return daysUntil(date) - daysUntil(FIRST_MORNING); }

Weather nextWeather(std::uint32_t& rng, Weather before, int day) {
    const bool isInSeason = seasonOf(day)[static_cast<std::size_t>(before)] > 0;
    return isInSeason && happens(rng, STAYS) ? before : usualWeather(rng, day);
}

Weather forecastFor(std::uint32_t& rng, Weather real, int day) { return happens(rng, FORECAST_IS_RIGHT) ? real : usualWeather(rng, day); }

bool isMuddyAfter(Weather weather, bool wasMuddy) {
    if (weather == Weather::RainAndWind) return true;
    return wasMuddy && weather == Weather::Fog; // sun dries the ground, and frost hardens it
}

} // namespace kombat::district
