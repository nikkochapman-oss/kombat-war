const test = require('node:test'), assert = require('node:assert/strict');
const { rules, scene, field, weapon } = require('./load');
const { HOUSES, TRENCHES, WOODS, clear, seen, spotsFrom, hides, whyNoShot, endSide } = rules;
const noSmoke = { smokes: [] };

test('open ground can be seen across, a building cannot', () => {
    assert.ok(clear(noSmoke, field, 2.4, { x: field.x + 200, z: field.z }, 2));
    const [x, z, halfWidth] = HOUSES[0];
    assert.ok(!clear(noSmoke, { x: x - halfWidth - 15, z }, 2, { x: x + halfWidth + 15, z }, 2));
});

test('a sight line works the same both ways', () => {
    for (let i = 0; i < 400; i++) {
        const a = { x: (i * 37) % 1000, z: (i * 91) % 1400 }, b = { x: (i * 53 + 200) % 1000, z: (i * 71 + 300) % 1400 };
        assert.equal(clear(noSmoke, a, 2, b, 2), clear(noSmoke, b, 2, a, 2));
    }
});

test('sight ends at the range of the sensors', () => {
    const state = scene([0, 'bohdana', field.x, field.z], [1, 't90', field.x + 200, field.z]), [gun, tank] = state.units, { sight } = rules.KINDS.bohdana;
    assert.ok(spotsFrom(state, gun, tank.x - 200, tank.z, tank));
    assert.ok(!spotsFrom(state, gun, tank.x - sight - 1, tank.z, tank));
});

test('woods and trenches hide units until they fire', () => {
    const [[ax, az], [bx, bz]] = TRENCHES[0], [wx, wz] = WOODS[0], state = scene([1, 'ruSquad', (ax + bx) / 2, (az + bz) / 2], [1, 't90', wx, wz], [1, 'ruSquad', wx, wz]), [inTrench, tank, inWoods] = state.units;
    assert.deepEqual([hides(inTrench), hides(tank), hides(inWoods)], [130, 160, 90]);
    assert.deepEqual([hides(inTrench, true), hides(tank, true), hides(inWoods, true)], [300, 260, 150], 'a camera in the air finds them from further away');
    inTrench.loud = 1; assert.equal(hides(inTrench), 0);
});

test('smoke blocks sight and fire, lasts through the next round, then clears', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 200, field.z, Math.PI]), [unit, enemy] = state.units, ap = weapon('t64', 'ap');
    assert.ok(seen(state, 0, enemy)); assert.equal(whyNoShot(state, unit, ap, enemy), '');
    state.smokes.push({ x: field.x + 100, z: field.z, r: 16, t: 2 });
    assert.ok(!seen(state, 0, enemy)); assert.equal(whyNoShot(state, unit, ap, enemy), 'Not in sight');
    while (state.turn < 2) endSide(state);
    assert.equal(state.smokes.length, 1);
    while (state.turn < 3) endSide(state);
    assert.equal(state.smokes.length, 0);
});

test('a drone high above looks down over a building', () => {
    const [x, z, halfWidth] = HOUSES[0];
    assert.ok(clear(noSmoke, { x: x - halfWidth - 5, z }, 30, { x: x + halfWidth + 25, z }, 2));
});

test('a forward drone finds targets for the howitzer behind the woods, but not for a tank', () => {
    const { G, MW, MH, KINDS, kindAt, spottersOf, forecast, doFire } = rules;
    const target = { x: field.x + 100, z: field.z };
    // a place in the rear, out of sight of the target because of woods or hills, though within a tank's gun range
    let rear = null;
    for (let z = 10; z < MH && !rear; z += 10) for (let x = 10; x < MW && !rear; x += 10) {
        const distance = Math.hypot(x - target.x, z - target.z), woodsBetween = [.2, .35, .5, .65, .8].filter(t => kindAt(x + (target.x - x) * t, z + (target.z - z) * t) === G.WOODS).length >= 2;
        if (distance > 300 && distance < 400 && kindAt(x, z) === G.FIELD && woodsBetween && !clear(noSmoke, { x, z }, KINDS.bohdana.eye, target, 2)) rear = { x, z };
    }
    assert.ok(rear, 'the map has such a place');
    const state = scene([0, 'bohdana', rear.x, rear.z], [0, 't64', rear.x, rear.z], [0, 'fpv', target.x - 60, target.z], [1, 'btr', target.x, target.z]), [gun, tank, drone, enemy] = state.units;
    const shell = weapon('bohdana', 'he155'), tankShell = weapon('t64', 'he');
    assert.deepEqual([...spottersOf(state, 0, enemy)].map(u => u.id), [drone.id]);
    const plan = forecast(state, gun, shell, enemy);
    assert.equal(plan.why, ''); assert.equal(plan.spotter, drone.id);
    assert.equal(forecast(state, drone, weapon('fpv', 'dive'), enemy).spotter, null, 'the drone sees for itself');
    assert.equal(whyNoShot(state, tank, tankShell, enemy), 'Line of fire blocked'); assert.equal(doFire(state, tank, tankShell, enemy), null);

    state.units.splice(state.units.indexOf(drone), 1);
    assert.equal(spottersOf(state, 0, enemy).length, 0); assert.equal(forecast(state, gun, shell, enemy).spotter, null);
    assert.equal(whyNoShot(state, gun, shell, enemy), 'Not in sight'); assert.equal(doFire(state, gun, shell, enemy), null);
    state.units.push(drone);
    assert.ok(doFire(state, gun, shell, enemy), 'fires again once the drone is back');
});

test('spotters are listed nearest first', () => {
    const state = scene([0, 't64', field.x, field.z], [0, 'mtlb', field.x + 120, field.z], [1, 't90', field.x + 200, field.z]), [far, close, enemy] = state.units;
    assert.deepEqual([...rules.spottersOf(state, 0, enemy)].map(u => u.id), [close.id, far.id]);
});
