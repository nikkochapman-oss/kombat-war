// Rules checks, then the computer against itself on the 3D rules:  node tests/battle3d.js 40
const fs = require('fs'), vm = require('vm'), path = require('path'), R = path.join(__dirname, '..');
const read = f => fs.readFileSync(path.join(R, f), 'utf8');

function checks() {
    const ok = (yes, what) => { if (!yes) throw new Error('rule broken: ' + what); passed++; }, near = (a, b, what) => ok(Math.abs(a - b) < .01, what + ' (' + a + ')');
    const weapon = (k, id) => KINDS[k].weapons.find(w => w.id === id), count = (n, f) => { let c = 0; for (let i = 0; i < n; i++) c += !!f(); return c; };
    // an empty battle with the given units, all of side 0 free to act: [side, kind, x, z, face]
    const scene = (...list) => { const s = newBattle('UA'); s.units = []; for (const [side, k, x, z, face = 0] of list) addUnit(s, side, k, x, z).face = face; s.order = s.units.map(u => ({ id: u.id, side: u.side, score: 0, why: [] })).sort((a, b) => a.side - b.side); s.at = 0; s.side = 0; return s; };
    // open, flat stretch with nothing in the way
    const F = (() => { for (let z = 100; z < 1300; z += 10) for (let x = 100; x < 750; x += 10) { let good = 1; for (let d = -20; d <= 220 && good; d += 5) for (const q of [-30, 0, 30]) if (kindAt(x + d, z + q) !== G.FIELD) good = 0; if (good && clear({ smokes: [] }, { x, z }, 2, { x: x + 200, z }, 1)) return { x, z }; } })();
    ok(F, 'the map has open ground');

    // map
    for (let j = 0; j < GZ; j += 3) for (let i = 0; i < GX; i += 3) { const x = (i + .5) * CELL, z = (j + .5) * CELL; ok(rawKind(x, z) === rawKind(MW - x, MH - z), 'same ground for both sides at ' + x + ',' + z); }
    for (const [x, z, w, l, t] of HOUSES) for (let a = -1; a <= 1; a += .125) for (let b = -1; b <= 1; b += .125) { const X = x + a * w * Math.cos(t) - b * l * Math.sin(t), Z = z + a * w * Math.sin(t) + b * l * Math.cos(t); ok(riverD(X, Z) > RIVER_W && !BRIDGES.some(b => Math.abs(X - b.x) < 8 && Math.abs(Z - b.z) < 36) && !ROADS.some(r => lineD(X, Z, r) < 6), 'house at ' + x + ',' + z + ' stands clear of water, road and bridge'); }

    // armour side
    for (const face of [0, 1, 2.5, -2, 6]) { const s = scene([0, 't64', 0, 0], [1, 't90', F.x + 100, F.z, face]), [u, t] = s.units, ap = weapon('t64', 'ap'); for (const [turn, side] of [[0, 'front'], [.8, 'front'], [1.57, 'side'], [-1.57, 'side'], [3.14, 'rear'], [-2.5, 'rear']]) { u.x = t.x + Math.sin(face + turn) * 90; u.z = t.z - Math.cos(face + turn) * 90; ok(plateOf(u, t, ap)[1] === side, 'hit from ' + turn + ' is ' + side); } ok(plateOf(u, t, weapon('uaSquad', 'nlaw'))[1] === 'roof', 'NLAW strikes the roof'); }
    { const w = weapon('t64', 'ap'), A = KINDS.t90.armour, d = A.slice(0, 3).map(a => hullHit(w, a)); ok(d[0] < d[1] && d[1] < d[2] && d[0] < 30, 'T-90M tough in front, weak behind'); ok(hullHit(weapon('t64', 'heat'), 16) > hullHit(w, 16), 'HEAT beats darts on thin armour'); }

    // blast rings, walls and trenches
    const m67 = weapon('uaSquad', 'frag'); ok(m67.blast.join() === '5,10,15', 'M67 rings'); near(ringDamage(m67.blast, 5), 1, 'M67 lethal to 5 m'); near(ringDamage(m67.blast, 10), .45, 'M67 severe to 10 m'); ok(ringDamage(m67.blast, 14.9) > .05 && ringDamage(m67.blast, 15.1) === 0, 'M67 ends at 15 m');
    { const s = scene([1, 'ruSquad', F.x, F.z]), t = s.units[0]; t.men.forEach((m, i) => { m.x = [0, 4.9, 9, 14, 16, 40][i]; m.z = 0; }); explode(s, m67, F.x, F.z, []); ok(t.men[0].hp <= 0 && t.men[1].hp <= 0, 'everyone inside the lethal ring in the open falls'); ok(t.men[2].hp > 0 && t.men[2].hp < 60 && t.men[3].hp > 70 && t.men[3].hp < 100 && t.men[4].hp === 100, 'damage fades with distance'); }
    { const T = TRENCHES[0], x = (T[0][0] + T[1][0]) / 2, z = (T[0][1] + T[1][1]) / 2, s = scene([1, 'ruSquad', x, z]), t = s.units[0]; near(coverOf(s, t), .6, 'trench cover'); near(coverOf(s, t, weapon('t90', 'he')), .3, 'airburst halves trench cover'); t.men.forEach(m => m.x = m.z = 0); ok(blastOn(s, m67, x, z, t)[0] < 60, 'a trench softens a blast'); }
    { const [x, z, w] = HOUSES[0], s = scene([1, 'ruSquad', x + w + 9, z]), t = s.units[0]; t.men.forEach(m => m.x = m.z = 0); ok(blastOn(s, weapon('bohdana', 'he155'), x - w - 6, z, t)[0] < 20, 'a building stops a blast'); }

    // sight and smoke
    { const s = scene([0, 't64', F.x, F.z], [1, 't90', F.x + 200, F.z, Math.PI]), [u, t] = s.units, ap = weapon('t64', 'ap'); ok(seen(s, 0, t) && !whyNoShot(s, u, ap, t), 'clear shot over open ground'); s.smokes.push({ x: F.x + 100, z: F.z, r: 16, t: 2 }); ok(!seen(s, 0, t) && whyNoShot(s, u, ap, t), 'smoke blocks sight'); endSide(s); endSide(s); ok(s.turn === 2 && s.smokes.length === 1, 'smoke outlasts the round it was fired in'); while (s.turn < 3) endSide(s); ok(!s.smokes.length, 'smoke clears'); }
    { const [x, z, w] = HOUSES[0]; ok(!clear({ smokes: [] }, { x: x - w - 15, z }, 2, { x: x + w + 15, z }, 2), 'a building blocks sight'); }

    // ammunition, actions, howitzer
    { const s = scene([0, 't64', F.x, F.z], [1, 't90', F.x + 200, F.z, Math.PI]), [u, t] = s.units, w = weapon('t64', 'atgm'); ok(doFire(s, u, w, t) && u.ammo.atgm === 1 && !u.main && u.bonus === 1, 'a missile costs one round and the action'); ok(doFire(s, u, w, t) === null && u.ammo.atgm === 1, 'no second main shot'); u.main = 1; u.ammo.atgm = 0; ok(whyNoWeapon(s, u, w) === 'None left', 'ammunition runs out'); }
    { const s = scene([0, 'bohdana', F.x, F.z]), u = s.units[0]; u.moved = 1; ok(whyNoWeapon(s, u, weapon('bohdana', 'he155')), 'howitzer cannot fire after moving'); }

    // movement points and a held bridge
    { const s = scene([0, 't64', F.x, F.z], [1, 'ruSquad', 500, 60]), u = s.units[0], ev = doMove(s, u, F.x + 60, F.z); ok(ev && u.left < 245 && u.left > 200 && u.moved, 'moving spends metres'); const l = u.left; ok(doMove(s, u, F.x + 90, F.z) && u.left < l, 'left-over metres can be spent'); }
    { const B = BRIDGES[1], s = scene([0, 't64', B.x, B.z + 45], [1, 't90', B.x, B.z, Math.PI]), [u, t] = s.units, far = cellAt(B.x, B.z - 45); ok(flood(u, 300).cost[far] < 300, 'an empty bridge can be crossed'); ok(flood(u, 300, s).cost[far] > 300, 'an enemy tank holds the bridge'); doMove(s, u, B.x, B.z - 45, flood(u, 300)); ok(u.z > t.z + 6, 'no driving through an enemy, even with an old reach map'); }

    // turn order
    { const s = scene([0, 't64', F.x, F.z], [0, 'mtlb', F.x, F.z + 30], [1, 'ruSquad', F.x + 200, F.z], [1, 'bohdana', 500, 60]), [a, b, c] = s.units; ok(active(s).length === 2 && isActive(s, a) && isActive(s, b) && !isActive(s, c), 'neighbours act together'); ok(doMove(s, c, c.x + 20, c.z) === null && doFire(s, c, weapon('ruSquad', 'rifle'), a) === null, 'others must wait'); a.left = 0; a.loud = 1; c.left = 0; ok(endSide(s).length === 0 && s.side === 1 && c.left === KINDS.ruSquad.move && a.left === 0 && a.loud === 1, 'only the group that starts is refreshed'); const e = endSide(s); ok(e.length === 1 && e[0].t === 'round' && s.turn === 2 && s.at === 0 && s.order.length === 4, 'a new round rolls a new order'); ok(s.order.every((o, i) => !i || s.order[i - 1].score >= o.score), 'order runs high to low'); ok(s.order.find(o => o.id === a.id).why.includes('Eyes on +4'), 'seeing an enemy helps'); ok(s.side === s.order[0].side, 'side follows the group'); }
    { const s = scene([0, 't64', F.x, F.z], [1, 't90', F.x + 200, F.z], [1, 'ruSquad', 500, 60]); s.order = [0, 1, 2].map(i => ({ id: s.units[i].id, side: +(i > 0), score: 0, why: [] })); s.units.splice(1, 2, s.units[2]); s.order = [s.order[0], s.order[1], { ...s.order[0] }, s.order[2]]; endSide(s); ok(active(s).length > 0, 'a group of the dead is skipped'); }
    { const s = scene([0, 'ruSquad', F.x + 200, F.z], [1, 't90', F.x, F.z]), u = s.units[0]; u.loud = 1; s.smokes = []; const r = readiness(s, u); ok(r.score >= 7 - 0 && r.why.includes('Eyes on +4'), 'a squad that sees the tank is ready'); }

    // plain data, so undo and saving are safe
    { const s = newBattle('RU'); for (let i = 0; i < 25 && !s.over; i++) if (!aiStep(s)) endSide(s); const t = JSON.parse(JSON.stringify(s)); ok(same(s, t), 'state is plain data'); ok(active(t).length === active(s).length, 'a restored battle plays on'); }
}
const same = (a, b) => a === b || a && b && typeof a === 'object' && typeof b === 'object' && Object.keys(a).length === Object.keys(b).length && Object.keys(a).every(k => same(a[k], b[k]));

