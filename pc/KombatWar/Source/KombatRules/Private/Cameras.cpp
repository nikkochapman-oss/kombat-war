#include "Kombat/Drones.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double WORST_PICTURE = 120, BEST_PICTURE = 480; // metres from which a camera shows somebody who walks in the open
constexpr double KEEN = 1.5;          // when a second pair of eyes watches the picture
constexpr double STILL = .55;         // whoever has not moved since his last turn is one spot among others
constexpr EnumArray<Posture, double> LOW = {{{1, .9, .75}}};
constexpr double UNDER_TREES = .3, IN_TRENCH = .6;
constexpr double IN_DUGOUT = 25;      // metres, through the entrance: it is dark in there

} // namespace

double shownWithin(const Field& field, const Unit& drone, const Unit& soldier, Point at) {
    const std::optional<Work> work = workAt(field, at);
    const double keenness = field.units && isGuided(*field.units, drone) ? KEEN : 1;
    const double open = std::lerp(WORST_PICTURE, BEST_PICTURE, kindOf(drone).camera) * keenness;
    if (soldier.loud) return open; // the flash and the dust
    if (work && work->kind == WorkKind::Dugout) return IN_DUGOUT * keenness;
    const double place = field.map.kindAt(at) == Ground::Woods ? UNDER_TREES : work && work->kind == WorkKind::Trench ? IN_TRENCH : 1;
    return open * place * LOW[soldier.posture] * (soldier.moved ? 1 : STILL);
}

} // namespace kombat
