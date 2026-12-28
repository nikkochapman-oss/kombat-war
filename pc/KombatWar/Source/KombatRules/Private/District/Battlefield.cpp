#include "Battlefield.h"

#include <iterator>
#include <limits>

namespace kombat::district {
namespace {

constexpr double WIDE = 155, AHEAD = 197, BEHIND = 188; // metres from the middle to either side, to the enemy's edge and to ours
constexpr double MARGIN = 8;                       // metres that nobody starts from the edge
constexpr double OUR_END = 78, NOT_AT_THE_EDGE = 20; // metres from our edge in which a group gathers. Closer to it is the way out
constexpr double HIS_END = 45;                     // metres from his edge in which his people appear
constexpr double APART = 11, SHOULDER_TO_SHOULDER = 4.5; // metres between two who watch, and between two of a group
constexpr double TOGETHER = 22;                    // metres round the middle of a group
constexpr double VEHICLE_ROOM = 7;                 // metres
constexpr double STANDING_EYE = 1.6, STANDING_BODY = 1.5, LOW_EYE = 1.1;
constexpr double SEES = 260;                       // metres, a little more than any soldier
constexpr double CHANCE = .4;                       // how much luck there is in the choice of a place
constexpr double SIDEWAYS = .6;                    // radians to either side of straight ahead

/** Ahead, and half to the left and right. */
constexpr double DIRECTIONS[] = {0, -SIDEWAYS, SIDEWAYS};

Point ahead(Holder side, Point at, double turn, double metres) {
    const double up = side == Holder::Us ? -1 : 1;
    return {at.x + math::sin(turn) * metres, at.z + up * math::cos(turn) * metres};
}

} // namespace

Battlefield::Battlefield(const Map& onMap, const Place& place, std::uint32_t dice)
    : area{place.middle.x - WIDE, place.middle.z - AHEAD, place.middle.x + WIDE, place.middle.z + BEHIND}, map(onMap), rng(dice) {
    const auto canStand = [&](Point at) {
        const bool isInside = at.x > area.left + MARGIN && at.x < area.right - MARGIN && at.z > area.top + MARGIN && at.z < area.bottom - MARGIN;
        return isInside && tollsFor(map, kindOf(KindId::UaRifle))[cellAt(at)] != 0;
    };
    middle = place.middle;
    for (double away = 0; !canStand(middle); away += CELL / 2) middle = {place.middle.x + math::sin(away) * away, place.middle.z + math::cos(away) * away};
    Grid<std::uint8_t> isReached(0);
    open = {cellCentre(cellAt(middle))};
    isReached[cellAt(middle)] = 1;
    for (std::size_t i = 0; i < open.size(); i++) {
        const Point from = open[i];
        for (const Point next : {Point{from.x - CELL, from.z}, Point{from.x + CELL, from.z}, Point{from.x, from.z - CELL}, Point{from.x, from.z + CELL}}) {
            if (!canStand(next) || isReached[cellAt(next)]) continue;
            isReached[cellAt(next)] = 1;
            open.push_back(next);
        }
    }
}

bool Battlefield::isTaken(Point at, double apart) const {
    return std::ranges::any_of(taken, [&](Point other) { return gap(at, other) < apart; });
}

double Battlefield::shelterAt(Holder side, Point at) const {
    double shelter = 0;
    for (const double turn : DIRECTIONS) shelter += coverFrom(Field(map, {}), at, ahead(side, at, turn, 90)) / static_cast<double>(std::size(DIRECTIONS));
    return shelter;
}

double Battlefield::viewFrom(Holder side, Point at) const {
    double seen = 0, all = 0;
    for (const double turn : DIRECTIONS) {
        for (const double metres : {50.0, 100.0, 150.0}) {
            all++;
            seen += clear(Field(map, {}), at, LOW_EYE, ahead(side, at, turn, metres), STANDING_BODY);
        }
    }
    return seen / all;
}

bool Battlefield::isHidden(Point at, std::span<const Point> watchers) const {
    return std::ranges::none_of(watchers, [&](Point from) { return gap(from, at) < SEES && clear(Field(map, {}), from, STANDING_EYE, at, STANDING_BODY); });
}

std::vector<Point> Battlefield::choose(Point centre, double within, std::size_t count, const std::function<double(Point)>& worthOf) {
    struct Choice {
        Point at;
        double worth = 0;
    };
    std::vector<Point> places;
    for (double reach = within; places.size() < count && reach < WIDE + AHEAD; reach *= 1.4) { // further away if there is no room
        std::vector<Choice> choices;
        for (const Point at : open) {
            if (gap(at, centre) < reach && !isTaken(at, APART) && isHidden(at, secret)) choices.push_back({at, worthOf(at) + CHANCE * random(rng)});
        }
        std::ranges::stable_sort(choices, std::ranges::greater{}, &Choice::worth);
        for (const Choice& choice : choices) {
            if (places.size() == count) break;
            if (isTaken(choice.at, APART)) continue;
            places.push_back(choice.at);
            taken.push_back(choice.at);
        }
    }
    while (places.size() < count) places.push_back(nearest(centre)); // more people than places
    return places;
}

std::vector<Point> Battlefield::watch(Holder side, Point centre, double within, std::size_t count) {
    return choose(centre, within, count, [&](Point at) { return 2 * shelterAt(side, at) + viewFrom(side, at) - .5 * gap(at, centre) / within; });
}

std::vector<Point> Battlefield::idle(Point centre, double within, std::size_t count) {
    return choose(centre, within, count, [&](Point at) { return -viewFrom(Holder::Them, at); });
}

std::vector<Point> Battlefield::cluster(std::span<const Point> list, Point at, std::size_t count) {
    std::vector<Point> near(list.begin(), list.end());
    std::ranges::stable_sort(near, {}, [&](Point other) { return gap(other, at); });
    std::vector<Point> places;
    for (const Point place : near) {
        if (places.size() == count) break;
        if (isTaken(place, SHOULDER_TO_SHOULDER)) continue;
        places.push_back(place);
        taken.push_back(place);
    }
    return places;
}

std::vector<Point> Battlefield::gather(std::size_t count) {
    const std::array watchers = {middle, Point{middle.x - 40, middle.z - 20}, Point{middle.x + 40, middle.z - 20}};
    std::vector<Point> room, hidden;
    for (const Point at : open) {
        const bool isAtOurEnd = at.z > area.bottom - OUR_END && at.z < area.bottom - NOT_AT_THE_EDGE && std::min(at.x - area.left, area.right - at.x) > NOT_AT_THE_EDGE;
        if (!isAtOurEnd || isTaken(at, SHOULDER_TO_SHOULDER)) continue;
        room.push_back(at);
        if (isHidden(at, watchers)) hidden.push_back(at);
    }
    const std::vector<Point>& list = hidden.size() >= count ? hidden : room;
    std::vector<Point> group;
    double best = -std::numeric_limits<double>::infinity();
    for (const Point anchor : list) {
        std::vector<Point> around;
        std::ranges::copy_if(list, std::back_inserter(around), [&](Point at) { return gap(at, anchor) < TOGETHER; });
        const double worth = static_cast<double>(std::min(around.size(), count)) * 10 - gap(anchor, middle) / 100 + CHANCE * random(rng); // together first, and then near
        if (worth <= best) continue;
        best = worth;
        std::ranges::stable_sort(around, {}, [&](Point at) { return gap(at, anchor); });
        around.resize(std::min(around.size(), count));
        group = std::move(around);
    }
    taken.insert(taken.end(), group.begin(), group.end());
    for (const Point place : cluster(list, group.front(), count - group.size())) group.push_back(place);
    secret.insert(secret.end(), group.begin(), group.end());
    return group;
}

std::vector<Point> Battlefield::arrive(double lane, std::size_t count, std::span<const Point> watchers) {
    const Point edge = {area.left + MARGIN + lane * (area.right - area.left - 2 * MARGIN), area.top + MARGIN};
    std::vector<Point> hidden;
    std::ranges::copy_if(open, std::back_inserter(hidden), [&](Point at) { return at.z < area.top + HIS_END && !isTaken(at, SHOULDER_TO_SHOULDER) && isHidden(at, watchers); });
    return cluster(hidden.size() >= count * 2 ? hidden : open, edge, count);
}

Point Battlefield::nearest(Point at, bool isForVehicle) {
    const auto hasRoom = [&](Point place) {
        if (isTaken(place, isForVehicle ? VEHICLE_ROOM : SHOULDER_TO_SHOULDER)) return false;
        if (!isForVehicle) return true;
        const Grid<float>& tolls = tollsFor(map, kindOf(KindId::Btr));
        return std::ranges::all_of(std::array{Point{0, 0}, Point{-CELL, 0}, Point{CELL, 0}, Point{0, -CELL}, Point{0, CELL}}, [&](Point aside) {
            const Point near = {place.x + aside.x, place.z + aside.z};
            return tolls[cellAt(near)] != 0 && map.kindAt(near) != Ground::Woods;
        });
    };
    Point best = at;
    double shortest = std::numeric_limits<double>::infinity();
    for (const Point place : open) {
        if (gap(place, at) >= shortest || !hasRoom(place)) continue;
        shortest = gap(place, at);
        best = place;
    }
    taken.push_back(best);
    return best;
}

} // namespace kombat::district
