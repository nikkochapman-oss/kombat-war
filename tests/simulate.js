// Plays the computer against itself to check rules and balance:  node tests/simulate.js 200
const fs = require('fs'), vm = require('vm'), path = require('path');
const src = ['game.js', 'engine.js'].map(f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8')).join('\n');
const N = +process.argv[2] || 100;
vm.runInNewContext(src + `
if (LIST) DEFS.forEach(d => print([d.name.padEnd(26), d.sides.join('/').padEnd(6), d.role.padEnd(7), 'cost', d.cost, 'move', d.move, 'range', d.min + '-' + d.range, 'sight', d.sight].join(' ')));
for (const map of MAPS) {
  if (map.half.some(r => r.length !== W)) throw new Error('bad map row ' + map.id);
  const r = { first: 0, UA: 0, RU: 0, turns: 0, why: {} }, buys = {};
  for (let i = 0; i < N; i++) {
    const s = newGame(i % 2 ? 'UA' : 'RU', map.id, 'normal');
    while (!s.over) {
      let ev, n = 0;
      while ((ev = aiStep(s))) {
        if (++n > 80) throw new Error('turn never ends');
        ev.forEach(e => { if (e.t === 'spawn') { const d = defOf(unitAt(s, e.x, e.y)).role; buys[d] = (buys[d] || 0) + 1; } if (e.big && e.t === 'fire') buys.strike = (buys.strike || 0) + 1; });
        const seen = new Set();
        for (const u of s.units) {
          const k = u.x + ',' + u.y;
          if (seen.has(k)) throw new Error('two units on ' + k);
          if (!passable(s, defOf(u), u.x, u.y)) throw new Error(defOf(u).name + ' on bad ground');
          if (u.hp <= 0) throw new Error('dead unit left on board');
          seen.add(k);
        }
        if (s.cp.some(c => c < 0)) throw new Error('negative supply');
      }
      aiFinish(s); endTurn(s);
    }
    if (s.over.winner === 0) r.first++;
    r[s.factions[s.over.winner]]++; r.turns += s.turn; r.why[s.over.why] = (r.why[s.over.why] || 0) + 1;
  }
  print(map.name, '| first player', Math.round(100 * r.first / N) + '%', '| Ukraine', Math.round(100 * r.UA / N) + '%', '| Russia', Math.round(100 * r.RU / N) + '%', '| avg turns', (r.turns / N).toFixed(1), JSON.stringify(r.why), JSON.stringify(buys));
}`, { print: console.log, N, LIST: process.argv.includes('--list'), console });
