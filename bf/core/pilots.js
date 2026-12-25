// Kombat-War core — drone pilots: soldiers on the ground who fly one drone after another.
//
// A kind with `drones: { k, n }` is a team of two that brings n drones of kind k. unit.drones is how many are left.
// A drone in the air is a unit like any other, with `pilot`: the id of its team. While it flies the pilot has his goggles
// on, so the team has no turn of its own: the drone takes its place in the turn order. When the drone is gone the team is
// back in the next round's order and can launch another. If the whole team falls, its drone falls too.

const LAUNCH_AHEAD = 12; // metres in front of the team

const pilotOf = (state, unit) => unit.pilot && state.units.find(other => other.id === unit.pilot) || null;
const droneOf = (state, team) => KINDS[team.k].drones && state.units.find(other => other.pilot === team.id) || null;

/** Is this a team that has its hands full with a drone in the air? */
const isFlying = (state, unit) => Boolean(droneOf(state, unit));

function whyNoLaunch(state, team) {
    if (!KINDS[team.k].drones) return 'Has no drones';
    if (state.setup) return 'The battle has not begun';
    if (isFlying(state, team)) return 'Already flying one';
    if (!team.drones) return 'None left';
    return team.main ? '' : 'Action used';
}

/** Order a team to launch its next drone. The drone joins the group at once, with half its flight distance. Returns events or null. */
function doLaunch(state, team) {
    if (state.over || !isActive(state, team) || whyNoLaunch(state, team)) return null;
    const known = knownEnemies(state, team.side), ahead = facing(0, LAUNCH_AHEAD, team.face);
    team.main = 0;
    team.drones--;
    const drone = addUnit(state, team.side, KINDS[team.k].drones.k, mid(team.x + ahead.x, 1, MW - 1), mid(team.z + ahead.z, 1, MH - 1));
    drone.face = team.face;
    drone.pilot = team.id;
    for (const gift of ['trait', 'skill', 'relief']) if (team[gift]) drone[gift] = team[gift];
    joinGroup(state, drone, team, 'Launched');
    state.orders.push({ do: 'launch', unit: team.id });
    const events = [{ t: 'launch', id: drone.id, team: team.id }];
    events.revealed = findsNewEnemy(state, team.side, known);
    return events;
}

function whyNoRecall(state, drone) {
    const team = pilotOf(state, drone);
    if (!team) return 'Has no pilot';
    return gap(drone, team) > drone.left ? 'Too far from its pilot' : '';
}

/** Order a drone to fly home, to be used again. Returns events or null. */
function doRecall(state, drone) {
    if (state.over || !isActive(state, drone) || whyNoRecall(state, drone)) return null;
    const team = pilotOf(state, drone);
    state.units.splice(state.units.indexOf(drone), 1);
    team.drones++;
    state.orders.push({ do: 'recall', unit: drone.id });
    return [{ t: 'recall', id: drone.id, team: team.id }];
}

/** A battle from before there were pilots and crews: gives every drone a team in the rear, and everybody a name. */
function adoptDrones(state) {
    useMap(state.map);
    Object.assign(state, { v: 8, fallen: [], escaped: [] });
    for (const unit of state.units) for (const member of [unit, ...(unit.riders || [])]) member.crew = [];
    const drones = state.units.filter(unit => KINDS[unit.k].air).map(unit => ({ side: unit.side, k: unit.k, uid: unit.uid, unit }));
    // In a campaign the pilots of drones that were already used up are still there too.
    const spent = (state.plan?.forces[0] || []).filter(({ k, id }) => KINDS[k].air && !drones.some(({ uid }) => uid === id)).map(({ k, id }) => ({ side: 0, k, uid: id }));
    const orphans = [...drones, ...spent], teamFor = drone => Object.keys(KINDS).find(k => KINDS[k].drones?.k === drone);
    for (const side of [0, 1]) {
        const own = orphans.filter(orphan => orphan.side === side);
        lineUp(own.map(({ k }) => teamFor(k))).forEach(([k, x, z], i) => {
            const team = addUnit(state, side, k, ...(side ? flip([x, z]) : [x, z])), { uid, unit } = own[i];
            team.drones--;
            if (uid !== undefined) team.uid = uid;
            if (unit) { unit.pilot = team.id; delete unit.uid; }
        });
    }
    nameCrews(state);
    return state;
}
