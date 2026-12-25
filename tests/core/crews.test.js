const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field, weapon, playOut } = require('./load');
const { KINDS, JOBS, TRAITS, HEROES, HUNTER, NAMES, MISSIONS, PRICE, newBattle, applyOrder, replay, active, isActive, rollOrder, readiness, refresh, moveOf, hitChance, wound, destroy, doFire, doMove, doBoard, doLaunch, doRecall, droneOf, pilotOf, isFlying,
    whyNoLaunch, whyNoRecall, endSide, settle, march, newCampaign, recruit, repair, repairCost, nextCrew, adoptDrones, nameArmy, fillCrew, gap } = rules;
const { x, z } = field;

const kinds = Object.keys(KINDS).filter(kind => !KINDS[kind].air);
/** A drone team and an enemy, with the team's own names. */
function flight(foe = 'btr', away = 150) {
    const state = scene([0, 'fpvTeam', x, z], [1, foe, x + away, z]), [team, enemy] = state.units;
    team.crew = ['Pilot One', 'Second Two'];
    return { state, team, enemy };
}
const strike = (state, drone, target) => doFire(state, drone, weapon('fpv', 'dive'), target);

// ── Names ──

test('everybody in a battle has a name of his own, and heroes lead the first unit of their kind', () => {
    const state = newBattle('UA', 5), names = state.units.flatMap(unit => copy(unit.crew));
    for (const unit of state.units) { assert.equal(unit.crew.length, JOBS[unit.k].length, unit.k); assert.ok(TRAITS[unit.trait], unit.k); if (unit.men) assert.equal(unit.men.length, unit.crew.length, unit.k); }
    assert.equal(new Set(names).size, names.length);
    assert.equal(state.units.find(unit => unit.k === 't64').crew[0], HEROES.UA.t64.n); assert.equal(state.units.find(unit => unit.k === 't90').crew[0], HUNTER.n);
    assert.deepEqual(copy(newBattle('UA', 5).units), copy(state.units), 'the same seed gives the same people');
});

test('every kind of ground unit has jobs, and there are names enough for any army', () => {
    for (const kind of kinds) assert.ok(JOBS[kind].length, kind);
    for (const { first, last } of Object.values(NAMES)) for (const list of [first, last]) assert.equal(new Set(list).size, list.length);
    const taken = new Set();
    for (let i = 0; i < 40; i++) assert.equal(fillCrew({ rng: i }, 'UA', 'uaSquad', taken).crew.length, 6);
    assert.equal(taken.size, 240);
});

// ── What people are good at ──

test('each trait does what it says', () => {
    const state = scene([0, 't64', x, z], [1, 't90', x + 200, z]), [tank, target] = state.units, ap = weapon('t64', 'heat');
    const plain = hitChance(state, tank, ap, target);
    tank.trait = 'aim'; assert.ok(Math.abs(hitChance(state, tank, ap, target) / plain - 1.1) < 1e-9);
    tank.trait = 'legs'; assert.equal(moveOf(tank), 345); refresh(tank); assert.equal(tank.left, 345);
    tank.trait = 'eyes'; assert.ok(readiness(state, tank).why.includes('Sharp eyes +2'));
    let lost = 0;
    for (let seed = 1; seed <= 40; seed++) {
        const fire = scene([0, 't64', x, z]), [burning] = fire.units;
        Object.assign(burning, { crew: ['A', 'B', 'C'], trait: seed % 2 ? 'out' : 'eyes' }); fire.rng = seed;
        destroy(fire, burning, []);
        if (seed % 2) assert.deepEqual(copy(fire.escaped[0].crew), ['A', 'B', 'C']); else lost += fire.fallen.length;
    }
    assert.ok(lost > 12 && lost < 36, `about four in ten die in a burning tank: ${lost} of 60`);
});

