#include "Kombat/Weather.h"

#include <iterator>

#include "Kombat/District/Climate.h"
#include "Rules.h"

namespace kombat {
namespace {

using district::Weather;

constexpr EnumArray<Weather, WeatherKind> DETAILS = {{{
    {},
    {.view = 120, .picture = .25, .arrives = .5, .lost = .08},
    {.view = 300, .thermals = .85, .picture = .6, .hearing = .6, .drift = 1.4, .arrives = .55, .lost = .15},
    {.view = 250, .picture = .8, .hearing = .8, .drift = 1.15, .arrives = .8, .lost = .08, .showsTracks = true},
    {.thermals = .75, .picture = .9, .drift = 1.15},
}}};

constexpr Going MUD = {.onFoot = 1.25, .wheels = 4, .tracks = 1.8}, SNOW = {.onFoot = 1.25, .wheels = 1.8, .tracks = 1.2};
constexpr double STURDY = .3; // share of that risk for a big drone with wings

double factorFor(const Going& going, Drive drive) {
    switch (drive) {
        case Drive::Foot: return going.onFoot;
        case Drive::Wheel: return going.wheels;
        case Drive::Track: return going.tracks;
        case Drive::Air: return 1;
    }
    return 1;
}

bool isPaved(Ground ground) { return ground == Ground::Road || ground == Ground::Bridge; }

} // namespace

const WeatherKind& detailsOf(Weather weather) { return DETAILS[weather]; }

Going goingIn(const Conditions& conditions) {
    if (district::isMuddyAfter(conditions.weather, conditions.isMuddy)) return MUD;
    return conditions.weather == Weather::Snow ? SNOW : Going{};
}

double viewOf(const Field& field, const Unit& observer) {
    const WeatherKind& weather = detailsOf(field.conditions.weather);
    const UnitKind& kind = kindOf(observer);
    const double sight = sightOf(observer) * (kind.air ? weather.picture : kind.inf ? 1 : weather.thermals);
    return weather.view > 0 ? std::min(sight, weather.view) : sight;
}

Grid<float> tollsIn(const Battle& battle, const UnitKind& kind) {
    Grid<float> tolls = tollsFor(*battle.map, kind);
    const double factor = factorFor(goingIn(battle.conditions), kind.drive);
    if (factor == 1) return tolls;
    for (int cell = 0; cell < tolls.CELLS; cell++) {
        if (!isPaved(battle.map->kinds[cell])) tolls[cell] = static_cast<float>(static_cast<double>(tolls[cell]) * factor);
    }
    return tolls;
}

void loseDrones(Battle& battle, Outcome& outcome) {
    const double risk = detailsOf(battle.conditions.weather).lost;
    if (risk == 0) return;
    std::vector<Unit*> flying;
    for (Unit& unit : battle.units) {
        if (kindOf(unit).air) flying.push_back(&unit);
    }
    Action action;
    for (Unit* drone : flying) {
        const double chance = risk * (kindOf(*drone).high ? STURDY : 1) / rankAt(drone->skill).aim; // a good pilot brings more of them through
        if (random(battle.rng) < chance) destroy(battle, *drone, action, true);
    }
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

} // namespace kombat
