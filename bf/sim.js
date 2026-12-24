// Kombat-War 3D test — battlefield and rules, no drawing. The map is the same for both sides when turned halfway round.
const MW = 1000, MH = 1400, CELL = 5, GX = MW / CELL, GZ = MH / CELL, GOAL = { x: 500, z: 700, r: 75 }, GOAL_WIN = 5;
const mid = (v, a, b) => Math.max(a, Math.min(b, v)), gap = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const flip = ([x, z, ...r]) => [MW - x, MH - z, ...r], both = L => [...L, ...L.map(flip)];

// ── THE GROUND ──
const RIVER_W = 17;
const riverZ = x => 700 + (x - 500) * .42 + 55 * Math.sin((x - 500) / 135);
const BRIDGES = [500, 190, 810].map(x => ({ x, z: riverZ(x) }));
const roadX = z => 500 + 80 * Math.sin((z - 700) / 175);
const ROADS = (() => {
    const main = []; for (let z = 0; z <= MH; z += 20) main.push([roadX(z), z]);
    const west = [[190, 575], [185, 640], [200, 740], [235, 850], [300, 960], [380, 1040], [roadX(1080), 1080]], lane = [[roadX(1080), 1080], [640, 1050], [760, 1040], [880, 1080], [1000, 1090]], up = [[190, 575], [180, 480], [130, 380], [60, 300], [0, 280]];
    const F = L => L.map(p => flip(p)); return [main, west, F(west), lane, F(lane), up, F(up)];
})();
const WOODS = both([[250, 1130, 95, 60], [130, 980, 70, 95], [820, 1190, 110, 65], [330, 830, 60, 45], [690, 860, 62, 48], [900, 930, 60, 50], [90, 760, 55, 60], [470, 960, 34, 26], [560, 1290, 45, 26]]);
const LINES = [[[420, 1160], [700, 1175]], [[60, 1240], [330, 1265]], [[700, 960], [840, 985]], [[575, 850], [640, 940]]].flatMap(l => [l, l.map(p => flip(p))]);
const TRENCHES = [[[360, 905], [400, 890], [430, 900], [470, 885]], [[590, 1000], [625, 985], [660, 1000]]].flatMap(l => [l, l.map(p => flip(p))]);
const MUD = both([[440, 790, 55, 30], [280, 700, 50, 34], [740, 1110, 48, 34], [620, 800, 36, 24], [380, 1000, 40, 26]]);
// x, z, width, length, turn, storeys
const HOUSES = both([[455, 745, 13, 9, .3, 1], [503, 769, 10, 15, .2, 1], [432, 778, 9, 13, .1, 1], [569, 801, 14, 10, -.2, 2], [440, 710, 10, 12, .5, 1], [521, 803, 11, 9, 0, 1], [608, 744, 9, 12, .4, 1], [585, 718, 10, 10, .1, 2], [338, 969, 14, 10, .6, 1], [340, 1028, 9, 9, .6, 1], [800, 1020, 18, 11, .1, 1], [835, 1010, 9, 12, .1, 1], [650, 1025, 12, 9, -.1, 1]]);
const HILLS = both([[180, 1090, 130, 14], [860, 1090, 150, 17], [600, 1160, 120, 7], [400, 900, 110, 8], [760, 880, 90, 11], [60, 880, 110, 12]]);
const segD = (px, pz, a, b) => { const dx = b[0] - a[0], dz = b[1] - a[1], t = mid(((px - a[0]) * dx + (pz - a[1]) * dz) / (dx * dx + dz * dz), 0, 1); return Math.hypot(px - a[0] - dx * t, pz - a[1] - dz * t); };
const lineD = (x, z, L) => { let d = 1e9; for (let i = 1; i < L.length; i++) d = Math.min(d, segD(x, z, L[i - 1], L[i])); return d; };
const inOval = (x, z, [a, b, r, s]) => { const w = 1 + .13 * Math.cos(Math.atan2(z - b, x - a) * 6 + Math.min(a, MW - a)); return ((x - a) / (r * w)) ** 2 + ((z - b) / (s * w)) ** 2; };
const riverD = (x, z) => Math.abs(z - riverZ(x)) * .87;
function rawHeight(x, z) {
    let h = 6 + 1.6 * Math.cos((x - 500) / 61) * Math.cos((z - 700) / 83) + 1.1 * Math.cos((x - 500 + (z - 700) * .7) / 37);
    for (const [a, b, r, k] of HILLS) h += k * Math.exp(-((x - a) ** 2 + (z - b) ** 2) / (r * r));
    const d = riverD(x, z), k = mid((d - RIVER_W) / 60, 0, 1), s = k * k * (3 - 2 * k);
    return (2.2 + (h - 2.2) * s) - (d < RIVER_W + 4 ? 3.4 * mid((RIVER_W + 4 - d) / 8, 0, 1) : 0);
}
// kinds of ground: 0 field 1 mud 2 woods 3 trench 4 road 5 bridge 6 water 7 building
const G = { FIELD: 0, MUD: 1, WOODS: 2, TRENCH: 3, ROAD: 4, BRIDGE: 5, WATER: 6, HOUSE: 7 };
const GROUND_NAME = ['open field', 'mud', 'woods', 'a trench', 'road', 'a bridge', 'water', 'a building'];
function rawKind(x, z) {
    for (const [a, b, w, l, t] of HOUSES) { const dx = x - a, dz = z - b, c = Math.cos(t), s = Math.sin(t); if (Math.abs(dx * c + dz * s) < w && Math.abs(-dx * s + dz * c) < l) return G.HOUSE; }
    const wet = riverD(x, z) < RIVER_W;
    for (const b of BRIDGES) if (Math.abs(x - b.x) < 8 && Math.abs(z - b.z) < 36) return G.BRIDGE;
    if (wet) return G.WATER;
    for (const r of ROADS) if (lineD(x, z, r) < 6) return G.ROAD;
    for (const t of TRENCHES) if (lineD(x, z, t) < 4) return G.TRENCH;
    for (const w of WOODS) if (inOval(x, z, w) < 1) return G.WOODS;
    for (const l of LINES) if (lineD(x, z, l) < 7) return G.WOODS;
    for (const m of MUD) if (inOval(x, z, m) < 1) return G.MUD;
    return G.FIELD;
}
const kindMap = new Uint8Array(GX * GZ), highMap = new Float32Array((GX + 1) * (GZ + 1)), steep = new Float32Array(GX * GZ);
for (let j = 0; j <= GZ; j++) for (let i = 0; i <= GX; i++) highMap[j * (GX + 1) + i] = rawHeight(i * CELL, j * CELL);
const ground = (x, z) => { x = mid(x / CELL, 0, GX - .001); z = mid(z / CELL, 0, GZ - .001); const i = x | 0, j = z | 0, u = x - i, v = z - j, k = j * (GX + 1) + i, a = highMap; return (a[k] * (1 - u) + a[k + 1] * u) * (1 - v) + (a[k + GX + 1] * (1 - u) + a[k + GX + 2] * u) * v; };
for (let j = 0; j < GZ; j++) for (let i = 0; i < GX; i++) { const x = (i + .5) * CELL, z = (j + .5) * CELL; kindMap[j * GX + i] = rawKind(x, z); steep[j * GX + i] = Math.hypot(ground(x + 5, z) - ground(x - 5, z), ground(x, z + 5) - ground(x, z - 5)) / 10; }
const cellAt = (x, z) => (mid(z / CELL | 0, 0, GZ - 1)) * GX + mid(x / CELL | 0, 0, GX - 1);
const kindAt = (x, z) => kindMap[cellAt(x, z)];
const surface = (x, z) => { const k = kindAt(x, z); return k === G.BRIDGE ? 3.6 : k === G.WATER ? 1.2 : ground(x, z); };

