const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy } = require('./load');
const { MAPS, KINDS, MH, MW, G, HOME_DEPTH, FLANK_ROOM, SHAPES, useMap, kindAt, gap, newBattle, applyOrder, replay, active, isHome, isOnFlank, flankOf, flankers, whyNoPlace, nearestPlace, whyNoBoarding, doMove, aiStep } = rules;

const seeds = Array.from({ length: 12 }, (_, i) => i + 1);
const open = (map, seed = 1, faction = 'UA') => { const state = newBattle(faction, seed, 'full', null, map); assert.ok(applyOrder(state, { do: 'setup' })); return state; };
const own = (state, kind) => state.units.find(unit => unit.side === 0 && unit.k === kind);
const place = (state, unit, x, z) => applyOrder(state, { do: 'place', unit: unit.id, x, z });
/** Puts a unit as near to a point as it may start. */
const placeNear = (state, unit, x, z) => { const spot = nearestPlace(state, unit, x, z); assert.ok(spot, `${unit.k} finds no place near ${x}, ${z}`); return place(state, unit, spot.x, spot.z); };

test('every battle starts with both sides in their own eighth of the map, apart from the enemy\'s flank', () => {
    for (const map in MAPS) for (const seed of seeds) for (const unit of newBattle('UA', seed, 'full', null, map).units) {
        assert.ok(isHome(unit.side, unit.x, unit.z) || unit.side === 1 && gap(flankOf(1), unit) < flankOf(1).r + 15, `${map}: ${unit.k} at ${unit.x}, ${unit.z}`);
    }
    assert.equal(HOME_DEPTH, MH / 8);
});

test('the enemy flanks in some battles, only with squads, and only on maps with a flank', () => {
    for (const map in MAPS) {
        const counts = Array.from({ length: 30 }, (_, seed) => { const state = newBattle('UA', seed + 1, 'full', null, map); return state.units.filter(unit => unit.side && !isHome(1, unit.x, unit.z)); });
        assert.ok(counts.flat().every(unit => unit.men), map);
        assert.ok(Math.max(...counts.map(list => list.length)) <= FLANK_ROOM, map);
        assert.equal(counts.some(list => list.length), Boolean(MAPS[map].flank), map);
        if (MAPS[map].flank) assert.ok(counts.some(list => !list.length), `${map}: it should not come every time`);
    }
});

test('a flank lies on the own half, out of sight of the enemy\'s start, with room for two vehicles', () => {
    for (const map in MAPS) {
        if (!MAPS[map].flank) continue;
        const state = open(map), { x, z } = flankOf(0);
        assert.ok(z > MH / 2 + 150 && z < MH - HOME_DEPTH, map);
        for (const kind of ['t64', 'bradley']) assert.ok(placeNear(state, own(state, kind), x, z), map);
        assert.equal(flankers(state, 0).length, 2);
        for (const foe of state.units.filter(unit => unit.side && isHome(1, unit.x, unit.z))) for (const mine of flankers(state, 0)) assert.ok(!rules.spotsFrom(state, foe, foe.x, foe.z, mine) || KINDS[foe.k].air, `${map}: ${foe.k} sees the flank at once`);
    }
});

test('nothing but placing is allowed during set-up, and it opens only at the very start', () => {
    const state = open('river'), tank = own(state, 't64'), before = copy(state);
    assert.equal(active(state).length, 0);
    assert.equal(applyOrder(state, { do: 'move', unit: tank.id, x: tank.x, z: tank.z - 50 }), null);
    assert.equal(applyOrder(state, { do: 'fire', unit: tank.id, weapon: KINDS.t64.weapons[0].id, x: 500, z: 700 }), null);
    assert.equal(applyOrder(state, { do: 'end' }), null);
    assert.equal(applyOrder(state, { do: 'setup' }), null);
    assert.equal(aiStep(state), null, 'the computer waits too');
    assert.equal(place(state, state.units.find(unit => unit.side === 1), 500, 1300), null, 'not the enemy\'s units');
    assert.deepEqual(copy(state), before);

    const begun = newBattle('UA', 1);
    applyOrder(begun, { do: 'end' });
    assert.equal(applyOrder(begun, { do: 'setup' }), null, 'too late');
    assert.equal(place(begun, own(begun, 't64'), 500, 1300), null);
});

test('units stay inside the area, off each other, and off ground they cannot stand on', () => {
    const state = open('village'), tank = own(state, 't64'), carrier = own(state, 'mtlb'), { x, z } = flankOf(0);
    assert.match(whyNoPlace(state, tank, 500, MH - HOME_DEPTH - 5), /Outside/);
    assert.match(whyNoPlace(state, tank, 500, 60), /Outside/);
    assert.match(whyNoPlace(state, tank, NaN, 60), /Off the map/);
    assert.match(whyNoPlace(state, tank, carrier.x + 1, carrier.z), /Too close/);
    for (const kind of ['bohdana', 'fpv', 'leleka']) assert.match(whyNoPlace(state, own(state, kind), x, z), /Only squads and vehicles/);
    placeNear(state, tank, x, z); placeNear(state, carrier, x, z);
    assert.match(whyNoPlace(state, own(state, 'uaSquad'), x, z), /Only 2 units/);
    const spot = nearestPlace(state, carrier, x, z);
    assert.ok(spot && place(state, carrier, spot.x, spot.z), 'one that is there already may move about');
    placeNear(state, tank, 500, 1300);
    assert.ok(nearestPlace(state, own(state, 'uaSquad'), x, z), 'and leaving makes room again');
});

test('a squad takes any shape and boards a vehicle for free, and gets out again', () => {
    const state = open('river'), squad = own(state, 'uaSquad'), carrier = own(state, 'mtlb');
    for (const shape in SHAPES) assert.ok(applyOrder(state, { do: 'form', unit: squad.id, shape }), shape);
    assert.equal(squad.left, KINDS.uaSquad.move);
    assert.equal(whyNoBoarding(state, squad, carrier), '');
    assert.ok(applyOrder(state, { do: 'board', unit: squad.id, carrier: carrier.id }));
    assert.deepEqual([carrier.riders.length, state.units.includes(squad)], [1, false]);
    placeNear(state, carrier, 300, 1300);
    assert.ok(applyOrder(state, { do: 'unload', unit: carrier.id, x: carrier.x + 12, z: carrier.z }));
    assert.ok(state.units.includes(squad) && gap(squad, carrier) < 30);
    assert.ok(applyOrder(state, { do: 'board', unit: squad.id, carrier: carrier.id }));
    applyOrder(state, { do: 'begin' });
    assert.ok(!state.order.some(entry => entry.id === squad.id), 'riders have no turn of their own');
});

test('a battle with a set-up phase plays on, and replays to the same end', () => {
    for (const map of ['river', 'treelines']) {
        const state = open(map, 5), flank = flankOf(0) || { x: 300, z: 1300 };
        for (const kind of ['t64', 'bradley']) placeNear(state, own(state, kind), flank.x, flank.z);
        assert.ok(applyOrder(state, { do: 'begin' }));
        assert.equal(applyOrder(state, { do: 'begin' }), null);
        assert.equal(state.order.length, state.units.length);
        assert.ok(active(state).length && active(state).every(unit => unit.left === KINDS[unit.k].move));
        rules.useMap(map);
        for (let i = 0; i < 6 && !state.over; i++) { while (aiStep(state)); applyOrder(state, { do: 'end' }); }
        assert.deepEqual(copy(replay('UA', 5, copy(state.orders), 'full', null, map)), copy(state));
    }
});
