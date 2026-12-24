const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, scene, field, weapon, selfPlay } = require('./load');
const { KINDS, GOAL, GOAL_WIN, TRENCHES, active, isActive, endSide, rollOrder, readiness, doMove, doFire, aiStep, newBattle, applyOrder, replay, check } = rules;

const endRound = state => { const { turn } = state; while (state.turn === turn && !state.over) endSide(state); };

test('initiative: sensors, a d4, and what the unit can see', () => {
    const state = scene([0, 't64', field.x, field.z], [0, 'bohdana', field.x, 1390], [1, 't90', field.x + 200, field.z]), [tank, gun, enemy] = state.units;
    for (let i = 0; i < 30; i++) {
        const { score, why } = readiness(state, tank), roll = +why.find(w => w.startsWith('Roll')).slice(6);
        assert.ok(roll >= 1 && roll <= 4); assert.ok(why.includes('Eyes on +4')); assert.ok(why.includes('Sensors +' + KINDS.t64.sense));
        assert.equal(score, why.reduce((sum, w) => sum + +w.split(' ').at(-1).replace('\u2212', '-'), 0));
    }
    assert.ok(readiness(state, gun).why.includes('Shared spot +2'));
    state.smokes.push({ x: tank.x, z: tank.z, r: 10, t: 2 });
    assert.ok(readiness(state, tank).why.includes('In smoke \u22122'));
    assert.ok(!readiness(state, enemy).why.includes('Eyes on +4'));
});

test('a unit watched by an enemy that nobody has found is surprised', () => {
    const [[ax, az], [bx, bz]] = TRENCHES[0], x = (ax + bx) / 2, z = (az + bz) / 2, state = scene([1, 'ruSquad', x, z], [0, 'bohdana', x, z]), [squad, gun] = state.units;
    const spot = [140, 160, 180, 200].flatMap(r => [0, 1, 2, 3, 4, 5].map(a => ({ x: x + Math.cos(a) * r, z: z + Math.sin(a) * r }))).find(p => rules.kindAt(p.x, p.z) === rules.G.FIELD && rules.clear(state, squad, 1.7, p, 2));
    Object.assign(gun, spot);
    assert.ok(readiness(state, gun).why.includes('Surprised \u22124'));
});

test('the order runs high to low, neighbours of one side act together, and the others must wait', () => {
    const state = scene([0, 't64', field.x, field.z], [0, 'mtlb', field.x, field.z + 30], [1, 'ruSquad', field.x + 200, field.z], [1, 'bohdana', 500, 60]), [a, b, c] = state.units;
    assert.equal(active(state).length, 2); assert.ok(isActive(state, a) && isActive(state, b) && !isActive(state, c));
    rollOrder(state);
    assert.ok(state.order.every((entry, i) => !i || state.order[i - 1].score >= entry.score)); assert.equal(state.side, state.order[0].side);
});

test('a unit is refreshed when its own group starts, not before', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 'ruSquad', field.x + 200, field.z]), [tank, squad] = state.units;
    Object.assign(tank, { left: 0, main: 0, loud: 1 }); Object.assign(squad, { left: 0, main: 0, loud: 1 });
    assert.equal(endSide(state).length, 0);
    assert.equal(state.side, 1); assert.deepEqual([squad.left, squad.main, squad.loud], [KINDS.ruSquad.move, 1, 0]); assert.deepEqual([tank.left, tank.main, tank.loud], [0, 0, 1]);
    const events = endSide(state);
    assert.deepEqual(copy(events), [{ t: 'round' }]); assert.equal(state.turn, 2); assert.equal(state.at, 0);
});

test('a group whose units are all dead is skipped', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 'ghoul', field.x + 200, field.z], [0, 'mtlb', field.x, field.z + 30], [1, 't90', 500, 60]);
    state.order = state.units.map(u => ({ id: u.id, side: u.side, score: 0, why: [] }));
    state.units.splice(1, 1);
    endSide(state);
    assert.equal(active(state)[0].k, 'mtlb');
});

