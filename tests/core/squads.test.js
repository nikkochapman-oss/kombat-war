const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field, weapon, selfPlay } = require('./load');
const { G, HOUSES, TRENCHES, SHAPES, KINDS, kindAt, alive, formation, placeSquad, exposedMen, shootersAt, seen, whyNoShot, forecast, doFire, doForm, doBoard, doUnload, doMove, endSide, active, isActive, replay } = rules;
const spots = unit => unit.men.filter(man => man.hp > 0).map(man => ({ x: unit.x + man.x, z: unit.z + man.z }));
const closest = list => Math.min(...list.flatMap((a, i) => list.slice(i + 1).map(b => Math.hypot(a.x - b.x, a.z - b.z))));
const width = list => Math.max(...list.map(a => Math.max(...list.map(b => Math.hypot(a.x - b.x, a.z - b.z)))));

test('in a trench the whole squad spreads out along it', () => {
    for (const line of TRENCHES) {
        const [[ax, az], [bx, bz]] = line, men = formation('cover', (ax + bx) / 2, (az + bz) / 2, 0);
        assert.equal(men.length, 6);
        for (const man of men) assert.equal(kindAt(man.x, man.z), G.TRENCH);
        assert.ok(closest(men) >= 2.9 && width(men) > 13, 'spread along it, not in a heap');
    }
});

test('behind a building the men stack up on the side away from the threat', () => {
    const [x, z, , halfLength] = HOUSES[0];
    const south = formation('stack', x, z + halfLength + 5, 0), north = formation('stack', x, z - halfLength - 5, Math.PI);
    assert.ok(south.every(man => man.z > z) && north.every(man => man.z < z));
    for (const man of [...south, ...north]) assert.notEqual(kindAt(man.x, man.z), G.HOUSE);
    assert.ok(width(south) < 22);
});

test('every shape gives each man his own place to stand, wherever it is used', () => {
    for (const shape of Object.keys(SHAPES)) for (let i = 0; i < 300; i++) {
        const x = 20 + (i * 137) % 960, z = 20 + (i * 211) % 1360;
        if (!rules.TOLL.foot[kindAt(x, z)]) continue;
        const men = formation(shape, x, z, i);
        assert.equal(men.length, 6);
        for (const man of men) assert.ok(rules.canStand(man.x, man.z) && Math.hypot(man.x - x, man.z - z) <= 20, `${shape} at ${x}, ${z}`);
    }
});

test('men behind a wall cannot be hit, however many shots are fired', () => {
    const [x, z, , halfLength] = HOUSES[0];
    // three men behind the house and three beside it, in the open
    const state = scene([0, 'btr', x, z - 130, Math.PI], [1, 'ruSquad', x, z + halfLength + 8]), [gun, squad] = state.units, behind = [0, 1, 2];
    squad.men.forEach((man, i) => { man.x = i < 3 ? i * 2 - 2 : 30 + i * 3; man.z = 0; });
    const inView = copy(exposedMen(state, gun, squad));
    assert.ok(inView.length && behind.every(i => !inView.includes(i)));
    gun.k = 'btr';
    for (let seed = 0; seed < 60; seed++) {
        const trial = copy(state); trial.rng = seed;
        if (whyNoShot(trial, trial.units[0], weapon('btr', 'coax'), trial.units[1])) continue;
        doFire(trial, trial.units[0], weapon('btr', 'coax'), trial.units[1]);
        const hit = trial.units.find(u => u.men);
        assert.ok(hit && behind.every(i => hit.men[i].hp === 100));
    }
});

test('a squad wholly behind a building is neither seen nor shot at', () => {
    const [x, z, , halfLength] = HOUSES[0], state = scene([0, 't64', x, z - 120, Math.PI], [1, 'ruSquad', x, z + 200]), [tank, squad] = state.units;
    placeSquad(squad, x, z + halfLength + 4, 0, 'stack');
    assert.equal(exposedMen(state, tank, squad).length, 0); assert.ok(!seen(state, 0, squad));
});

test('only soldiers with a clear line fire', () => {
    const state = scene([0, 'uaSquad', field.x, field.z, Math.PI / 2], [1, 'ruSquad', field.x + 150, field.z]), [squad, enemy] = state.units, rifles = weapon('uaSquad', 'rifle');
    assert.equal(shootersAt(state, squad, enemy).length, 6);
    assert.equal(forecast(state, squad, rifles, enemy).shooters, 6); assert.equal(forecast(state, squad, rifles, enemy).inView, 6);
    squad.men[0].hp = 0;
    assert.equal(shootersAt(state, squad, enemy).length, 5);
});

test('changing shape costs 10 m and is refused when it makes no sense', () => {
    const state = scene([0, 'uaSquad', field.x, field.z], [0, 't64', field.x + 50, field.z], [1, 't90', 500, 60]), [squad, tank, enemy] = state.units, tight = width(spots(squad));
    assert.ok(doForm(state, squad, 'spread', 0));
    assert.equal(squad.left, KINDS.uaSquad.move - 10); assert.ok(width(spots(squad)) > tight);
    const before = JSON.stringify(state);
    for (const refused of [() => doForm(state, tank, 'line', 0), () => doForm(state, enemy, 'line', 0), () => doForm(state, squad, 'toString', 0), () => doForm(state, squad, 'line', NaN)]) assert.equal(refused(), null);
    squad.left = 5; assert.equal(doForm(state, squad, 'line', 0), null); squad.left = KINDS.uaSquad.move - 10;
    assert.equal(JSON.stringify(state), before);
});

