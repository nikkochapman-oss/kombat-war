// Balance check: the computer against itself.  node tests/battle3d.js [battles = 40] [first seed = 1] [full | skirmish] [map]
// The rules themselves are tested in tests/core:  node --test tests/core/*.test.js
const { selfPlay, rules } = require('./core/load');
const battles = +process.argv[2] || 40, firstSeed = +process.argv[3] || 1, size = process.argv[4] || 'full', map = process.argv[5] || 'river';

const wins = { UA: 0, RU: 0 }, reasons = {}, weapons = {}, losses = {}, times = [];
const add = (table, key) => { table[key] = (table[key] || 0) + 1; };
const list = table => Object.entries(table).sort().map(([key, n]) => `${key} ${n}`).join(', ');
let bottomWins = 0, rounds = 0, last = 0;

function record(state, events) {
    times.push(performance.now() - last);
    const used = events.find(e => e.t === 'shot') || events.find(e => e.t === 'smoke'); // one per order, however many rounds it fires
    if (used) add(weapons, used.t === 'smoke' ? `${state.units.find(u => u.id === used.id).k} smoke` : `${used.k} ${used.w}`);
    for (const event of events) if (event.t === 'dead') add(losses, event.k);
    last = performance.now();
}

for (let i = 0; i < battles; i++) {
    last = performance.now();
    const end = selfPlay(i % 2 ? 'UA' : 'RU', firstSeed + i, record, size, map), { winner, why } = end.over;
    wins[end.sides[winner]]++; bottomWins += winner === 0; add(reasons, `${end.sides[winner]} ${why}`); rounds += end.turn;
}

const percent = n => `${(n / battles * 100).toFixed(1)}%`;
times.sort((a, b) => a - b);
console.log(`${battles} battles: Ukraine ${percent(wins.UA)}, Russia ${percent(wins.RU)}, bottom side ${percent(bottomWins)}, ${(rounds / battles).toFixed(1)} rounds each`);
console.log(`Computer's orders: 99% under ${times[times.length * .99 | 0].toFixed(0)} ms, slowest ${times.at(-1).toFixed(0)} ms`);
console.log('Ended by: ' + list(reasons)); console.log('Orders to fire: ' + list(weapons)); console.log('Losses: ' + list(losses));
