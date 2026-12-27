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
    /** Places at our end, all close together and out of sight of the middle. From then on nobody of the enemy's stands where he could see them. */
    std::vector<Point> gather(std::size_t count);
    /** Nobody of the enemy's stands where he could see this place either. */
    void hide(Point at) { secret.push_back(at); }
    /** Places at the enemy's end, out of sight of these if that is possible. `lane`: 0 is the left side of it and 1 the right one. */
    std::vector<Point> arrive(double lane, std::size_t count, std::span<const Point> watchers = {});
    /** The free place nearest to a point, with room for a vehicle or for one person. */
    Point nearest(Point at, bool isForVehicle = false);

private:
    /** The best places near `centre`, by what each is worth. */
    std::vector<Point> choose(Point centre, double within, std::size_t count, const std::function<double(Point)>& worthOf);
    bool isTaken(Point at, double apart) const;
    /** The free places of a list that are nearest to a point. */
    std::vector<Point> cluster(std::span<const Point> list, Point at, std::size_t count);
    double shelterAt(Holder side, Point at) const;
    double viewFrom(Holder side, Point at) const;
    bool isHidden(Point at, std::span<const Point> watchers) const;

    const Map& map;
    std::uint32_t rng;
    std::vector<Point> open;           // the middles of all cells that can be reached on foot from the middle of the place
    std::vector<Point> taken;
    std::vector<Point> secret;         // where our people gather, which the enemy must not see
};

} // namespace kombat::district