const ride = () => {
    const state = scene([0, 'uaSquad', field.x, field.z], [0, 'mtlb', field.x + 60, field.z], [1, 't90', 500, 60]);
    state.units.forEach(unit => { if (unit.side === 0) unit.acted = state.turn; });
    return { state, squad: state.units[0], carrier: state.units[1] };
};

test('a squad walks to a carrier, rides unseen, and has no movement left when it gets out in the same round', () => {
    const { state, squad, carrier } = ride();
    assert.ok(doBoard(state, squad, carrier));
    assert.ok(!state.units.includes(squad)); assert.equal(carrier.riders[0], squad); assert.ok(!isActive(state, squad));
    assert.ok(doMove(state, carrier, field.x + 150, field.z));
    assert.ok(doUnload(state, carrier, { x: carrier.x, z: carrier.z + 15 }));
    assert.ok(state.units.includes(squad) && !carrier.riders.length); assert.equal(squad.left, 0); assert.equal(squad.main, 1);
});

test('a squad that has not acted yet joins the carrier’s turn at half movement', () => {
    const { state, squad, carrier } = ride();
    doBoard(state, squad, carrier); state.turn++; // it rode through a whole round
    doUnload(state, carrier, { x: carrier.x, z: carrier.z + 15 });
    assert.ok(isActive(state, squad)); assert.equal(squad.left, KINDS.uaSquad.move / 2); assert.equal(squad.main, 1);
    assert.equal(state.order.filter(entry => entry.id === squad.id).length, 1);
});

test('a move can name the shape the squad takes on arrival, for squads only', () => {
    const { state, squad, carrier } = ride(), before = JSON.stringify(state);
    assert.equal(doMove(state, carrier, field.x + 100, field.z, 'line'), null); assert.equal(doMove(state, squad, field.x + 40, field.z, 'nonsense'), null);
    assert.equal(JSON.stringify(state), before);
    assert.ok(doMove(state, squad, field.x + 30, field.z + 30, 'spread'));
    assert.equal(squad.shape, 'spread'); assert.equal(state.orders.at(-1).shape, 'spread');
});

test('boarding and unloading are refused when they make no sense', () => {
    const { state, squad, carrier } = ride(), [, , enemy] = state.units, before = JSON.stringify(state);
    assert.equal(doBoard(state, squad, enemy), null); assert.equal(doBoard(state, carrier, squad), null); assert.equal(doUnload(state, carrier, { x: carrier.x, z: carrier.z + 10 }), null);
    assert.equal(JSON.stringify(state), before);
    doBoard(state, squad, carrier);
    assert.equal(doUnload(state, carrier, { x: carrier.x + 60, z: carrier.z }), null, 'too far');
    rules.addUnit(state, 0, 'uaSquad', carrier.x, carrier.z + 15); state.order.unshift({ id: state.units.at(-1).id, side: 0, score: 0, why: [] });
    assert.equal(doBoard(state, state.units.at(-1), carrier), null, 'full');
});

test('when a carrier is destroyed, about half the men inside get out', () => {
    let out = 0;
    for (let seed = 0; seed < 200; seed++) {
        const { state, squad, carrier } = ride(); state.rng = seed;
        doBoard(state, squad, carrier);
        const events = []; rules.wound(state, carrier, 999, events);
        const { n } = events.find(event => event.t === 'bail');
        assert.equal(state.units.includes(squad), n > 0); assert.equal(alive(squad), n);
        out += n;
    }
    assert.ok(out / 1200 > .42 && out / 1200 < .58, String(out / 1200));
});

test('battles with riding and shapes replay exactly, and the computer uses carriers', () => {
    let boarded = 0;
    for (let seed = 1; seed <= 4; seed++) {
        const state = selfPlay('UA', seed);
        boarded += state.orders.filter(order => order.do === 'board').length;
        assert.equal(JSON.stringify(replay('UA', seed, copy(state.orders))), JSON.stringify(state));
    }
    assert.ok(boarded > 0);
});

test('who can be seen of a squad changes as soon as one of the men looking at it falls', () => {
    const state = scene([0, 'uaSquad', field.x, field.z], [1, 'ruSquad', field.x + 150, field.z]), [watchers, target] = state.units, { exposedMen } = rules;
    for (const man of watchers.men) {
        exposedMen(state, watchers, target);
        man.hp = 0;
        const fresh = exposedMen(state, watchers, copy(target));
        assert.deepEqual([...exposedMen(state, watchers, target)], [...fresh], 'the remembered answer is not out of date');
    }
    assert.equal(exposedMen(state, watchers, target).length, 0, 'nobody is left to look');
});
