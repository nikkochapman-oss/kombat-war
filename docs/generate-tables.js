// Writes the unit, weapon, starting force and map tables in docs/RULES.md from the game's own data.
//   node docs/generate-tables.js           update the tables
//   node docs/generate-tables.js --check   fail if they are out of date
const fs = require('fs'), path = require('path');
const { rules } = require('../tests/core/load');
const { KINDS, FORCES, REINFORCEMENTS } = rules, FILE = path.join(__dirname, 'RULES.md');

const row = cells => `| ${cells.join(' | ')} |`;
const table = (head, rows) => [row(head), row(head.map(() => '---')), ...rows.map(row)].join('\n');
const yes = value => value ? 'yes' : '';
const plain = value => value === undefined || value === 0 ? '' : String(value);
const name = kind => kind.info.name;

const units = table(
    ['id', 'Name', 'Side', 'hp', 'Armour front / side / rear / roof', 'move', 'drive', 'swims', 'seats', 'sight', 'radar', 'high', 'sense', 'eye', 'size'],
    Object.entries(KINDS).map(([id, k]) => [id, name(k), k.side, k.inf ? `${k.men} men x 100` : k.hp, [...k.armour].join(' / '), k.move, k.drive, yes(k.swims), plain(k.seats), k.sight, plain(k.radar), yes(k.high), `${k.sense} (${k.senseNote})`, k.eye, k.size]));

const FLAGS = { area: 'area', arc: 'arc', top: 'top', still: 'still', suicide: 'suicide', dart: 'dart', flat: 'flat', airburst: 'airburst', antiAir: 'antiAir', airOnly: 'airOnly', quiet: 'quiet' };
const weapons = table(
    ['Unit', 'id', 'Name', 'slot', 'range', 'min', 'need', 'acc', 'shots', 'dmg', 'pen', 'blast', 'scatter', 'ammo', 'Flags'],
    Object.entries(KINDS).flatMap(([id, k]) => k.weapons.map(w => [
        id, w.id, w.n, w.slot, w.suicide ? 'metres left' : w.range, plain(w.min), w.need, plain(w.acc), w.perMan ? `${w.perMan} per man` : plain(w.shots), plain(w.dmg), plain(w.pen),
        w.blast ? [...w.blast].join(' / ') : '', plain(w.scatter), w.ammo || 'no limit',
        [...Object.keys(FLAGS).filter(f => w[f]), w.setup ? `setup ${w.setup}` : '', w.icon === 'mg' ? 'mg' : '', w.clouds ? `clouds ${w.clouds}, radius ${w.cloudR}${w.throwTo ? `, thrown ${w.throwTo}` : ''}` : ''].filter(Boolean).join(', '),
    ])));

const forces = table(['Side', 'Unit', 'x', 'z', 'Battle'], Object.keys(FORCES).flatMap(side =>
    [...FORCES[side].map(unit => [side, ...unit, 'both']), ...REINFORCEMENTS[side].map(unit => [side, ...unit, 'full only'])]));

const list = shapes => shapes.map(shape => JSON.stringify(shape, (key, v) => typeof v === 'number' ? +v.toFixed(3) : v)).join('<br>');
const map = table(['Shape', 'Values'], [
    ['WOODS [x, z, radius x, radius z]', list(rules.WOODS)], ['LINES (tree lines) [x, z] points', list(rules.LINES)], ['TRENCHES [x, z] points', list(rules.TRENCHES)],
    ['MUD [x, z, radius x, radius z]', list(rules.MUD)], ['HILLS [x, z, radius, height]', list(rules.HILLS)], ['HOUSES [x, z, half width, half length, turn, storeys]', list(rules.HOUSES)],
    ['BRIDGES', list(rules.BRIDGES)], ['ROADS other than the main road [x, z] points', list(rules.ROADS.slice(1))],
]);

let text = fs.readFileSync(FILE, 'utf8');
for (const [key, value] of Object.entries({ units, weapons, forces, map })) {
    const from = `<!-- table:${key} -->`, to = `<!-- end:${key} -->`, start = text.indexOf(from), end = text.indexOf(to);
    if (start < 0 || end < 0) throw new Error('RULES.md has no place for the table ' + key);
    text = text.slice(0, start + from.length) + '\n' + value + '\n' + text.slice(end);
}
if (process.argv.includes('--check')) {
    if (text !== fs.readFileSync(FILE, 'utf8')) { console.error('docs/RULES.md is out of date: run node docs/generate-tables.js'); process.exit(1); }
} else fs.writeFileSync(FILE, text);
