const test = require('node:test'), assert = require('node:assert/strict'), fs = require('fs'), path = require('path');
const { rules, ROOT, FILES } = require('./load');
const { MW, MH, GX, GZ, G, HOUSES, BRIDGES, ROADS, RIVER_W, kindMap, highMap, riverD, lineD, kindAt } = rules;

test('both sides get the same ground, turned halfway round', () => {
    const last = GX * GZ - 1;
    for (let cell = 0; cell <= last; cell++) assert.equal(kindMap[cell], kindMap[last - cell], 'cell ' + cell);
    for (let i = 0; i < highMap.length; i++) assert.ok(Math.abs(highMap[i] - highMap[highMap.length - 1 - i]) < 1e-3);
});

test('no building overlaps water, a road or a bridge', () => {
    for (const [cx, cz, halfWidth, halfLength, turn] of HOUSES) for (let a = -1; a <= 1; a += .125) for (let b = -1; b <= 1; b += .125) {
        const x = cx + a * halfWidth * Math.cos(turn) - b * halfLength * Math.sin(turn), z = cz + a * halfWidth * Math.sin(turn) + b * halfLength * Math.cos(turn), name = `house at ${cx}, ${cz}`;
        assert.ok(x > 0 && x < MW && z > 0 && z < MH, name + ' is on the map');
        assert.ok(riverD(x, z) > RIVER_W, name + ' is dry');
        assert.ok(!BRIDGES.some(bridge => Math.abs(x - bridge.x) < 8 && Math.abs(z - bridge.z) < 36), name + ' is off the bridge');
        assert.ok(!ROADS.some(road => lineD(x, z, road) < 6), name + ' is off the road');
    }
});

test('starting places are on cell centres, so turning them round changes nothing', () => {
    for (const force of [...Object.values(rules.FORCES), ...Object.values(rules.REINFORCEMENTS)]) for (const [kind, x, z] of force) { assert.equal(x % 5, 2.5, kind); assert.equal(z % 5, 2.5, kind); }
});

test('every bridge crosses the water', () => {
    for (const bridge of BRIDGES) { assert.equal(kindAt(bridge.x, bridge.z), G.BRIDGE); assert.equal(kindAt(bridge.x + 20, bridge.z + 8), G.WATER); }
});

test('the core has no browser, drawing or timing code, and only the default seed is truly random', () => {
    for (const file of FILES.filter(f => f.startsWith('bf/'))) {
        const code = fs.readFileSync(path.join(ROOT, file), 'utf8').replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, '');
        assert.doesNotMatch(code, /\b(document|window|THREE|localStorage|setTimeout|requestAnimationFrame|Date|performance)\b/, file);
        assert.equal((code.match(/Math\.random/g) || []).length, /turns\.js|campaign\.js/.test(file) ? 1 : 0, file);
    }
});