// ── MOVEMENT ── cost of one metre by [field, mud, woods, trench, road, bridge, water, building]
const TOLL = { track: [1, 1.5, 2.4, 1.6, .7, .7, 0, 0], wheel: [1.2, 2.8, 3.5, 3, .5, .5, 0, 0], foot: [1, 1.5, 1.25, 1, .9, .9, 0, 0], air: [1, 1, 1, 1, 1, 1, 1, 1] };
const tollKey = K => K.air ? 'air' : K.drive + (K.swims ? '+' : ''), TOLLS = {}; // worked out once per kind of drive, 0 = no way through
for (const k in KINDS) { const K = KINDS[k], key = tollKey(K); if (!TOLLS[key]) TOLLS[key] = Float32Array.from(kindMap, (g, c) => K.air ? 1 : g === G.WATER && K.swims ? 3 : TOLL[K.drive][g] * (1 + steep[c] * (K.drive === 'foot' ? 1 : 1.8))); }
const tollAt = (K, c) => TOLLS[tollKey(K)][c];
const DIRS = [[1, 0, 1], [-1, 0, 1], [0, 1, 1], [0, -1, 1], [1, 1, 1.414], [1, -1, 1.414], [-1, 1, 1.414], [-1, -1, 1.414], [2, 1, 2.236], [2, -1, 2.236], [-2, 1, 2.236], [-2, -1, 2.236], [1, 2, 2.236], [1, -2, 2.236], [-1, 2, 2.236], [-1, -2, 2.236]];
function flood(u, limit, s) { // how far this unit can get, as a smooth field of metres spent. Pass s so that enemies in sight block the way
    const K = KINDS[u.k], cost = new Float32Array(GX * GZ).fill(1e9), from = new Int32Array(GX * GZ).fill(-1), start = cellAt(u.x, u.z); let toll = TOLLS[tollKey(K)];
    if (K.air) { // nothing slows a drone, so it is simply the distance
        const x0 = start % GX, z0 = start / GX | 0, R = Math.ceil(limit / CELL);
        for (let j = Math.max(0, z0 - R); j <= Math.min(GZ - 1, z0 + R); j++) for (let i = Math.max(0, x0 - R); i <= Math.min(GX - 1, x0 + R); i++) { const v = Math.hypot(i - x0, j - z0) * CELL; if (v <= limit) { cost[j * GX + i] = v; from[j * GX + i] = start; } }
        cost[start] = 0; from[start] = -1; return { cost, from, start, limit, toll };
    }
    if (s) for (const t of s.units) { // no driving through an enemy: one tank can hold a bridge
        const r = (KINDS[t.k].size + K.size) * .9; if (t.side === u.side || KINDS[t.k].air || gap(t, u) > limit * 2 + r || !seen(s, u.side, t)) continue; if (toll === TOLLS[tollKey(K)]) toll = toll.slice();
        for (let z = t.z - r; z <= t.z + r; z += 2) for (let x = t.x - r; x <= t.x + r; x += 2) { const c = cellAt(x, z); if (c !== start && Math.hypot((c % GX + .5) * CELL - t.x, ((c / GX | 0) + .5) * CELL - t.z) < r) toll[c] = 0; }
    }
    const bins = [[start]]; cost[start] = 0;
    for (let b = 0; b < bins.length; b++) { const L = bins[b]; if (!L) continue; for (let q = 0; q < L.length; q++) {
        const c = L[q], here = cost[c]; if ((here / 2 | 0) !== b) continue; const i = c % GX, j = c / GX | 0, tc = toll[c] || 1;
        for (let m = 0; m < 16; m++) {
            const D = DIRS[m], di = D[0], dj = D[1], w = D[2], a = i + di, d = j + dj; if (a < 0 || d < 0 || a >= GX || d >= GZ) continue; const n = d * GX + a, tn = toll[n]; if (!tn) continue;
            const v = here + w * CELL * (tc + tn) / 2; if (v > limit || v >= cost[n] - .01) continue;
            if (m > 7 ? !toll[(j + (dj / 2 | 0)) * GX + i + (di / 2 | 0)] || !toll[(j + Math.sign(dj)) * GX + i + Math.sign(di)] : m > 3 && (!toll[j * GX + a] || !toll[d * GX + i])) continue; // no cutting corners
            cost[n] = v; from[n] = c; const k = v / 2 | 0; if (bins[k]) bins[k].push(n); else bins[k] = [n];
        } } }
    return { cost, from, start, limit, toll };
}
function legCost(K, a, b, toll = TOLLS[tollKey(K)]) { const dx = b[0] - a[0], dz = b[1] - a[1], d = Math.hypot(dx, dz), n = Math.max(1, Math.ceil(d / 2.5)); let s = 0; for (let i = 0; i < n; i++) { const t = (i + .5) / n, c = toll[cellAt(a[0] + dx * t, a[1] + dz * t)]; if (!c) return 1e9; s += c; } return s * d / n; }
const crowded = (s, u, x, z) => s.units.some(o => o !== u && !KINDS[o.k].air === !KINDS[u.k].air && Math.hypot(o.x - x, o.z - z) < KINDS[o.k].size + KINDS[u.k].size);
function route(s, u, F, x, z) { // nearest spot to (x, z) it can afford, and a straightened path there
    const K = KINDS[u.k]; let best = -1, bd = 1e9; const c0 = cellAt(x, z);
    if (F.cost[c0] <= F.limit && !crowded(s, u, x, z)) best = c0;
    else for (let c = 0; c < F.cost.length; c++) if (F.cost[c] <= F.limit) { const X = (c % GX + .5) * CELL, Z = ((c / GX | 0) + .5) * CELL, d = (X - x) ** 2 + (Z - z) ** 2; if (d < bd && !crowded(s, u, X, Z)) { bd = d; best = c; } }
    if (best < 0) return null;
    const cells = []; for (let c = best; c >= 0; c = F.from[c]) cells.unshift(c);
    const pts = cells.map(c => [(c % GX + .5) * CELL, ((c / GX | 0) + .5) * CELL]); pts[0] = [u.x, u.z]; if (best === c0 && pts.length > 1) pts[pts.length - 1] = [x, z];
    const out = [pts[0]], sum = [0]; let i = 0, total = 0; for (let k = 1; k < pts.length; k++) sum.push(sum[k - 1] + legCost(K, pts[k - 1], pts[k], F.toll));
    while (i < pts.length - 1) { // the longest straight leg that costs no more than the winding one
        let j = Math.min(pts.length - 1, i + 60), c = 1e9;
        for (; j > i + 1; j--) { c = legCost(K, pts[i], pts[j], F.toll); if (c < 1e8 && c <= (sum[j] - sum[i]) * 1.02 + .5) break; }
        if (j === i + 1) c = sum[j] - sum[i]; if (c > 1e8) c = F.cost[cells[j]] - F.cost[cells[i]]; total += c; out.push(pts[j]); i = j;
    }
    if (out.length < 2 || Math.hypot(out.at(-1)[0] - u.x, out.at(-1)[1] - u.z) < 1.5) return null;
    return { pts: out, cost: Math.min(total, F.limit), x: out.at(-1)[0], z: out.at(-1)[1] };
}

