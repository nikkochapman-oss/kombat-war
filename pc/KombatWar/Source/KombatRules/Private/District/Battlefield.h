// The piece of ground that a place is fought over, and where people stand on it. All points are as they lie on the map: ours
// is the lower end and the enemy's the upper one.
#pragma once

#include <functional>
#include <span>

#include "Dice.h"
#include "Kombat/District/Places.h"

namespace kombat::district {

class Battlefield {
public:
    /** `dice`: where somebody stands changes from one battle to the next, the ground does not. */
    Battlefield(const Map& map, const Place& place, std::uint32_t dice);

    Area area;
    Point middle;

    /** Places from which somebody watches the other side's end, close to `centre`: cover first, then a view. `side`: who stands there. Never two in the same place, whoever asks. */
    std::vector<Point> watch(Holder side, Point centre, double within, std::size_t count);
    /** Where guards of the enemy's stand on a quiet day: out of the wind, where they do not see much. */
    std::vector<Point> idle(Point centre, double within, std::size_t count);
    /** Places at our end, all close together, that nobody can see from any of these. */
    std::vector<Point> gather(std::size_t count, std::span<const Point> watchers);
    /** Places at the enemy's edge. `lane`: 0 is the left end of it and 1 the right one. */
    std::vector<Point> arrive(double lane, std::size_t count);
    /** The free place nearest to a point, with room for a vehicle or for one person. */
    Point nearest(Point at, bool isForVehicle = false);

private:
    /** The best places near `centre`, by what each is worth. */
    std::vector<Point> choose(Point centre, double within, std::size_t count, const std::function<double(Point)>& worthOf);
    bool isTaken(Point at, double apart) const;
    /** The free places nearest to a point. */
    std::vector<Point> cluster(Point at, std::size_t count);
    double shelterAt(Holder side, Point at) const;
    double viewFrom(Holder side, Point at) const;
    bool isHidden(Point at, std::span<const Point> watchers) const;

    const Map& map;
    std::uint32_t rng;
    std::vector<Point> open;           // the middles of all cells that can be reached on foot from the middle of the place
    std::vector<Point> taken;
};

} // namespace kombat::district
