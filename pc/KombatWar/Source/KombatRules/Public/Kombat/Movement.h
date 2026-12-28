// Moving. A unit spends metres; rough or steep ground costs more than one metre per metre. The counterpart of bf/core/movement.js.
#pragma once

#include <optional>
#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

/** How far a unit can get. */
struct Reach {
    Grid<float> cost;   // metres to reach each cell, NO_WAY if it cannot be reached
    Grid<int> from;     // the cell before it, or -1
    Grid<float> toll;   // cost of one metre in each cell, with those that enemies stand on closed
    double limit = 0;
};

struct Route {
    std::vector<Point> points;
    double cost = 0;
};

/** How far this unit can get for `limit` metres. Enemies that its side sees block the way. */
KOMBATRULES_API Reach flood(const Battle& battle, const Unit& unit, double limit);

/** Path to a point, or as near as the unit can get. Nothing if it would not move. */
KOMBATRULES_API std::optional<Route> route(const Battle& battle, const Unit& unit, const Reach& reach, Point to);

/** Is a place on the part of the map that is fought over? Nobody can be sent anywhere else. */
KOMBATRULES_API bool isInArea(const Battle& battle, Point at);

/** Why a vehicle cannot drive at all, whatever movement it has left. */
KOMBATRULES_API Refusal whyNoDriving(const Unit& unit);

/** Metres that a unit may end up away from where it is sent, because its driver is hurt or not a driver. */
KOMBATRULES_API double strayOf(const Unit& unit, Point to);

/** Is a place too close to another unit for this one to stop there? Drones only crowd drones. */
KOMBATRULES_API bool crowded(const Battle& battle, const Unit& unit, Point at);

} // namespace kombat
