// Computer against itself on the 3D rules:  node tests/battle3d.js 40
const fs = require('fs'), vm = require('vm'), path = require('path'), R = path.join(__dirname, '..');
vm.runInNewContext(['game.js', 'bf/data.js', 'bf/sim.js'].map(f => fs.readFileSync(path.join(R, f), 'utf8')).join('\n') + `
for (const k in KINDS) if (!KINDS[k].info) throw new Error('no card for ' + k);
for (let j = 0; j < GZ; j += 3) for (let i = 0; i < GX; i += 3) { const x = (i + .5) * CELL, z = (j + .5) * CELL; if (rawKind(x, z) !== rawKind(MW - x, MH - z)) odd++; }
const T0 = Date.now(), use = {}; let slow = 0;
for (let g = 0; g < N; g++) { const s = newBattle(g % 2 ? 'UA' : 'RU'); while (!s.over) { let ev, n = 0; const t = Date.now(); while ((ev = aiStep(s))) { if (++n > 60) throw new Error('stuck'); for (const e of ev) if (e.t === 'shot' && !e.quick || e.t === 'smoke') use[e.k + ' ' + e.w] = (use[e.k + ' ' + e.w] || 0) + 1;
  for (const u of s.units) { if (!(u.x >= 0 && u.x <= MW && u.z >= 0 && u.z <= MH)) throw new Error('off map'); if (!KINDS[u.k].air && !tollAt(KINDS[u.k], cellAt(u.x, u.z))) throw new Error(u.k + ' standing in ' + GROUND_NAME[kindAt(u.x, u.z)]); if (u.left < 0 || !alive(u)) throw new Error('bad unit'); } } slow = Math.max(slow, Date.now() - t); endSide(s); }
  won[s.sides[s.over.winner]]++; first += !s.over.winner; why[s.over.why] = (why[s.over.why] || 0) + 1; turns += s.turn; }
print('Ukraine', won.UA, 'Russia', won.RU, 'first player', first, 'turns', (turns / N).toFixed(1), JSON.stringify(why), 'slowest turn', slow + ' ms', 'uneven ground', odd); print(JSON.stringify(use));`,
    { print: console.log, N: +process.argv[2] || 40, won: { UA: 0, RU: 0 }, why: {}, first: 0, turns: 0, odd: 0 });