test('a squad loses its trait with its leader, and a missile team shoots worse without its gunner', () => {
    const state = scene([0, 'stugna', x, z], [1, 't90', x + 200, z]), [team, target] = state.units, missile = weapon('stugna', 'stugna');
    Object.assign(team, { crew: ['Gunner', 'Loader', 'Lookout'], trait: 'legs' });
    const before = hitChance(state, team, missile, target), events = [];
    wound(state, team, 100, events, 1); assert.equal(team.trait, 'legs'); assert.equal(hitChance(state, team, missile, target), before);
    wound(state, team, 100, events, 0); assert.equal(team.trait, undefined); assert.ok(hitChance(state, team, missile, target) < before * .85);
    assert.deepEqual(copy(state.fallen.map(({ n, job }) => [n, job])), [['Loader', 'Loader'], ['Gunner', 'Missile gunner']]);
    assert.deepEqual(copy(events.map(event => event.n)), ['Loader', 'Gunner']);
});

// ── Drone pilots ──

test('a pilot flies one drone at a time and has four', () => {
    const { state, team } = flight();
    assert.equal(team.drones, 4);
    assert.ok(doLaunch(state, team));
    const drone = droneOf(state, team);
    assert.deepEqual([drone.k, team.drones, pilotOf(state, drone), drone.left], ['fpv', 3, team, KINDS.fpv.move / 2]);
    assert.ok(isActive(state, drone), 'the drone joins the group at once'); assert.ok(!isActive(state, team), 'the pilot has his hands full');
    assert.equal(whyNoLaunch(state, team), 'Already flying one'); assert.equal(doLaunch(state, team), null); assert.equal(doMove(state, team, x, z + 20), null);
    rollOrder(state);
    assert.ok(state.order.some(({ id }) => id === drone.id) && !state.order.some(({ id }) => id === team.id), 'the drone has the turn, not the pilot');
});

test('when a drone is used up the pilot launches the next one, until none are left', () => {
    const { state, team, enemy } = flight();
    enemy.hp = 1e6;
    for (let left = 3; left >= 0; left--) {
        assert.ok(doLaunch(state, team), `with ${left} to follow`);
        const drone = droneOf(state, team);
        assert.ok(strike(state, drone, enemy)); assert.equal(team.drones, left); assert.ok(!isFlying(state, team));
        assert.equal(whyNoLaunch(state, team), left ? 'Action used' : 'None left', 'not twice in one turn');
        do endSide(state); while (!isActive(state, team));
    }
    assert.equal(doLaunch(state, team), null);
});

test('a drone comes home if it has the distance left, and can be flown again', () => {
    const { state, team } = flight();
    doLaunch(state, team);
    const drone = droneOf(state, team);
    drone.x = x + 180; drone.left = 100;
    assert.match(whyNoRecall(state, drone), /Too far/); assert.equal(doRecall(state, drone), null);
    drone.left = 200;
    assert.ok(doRecall(state, drone)); assert.equal(team.drones, 4); assert.ok(!state.units.includes(drone)); assert.ok(isActive(state, team));
});

test('the assistant takes over from a fallen pilot and flies worse; without both the drone falls', () => {
    const { state, team, enemy } = flight(), events = [];
    team.trait = 'aim';
    doLaunch(state, team);
    const drone = droneOf(state, team), before = hitChance(state, drone, weapon('fpv', 'dive'), enemy);
    wound(state, team, 100, events, 0);
    assert.ok(state.units.includes(drone)); assert.ok(hitChance(state, drone, weapon('fpv', 'dive'), enemy) < before * .8);
    wound(state, team, 100, events, 1);
    assert.ok(!state.units.includes(drone) && !state.units.includes(team));
    assert.deepEqual(copy(events.filter(event => event.t === 'dead').map(({ k, adrift }) => [k, adrift])), [['fpvTeam', false], ['fpv', true]]);
});

test('a drone\'s success is its pilot\'s', () => {
    const { state, team, enemy } = flight();
    enemy.hp = 1; doLaunch(state, team); state.rng = 5;
    for (let tries = 0; state.units.includes(enemy) && tries < 4; tries++) { strike(state, droneOf(state, team), enemy); team.main = 1; if (state.units.includes(enemy)) doLaunch(state, team); }
    assert.equal(team.kills, 1);
});