test('holding the bridge alone wins; sharing it does not count', () => {
    const state = scene([0, 't64', GOAL.x, GOAL.z + 20], [1, 't90', 500, 60]);
    endRound(state); assert.deepEqual(copy(state.hold), [1, 0]);
    Object.assign(state.units[1], { x: GOAL.x, z: GOAL.z - 20 }); endRound(state); assert.deepEqual(copy(state.hold), [1, 0]);
    Object.assign(state.units[1], { x: 500, z: 60 });
    while (!state.over) endRound(state);
    assert.deepEqual(copy(state.over), { winner: 0, why: 'goal' }); assert.equal(state.hold[0], GOAL_WIN);
});

test('losing every ground unit loses the battle, drones or not; time runs out after 25 rounds', () => {
    const state = scene([0, 'fpv', 500, 1300], [1, 't90', 500, 60]);
    check(state); assert.deepEqual(copy(state.over), { winner: 1, why: 'wiped' });
    const slow = scene([0, 't64', 500, 1300], [1, 't90', 500, 60]);
    slow.units[1].hp = 40;
    while (!slow.over) endRound(slow);
    assert.deepEqual(copy(slow.over), { winner: 0, why: 'time' }); assert.equal(slow.turn, 26);
    const before = JSON.stringify(slow);
    assert.equal(endSide(slow).length, 0); assert.equal(aiStep(slow), null); assert.equal(JSON.stringify(slow), before, 'nothing happens after the end');
});

test('a battle saved and loaded in the middle plays on exactly the same', () => {
    const state = newBattle('RU', 99);
    for (let i = 0; i < 40 && !state.over; i++) if (!aiStep(state)) endSide(state);
    const loaded = copy(state);
    assert.deepEqual(copy(loaded), copy(state));
    for (const battle of [state, loaded]) while (!battle.over) { while (aiStep(battle)); endSide(battle); }
    assert.equal(JSON.stringify(loaded), JSON.stringify(state));
});

test('the same seed and orders give an identical final state', () => {
    for (const [faction, seed] of [['UA', 1], ['RU', 2], ['UA', 4294967295]]) {
        const played = selfPlay(faction, seed);
        const again = replay(faction, seed, copy(played.orders));
        assert.equal(JSON.stringify(again), JSON.stringify(played));
        assert.ok(played.over && played.orders.length > 20);
    }
    assert.notEqual(JSON.stringify(selfPlay('UA', 1)), JSON.stringify(selfPlay('UA', 2)));
});

test('the dice are the published mulberry32 sequence', () => {
    const state = { rng: 1 }, numbers = [1, 2, 3].map(() => Math.floor(rules.random(state) * 4294967296));
    assert.deepEqual(numbers, [2693262067, 11749833, 2265367787]);
});

test('broken orders are refused', () => {
    const state = scene([0, 't64', field.x, field.z], [1, 't90', field.x + 200, field.z]), before = JSON.stringify(state), id = state.units[0].id;
    for (const order of [null, {}, { do: 'move', unit: 999, x: 5, z: 5 }, { do: 'move', unit: id }, { do: 'fire', unit: id, weapon: 'nuke', target: state.units[1].id }, { do: 'fire', unit: id, weapon: 'ap', target: 999 }, { do: 'dance', unit: id }]) assert.equal(applyOrder(state, order), null);
    assert.equal(JSON.stringify(state), before);
});

test('the computer only gives legal orders and always finishes its turn', () => {
    const { MW, MH, tollAt, cellAt, alive } = rules;
    for (let seed = 1; seed <= 6; seed++) selfPlay(seed % 2 ? 'UA' : 'RU', seed, state => {
        for (const u of state.units) {
            assert.ok(u.x >= 0 && u.x <= MW && u.z >= 0 && u.z <= MH && u.left >= 0 && alive(u));
            assert.ok(KINDS[u.k].air || tollAt(KINDS[u.k], cellAt(u.x, u.z)), u.k + ' stands on ground it can use');
            assert.ok(Object.values(u.ammo).every(n => n >= 0));
        }
    });
});
