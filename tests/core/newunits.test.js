const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field, weapon, selfPlay } = require('./load');
const { KINDS, FORCES, REINFORCEMENTS, seen, whyNoShot, whyNoWeapon, hitChance, forecast, doFire, doMove, newBattle, replay, alive } = rules;
const { x, z } = field;

test('a spotter drone is out of reach of everything but air defence', () => {
    const state = scene([0, 'gepard', x, z], [0, 'uaSquad', x + 10, z + 25], [0, 't64', x, z + 50], [1, 'zala', x + 120, z], [1, 'ghoul', x + 120, z + 20]);
    const [gepard, squad, tank, spotter, diver] = state.units;
    assert.equal(whyNoShot(state, gepard, weapon('gepard', 'flak'), spotter), '');
    assert.equal(whyNoShot(state, squad, weapon('uaSquad', 'rifle'), spotter), 'Flies too high'); assert.equal(whyNoShot(state, tank, weapon('t64', 'coax'), spotter), 'Flies too high');
    assert.equal(whyNoShot(state, squad, weapon('uaSquad', 'rifle'), diver), '');
    assert.ok(hitChance(state, gepard, weapon('gepard', 'flak'), diver) > 5 * hitChance(state, squad, weapon('uaSquad', 'rifle'), diver));
});

test('guns that are not made for it rarely hit a drone, and only from close by', () => {
    for (const [kind, id] of [['bradley', 'ap'], ['t64', 'coax'], ['t90', 'hmg'], ['ruSquad', 'rifle']]) {
        const gun = weapon(kind, id), state = scene([0, kind, x, z], [1, KINDS[kind].side === 'UA' ? 'ghoul' : 'fpv', x + 60, z]), [unit, drone] = state.units;
        assert.equal(whyNoShot(state, unit, gun, drone), '', kind);
        assert.ok(hitChance(state, unit, gun, drone) < .12, kind);
        drone.x = x + 201; assert.notEqual(whyNoShot(state, unit, gun, drone), '', kind);
    }
});

test('an attack drone strikes as far as it can see, however long it has searched', () => {
    for (const kind of ['fpv', 'ghoul', 'lancet']) assert.ok(weapon(kind, 'dive').range >= KINDS[kind].sight, kind);
    const state = scene([0, 'fpv', x, z], [1, 't90', x + 200, z]), [drone, tank] = state.units;
    drone.left = 0;
    assert.equal(whyNoShot(state, drone, weapon('fpv', 'dive'), tank), '');
});

test('Verba hits drones and nothing else', () => {
    const state = scene([0, 'verba', x, z], [1, 'leleka', x + 200, z], [1, 't64', x + 100, z]), [team, drone, tank] = state.units, missile = weapon('verba', 'verba');
    assert.equal(whyNoShot(state, team, missile, drone), ''); assert.equal(whyNoShot(state, team, missile, tank), 'Only hits drones');
});

test('a radar finds drones further away than eyes do', () => {
    for (const [kind, isFound] of [['gepard', true], ['t64', false]]) {
        const state = scene([0, kind, 500, 1200], [1, 'zala', 500, 1200 - 600]);
        assert.equal(seen(state, 0, state.units[1]), isFound, kind);
    }
});

test('air defence makes a dive less likely to hit, until its missiles are gone', () => {
    const state = scene([0, 'fpv', x, z], [1, 't90', x + 200, z], [1, 'verba', x + 200, z + 40]), [drone, tank, team] = state.units, dive = weapon('fpv', 'dive');
    const covered = hitChance(state, drone, dive, tank);
    assert.ok(forecast(state, drone, dive, tank).guarded);
    team.ammo.verba = 0;
    assert.ok(hitChance(state, drone, dive, tank) > covered * 1.3); assert.ok(!forecast(state, drone, dive, tank).guarded);
});

test('artillery lands closer to what a spotter drone watches', () => {
    const spreadOf = withDrone => {
        let sum = 0;
        for (let seed = 0; seed < 200; seed++) {
            const state = scene([0, 'msta', x, 1390], [1, 't64', 40, 40], ...(withDrone ? [[0, 'zala', x + 50, z + 60]] : [])); state.rng = seed;
            const [shot] = doFire(state, state.units[0], weapon('msta', 'he152'), { x, z });
            sum += Math.hypot(shot.x - x, shot.z - z);
        }
        return sum / 200;
    };
    const ratio = spreadOf(true) / spreadOf(false);
    assert.ok(Math.abs(ratio - .5) < .01, String(ratio));
});

test('a missile team needs movement left to set up, and Stugna-P does not give itself away', () => {
    for (const [kind, foe, staysHidden] of [['stugna', 't90', true], ['kornet', 't64', false]]) {
        const state = scene([0, kind, x, z], [1, foe, x + 150, z]), [team, target] = state.units, missile = weapon(kind, kind);
        team.left = 39; assert.match(whyNoWeapon(state, team, missile), /Setting up/); assert.equal(doFire(state, team, missile, target), null);
        team.left = 60; assert.ok(doFire(state, team, missile, target)); assert.equal(team.left, 20); assert.equal(!team.loud, staysHidden);
        assert.equal(team.men.length, 3);
    }
});

test('a Bradley fires its guns on the move, but not its TOW', () => {
    const state = scene([0, 'bradley', x, z], [1, 't90', x + 200, z]), [vehicle, target] = state.units;
    doMove(state, vehicle, x + 40, z);
    assert.match(whyNoWeapon(state, vehicle, weapon('bradley', 'tow')), /after moving/); assert.equal(whyNoShot(state, vehicle, weapon('bradley', 'ap'), target), '');
});

test('both sizes of battle start with their own units and replay exactly', () => {
    for (const size of rules.BATTLE_SIZES) {
        const extra = size === 'full' ? REINFORCEMENTS.UA.length + REINFORCEMENTS.RU.length : 0;
        assert.equal(newBattle('UA', 1, size).units.length, FORCES.UA.length + FORCES.RU.length + extra);
        const state = selfPlay('RU', 7, undefined, size);
        assert.equal(JSON.stringify(replay('RU', 7, copy(state.orders), size)), JSON.stringify(state));
    }
});

test('every unit has a full card', () => {
    for (const kind of Object.values(KINDS)) { assert.ok(kind.info?.name && kind.info.description, kind.id); if (!kind.info.stats) assert.ok(['Infantry', 'Drone pilots'].includes(kind.info.type), kind.id); }
});

test('the computer can weigh every threat to every unit', () => {
    const state = scene();
    for (const foe of Object.keys(KINDS)) for (const kind of Object.keys(KINDS)) {
        state.units = []; rules.addUnit(state, 0, foe, x, z); rules.addUnit(state, 1, kind, x + 120, z);
        const share = rules.menace(state, ...state.units);
        assert.ok(share >= 0 && share <= 1, `${foe} against ${kind}: ${share}`);
    }
});