test('pilots ride like other soldiers, but not while they fly', () => {
    const state = scene([0, 'fpvTeam', x, z], [0, 'mtlb', x + 20, z]), [team, carrier] = state.units;
    doLaunch(state, team); assert.equal(doBoard(state, team, carrier), null);
    doRecall(state, droneOf(state, team)); assert.ok(doBoard(state, team, carrier)); assert.equal(carrier.riders[0], team);
});

test('launching and flying home replay like any other order', () => {
    const state = newBattle('UA', 8), launched = [];
    while (!state.over && state.turn < 4) {
        const team = active(state).find(unit => !whyNoLaunch(state, unit) && unit.side === 0), drone = active(state).find(unit => unit.pilot && unit.side === 0);
        if (team) { applyOrder(state, { do: 'launch', unit: team.id }); launched.push(team.id); } else if (drone && !whyNoRecall(state, drone)) applyOrder(state, { do: 'recall', unit: drone.id });
        applyOrder(state, { do: 'end' });
    }
    assert.ok(launched.length > 2 && state.orders.some(order => order.do === 'recall'));
    assert.deepEqual(copy(replay('UA', 8, copy(state.orders))), copy(state));
});

// ── Campaign ──

const own = (state, kind) => state.units.find(unit => unit.side === 0 && unit.k === kind);
function finish(campaign, state, winner = 0) { state.over = { winner, why: 'time' }; assert.ok(settle(campaign, state)); }

test('a crew that gets out of its tank takes over the next vehicle, with half of what it knew', () => {
    const campaign = newCampaign(1), [member] = campaign.army, { crew } = copy(member);
    member.xp = 8; member.trait = 'out';
    const state = march(campaign);
    destroy(state, own(state, 't64'), []); finish(campaign, state);
    assert.deepEqual(copy(campaign.report.escaped), crew); assert.deepEqual(copy(nextCrew(campaign).crew), crew); assert.ok(!campaign.army.some(({ k }) => k === 't64'));
    campaign.points = 50; assert.ok(recruit(campaign, 'uaSquad')); assert.equal(campaign.crews.length, 1, 'a squad does not take tankers');
    assert.ok(recruit(campaign, 'bohdana'));
    const gun = campaign.army.at(-1);
    assert.deepEqual(copy(gun.crew.slice(0, 3)), crew); assert.equal(gun.crew.length, 4); assert.equal(gun.xp, 3, '8 x 3/4 x 1/2'); assert.equal(gun.trait, 'out'); assert.equal(campaign.crews.length, 0);
});

test('the dead are remembered by name and never come back', () => {
    const campaign = newCampaign(1), state = march(campaign), squad = own(state, 'uaSquad'), names = copy(squad.crew);
    wound(state, squad, 100, [], 0); wound(state, squad, 100, [], 3); finish(campaign, state);
    assert.deepEqual(copy(campaign.wall), [{ n: names[0], job: 'Squad leader', k: 'uaSquad', stage: 0 }, { n: names[3], job: 'Medic', k: 'uaSquad', stage: 0 }]);
    const member = campaign.army.find(({ crew }) => crew.includes(names[1]));
    assert.deepEqual(copy(member.crew), names.filter((_, i) => i !== 0 && i !== 3)); assert.equal(member.trait, undefined);
    campaign.points = 50; assert.ok(repair(campaign, member.id));
    assert.equal(member.crew.length, 6); assert.ok(TRAITS[member.trait], 'the new leader is good at something too'); assert.ok(!member.crew.includes(names[0]));
    while (campaign.army.length < 12) recruit(campaign, 'uaSquad');
    assert.ok(!campaign.army.some(({ crew }) => crew.includes(names[0])));
});

