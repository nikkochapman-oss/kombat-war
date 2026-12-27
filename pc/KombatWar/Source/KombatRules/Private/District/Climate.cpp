#include "Kombat/District/Climate.h"

#include "Dice.h"

namespace kombat::district {
namespace {

using namespace std::chrono;

constexpr sys_days FIRST_MORNING = 2022y / February / 24d;
constexpr int STAYS = 45;              // percent chance that the weather does not change overnight
constexpr int FORECAST_IS_RIGHT = 75;  // percent

/** How often each kind of weather comes in each quarter of the year, beginning with December. In the order of Weather. */
constexpr std::array<std::array<int, 5>, 4> SEASONS = {{{35, 25, 10, 30, 0}, {50, 15, 35, 0, 0}, {50, 5, 15, 0, 30}, {40, 25, 35, 0, 0}}};

const std::array<int, 5>& seasonOf(int day) { return SEASONS[static_cast<unsigned>(dateOf(day).month()) % 12 / 3]; }

Weather usualWeather(std::uint32_t& rng, int day) { return static_cast<Weather>(pickByWeight(rng, seasonOf(day))); }

} // namespace

year_month_day dateOf(int day) { return FIRST_MORNING + days(day); }

int dayOf(year_month_day date) { return static_cast<int>((sys_days(date) - FIRST_MORNING).count()); }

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
