#include "Kombat/Drones.h"
#include "Kombat/Weather.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double WORST_PICTURE = 120, BEST_PICTURE = 480; // metres from which a camera shows somebody who walks in the open
constexpr double KEEN = 1.5;          // how much further off a drone finds somebody when a second pair of eyes watches the picture
constexpr double STILL = .55;         // whoever has not moved since his last turn is one spot among others
constexpr EnumArray<Posture, double> LOW = {{{1, .9, .75}}};
constexpr double UNDER_TREES = .3, IN_TRENCH = .6, UNDER_EAVES = .6; // share of that from which they still find him

/** Right beside a house, where the roof and its shadow hide him. */
bool isUnderEaves(const Map& map, Point at) {
    constexpr double STEP = 3;
    return std::ranges::any_of(std::array<Point, 4>{{{STEP, 0}, {-STEP, 0}, {0, STEP}, {0, -STEP}}}, [&](Point step) { return map.kindAt({at.x + step.x, at.z + step.z}) == Ground::House; });
}

} // namespace

double pictureKeenness(const Field& field, const Unit& drone) { return field.units && isGuided(*field.units, drone) ? KEEN : 1; }

double shownWithin(const Field& field, const Unit& drone, const Unit& soldier, Point at) {
    const std::optional<Work> work = workAt(field, at);
    const double keenness = pictureKeenness(field, drone);
    const WeatherKind& weather = detailsOf(field.conditions.weather);
    const double open = std::lerp(WORST_PICTURE, BEST_PICTURE, kindOf(drone).camera) * keenness * weather.picture;
    if (soldier.loud) return open; // the flash and the dust
    if (work && work->kind == WorkKind::Dugout) return MAN_IN_DUGOUT.inAir * keenness;
    const double place = field.map.kindAt(at) == Ground::Woods ? UNDER_TREES : work && work->kind == WorkKind::Trench && !soldier.hasLeftTracks ? IN_TRENCH : isUnderEaves(field.map, at) ? UNDER_EAVES : 1; // his tracks end there
    return open * place * (weather.showsTracks ? 1 : LOW[soldier.posture]) * (soldier.moved || soldier.hasLeftTracks ? 1 : STILL);
}

} // namespace kombat