// ── SIGHT ──
function clear(s, a, ha, b, hb) { // can a straight line pass between two points?
    const dx = b.x - a.x, dz = b.z - a.z, d = Math.hypot(dx, dz), n = Math.max(1, Math.ceil(d / 6)), ya = surface(a.x, a.z) + ha, yb = surface(b.x, b.z) + hb; let leaves = 0;
    if (s.smokes.length && Math.min(ya, yb) < 25) for (const c of s.smokes) if (d && segD(c.x, c.z, [a.x, a.z], [b.x, b.z]) < c.r * .85) return false;
    for (let i = 1; i < n; i++) {
        const t = i / n, x = (a.x + dx * t) / CELL, z = (a.z + dz * t) / CELL, y = ya + (yb - ya) * t, I = Math.max(0, Math.min(GX - 1, x | 0)), J = Math.max(0, Math.min(GZ - 1, z | 0)), u = x - I, v = z - J, k = J * (GX + 1) + I, m = k + GX + 1;
        const g = (highMap[k] * (1 - u) + highMap[k + 1] * u) * (1 - v) + (highMap[m] * (1 - u) + highMap[m + 1] * u) * v; if (y < g - .3) return false;
        if (y < g + 9) { const kind = kindMap[J * GX + I]; if (kind === G.HOUSE && y < g + 8) return false; if (kind === G.WOODS && (leaves += d / n) > 32) return false; }
    }
    return true;
}
const hides = u => { const k = kindAt(u.x, u.z), K = KINDS[u.k]; return !K.air && !u.loud && (k === G.WOODS ? (K.inf ? 90 : 160) : k === G.TRENCH && K.inf ? 130 : 0); };
function spotsFrom(s, o, x, z, t) { const K = KINDS[o.k], d = Math.hypot(t.x - x, t.z - z), h = hides(t), r = Math.min(K.sight * (KINDS[t.k].air ? .7 : 1), h || 1e9); return d <= r && clear(s, { x, z }, K.eye, t, KINDS[t.k].air ? 20 : KINDS[t.k].inf ? 1.3 : 2); }
let KNOWN = null; // while the computer weighs its options, the enemies it has already found
const seen = (s, side, t) => t.side === side || (KNOWN ? KNOWN.has(t) : s.units.some(o => o.side === side && spotsFrom(s, o, o.x, o.z, t)));

