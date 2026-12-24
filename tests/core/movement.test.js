const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field } = require('./load');
const { KINDS, BRIDGES, G, flood, route, doMove, cellAt, tollAt, kindAt, legCost, kindMap } = rules;

const sumOf = numbers => numbers.reduce((a, b) => a + b, 0);

test('ground costs: roads are cheap, woods dear, water closed unless the vehicle swims', () => {
    const cellOf = kind => kindMap.indexOf(kind);
    assert.ok(tollAt(KINDS.btr, cellOf(G.ROAD)) < tollAt(KINDS.btr, cellAt(field.x, field.z)));
    assert.ok(tollAt(KINDS.btr, cellOf(G.WOODS)) >= 3.5);
    assert.equal(tollAt(KINDS.t64, cellOf(G.WATER)), 0);
    assert.equal(tollAt(KINDS.btr, cellOf(G.WATER)), 3);
    assert.equal(tollAt(KINDS.uaSquad, cellOf(G.HOUSE)), 0);
    assert.equal(tollAt(KINDS.fpv, cellOf(G.HOUSE)), 1);
});

test('reach grows evenly in all directions for a drone and never passes the limit', () => {
    const state = scene([0, 'fpv', 502.5, 702.5]), reach = flood(state.units[0], 200, state);
    assert.equal(reach.cost[cellAt(502.5 + 150, 702.5)], 150);
    assert.ok(Math.abs(reach.cost[cellAt(502.5 - 90, 702.5 + 120)] - 150) < .01);
    assert.ok(reach.cost[cellAt(502.5 + 205, 702.5)] > 200);
});

test('a move costs the metres of its path, and what is left can be spent later', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 'ruSquad', 500, 60]), unit = state.units[0], before = unit.left;
    const events = doMove(state, unit, field.x + 60, field.z), pts = events[0].pts;
    const expected = sumOf(pts.slice(1).map((p, i) => legCost(KINDS.t64, pts[i], p)));
    assert.ok(Math.abs(before - unit.left - expected) < 1, 'pays for its path');
    assert.equal(unit.x, field.x + 60); assert.equal(unit.moved, 1);
    assert.ok(Math.abs(unit.face - Math.PI / 2) < .3, 'faces where it went');
    const left = unit.left;
    assert.ok(doMove(state, unit, field.x + 90, field.z)); assert.ok(unit.left < left);
});

test('a path never crosses closed ground, and a place out of reach means going as near as possible', () => {
    const state = scene([0, 't64', 497.5, 1002.5]), unit = state.units[0];
    const path = route(state, unit, flood(unit, unit.left, state), 497.5, 400);
    assert.ok(path.cost <= unit.left);
    for (let i = 1; i < path.pts.length; i++) assert.ok(legCost(KINDS.t64, path.pts[i - 1], path.pts[i]) < 1e8);
    assert.ok(path.z < 850);
});

test('units do not stop on top of each other', () => {
    const state = scene([0, 't64', field.x, field.z], [0, 'mtlb', field.x + 60, field.z]), [unit, other] = state.units;
    doMove(state, unit, other.x, other.z);
    assert.ok(rules.gap(unit, other) >= KINDS.t64.size + KINDS.mtlb.size);
});

test('an enemy tank holds a bridge', () => {
    const bridge = BRIDGES[1], state = scene([0, 't64', bridge.x, bridge.z + 45], [1, 't90', bridge.x, bridge.z, Math.PI]), [unit, enemy] = state.units, farBank = cellAt(bridge.x, bridge.z - 45);
    assert.equal(kindAt(bridge.x, bridge.z), G.BRIDGE);
    assert.ok(flood(unit, 300).cost[farBank] < 300, 'open without the enemy');
    assert.ok(flood(unit, 300, state).cost[farBank] > 300, 'closed with it');
    doMove(state, unit, bridge.x, bridge.z - 45);
    assert.ok(unit.z > enemy.z);
});

test('a move that uncovers an enemy stops there and says so', () => {
    const state = scene([0, 'uaSquad', field.x, field.z - 5], [1, 'ruSquad', field.x + 200, field.z - 5]), [unit, enemy] = state.units;
    state.smokes.push({ x: field.x + 100, z: field.z - 5, r: 16, t: 2 });
    assert.ok(!rules.seen(state, 0, enemy), 'smoke hides it at first');
    const events = doMove(state, unit, field.x, field.z + 100);
    assert.ok(events.revealed); assert.ok(rules.seen(state, 0, enemy));
    assert.equal(events[1].text, 'Contact!'); assert.ok(unit.z < field.z + 60, 'stops short');
});

test('illegal moves are refused and change nothing', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 200, field.z]), [unit, enemy] = state.units;
    const refused = (what, act) => { const before = JSON.stringify(state); assert.equal(act(), null, what); assert.equal(JSON.stringify(state), before, what + ' changes nothing'); };
    refused('not its turn', () => doMove(state, enemy, field.x + 150, field.z));
    refused('not a number', () => doMove(state, unit, NaN, field.z));
    refused('missing place', () => doMove(state, unit));
    refused('text', () => doMove(state, unit, '300', field.z));
    refused('off the map', () => doMove(state, unit, -5, field.z));
    refused('already there', () => doMove(state, unit, unit.x, unit.z));
    refused('a unit from another battle', () => doMove(state, copy(unit), field.x + 50, field.z));
    unit.left = 2; refused('no metres left', () => doMove(state, unit, field.x + 50, field.z));
    unit.left = 300; state.over = { winner: 0, why: 'goal' }; refused('battle over', () => doMove(state, unit, field.x + 50, field.z));
});