test('used drones are paid for at headquarters, and one in the air comes home', () => {
    const campaign = newCampaign(1), state = march(campaign), team = own(state, 'fpvTeam');
    state.order = [{ id: team.id, side: 0, score: 0, why: [] }]; state.at = 0;
    team.drones = 2; doLaunch(state, team); finish(campaign, state);
    const member = campaign.army.find(({ k }) => k === 'fpvTeam');
    assert.equal(member.drones, 2); assert.equal(repairCost(member), 1); campaign.points = 1; assert.ok(repair(campaign, member.id)); assert.equal(member.drones, 4);
});

test('Sorokin comes back until he is killed', () => {
    const campaign = newCampaign(1);
    for (const [outcome, isBack] of [['escaped', true], ['dead', false]]) {
        campaign.stage = 3;
        const state = march(campaign), tank = state.units.find(({ k }) => k === 't90');
        assert.equal(tank.crew[0], HUNTER.n);
        if (outcome === 'escaped') tank.trait = 'out'; else { state.rng = 0; for (let seed = 1; ; seed++) { const test = { rng: seed }; if (rules.random(test) >= rules.CREW_ESCAPE) { state.rng = seed; break; } } }
        destroy(state, tank, []); finish(campaign, state);
        assert.equal(campaign.report.hunter, outcome); assert.equal(campaign.hunter, isBack);
    }
    campaign.stage = 6;
    assert.ok(!march(campaign).units.some(({ crew }) => crew.includes(HUNTER.n)));
});

// ── Saves from before there were crews ──

test('an older battle goes on: each drone gets a pilot, everybody a name', () => {
    const state = scene([0, 't64', x, z], [0, 'fpv', x, z + 40], [0, 'fpv', x + 40, z + 40], [1, 'btr', x + 200, z], [1, 'lancet', 500, 60], [0, 'mtlb', x, z + 80], [0, 'uaSquad', x + 20, z + 80]), carrier = state.units[5];
    carrier.riders.push(state.units.pop());
    const old = copy(state); old.v = 7; delete old.fallen; delete old.escaped;
    for (const unit of [...old.units, ...old.units[5].riders]) delete unit.crew;
    adoptDrones(old);
    assert.equal(old.v, 8);
    const drones = old.units.filter(({ k }) => KINDS[k].air);
    assert.equal(drones.length, 3);
    for (const drone of drones) { const team = pilotOf(old, drone); assert.equal(team.side, drone.side); assert.equal(team.drones, KINDS[team.k].drones.n - 1); assert.ok(team.crew.length === 2); }
    assert.ok(old.units[0].crew.length === 3 && old.units[5].riders[0].crew.length === 6);
    playOut(old);
    assert.ok(old.over);
});

test('an older campaign and its battle go on with the same army', () => {
    const campaign = newCampaign(2), battle = march(campaign), old = copy(campaign), fight = copy(battle);
    Object.assign(old, { v: 1 }); for (const name of ['crews', 'wall', 'named', 'hunter']) delete old[name];
    old.army = old.army.map(({ id, k, hp, crew, xp }) => ({ id, k: k === 'fpvTeam' ? 'fpv' : k, hp: KINDS[k].men && k !== 'fpvTeam' ? 0 : hp, men: k === 'uaSquad' ? crew.length - 1 : 0, xp }));
    Object.assign(fight, { v: 7 }); delete fight.fallen; delete fight.escaped;
    fight.units = fight.units.filter(({ k }) => k !== 'fpvTeam'); // its drone has flown its last flight
    fight.plan.forces[0].find(({ k }) => k === 'fpvTeam').k = 'fpv';
    nameArmy(old); adoptDrones(fight);
    assert.deepEqual(copy(old.army.map(({ k }) => k)), ['t64', 'mtlb', 'uaSquad', 'uaSquad', 'fpvTeam']); assert.equal(old.army[2].crew.length, 5);
    fight.over = { winner: 0, why: 'time' };
    assert.ok(settle(old, fight)); assert.deepEqual(copy(old.report.lost), []); assert.equal(old.army[4].drones, 3);
    assert.ok(MISSIONS.every(({ enemy }) => enemy.every(kind => PRICE[kind])));
});
