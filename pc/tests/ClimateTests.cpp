#include <set>

#include "Kombat/District/Climate.h"
#include "Testing.h"

using namespace kombat::district;

namespace {

/** Every kind of weather that comes up on this date in the end. */
std::set<Weather> weatherOn(int month, int day) {
    std::uint32_t rng = 3;
    std::set<Weather> seen;
    Weather weather{};
    for (int i = 0; i < 300; i++) seen.insert(weather = nextWeather(rng, weather, dayOf({2023, month, day})));
    return seen;
}

} // namespace

TEST("days are dates") {
    CHECK((dateOf(0) == Date{2022, 2, 24} && dateOf(1) == Date{2022, 2, 25}));
    CHECK((dateOf(dayOf({2024, 2, 29})) == Date{2024, 2, 29}));
    CHECK((dayOf({2023, 2, 24}) == 365 && dayOf({2024, 12, 31}) == 1041 && dayOf({2026, 8, 1}) == 1619));
    for (int day = 0; day < 2000; day++) CHECK(dayOf(dateOf(day)) == day);
}

TEST("the weather keeps to the season") {
    CHECK(weatherOn(1, 10).contains(Weather::Snow) && !weatherOn(1, 10).contains(Weather::Heat));
    CHECK(weatherOn(7, 10).contains(Weather::Heat) && !weatherOn(7, 10).contains(Weather::Snow));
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