function battles() {
    const add = (o, k, n = 1) => { o[k] = (o[k] || 0) + n; }, use = {}, why = {}, won = { UA: 0, RU: 0 }, steps = []; let bottom = 0, turns = 0, groups = 0;
    for (let g = 0; g < N; g++) {
        const s = newBattle(g % 2 ? 'UA' : 'RU');
        while (!s.over) {
            if (!active(s).length || active(s).some(u => u.side !== s.side)) throw new Error('bad group'); groups++;
            for (let n = 0; ; n++) {
                const t = performance.now(), ev = aiStep(s); steps.push(performance.now() - t); if (!ev) break; if (n > 60) throw new Error('stuck');
                const shot = ev.find(e => e.t === 'shot'), smoke = ev.find(e => e.t === 'smoke'); if (shot) add(use, shot.k + ' ' + shot.w); if (smoke) add(use, (s.units.find(u => u.id === smoke.id) || {}).k + ' smoke');
                for (const u of s.units) { if (!(u.x >= 0 && u.x <= MW && u.z >= 0 && u.z <= MH)) throw new Error('off map'); if (!KINDS[u.k].air && !tollAt(KINDS[u.k], cellAt(u.x, u.z))) throw new Error(u.k + ' standing in ' + GROUND_NAME[kindAt(u.x, u.z)]); if (u.left < 0 || !alive(u) || Object.values(u.ammo).some(n => n < 0)) throw new Error('bad unit'); }
            }
            endSide(s);
        }
        won[s.sides[s.over.winner]]++; bottom += !s.over.winner; add(why, s.over.why); turns += s.turn;
    }
    steps.sort((a, b) => a - b);
    print('Ukraine', won.UA, 'Russia', won.RU, 'bottom side', bottom, 'rounds', (turns / N).toFixed(1), 'groups a round', (groups / turns).toFixed(1), JSON.stringify(why), 'slowest step', steps.at(-1).toFixed(0) + ' ms');
    print(Object.entries(use).sort().map(e => e.join(' ')).join(', '));
}
vm.runInNewContext(['game.js', 'bf/data.js', 'bf/sim.js'].map(read).join('\n') + `
for (const k in KINDS) if (!KINDS[k].info) throw new Error('no card for ' + k);
const same = ${same}; let passed = 0; (${checks})(); print(passed, 'checks passed'); (${battles})();`, { print: console.log, performance, N: process.argv[2] === undefined ? 40 : +process.argv[2] });
