const test = require('node:test'), assert = require('node:assert/strict'), fs = require('fs'), path = require('path');
const { rules, ROOT, FILES } = require('./load');
const { MW, MH, GX, GZ, G, MAPS, KINDS, MISSIONS, PROP_KINDS, GROUND_NAME, TOLL, RIVER_W, useMap, riverD, lineD, kindAt, insideHouse, cellAt, flood, lineUp } = rules;

/** Runs a check on every map, with its name in front of any complaint. */
const onEveryMap = check => { for (const id of Object.keys(MAPS)) { useMap(id); try { check(MAPS[id].shapes, id); } catch (error) { error.message = `${id}: ${error.message}`; throw error; } } useMap('river'); };

test('both sides get the same ground, turned halfway round', () => onEveryMap(() => {
    const { kindMap, highMap, tallMap } = rules, last = GX * GZ - 1;
    for (let cell = 0; cell <= last; cell++) { assert.equal(kindMap[cell], kindMap[last - cell], `cell ${cell % GX}, ${cell / GX | 0}`); assert.equal(tallMap[cell], tallMap[last - cell]); }
    for (let i = 0; i < highMap.length; i++) assert.ok(Math.abs(highMap[i] - highMap[highMap.length - 1 - i]) < 1e-3);
}));

test('no building overlaps water, a road, a trench, a bridge or another building', () => onEveryMap(({ HOUSES, BRIDGES, ROADS, TRENCHES }) => {
    HOUSES.forEach((house, i) => {
        const [cx, cz, halfWidth, halfLength, turn] = house, name = `house at ${cx.toFixed()}, ${cz.toFixed()}`;
        for (let a = -1; a <= 1; a += .125) for (let b = -1; b <= 1; b += .125) {
            const x = cx + a * halfWidth * Math.cos(turn) - b * halfLength * Math.sin(turn), z = cz + a * halfWidth * Math.sin(turn) + b * halfLength * Math.cos(turn);
            assert.ok(x > 0 && x < MW && z > 0 && z < MH, name + ' is on the map');
            assert.ok(riverD(x, z) > RIVER_W, name + ' is dry');
            assert.ok(!BRIDGES.some(bridge => Math.abs(x - bridge.x) < 8 && Math.abs(z - bridge.z) < 36), name + ' is off the bridge');
            assert.ok(!ROADS.some(road => lineD(x, z, road) < 6), name + ' is off the road');
            assert.ok(!TRENCHES.some(trench => lineD(x, z, trench) < 5), name + ' is off the trench');
            HOUSES.forEach((other, k) => assert.ok(k === i || !insideHouse(x, z, other), `${name} is clear of the one at ${other[0].toFixed()}, ${other[1].toFixed()}`));
        }
    });
}));

test('things that lie about stand free, and never close a road', () => onEveryMap(({ PROPS, HOUSES, TRENCHES }) => {
    for (const { k, x, z } of PROPS) {
        const name = `${k} at ${x}, ${z}`;
        assert.ok(PROP_KINDS[k], name); assert.ok(x % 5 && z % 5, name + ' lies on the line between two cells');
        assert.ok(!HOUSES.some(([cx, cz, w, l, turn]) => insideHouse(x, z, [cx, cz, w + .5, l + .5, turn])), name + ' is not in a building');
        assert.ok(!TRENCHES.some(trench => lineD(x, z, trench) < 4.5), name + ' is not in a trench'); assert.ok(riverD(x, z) > RIVER_W, name);
    }
}));

test('starting places are on cell centres, so turning them round changes nothing', () => onEveryMap(() => {
    for (const side of ['UA', 'RU']) for (const [kind, x, z] of lineUp([...rules.FORCES[side], ...rules.REINFORCEMENTS[side]])) { assert.equal(x % 5, 2.5, kind); assert.equal(z % 5, 2.5, kind); }
}));

test('there is room to start on every map, and every way of moving leads to the goal', () => onEveryMap((shapes, id) => {
    const goals = [MAPS[id].goal, ...MISSIONS.filter(mission => mission.map === id).map(mission => mission.goal)];
    for (const kind of ['t64', 'bohdana', 'uaSquad']) {
        const [[, x, z]] = lineUp([kind]), reach = flood({ id: 1, k: kind, side: 0, x, z }, 6000, { units: [] });
        for (const { x: gx, z: gz, n, r } of goals) {
            let isReached = false;
            for (let dx = -r / 2; dx <= r / 2; dx += 5) for (let dz = -r / 2; dz <= r / 2; dz += 5) isReached ||= reach.cost[cellAt(gx + dx, gz + dz)] < 6000;
            assert.ok(isReached, `${kind} cannot get to ${n}`);
        }
    }
}));

test('no open ground is walled in', () => onEveryMap(() => {
    const [[, x, z]] = lineUp(['uaSquad']), reach = flood({ id: 1, k: 'uaSquad', side: 0, x, z }, 20000, { units: [] }), { kindMap } = rules;
    const lost = [...kindMap].filter((under, cell) => TOLL.foot[under] && reach.cost[cell] > 20000 && !(under === G.BRIDGE)).length;
    assert.ok(lost < 40, lost + ' cells cannot be reached');
}));

test('every bridge crosses the water', () => {
    for (const bridge of rules.BRIDGES) { assert.equal(kindAt(bridge.x, bridge.z), G.BRIDGE); assert.equal(kindAt(bridge.x + 20, bridge.z + 8), G.WATER); }
});

test('every kind of ground has a name and a cost, and every map says what it looks like', () => {
    for (const under of Object.values(G)) { assert.ok(GROUND_NAME[under]); for (const costs of Object.values(TOLL)) assert.ok(costs[under] >= 0); }
    for (const { n, text, goal } of Object.values(MAPS)) assert.ok(n && text.length > 60 && goal.n);
});

test('changing maps back and forth gives the same map', () => {
    useMap('river'); const before = rules.kindMap; useMap('town'); assert.notEqual(rules.kindMap, before); useMap('river'); assert.equal(rules.kindMap, before);
});

test('the core has no browser, drawing or timing code, and only the default seed is truly random', () => {
    for (const file of FILES.filter(f => f.startsWith('bf/'))) {
        const code = fs.readFileSync(path.join(ROOT, file), 'utf8').replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, '');
        assert.doesNotMatch(code, /\b(document|window|THREE|localStorage|setTimeout|requestAnimationFrame|Date|performance)\b/, file);
        assert.equal((code.match(/Math\.random/g) || []).length, /turns\.js|campaign\.js/.test(file) ? 1 : 0, file);
    }
});
