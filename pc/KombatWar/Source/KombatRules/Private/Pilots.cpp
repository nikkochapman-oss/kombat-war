// A kind with drones is a team of two that brings a number of them. A drone in the air is a unit like any other, with the id
// of its team in Unit::pilot. While it flies the pilot has his goggles on, so the team has no turn of its own: the drone
// takes its place in the turn order. When the drone is gone the team is back in the next round's order and can launch
// another. If the whole team falls, its drone falls too.
#include "Rules.h"

namespace kombat {
namespace {

constexpr int UNTRAINED = 2;           // ranks that somebody flies below his own who is no pilot

} // namespace

const Unit* pilotOf(const Battle& battle, const Unit& unit) { return unit.pilot ? findUnit(battle, unit.pilot) : nullptr; }

const Unit* droneOf(const Battle& battle, const Unit& team) {
    const auto drone = std::ranges::find(battle.units, team.id, &Unit::pilot);
    return drone == battle.units.end() ? nullptr : &*drone;
}

bool isFlying(const Battle& battle, const Unit& unit) { return droneOf(battle, unit) != nullptr; }

Refusal whyNoLaunch(const Battle& battle, const Unit& team) {
    if (!team.flies) return Refusal::HasNoDrones;
    if (battle.setup) return Refusal::BattleNotBegun;
    if (isFlying(battle, team)) return Refusal::AlreadyFlying;
    if (team.drones == 0) return Refusal::NoneLeft;
    if (!team.prisoners.empty()) return Refusal::HandsFull;
    if (usesPoints(team)) return canPay(team, costOf(team, Deed::Launch)) ? Refusal::Allowed : Refusal::NotEnoughTime;
    return team.main ? Refusal::Allowed : Refusal::ActionUsed;
}

/** Order a team to launch its next drone. The drone joins the group at once, with half its flight distance. */
std::optional<Outcome> doLaunch(Battle& battle, Unit& team) {
    if (battle.over || !isActive(battle, team) || whyNoLaunch(battle, team) != Refusal::Allowed) return std::nullopt;
    const Known known = knownEnemies(battle, team.side);
    const Point ahead = wayOut(battle, team, LAUNCH_AHEAD);
    if (usesPoints(team)) pay(team, costOf(team, Deed::Launch));
    else team.main = false;
    team.drones--;
    Unit& drone = addUnit(battle, team.side, *team.flies, {std::clamp(team.x + ahead.x, 1.0, MW - 1), std::clamp(team.z + ahead.z, 1.0, MH - 1)});
    drone.face = team.face;
    drone.pilot = team.id;
    drone.trait = team.trait;
    drone.traits = team.traits;
    drone.skill = kindOf(team).drones ? team.skill : std::max(CONSCRIPT, team.skill - UNTRAINED); // whoever has not learned it still gets it into the air
    drone.boost = team.boost;
    drone.relief = team.relief;
    joinGroup(battle, drone, team, Reason::Launched);
    hearLaunch(battle, team, drone);
    battle.orders.push_back(order::Launch{team.id});
    return Outcome{{event::Launched{drone.id, team.id}}, findsNewEnemy(battle, team.side, known)};
}

Refusal whyNoRecall(const Battle& battle, const Unit& drone) {
    const Unit* team = pilotOf(battle, drone);
    if (!team) return Refusal::HasNoPilot;
    return gap(drone, *team) > drone.left ? Refusal::TooFarFromPilot : Refusal::Allowed;
}

/** Order a drone to fly home, to be used again. */
std::optional<Outcome> doRecall(Battle& battle, Unit& drone) {
    if (battle.over || !isActive(battle, drone) || whyNoRecall(battle, drone) != Refusal::Allowed) return std::nullopt;
    Unit& team = *findUnit(battle, drone.pilot);
    team.drones++;
    battle.orders.push_back(order::Recall{drone.id});
    std::list<Unit> packed;
    transfer(battle.units, drone, packed);
    return Outcome{{event::Recalled{drone.id, team.id}}};
}

} // namespace kombat