// ── UNITS AND TURNS ──
function newBattle(faction) {
    const s = { v: 1, sides: [faction, faction === 'UA' ? 'RU' : 'UA'], turn: 1, side: 0, units: [], smokes: [], scars: [], wrecks: [], hold: [0, 0], nid: 1, over: null, order: [], at: 0 };
    for (const side of [0, 1]) for (const [k, x, z] of FORCES[s.sides[side]]) addUnit(s, side, k, ...(side ? flip([x, z]) : [x, z]));
    rollOrder(s); startGroup(s); return s;
}
function addUnit(s, side, k, x, z) {
    const K = KINDS[k], u = { id: s.nid++, side, k, x, z, face: side ? Math.PI : 0, aim: 0, hp: K.hp, left: K.move, main: 1, bonus: 1, moved: 0, ammo: {} };
    if (K.inf) u.men = [[-6, -2], [-2, -6], [3, -4], [6, 1], [1, 3], [-4, 5]].map(([x, z]) => ({ x, z, hp: 100 }));
    K.weapons.forEach(w => { if (w.ammo) u.ammo[w.id] = w.ammo; }); s.units.push(u); return u;
}
function refresh(u) { u.left = KINDS[u.k].move; u.main = 1; u.bonus = 1; u.moved = 0; u.loud = 0; delete u.done; }
const alive = u => u.men ? u.men.filter(m => m.hp > 0).length : u.hp > 0 ? 1 : 0;
const health = u => u.men ? alive(u) / u.men.length : u.hp / KINDS[u.k].hp;
// Who acts when: whoever sees first acts first. Sensors + d4 + what the unit can see right now, rolled fresh every round.
function readiness(s, u) {
    const K = KINDS[u.k], foes = s.units.filter(t => t.side !== u.side), high = ground(u.x, u.z) > 13 && !K.air, why = ['Sensors +' + K.sense]; let score = K.sense; const add = (n, text) => { score += n; why.push(text + (n > 0 ? ' +' : ' \u2212') + Math.abs(n)); };
    add(1 + (Math.random() * 4 | 0), 'Roll');
    if (foes.some(t => spotsFrom(s, u, u.x, u.z, t))) add(4, 'Eyes on'); else if (foes.some(t => seen(s, u.side, t))) add(2, 'Shared spot');
    const watchers = foes.filter(t => spotsFrom(s, t, t.x, t.z, u)); if (watchers.length && !watchers.some(t => seen(s, u.side, t))) add(-4, 'Surprised');
    if (s.smokes.some(c => gap(c, u) < c.r + 8)) add(-2, 'In smoke'); if (high) add(1, 'High ground');
    return { id: u.id, side: u.side, score, why };
}
function rollOrder(s) { // s.order runs high to low; equal scores are settled by chance
    s.order = s.units.map(u => ({ e: readiness(s, u), tie: Math.random() })).sort((a, b) => b.e.score - a.e.score || b.tie - a.tie).map(o => o.e); s.at = 0; if (s.order.length) s.side = s.order[0].side; return s.order;
}
function groupEnd(s) { let i = s.at; while (i < s.order.length && s.order[i].side === s.order[s.at].side) i++; return i; } // neighbours on the same side act together
function active(s) { const out = [], end = groupEnd(s); for (let i = s.at; i < end; i++) { const u = s.units.find(u => u.id === s.order[i].id); if (u) out.push(u); } return out; }
const isActive = (s, u) => active(s).includes(u);
function startGroup(s) { if (s.order[s.at]) s.side = s.order[s.at].side; const L = active(s); L.forEach(refresh); return L.length; }
function endSide(s) { // ends the current group and starts the next one that still has someone in it
    if (s.over) return []; let round = false;
    for (;;) {
        s.at = groupEnd(s);
        if (s.at >= s.order.length) {
            round = true; s.turn++; s.smokes = s.smokes.filter(c => --c.t > 0);
            const here = [0, 1].map(k => s.units.some(u => u.side === k && !KINDS[u.k].air && gap(u, GOAL) < GOAL.r)); if (here[0] !== here[1]) s.hold[here[0] ? 0 : 1]++;
            check(s); if (s.over) break; rollOrder(s);
        }
        if (startGroup(s)) break;
    }
    return round ? [{ t: 'round' }] : [];
}
function check(s) { for (const k of [0, 1]) { if (!s.units.some(u => u.side === k && !KINDS[u.k].air)) s.over = { winner: 1 - k, why: 'wiped' }; else if (s.hold[k] >= GOAL_WIN) s.over = { winner: k, why: 'goal' }; } if (s.turn > 25 && !s.over) { const left = k => s.hold[k] * 100 + s.units.reduce((n, u) => n + (u.side === k ? health(u) : 0), 0); s.over = { winner: left(0) >= left(1) ? 0 : 1, why: 'time' }; } }
function doMove(s, u, x, z, F) {
    if (u.left < 3 || s.over || !isActive(s, u)) return null; const r = route(s, u, F || flood(u, u.left, s), x, z); if (!r) return null; const K = KINDS[u.k];
    const enemies = s.units.filter(t => t.side !== u.side), before = new Set(enemies.filter(t => seen(s, u.side, t)).map(t => t.id)), solid = K.air ? [] : enemies.filter(t => !KINDS[t.k].air), start = r.pts[0]; let pts = [start], halt = false, say = 'Contact!', good = null;
    // walk it: stop short if a new enemy comes into view, or if an enemy stands in the way
    for (let i = 1; i < r.pts.length && !halt; i++) {
        const [ax, az] = r.pts[i - 1], [bx, bz] = r.pts[i], d = Math.hypot(bx - ax, bz - az), n = Math.max(1, Math.ceil(d / 7.5));
        for (let q = 1; q <= n && !K.air; q++) {
            const px = ax + (bx - ax) * q / n, pz = az + (bz - az) * q / n, last = q === n && i === r.pts.length - 1, near = t => Math.hypot(t.x - px, t.z - pz);
            if (solid.some(t => near(t) < (KINDS[t.k].size + K.size) * .85 && near(t) < gap(t, u))) { if (!good) return null; pts = good; halt = true; say = 'Way blocked'; break; }
            const free = tollAt(K, cellAt(px, pz)) && !crowded(s, u, px, pz); if (free) good = [...pts, [px, pz]];
            if (free && !last && (q % 2 === 0 || q === n) && enemies.some(t => !before.has(t.id) && spotsFrom(s, u, px, pz, t))) { pts = good; halt = true; break; }
        }
        if (!halt) pts.push([bx, bz]);
    }
    let spent = r.cost; if (halt) { spent = 0; for (let i = 1; i < pts.length; i++) spent += legCost(K, pts[i - 1], pts[i]); spent = Math.min(spent, r.cost); }
    const e = pts.at(-1), p = pts.at(-2); u.x = e[0]; u.z = e[1]; u.face = Math.atan2(e[0] - p[0], p[1] - e[1]); u.left = Math.max(0, u.left - spent); u.moved = 1;
    const found = s.units.some(t => t.side !== u.side && !before.has(t.id) && seen(s, u.side, t)), ev = [{ t: 'move', id: u.id, pts }]; if (halt) ev.push({ t: 'say', id: u.id, text: say }); ev.revealed = found; return ev;
}

