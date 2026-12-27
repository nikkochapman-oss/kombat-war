#include <set>

#include "Kombat/District/Climate.h"
#include "Testing.h"

using namespace kombat::district;
using namespace std::chrono;

namespace {

/** Every kind of weather that comes up on this date in the end. */
std::set<Weather> weatherOn(month_day date) {
    std::uint32_t rng = 3;
    std::set<Weather> seen;
    Weather weather{};
    for (int i = 0; i < 300; i++) seen.insert(weather = nextWeather(rng, weather, dayOf(2023y / date.month() / date.day())));
    return seen;
}

} // namespace

TEST("days are dates") {
    CHECK(dateOf(0) == 2022y / February / 24d && dateOf(1) == 2022y / February / 25d);
    CHECK(dateOf(dayOf(2024y / February / 29d)) == 2024y / February / 29d);
}

TEST("the weather keeps to the season") {
    CHECK(weatherOn(January / 10d).contains(Weather::Snow) && !weatherOn(January / 10d).contains(Weather::Heat));
    CHECK(weatherOn(July / 10d).contains(Weather::Heat) && !weatherOn(July / 10d).contains(Weather::Snow));
}

TEST("the forecast is mostly right, but not always") {
    std::uint32_t rng = 5;
    int right = 0;
    for (int i = 0; i < 1000; i++) right += forecastFor(rng, Weather::Fog, 0) == Weather::Fog;
    CHECK(right > 700 && right < 900);
}

TEST("rain leaves mud that fog keeps, and sun or frost takes away") {
    CHECK(isMuddyAfter(Weather::RainAndWind, false) && isMuddyAfter(Weather::Fog, true) && !isMuddyAfter(Weather::Fog, false));
    CHECK(!isMuddyAfter(Weather::Clear, true) && !isMuddyAfter(Weather::Snow, true));
}
