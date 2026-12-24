const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field, weapon } = require('./load');
const { KINDS, HOUSES, TRENCHES, ringDamage, blastOn, explode, plateOf, hullHit, coverOf, doFire, whyNoWeapon, whyNoShot, forecast, hitChance } = rules;
const near = (actual, expected, what) => assert.ok(Math.abs(actual - expected) < .005, `${what}: ${actual}, expected ${expected}`);
const trenchSpot = () => { const [[ax, az], [bx, bz]] = TRENCHES[0]; return [(ax + bx) / 2, (az + bz) / 2]; };

test('the side of the armour that is hit follows the hull, not the turret', () => {
    const ap = weapon('t64', 'ap');
    for (const face of [0, 1, 2.5, -2, 6]) {
        const state = scene([0, 't64', 0, 0], [1, 't90', 500, 600, face]), [unit, target] = state.units;
        target.aim = 2;
        for (const [turn, side] of [[0, 'front'], [.85, 'front'], [-.85, 'front'], [.95, 'side'], [-1.57, 'side'], [2.25, 'side'], [2.35, 'rear'], [3.14, 'rear'], [-2.5, 'rear']]) {
            unit.x = target.x + Math.sin(face + turn) * 90; unit.z = target.z - Math.cos(face + turn) * 90;
            assert.equal(plateOf(unit, target, ap)[1], side, `${turn} rad off the nose`);
        }
        assert.equal(plateOf(unit, target, weapon('uaSquad', 'nlaw'))[1], 'roof');
        assert.equal(plateOf(unit, target, weapon('bohdana', 'he155'))[1], 'roof');
    }
});

test('tanks are tough in front and weak behind', () => {
    const [front, side, rear] = KINDS.t90.armour.map(armour => hullHit(weapon('t64', 'ap'), armour));
    assert.ok(front < 30 && front < side && side < rear, [front, side, rear].join());
});

test('HEAT beats a dart on thin armour', () => assert.ok(hullHit(weapon('t64', 'heat'), 16) > hullHit(weapon('t64', 'ap'), 16)));

test('blast fades over the M67 rings of 5, 10 and 15 m', () => {
    const { blast } = weapon('uaSquad', 'frag');
    assert.equal(blast.join(), '5,10,15');
    for (const [distance, share] of [[0, 1], [5, 1], [7.5, .725], [10, .45], [12.5, .265], [15, .08], [15.1, 0]]) near(ringDamage(blast, distance), share, distance + ' m');
});

test('nobody in the open survives the lethal ring; further out men are only hurt', () => {
    const state = scene([1, 'ruSquad', field.x, field.z], [1, 't90', 500, 60]), squad = state.units[0];
    squad.men.forEach((man, i) => { man.x = [0, 4.9, 9, 14, 16, 40][i]; man.z = 0; });
    explode(state, weapon('uaSquad', 'frag'), squad.x, squad.z, []);
    const hp = squad.men.map(man => man.hp);
    assert.ok(hp[0] <= 0 && hp[1] <= 0); assert.ok(hp[2] > 20 && hp[2] < 60); assert.ok(hp[3] > 70 && hp[3] < 100); assert.deepEqual(copy(hp.slice(4)), [100, 100]);
});

test('cover: trenches best, then woods and buildings; an airburst reaches into trenches', () => {
    const [x, z] = trenchSpot(), state = scene([1, 'ruSquad', x, z], [1, 'ruSquad', field.x, field.z], [1, 'ghoul', x, z]), [squad, open, drone] = state.units;
    assert.equal(coverOf(state, squad), .6); assert.equal(coverOf(state, squad, weapon('t90', 'he')), .3);
    assert.equal(coverOf(state, open), 0); assert.equal(coverOf(state, drone), 0);
    squad.men.forEach(man => { man.x = man.z = 0; });
    near(blastOn(state, weapon('uaSquad', 'frag'), x, z, squad)[0], 100 * (1 - .6 * .85), 'grenade in a trench');
});

test('a building stops most of a blast', () => {
    const [x, z, halfWidth] = HOUSES[0], state = scene([1, 'ruSquad', x + halfWidth + 9, z]), squad = state.units[0];
    squad.men.forEach(man => { man.x = man.z = 0; });
    assert.ok(blastOn(state, weapon('bohdana', 'he155'), x - halfWidth - 6, z, squad)[0] < 20);
});