// ── FIRING ──
const reachOf = (u, w) => w.suicide ? u.left : w.range;
function whyNoWeapon(s, u, w) { if (!u[w.slot]) return w.slot === 'main' ? 'Action used' : 'Bonus action used'; if (w.ammo && !u.ammo[w.id]) return 'None left'; if (w.still && u.moved) return 'Can’t fire after moving'; return ''; }
function whyNoShot(s, u, w, p) { // p is a unit or a point
    const d = gap(u, p), unit = p.k !== undefined; if (d > reachOf(u, w) + .5) return w.suicide ? 'Too far to fly' : 'Out of range'; if (w.min && d < w.min) return 'Too close';
    if (!unit && !w.area) return 'Needs a target'; if (unit && !seen(s, u.side, p)) return 'Not in sight';
    if (unit && KINDS[p.k].air && (w.suicide || w.arc || w.icon !== 'mg' && w.shots === 1)) return 'Can’t hit a drone';
    if (w.need === 'los' && !clear(s, u, KINDS[u.k].eye, p, unit ? (KINDS[p.k].inf ? 1.3 : KINDS[p.k].air ? 20 : 2) : 1)) return 'Line of fire blocked'; return '';
}
function coverOf(s, t, w = {}) { const k = kindAt(t.x, t.z), K = KINDS[t.k]; if (K.air) return 0; if (K.inf) { let c = k === G.TRENCH ? (w.airburst ? .3 : .6) : k === G.WOODS ? .4 : 0; if (!c) for (const [a, b] of HOUSES) if (Math.hypot(a - t.x, b - t.z) < 26) c = .35; return c; } return k === G.WOODS ? .2 : 0; }
function plateOf(u, t, w) { const A = KINDS[t.k].armour; if (w.top) return [A[3], 'roof']; if (w.arc) return [A[3], 'roof']; const a = Math.abs(((Math.atan2(u.x - t.x, t.z - u.z) - t.face) % (2 * Math.PI) + 3 * Math.PI) % (2 * Math.PI) - Math.PI); return a < .9 ? [A[0], 'front'] : a < 2.3 ? [A[1], 'side'] : [A[2], 'rear']; }
const bite = (pen, arm) => pen <= arm * .7 ? .04 : mid(.35 + (pen - arm) / 60, .1, 1);
const hullHit = (w, arm) => w.dmg * bite(w.pen, arm) * (w.dart && arm < 20 ? .7 : 1); // a dart passes straight through thin armour and wrecks less inside
function hitChance(s, u, w, t) {
    const d = gap(u, t), far = w.flat ? 0 : .45 * Math.pow(d / reachOf(u, w), 1.6); let p = w.acc * (1 - far) * (1 - coverOf(s, t, w) * (w.flat ? .4 : 1));
    if (KINDS[t.k].air) p *= .45; if (KINDS[t.k].inf && w.shots === 1 && !w.blast) p *= .5;
    if (w.suicide) for (const o of s.units) if (o.side !== u.side && !KINDS[o.k].air && KINDS[o.k].weapons.some(q => q.icon === 'mg') && gap(o, t) < 130) p *= .92; // machine guns near the target
    return mid(p, .05, .95);
}
function ringDamage(R, d) { const [a, b, c] = R; return d <= a ? 1 : d <= b ? 1 - (d - a) / (b - a) * .55 : d <= c ? .45 - (d - b) / (c - b) * .37 : 0; }
function blastOn(s, w, x, z, t) { // damage to each soldier, or to a vehicle's hull
    const K = KINDS[t.k], P = { x, z }; if (K.air && !w.airburst || gap(P, t) > w.blast[2] + 9) return null; const wall = (X, Z) => { const n = Math.ceil(Math.hypot(X - x, Z - z) / 3); for (let i = 1; i < n; i++) if (kindAt(x + (X - x) * i / n, z + (Z - z) * i / n) === G.HOUSE) return .15; return 1; };
    if (t.men) { const c = 1 - coverOf(s, t, w) * .85; return t.men.map(m => { if (m.hp <= 0) return 0; const X = t.x + m.x, Z = t.z + m.z; return 100 * ringDamage(w.blast, Math.hypot(X - x, Z - z)) * wall(X, Z) * c; }); }
    const k = ringDamage(w.blast, Math.max(0, gap(P, t) - K.size * .6)); return k ? k * w.blast[0] * 3.2 * bite(w.blast[0] * 1.6, K.armour[3]) * wall(t.x, t.z) : 0;
}
function forecast(s, u, w, p) {
    const unit = p.k !== undefined, out = { why: whyNoWeapon(s, u, w) || whyNoShot(s, u, w, p), own: [], foes: [] }; if (w.clouds) return out;
    if (unit) { const K = KINDS[p.k]; out.p = hitChance(s, u, w, p); if (K.inf && !w.blast) out.men = Math.min(alive(p), (w.perMan ? alive(u) * w.perMan : w.shots) * out.p * (w.shots === 1 ? 1 : .8)); else if (!K.inf) { const [arm, side] = plateOf(u, p, w); out.plate = side; out.dmg = Math.min(p.hp, Math.round(hullHit(w, arm))); out.shots = w.shots || 1; } }
    if (w.blast) for (const t of s.units) { if (t.side !== u.side && !seen(s, u.side, t)) continue; if (t === u && w.suicide) continue; const b = blastOn(s, w, p.x, p.z, t); if (!b) continue; const n = t.men ? t.men.reduce((a, m, i) => a + (m.hp > 0 ? Math.min(1, b[i] / m.hp) : 0), 0) : b; if (n > .15) (t.side === u.side ? out.own : out.foes).push({ t, n: t.men ? n : Math.round(n) }); }
    return out;
}
function wound(s, t, amount, ev, man) { // amount for a vehicle; man index for a soldier
    if (t.men) { const m = t.men[man]; if (m.hp <= 0) return; m.hp -= amount; if (m.hp <= 0) ev.push({ t: 'down', id: t.id, man }); } else { t.hp -= amount; ev.push({ t: 'hurt', id: t.id, n: Math.round(amount), x: t.x, z: t.z }); }
    if (!alive(t) && s.units.includes(t)) { s.units.splice(s.units.indexOf(t), 1); if (!t.men && !KINDS[t.k].air) s.wrecks.push({ k: t.k, x: t.x, z: t.z, face: t.face }); ev.push({ t: 'dead', id: t.id, x: t.x, z: t.z, side: t.side, k: t.k }); }
}
function explode(s, w, x, z, ev) { ev.push({ t: 'blast', x, z, r: w.blast, air: w.airburst }); if (w.blast[0] > 2) { s.scars.push([x, z, w.blast[0] * .55]); if (s.scars.length > 40) s.scars.shift(); } for (const t of [...s.units]) { const b = blastOn(s, w, x, z, t); if (!b) continue; if (t.men) b.forEach((n, i) => n > 1 && s.units.includes(t) && wound(s, t, n >= 99 ? 100 : n * (.85 + Math.random() * .3), ev, i)); else if (b >= 1) wound(s, t, b, ev); } }
function doFire(s, u, w, p) {
    if (s.over || !isActive(s, u) || whyNoWeapon(s, u, w) || whyNoShot(s, u, w, p)) return null; const unit = p.k !== undefined, ev = [], K = KINDS[u.k];
    u[w.slot] = 0; if (w.ammo) u.ammo[w.id]--; u.loud = 1; u.aim = Math.atan2(p.x - u.x, u.z - p.z); const at = { x: p.x, z: p.z }, from = { x: u.x, z: u.z };
    if (w.clouds) { const a = u.aim, D = w.throwTo; for (let i = 0; i < w.clouds; i++) { const b = a + (i - (w.clouds - 1) / 2) * .55, c = D ? { x: u.x + Math.sin(b) * D, z: u.z - Math.cos(b) * D } : at; s.smokes.push({ ...c, r: w.cloudR, t: 2 }); ev.push({ t: 'smoke', id: u.id, from, ...c, r: w.cloudR, arc: w.arc }); } return ev; }
    const chance = unit ? hitChance(s, u, w, p) : 1;
    if (w.suicide) s.units.splice(s.units.indexOf(u), 1);
    const n = w.perMan ? Math.round(alive(u) * w.perMan) : w.shots, men = unit && p.men;
    for (let i = 0; i < n; i++) {
        if (unit && !s.units.includes(p)) break; let hit = Math.random() < chance, x = at.x, z = at.z;
        if (unit && men && !w.blast) { const L = p.men.map((m, i) => m.hp > 0 ? i : -1).filter(i => i >= 0), m = L[Math.random() * L.length | 0]; x += p.men[m].x; z += p.men[m].z; if (!hit) { x += Math.random() * 10 - 5; z += Math.random() * 10 - 5; } ev.push({ t: 'shot', id: u.id, k: u.k, w: w.id, icon: w.icon, from, x, z, hit, quick: n > 2 }); if (hit) wound(s, p, 70 + Math.random() * 70, ev, m); continue; }
        if (!hit || w.scatter && !unit) { const r = (w.scatter || 9) * (hit && w.flat ? .3 : .35 + Math.random() * .65), a = Math.random() * 7; x += Math.cos(a) * r; z += Math.sin(a) * r; }
        if (w.suicide && !hit && Math.random() < .5) { x = u.x + (at.x - u.x) * .8; z = u.z + (at.z - u.z) * .8; ev.push({ t: 'shot', id: u.id, k: u.k, w: w.id, icon: w.icon, from, x, z, hit, suicide: 1, shotDown: 1 }); break; }
        ev.push({ t: 'shot', id: u.id, k: u.k, w: w.id, icon: w.icon, from, x, z, hit: hit && unit, arc: w.arc, suicide: w.suicide, quick: n > 2 });
        if (unit && hit && !men) { const [arm] = plateOf(u, p, w), k = bite(w.pen, arm); wound(s, p, hullHit(w, arm) * (.85 + Math.random() * .3), ev); if (k < .06) ev.push({ t: 'say', x: p.x, z: p.z, text: 'Bounced' }); } else if (unit && !hit) ev.push({ t: 'say', x, z, text: 'Missed' });
        if (w.blast) explode(s, w, x, z, ev);
    }
    check(s); return ev;
}

