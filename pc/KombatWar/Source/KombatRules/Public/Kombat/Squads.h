// Soldiers: where each one stands, what hides him, and riding in vehicles. The counterpart of bf/core/squads.js.
//
// A squad has a middle, where the unit is, and its men at offsets from it. Every man has his own cover and can be seen
// and shot at only where he stands.
#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

struct ShapeText {
    std::string_view name, tip;
};
KOMBATRULES_API extern const EnumArray<Shape, ShapeText> SHAPES;

/** Soldiers still standing, or 1 for a vehicle or drone that is not destroyed. */
KOMBATRULES_API int alive(const Unit& unit);
/** What is left of a unit, 0 to 1. */
KOMBATRULES_API double health(const Unit& unit);

/** Where a man stands on the map. */
KOMBATRULES_API Point spotOf(const Unit& unit, const Soldier& man);

/** Where the men would stand after a move to a point, for the player to see beforehand. They guard what they should if `face` is left out. */
KOMBATRULES_API std::vector<Point> previewSquad(const Battle& battle, const Unit& unit, Point at, std::optional<Shape> shape = {}, std::optional<double> face = {});

/** Share of fire that a man at this place avoids, 0 to 1. An airburst comes from above and reaches into trenches. */
KOMBATRULES_API double manCover(const Map& map, Point at, bool airburst = false);

/** Has `unit` a clear line of fire to a unit or a point? */
KOMBATRULES_API bool hasLine(const Field& field, const Unit& unit, const Target& target);
/** Numbers of the standing men of a squad that `unit` has a clear line to. */
KOMBATRULES_API std::vector<std::size_t> exposedMen(const Field& field, const Unit& unit, const Unit& target);
/** Numbers of the men of a squad who have a clear line to the target. */
KOMBATRULES_API std::vector<std::size_t> shootersAt(const Field& field, const Unit& unit, const Target& target);

/** May this squad board this vehicle? It may still have to walk there first. */
KOMBATRULES_API Refusal whyNoBoarding(const Battle& battle, const Unit& unit, const Unit& carrier);
/** May the squad inside get out at this point? */
KOMBATRULES_API Refusal whyNoUnloading(const Battle& battle, const Unit& carrier, Point at);

} // namespace kombat