test('accuracy falls with distance, except for guided weapons', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 50, field.z]), [unit, target] = state.units, chance = id => hitChance(state, unit, weapon('t64', id), target);
    const [dart, missile] = [chance('ap'), chance('atgm')];
    target.x += 150;
    assert.ok(chance('ap') < dart); assert.equal(chance('atgm'), missile);
});

test('firing uses the action and the ammunition, and gives the unit away', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 200, field.z, Math.PI]), [unit, target] = state.units, missile = weapon('t64', 'atgm');
    assert.ok(doFire(state, unit, missile, target));
    assert.deepEqual([unit.main, unit.bonus, unit.loud, unit.ammo.atgm], [0, 1, 1, missile.ammo - 1]);
    assert.equal(whyNoWeapon(state, unit, missile), 'Action used');
    unit.main = 1; unit.ammo.atgm = 0;
    assert.equal(whyNoWeapon(state, unit, missile), 'None left');
});

test('a one-way drone is gone after its dive, hit or miss', () => {
    for (let seed = 0; seed < 20; seed++) {
        const state = scene([0, 'fpv', field.x, field.z], [1, 't90', field.x + 200, field.z]), [drone, target] = state.units;
        state.rng = seed;
        const events = doFire(state, drone, weapon('fpv', 'dive'), target);
        assert.ok(!state.units.includes(drone)); assert.equal(rules.active(state).length, 0);
        assert.ok(events[0].shotDown || events.some(e => e.t === 'blast'));
    }
});

test('the howitzer cannot fire after moving, and needs someone to spot for it', () => {
    const state = scene([0, 'bohdana', field.x, 1390], [1, 't90', field.x, 60]), [gun, target] = state.units, shell = weapon('bohdana', 'he155');
    assert.equal(whyNoShot(state, gun, shell, target), 'Not in sight');
    gun.moved = 1; assert.equal(whyNoWeapon(state, gun, shell), 'Can’t fire after moving');
});

test('the forecast matches what a sure hit does', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 100, field.z, 0]), [unit, target] = state.units, ap = weapon('t64', 'ap'), { dmg, plate } = forecast(state, unit, ap, target);
    assert.equal(plate, 'side');
    for (let seed = 0; seed < 40; seed++) {
        const trial = copy(state); trial.rng = seed;
        doFire(trial, trial.units[0], ap, trial.units[1]);
        const lost = trial.units[1] ? target.hp - trial.units[1].hp : target.hp;
        assert.ok(lost === 0 || lost > dmg * .84 && lost < dmg * 1.17, `lost ${lost}, forecast ${dmg}`);
    }
});

test('illegal shots are refused and change nothing', () => {
    const state = scene([0, 't64', field.x, field.z], [0, 'mtlb', field.x, field.z + 25], [1, 't90', field.x + 200, field.z, Math.PI], [1, 'ghoul', field.x + 100, field.z]), [unit, friend, enemy, drone] = state.units;
    const refused = (what, act) => { const before = JSON.stringify(state); assert.equal(act(), null, what); assert.equal(JSON.stringify(state), before, what + ' changes nothing'); };
    refused('not its turn', () => doFire(state, enemy, weapon('t90', 'ap'), unit));
    refused('someone else’s weapon', () => doFire(state, unit, weapon('t90', 'ap'), enemy));
    refused('no weapon', () => doFire(state, unit, undefined, enemy));
    refused('no target', () => doFire(state, unit, weapon('t64', 'ap'), undefined));
    refused('a dart at the ground', () => doFire(state, unit, weapon('t64', 'ap'), { x: enemy.x, z: enemy.z }));
    refused('a friend', () => doFire(state, unit, weapon('t64', 'ap'), friend));
    refused('a unit from another battle', () => doFire(state, unit, weapon('t64', 'ap'), copy(enemy)));
    refused('a shell at a drone', () => doFire(state, unit, weapon('t64', 'he'), drone));
    refused('not a number', () => doFire(state, unit, weapon('t64', 'he'), { x: NaN, z: 5 }));
    refused('off the map', () => doFire(state, unit, weapon('t64', 'he'), { x: field.x, z: -20 }));
    refused('too close', () => doFire(state, unit, weapon('t64', 'atgm'), { ...enemy, x: unit.x + 5 }));
    unit.main = 0; refused('action used', () => doFire(state, unit, weapon('t64', 'ap'), enemy));
});