// ── COMPUTER COMMANDER ── one action per call, null when done
const WORTH = { t64: 10, t90: 11, btr: 7, mtlb: 5, bohdana: 9, fpv: 2.5, ghoul: 2.5, lancet: 3.5, uaSquad: 5, ruSquad: 5 };
function valueOf(s, u, w, p) {
    const f = forecast(s, u, w, p); if (f.why) return -1; let v = 0; const share = (t, n) => (t.men ? n / 6 : n / KINDS[t.k].hp * (n >= t.hp ? 1.6 : 1)) * WORTH[t.k];
    if (f.dmg) v += f.p * share(p, Math.min(p.hp, f.dmg * f.shots)); if (f.men) v += share(p, f.men);
    for (const { t, n } of f.foes) if (!(t === p && f.dmg)) v += share(t, n) * (w.scatter > 10 ? .55 : f.p || .9); for (const { t, n } of f.own) v -= 2 * share(t, n);
    if (w.suicide) v -= WORTH[u.k] * .5; if (w.ammo) v -= .25; return v;
}
function bestShot(s, u, slot, foes) { // best weapon and target from where it stands
    let b = null; const K = KINDS[u.k], open = foes.map(t => clear(s, u, K.eye, t, KINDS[t.k].inf ? 1.3 : KINDS[t.k].air ? 20 : 2));
    for (const w of K.weapons) {
        if (w.slot !== slot || w.clouds || whyNoWeapon(s, u, w)) continue;
        foes.forEach((t, i) => {
            if (w.need === 'los' && !open[i] || gap(u, t) > reachOf(u, w) + .5) return; const v = valueOf(s, u, w, t); if (v > .12 && (!b || v > b.v)) b = { v, w, p: t };
            if (w.area && !KINDS[t.k].air) { const P = { x: t.x, z: t.z }, q = valueOf(s, u, w, P) * .98; if (q > .12 && (!b || q > b.v)) b = { v: q, w, p: P }; }
        });
    } return b;
}
function menace(s, f, u) { // share of u that f could destroy next turn with a clear shot
    const K = KINDS[u.k], r = gap(f, u); let m = 0;
    for (const w of KINDS[f.k].weapons) {
        if (w.slot !== 'main' || w.clouds || w.suicide || w.arc || r > w.range || r < (w.min || 0)) continue; const p = hitChance(s, f, w, u);
        m = Math.max(m, !K.inf ? p * hullHit(w, plateOf(f, u, w)[0]) * w.shots / u.hp : w.perMan ? alive(f) * w.perMan * .8 * p / alive(u) : w.blast ? w.blast[1] / 40 * (1 - coverOf(s, u, w) * .85) * w.acc : p * w.shots * .8 / alive(u));
    } return Math.min(1, m);
}
const eyes = (s, f, u) => clear(s, f, KINDS[f.k].eye, u, KINDS[u.k].inf ? 1.3 : 2);
function smokePlan(s, u, foes) { // is a screen worth more than what the unit could shoot through it?
    const K = KINDS[u.k], w = K.weapons.find(w => w.clouds && !whyNoWeapon(s, u, w)); if (!w || K.air) return null; const grounded = foes.filter(f => !KINDS[f.k].air); let best = null;
    const mine = w.throwTo || !w.still && w.range < 100 ? [u] : s.units.filter(o => o.side === u.side && o !== u && !KINDS[o.k].air), list = [];
    for (const o of mine) for (const f of grounded) if (eyes(s, f, o)) list.push([o, f, menace(s, f, o) * WORTH[o.k] * (.5 + health(o) / 2)]);
    for (const [o, f, m] of list) {
        if (m < .8 || gap(o, f) < 60) continue; const d = gap(o, f), k = (w.throwTo || (w.still ? Math.min(70, d / 2) : Math.min(28, d / 2))) / d, p = { x: o.x + (f.x - o.x) * k, z: o.z + (f.z - o.z) * k }; if (!w.throwTo && whyNoShot(s, u, w, p)) continue;
        const a = Math.atan2(p.x - o.x, o.z - p.z), add = w.throwTo ? [-1, 0, 1].map(q => ({ x: o.x + Math.sin(a + q * .55) * w.throwTo, z: o.z - Math.cos(a + q * .55) * w.throwTo, r: w.cloudR })) : [{ ...p, r: w.cloudR }], T = { smokes: add };
        let v = 0; for (const [q, g, n] of list) if (!eyes(T, g, q)) v += n; // danger it takes away
        const main = o.main; o.main = 1; const next = bestShot(s, o, 'main', grounded); o.main = main; if (next) v -= next.v * .6; if (v > 1 && (!best || v > best.v)) best = { v, w, p };
    } return best;
}
const TRENCH_SPOTS = TRENCHES.flatMap(L => L.slice(1).flatMap((b, i) => [.05, .35, .65, .95].map(t => [L[i][0] + (b[0] - L[i][0]) * t, L[i][1] + (b[1] - L[i][1]) * t])));
const pressing = (s, side) => s.hold[1 - side] >= GOAL_WIN - 2 || s.turn > 16; // must take the bridge now
function pickSpot(s, u, foes, F) { // weigh up places it can reach this turn
    const K = KINDS[u.k], me = u.side, home = me ? 1 : -1, ox = u.x, oz = u.z, face = u.face, grounded = foes.filter(f => !KINDS[f.k].air), worth = WORTH[u.k], still = K.weapons.some(w => w.still);
    const gun = u.k === 'lancet' && s.units.find(o => o.side !== me && o.k === 'bohdana' && o.loud); // the muzzle report gives a howitzer away: Lancets go hunting for it
    const goal = gun ? { x: gun.x, z: gun.z + home * 150 } : K.air ? { x: 500 + (u.x < 500 ? -150 : 150), z: 700 + home * -60 } : still ? { x: 500, z: me ? 100 : 1300 } : GOAL;
    const holders = s.units.filter(o => o !== u && o.side === me && !KINDS[o.k].air && gap(o, GOAL) < GOAL.r).length, prize = (holders ? 1 : 3) * (pressing(s, me) ? 2 : 1), fear = pressing(s, me) ? .35 : .6;
    const wary = !K.air && !K.inf && !still && !grounded.length && s.turn < 4; // vehicles wait short of the bridge until someone has found the enemy
    const rate = (x, z) => {
        u.x = x; u.z = z; if (x !== ox || z !== oz) u.face = Math.atan2(x - ox, oz - z); let v = -Math.max(wary ? 240 : 0, Math.hypot(x - goal.x, z - goal.z)) / (K.inf ? 130 : 170);
        if (!K.air && !still && !wary && gap(u, GOAL) < GOAL.r) v += prize; if (K.inf) v += coverOf(s, u) * 2; else if (!K.air && hides(u)) v += .3;
        if (!still || u.moved === 0 && x === ox && z === oz) { const a = u.main && bestShot(s, u, 'main', foes), b = u.bonus && bestShot(s, u, 'bonus', foes); if (a) v += a.v * 1.3; if (b) v += b.v; }
        if (!K.air) { let t = 0; for (const f of grounded) if (gap(f, u) < 750 && eyes(s, f, u)) t += menace(s, f, u); v -= Math.min(t, 1.3) * worth * fear; }
        u.x = ox; u.z = oz; u.face = face; return v;
    };
    let best = { v: rate(ox, oz) + .1, x: ox, z: oz }; const spots = [], n = 56, R = u.left * (K.drive === 'wheel' ? 1.8 : K.air ? 1 : 1.35);
    for (let i = 0; i < n; i++) { const a = i * 2.4 + (me ? Math.PI : 0), r = Math.sqrt((i + 1) / n) * R; spots.push([ox + Math.cos(a) * r, oz + Math.sin(a) * r]); }
    if (K.inf) spots.push(...TRENCH_SPOTS.filter(p => Math.hypot(p[0] - ox, p[1] - oz) < u.left));
    else if (!K.air && !still) for (const f of grounded) if (!KINDS[f.k].inf) for (const a of [1.6, -1.6, 2.7]) for (const r of [110, 220]) spots.push([f.x + Math.sin(f.face + a) * r, f.z - Math.cos(f.face + a) * r]); // side and rear shots
    for (const [X, Z] of spots) { const x = mid(X, 8, MW - 8), z = mid(Z, 8, MH - 8); if (F.cost[cellAt(x, z)] > u.left || crowded(s, u, x, z)) continue; const v = rate(x, z); if (v > best.v) best = { v, x, z }; }
    return best;
}
function aiStep(s) { // drones scout and strike, then the howitzer, vehicles and squads; screens and late artillery come last
    if (s.over) return null; const me = s.side, foes = s.units.filter(t => t.side !== me && seen(s, me, t)), known = new Set(foes), weigh = f => { KNOWN = known; try { return f(); } finally { KNOWN = null; } };
    const order = u => KINDS[u.k].air ? 0 : u.k === 'bohdana' ? 1 : KINDS[u.k].inf ? 3 : 2, mine = active(s).sort((a, b) => order(a) - order(b));
    for (const u of mine) {
        if (u.done) continue; const K = KINDS[u.k], still = K.weapons.some(w => w.still), now = u.main && weigh(() => bestShot(s, u, 'main', foes)), ready = now && (!K.air || now.v > (s.turn > 4 ? .12 : u.k === 'lancet' ? 4 : 1.2));
        if (!u.moved && u.left > 20 && !still && !(K.air && ready)) {
            const F = flood(u, u.left, s), to = weigh(() => pickSpot(s, u, foes, F)); if (to.x !== u.x || to.z !== u.z) { const ev = doMove(s, u, to.x, to.z, F); if (ev) return ev; }
        }
        if (ready) { const ev = doFire(s, u, now.w, now.p); if (ev) return ev; }
        const b = u.bonus && weigh(() => bestShot(s, u, 'bonus', foes)); if (b && (weigh(() => smokePlan(s, u, foes)) || { v: 0 }).v <= b.v) { const ev = doFire(s, u, b.w, b.p); if (ev) return ev; }
        u.done = 1;
    }
    for (const u of mine) {
        if (u.done !== 1) continue; const K = KINDS[u.k], now = u.main && weigh(() => bestShot(s, u, 'main', foes)); if (now && (!K.air || now.v > (u.k === 'lancet' && s.turn < 5 ? 4 : .5))) { const ev = doFire(s, u, now.w, now.p); if (ev) return ev; }
        const plan = weigh(() => smokePlan(s, u, foes)); if (plan) { const ev = doFire(s, u, plan.w, plan.p); if (ev) return ev; }
        u.done = 2;
        if (u.k === 'bohdana' && !u.moved && foes.some(f => !KINDS[f.k].air && gap(f, u) < 600 && eyes(s, f, u))) { const F = flood(u, u.left, s), to = weigh(() => pickSpot(s, u, foes, F)), ev = (to.x !== u.x || to.z !== u.z) && doMove(s, u, to.x, to.z, F); if (ev) return ev; }
    } return null;
}
