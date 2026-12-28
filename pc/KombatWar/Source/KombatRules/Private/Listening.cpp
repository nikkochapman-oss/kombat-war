#include "Kombat/Listening.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double ATTACK_DRONE = 200, QUIET_DRONE = 90; // metres from which an ordinary soldier hears them. Squeezed like all ranges, and ours
constexpr double CLOSE = .5;           // share of that within which it sounds close
constexpr double BEARING = .26;        // half the angle, in radians, in which somebody would look for the place of a launch
constexpr double MISHEARD = .7;        // share of it by which the middle may be wrong
constexpr double EYES_ON_THREAD = 20, CAMERA_ON_THREAD = 60; // metres from which a thread on the ground is found
constexpr double GOOD_CAMERA = .5;     // the least picture that shows something so thin

/** Metres from which he hears it. Nothing while he has his head in the dirt. */
double hearsWithin(const Battle& battle, const Unit& listener, const UnitKind& drone) {
    const bool canListen = isSoldier(listener) && isFighting(listener) && !isPinned(listener);
    return canListen ? (drone.weapons.empty() ? QUIET_DRONE : ATTACK_DRONE) * traitFactor(listener, &Effects::hears) * detailsOf(battle.conditions.weather).hearing : 0;
}

/** Whoever of this side hears this kind of drone best at a place, or null. */
const Unit* listenerTo(const Battle& battle, int side, const UnitKind& drone, Point at) {
    const Unit* best = nullptr;
    double loudest = 1;
    for (const Unit& unit : battle.units) {
        const double within = unit.side == side ? hearsWithin(battle, unit, drone) : 0;
        if (within == 0 || gap(unit, at) / within >= loudest) continue;
        loudest = gap(unit, at) / within;
        best = &unit;
    }
    return best;
}

/** By how much he is wrong about the direction, -1 to 1. It takes no dice, so that nothing else in a battle depends on who listens. */
double mistakeOf(const Unit& listener, int drone) { return (listener.id * 37 + drone * 61) % 21 / 10.0 - 1; }

bool canFind(const Unit& unit, Point piece) {
    const UnitKind& kind = kindOf(unit);
    const double within = isSoldier(unit) && isFighting(unit) ? EYES_ON_THREAD : kind.air && kind.camera >= GOOD_CAMERA ? CAMERA_ON_THREAD : 0;
    return gap(unit, piece) < within;
}

} // namespace

double directionTo(Point from, Point to) { return math::atan2(to.x - from.x, from.z - to.z); }

std::vector<Heard> heardBy(const Battle& battle, int side) {
    constexpr double EIGHTH = math::HALF_TURN / 4;
    std::vector<Heard> heard;
    for (const Unit& drone : battle.units) {
        if (drone.side == side || !kindOf(drone).air) continue;
        const Unit* listener = listenerTo(battle, side, kindOf(drone), drone);
        if (!listener) continue;
        const bool isClose = gap(*listener, drone) < hearsWithin(battle, *listener, kindOf(drone)) * CLOSE;
        heard.push_back({drone.id, listener->id, math::round(directionTo(*listener, drone) / EIGHTH) * EIGHTH, isClose});
    }
    return heard;
}

void hearLaunch(Battle& battle, const Unit& team, const Unit& drone) {
    const Unit* listener = battle.rules == RuleSet::Pc ? listenerTo(battle, 1 - team.side, kindOf(drone), team) : nullptr;
    if (!listener) return;
    const double face = directionTo(*listener, team) + mistakeOf(*listener, drone.id) * BEARING * MISHEARD;
    battle.bearings.push_back({*listener, listener->side, battle.turn, face, BEARING, hearsWithin(battle, *listener, kindOf(drone))});
}

void leaveThread(Battle& battle, const Unit& drone, Point end) {
    const Unit* pilot = kindOf(drone).link == Link::Fibre ? pilotOf(battle, drone) : nullptr;
    if (!pilot) return;
    battle.threads.push_back({end, *pilot, drone.side, std::vector<bool>(static_cast<std::size_t>(gap(end, *pilot) / THREAD_PIECE) + 1)});
    findThreads(battle);
}

Point pieceOf(const Thread& thread, std::size_t piece) {
    const double share = std::min(1.0, static_cast<double>(piece) * THREAD_PIECE / std::max(1.0, gap(thread.end, thread.pilot)));
    return {thread.end.x + (thread.pilot.x - thread.end.x) * share, thread.end.z + (thread.pilot.z - thread.end.z) * share};
}

void findThreads(Battle& battle) {
    for (Thread& thread : battle.threads) {
        for (std::size_t piece = 0; piece < thread.found.size(); piece++) {
            if (!thread.found[piece]) thread.found[piece] = std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side != thread.side && canFind(unit, pieceOf(thread, piece)); });
        }
    }
}

} // namespace kombat
