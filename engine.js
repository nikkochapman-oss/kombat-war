// Kombat-War: Frontline — rules engine. No drawing or page code in here, so it can be tested on its own.

const W = 9, H = 11, WIN_POINTS = 15, MAX_UNITS = 10, BASE_INCOME = 6, HUB_INCOME = 1, TURN_LIMIT = 40;

// ── ROLES ── first match on the card's `type` wins, so new cards get a role automatically
const ROLE_RULES = [
    [/submarine/i, 'sub'],
    [/naval strike drone|surface vessel|warship|corvette|frigate/i, 'usv'],
    [/helicopter/i, 'heli'],
    [/fighter|bomber aircraft/i, 'jet'],
    [/\bSAM\b|air defen[cs]e|missile defen[cs]e|anti-aircraft/i, 'ad'],
    [/launcher|launch rocket|mlrs|howitzer|artillery|mortar/i, 'arty'],
    [/cruise missile|hypersonic|ballistic missile|glide bomb/i, 'strike'],
    [/reconnaissance|mapping|surveillance/i, 'recon'],
    [/hexacopter|endurance strike uav|bomber drone/i, 'ucav'],
    [/loitering|kamikaze|one-way|quadcopter|drone|uav/i, 'kami'],
    [/battle tank/i, 'tank'],
    [/./, 'ifv'],
];

// dmg: multiplier against [armour, light vehicles, launchers & air defence, aircraft, drones, naval]
const ROLES = {
    tank:   { label: 'Tank',             dom: 'ground', cat: 0, dmg: [1, 1.15, 1.3, 0, .4, .8],   tip: 'Tough front-line fighter. Captures hubs.' },
    ifv:    { label: 'Armoured carrier', dom: 'ground', cat: 1, dmg: [.75, 1, 1.2, .5, .9, .5],   tip: 'Quick to capture hubs, and its autocannon can hit drones and helicopters.' },
    arty:   { label: 'Artillery',        dom: 'ground', cat: 2, dmg: [.95, 1.1, 1.3, 0, 0, .8],   tip: 'Hits from far away without being hit back. Moves or fires, not both.', heavy: 1, min: 2 },
    ad:     { label: 'Air defence',      dom: 'ground', cat: 2, dmg: [0, 0, 0, 1.4, 2, 0],        tip: 'Shoots down aircraft, and automatically stops one drone or missile strike near it each round.' },
    heli:   { label: 'Helicopter',       dom: 'air',    cat: 3, dmg: [1.05, 1.2, 1.2, .6, .8, .9], tip: 'Flies over anything and hunts armour. Keep it away from air defence.' },
    jet:    { label: 'Strike jet',       dom: 'air',    cat: 3, dmg: [1, 1.1, 1.3, .8, .8, 1],    tip: 'Fast, long-reaching attacker. Halves the cost of glide bombs while it is on the board.' },
    ucav:   { label: 'Attack drone',     dom: 'air',    cat: 4, dmg: [.9, 1.1, 1.2, 0, 0, .9],    tip: 'Reusable drone that drops munitions and sees a long way.', hp: 60 },
    recon:  { label: 'Recon drone',      dom: 'air',    cat: 4, dmg: [.4, .4, .4, 0, .4, .4],     tip: 'Sees furthest. Its attack marks a target, so the next hit does 30% more.', hp: 50 },
    kami:   { label: 'One-way drone',    dom: 'air',    cat: 4, dmg: [1.3, 1.45, 1.5, 0, 0, 1.2], tip: 'Flies into its target and is used up. Moves or strikes, not both.', heavy: 1, hp: 35, oneWay: 1 },
    sub:    { label: 'Submarine',        dom: 'naval',  cat: 5, dmg: [.9, 1, 1.2, 0, 0, 1.2],     tip: 'Fires missiles from the water. Hard to spot until something is close.', heavy: 1, min: 2 },
    usv:    { label: 'Naval drone',      dom: 'naval',  cat: 5, dmg: [1, 1.1, 1.2, 0, 0, 2],      tip: 'Explosive speedboat, used up when it strikes. Hits ships hardest.', heavy: 1, hp: 35, oneWay: 1 },
    strike: { label: 'Missile strike',   dom: 'none',   cat: 5, dmg: [1.55, 1.6, 1.6, 0, 0, 2],   tip: 'Not a unit: buy it and hit any enemy you can see. Enemies next to the target take 40%.', oneWay: 1 },
};
const CAT_COVER = { ground: 1, air: 0, naval: 0 };

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

const DEFS = MILITARY_ASSETS.map((c, id) => {
    const role = ROLE_RULES.find(r => r[0].test(c.type))[1], R = ROLES[role], s = c.stats;
    let move = R.dom === 'air' ? clamp(Math.round(s.spd / 20) + 1, 3, 6) : clamp(Math.round(s.spd / 20), 2, 4);
    let range = clamp(Math.round(s.rng / 25), 1, 3);
    if (role === 'arty') range = clamp(Math.round(s.rng / 15), 2, 6);
    if (role === 'sub') range = clamp(Math.round(s.rng / 15), 2, 6);
    if (role === 'ad') range = clamp(Math.round(s.rng / 20), 2, 5);
    if (role === 'recon') range = 3;
    if (role === 'kami' || role === 'usv') { move = clamp(Math.round((s.spd + s.rng) / 30), 3, 6); range = move; }
    if (role === 'tank') range = 2;
    if (role === 'ifv') range = s.rng >= 60 ? 2 : 1;
    let sight = clamp(Math.round(s.tec / 30), 2, 3) + (R.dom === 'air' ? 1 : 0) + (role === 'recon' ? 1 : 0);
    if (role === 'kami') sight = 2;
    const cost = role === 'strike' ? c.rank - 4 : role === 'kami' ? c.rank : role === 'usv' ? c.rank - 3 : c.rank + 1;
    return {
        id, card: c, name: c.name, role, dom: R.dom, cat: R.cat, move, range, min: R.min && range > 2 ? R.min : 1, sight, cost,
        maxHp: R.hp || 100, fp: s.fp, def: s.def, tec: s.tec, heavy: !!R.heavy, oneWay: !!R.oneWay,
        hyper: /hypersonic/i.test(c.type), glide: /glide/i.test(c.type), ignoresCover: /thermobaric/i.test(c.type),
        intercept: role === 'ad' ? (range >= 5 ? 3 : 2) : 0,
        sides: c.country === 'BOTH' ? ['UA', 'RU'] : [c.country],
    };
});
const defOf = u => DEFS[u.d];
const defByName = n => DEFS.find(d => d.name === n);
const roster = f => DEFS.filter(d => d.sides.includes(f)).sort((a, b) => a.cost - b.cost);

// ── MAPS ── top half + middle row; the bottom half mirrors it so neither side has better ground
// . field  F forest  H hill  T town  = road  W water  B bridge
const MAPS = [
    { id: 'coast', name: 'Coastline', blurb: 'Sea down one side. Ships and submarines matter.', half: [
        'WW.TTT.F.', 'W...=...F', 'WWF.=.FH.', 'W...==...', 'W.H.F=.F.', 'WT=F.T=.T'], hubs: [[1, 5], [5, 5], [8, 5]], hq: [4, 0] },
    { id: 'river', name: 'River crossing', blurb: 'Three bridges, and a fight for each one.', half: [
        '.F.TTT.F.', '...F=....', '.==.=.==F', 'F=.H=F.=.', '.=F.=.H=.', 'WBWWBWWBW'], hubs: [[1, 5], [4, 5], [7, 5]], hq: [4, 0] },
    { id: 'heights', name: 'Wooded heights', blurb: 'Forests and hills. Good for ambushes.', half: [
        'F..TTT..F', '.F..=..F.', '..H.=.H..', 'F.==F==.F', '.H=.F.=H.', 'T.=FHF=.T'], hubs: [[0, 5], [4, 5], [8, 5]], hq: [4, 0] },
];
const TERRAIN = {
    '.': { name: 'Field', cost: 1, cover: 0 }, '=': { name: 'Road', cost: 1, cover: 0 }, 'B': { name: 'Bridge', cost: 1, cover: 0 },
    'F': { name: 'Forest', cost: 2, cover: .25 }, 'T': { name: 'Town', cost: 1, cover: .3 }, 'H': { name: 'Hill', cost: 2, cover: .15 },
    'W': { name: 'Water', cost: 99, cover: 0 },
};
const mapOf = s => {
    const m = MAPS.find(m => m.id === s.map);
    if (!m.rows) { m.rows = [...m.half, ...m.half.slice(0, 5).reverse()]; m.hqs = [[m.hq[0], H - 1 - m.hq[1]], m.hq]; }
    return m;
};
const tile = (s, x, y) => mapOf(s).rows[y][x];
const inside = (x, y) => x >= 0 && y >= 0 && x < W && y < H;
const dist = (a, b) => Math.abs(a.x - b.x) + Math.abs(a.y - b.y);
const unitAt = (s, x, y) => s.units.find(u => u.x === x && u.y === y);
const NEXT = [[1, 0], [-1, 0], [0, 1], [0, -1]];

// ── SETUP ── side 0 is the player at the bottom, side 1 the computer at the top
const STARTERS = { UA: ['T-64BV', 'MT-LB', 'MT-LB', 'Baba Yaga Vampire'], RU: ['T-72B3M', 'BTR-82A', 'Orlan-10'] };
function newGame(faction, map, level) {
    const s = { v: 1, map, level, factions: [faction, faction === 'UA' ? 'RU' : 'UA'], turn: 1, side: 0, cp: [8, 8], vp: [0, 0], units: [], nid: 1, over: null, hubs: [null, null, null], stats: { lost: [0, 0], seen: [] } };
    for (const side of [0, 1]) {
        STARTERS[s.factions[side]].forEach((n, i) => {
            const d = defByName(n), row = side ? 1 : H - 2;
            const xs = [4, 5, 3, 6, 2];
            const x = xs.find(x => !unitAt(s, x, row) && passable(s, d, x, row));
            spawn(s, side, d, x, row, true);
        });
    }
    return s;
}
function passable(s, d, x, y) {
    const t = tile(s, x, y);
    return d.dom === 'air' ? true : d.dom === 'naval' ? t === 'W' || t === 'B' : t !== 'W';
}
function spawn(s, side, d, x, y, ready) {
    const u = { id: s.nid++, d: d.id, side, x, y, hp: d.maxHp, moved: !ready, acted: !ready, mp: ready ? d.move : 0, charge: true, mark: false, face: side ? 2 : 0 };
    s.units.push(u);
    return u;
}

// ── SIGHT ──
function sightOf(s, u) { return defOf(u).sight + (tile(s, u.x, u.y) === 'H' && defOf(u).dom === 'ground' ? 1 : 0); }
function visibleTiles(s, side) {
    const v = new Set(), see = (cx, cy, r) => {
        for (let y = cy - r; y <= cy + r; y++) for (let x = cx - r; x <= cx + r; x++)
            if (inside(x, y) && Math.abs(x - cx) + Math.abs(y - cy) <= r) v.add(y * W + x);
    };
    s.units.forEach(u => u.side === side && see(u.x, u.y, sightOf(s, u)));
    s.hubs.forEach((o, i) => o === side && see(...mapOf(s).hubs[i], 1));
    see(...mapOf(s).hqs[side], 2);
    return v;
}
// Ground units in forest, and submarines, are only seen from 2 tiles or closer
function canSee(s, side, t, vis) {
    if (t.side === side) return true;
    if (!(vis || visibleTiles(s, side)).has(t.y * W + t.x)) return false;
    const d = defOf(t);
    const hidden = d.role === 'sub' || (d.dom === 'ground' && tile(s, t.x, t.y) === 'F');
    return !hidden || s.units.some(u => u.side === side && dist(u, t) <= 2);
}

// ── MOVEMENT ── each unit has movement points (mp) to spend in as many steps as it likes until it attacks
const movesLeft = u => u.mp ?? (u.moved ? 0 : defOf(u).move);
function reach(s, u) {
    const d = defOf(u), left = movesLeft(u), vis = visibleTiles(s, u.side);
    const best = new Map([[u.y * W + u.x, { x: u.x, y: u.y, c: 0, from: null }]]), open = [best.get(u.y * W + u.x)];
    while (open.length) {
        open.sort((a, b) => a.c - b.c);
        const n = open.shift();
        for (const [dx, dy] of NEXT) {
            const x = n.x + dx, y = n.y + dy;
            if (!inside(x, y) || !passable(s, d, x, y)) continue;
            const o = unitAt(s, x, y);
            if (o && o.side !== u.side && canSee(s, u.side, o, vis)) continue;
            const c = n.c + (d.dom === 'ground' ? TERRAIN[tile(s, x, y)].cost : 1), k = y * W + x;
            if (c > left || (best.has(k) && best.get(k).c <= c)) continue;
            const e = { x, y, c, from: n }; best.set(k, e); open.push(e);
        }
    }
    for (const [k, e] of best) { const o = unitAt(s, e.x, e.y); if (o && o !== u && (o.side === u.side)) e.pass = true; }
    return best;
}
function pathTo(r, x, y) { const p = []; for (let n = r.get(y * W + x); n; n = n.from) p.unshift([n.x, n.y]); return p; }
const canMove = (s, u) => !s.over && u.side === s.side && !u.acted && movesLeft(u) > 0;
const canFire = (s, u) => !s.over && u.side === s.side && !u.acted && !(defOf(u).heavy && u.moved);

function doMove(s, u, x, y) {
    if (!canMove(s, u)) return null;
    const r = reach(s, u), e = r.get(y * W + x);
    if (!e || e.pass || (x === u.x && y === u.y)) return null;
    const full = pathTo(r, x, y), seenBefore = s.units.filter(t => t.side !== u.side && canSee(s, u.side, t)).map(t => t.id);
    let path = [full[0]], ambush = null;
    for (const p of full.slice(1)) {
        const o = unitAt(s, ...p);
        if (o && o.side !== u.side) { ambush = o; break; }
        path.push(p);
    }
    while (path.length > 1 && unitAt(s, ...path[path.length - 1])) path.pop(); // never stop on a friend
    const end = path[path.length - 1];
    u.mp = movesLeft(u) - r.get(end[1] * W + end[0]).c;
    [u.x, u.y] = end; if (path.length > 1) u.moved = true;
    if (path.length > 1) { const a = path[path.length - 2]; u.face = faceTo(a[0], a[1], ...end); }
    const ev = [{ t: 'move', id: u.id, side: u.side, path, face: u.face }];
    if (ambush) ev.push({ t: 'note', x: u.x, y: u.y, text: 'Blocked!', side: u.side });
    capture(s, u, ev);
    const spotted = s.units.filter(t => t.side !== u.side && canSee(s, u.side, t) && !seenBefore.includes(t.id));
    ev.revealed = !!ambush || spotted.length > 0;
    return ev;
}
const faceTo = (x0, y0, x1, y1) => Math.abs(x1 - x0) > Math.abs(y1 - y0) ? (x1 > x0 ? 1 : 3) : (y1 > y0 ? 2 : 0);
function capture(s, u, ev) {
    if (defOf(u).dom !== 'ground') return;
    mapOf(s).hubs.forEach(([x, y], i) => {
        if (u.x === x && u.y === y && s.hubs[i] !== u.side) { s.hubs[i] = u.side; ev.push({ t: 'hub', i, side: u.side }); }
    });
}

// ── COMBAT ── no dice: the forecast is exactly what happens, unless hidden air defence steps in
function damage(s, d, hpFrac, t, scale = 1) {
    const td = defOf(t), R = ROLES[d.role];
    const cover = CAT_COVER[td.dom] && !d.ignoresCover ? TERRAIN[tile(s, t.x, t.y)].cover : 0;
    const armour = td.def / 200 * (d.oneWay ? .5 : 1);
    const raw = d.fp * .75 * R.dmg[td.cat] * (1 - armour) * (1 - cover) * (.5 + .5 * hpFrac) * (t.mark ? 1.3 : 1) * scale;
    return raw <= 0 ? 0 : Math.max(1, Math.round(raw));
}
const frac = u => u.hp / defOf(u).maxHp;
function canHit(d, t) { return ROLES[d.role].dmg[defOf(t).cat] > 0; }
function inRange(d, a, t) { const r = dist(a, t); return r >= d.min && r <= d.range; }
function targets(s, u, from = u) {
    if (!canFire(s, u)) return [];
    const d = defOf(u), vis = visibleTiles(s, u.side);
    return s.units.filter(t => t.side !== u.side && canHit(d, t) && inRange(d, from, t) && canSee(s, u.side, t, vis));
}
function interceptors(s, d, side, t, knownTo) {
    if (!d.oneWay || d.dom === 'naval') return [];
    return s.units.filter(a => a.side !== side && a.charge && defOf(a).intercept >= dist(a, t) && defOf(a).intercept > 0
        && (!d.hyper || defOf(a).tec >= 95) && (knownTo === undefined || canSee(s, knownTo, a)));
}
function counterDamage(s, u, t, tHp) {
    const d = defOf(u), td = defOf(t);
    if (d.oneWay || td.oneWay || td.heavy || tHp <= 0 || !canHit(td, u) || !inRange(td, t, u) || !canSee(s, t.side, u)) return 0;
    return damage(s, td, tHp / td.maxHp, u, .5);
}
function forecast(s, u, t) {
    const d = defOf(u), dmg = Math.min(t.hp, damage(s, d, frac(u), t));
    return { dmg, kill: dmg >= t.hp, counter: Math.min(u.hp, counterDamage(s, u, t, t.hp - dmg)), risk: interceptors(s, d, u.side, t, u.side).length > 0, used: d.oneWay };
}
function hurt(s, t, dmg, ev, by) {
    t.hp = Math.max(0, t.hp - dmg);
    ev.push({ t: 'hit', id: t.id, x: t.x, y: t.y, dmg, hp: t.hp, side: t.side });
    if (!t.hp) {
        s.units.splice(s.units.indexOf(t), 1); s.stats.lost[t.side]++;
        ev.push({ t: 'die', id: t.id, x: t.x, y: t.y, side: t.side, d: t.d, by });
    }
}
function doAttack(s, u, t) {
    if (!targets(s, u).includes(t)) return null;
    const d = defOf(u), ev = [];
    u.acted = u.moved = true; u.mp = 0; u.face = faceTo(u.x, u.y, t.x, t.y);
    ev.push({ t: 'fire', id: u.id, d: d.id, side: u.side, from: [u.x, u.y], to: [t.x, t.y], face: u.face, tid: t.id });
    if (d.oneWay) {
        const ad = interceptors(s, d, u.side, t)[0];
        s.units.splice(s.units.indexOf(u), 1);
        ev.push({ t: 'spent', id: u.id });
        if (ad) { ad.charge = false; ev.push({ t: 'stop', x: t.x, y: t.y, by: ad.id, from: [ad.x, ad.y], d: d.id }); return ev; }
    }
    const f = damage(s, d, frac(u), t);
    t.mark = d.role === 'recon';
    hurt(s, t, f, ev, u.d);
    if (t.hp && t.mark) ev.push({ t: 'note', x: t.x, y: t.y, text: 'Marked' });
    const c = t.hp ? counterDamage(s, u, t, t.hp) : 0;
    if (c) { ev.push({ t: 'fire', id: t.id, d: t.d, side: t.side, from: [t.x, t.y], to: [u.x, u.y], face: t.face, counter: true }); hurt(s, u, c, ev, t.d); }
    return ev;
}

// ── REINFORCEMENTS ──
function costOf(s, side, d) {
    return d.glide && s.units.some(u => u.side === side && defOf(u).role === 'jet') ? Math.ceil(d.cost / 2) : d.cost;
}
function deployTiles(s, side, d) {
    const out = [];
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
        const depth = side ? y : H - 1 - y;
        if (depth < (d.dom === 'naval' ? 4 : 2) && passable(s, d, x, y) && !unitAt(s, x, y)) out.push({ x, y });
    }
    return out;
}
function whyNot(s, side, d) {
    if (s.cp[side] < costOf(s, side, d)) return `Needs ${costOf(s, side, d)} supply`;
    if (d.role === 'strike') return strikeTargets(s, side, d).length ? '' : 'No enemy in sight to hit';
    if (s.units.filter(u => u.side === side).length >= MAX_UNITS) return `${MAX_UNITS} units is the limit`;
    if (!deployTiles(s, side, d).length) return d.dom === 'naval' ? 'No open water on this map' : 'No free tile at your base';
    return '';
}
function doDeploy(s, side, d, x, y) {
    if (s.over || side !== s.side || whyNot(s, side, d) || !deployTiles(s, side, d).some(p => p.x === x && p.y === y)) return null;
    s.cp[side] -= costOf(s, side, d);
    const u = spawn(s, side, d, x, y, false);
    return [{ t: 'spawn', id: u.id, x, y, side }];
}
function strikeTargets(s, side, d) { const vis = visibleTiles(s, side); return s.units.filter(t => t.side !== side && canHit(d, t) && canSee(s, side, t, vis)); }
function strikeForecast(s, side, d, t) {
    const dmg = Math.min(t.hp, damage(s, d, 1, t));
    const near = s.units.filter(o => o.side === t.side && o !== t && dist(o, t) === 1 && canHit(d, o));
    return { dmg, kill: dmg >= t.hp, counter: 0, near: near.length, risk: interceptors(s, d, side, t, side).length > 0, used: true };
}
function doStrike(s, side, d, t) {
    if (s.over || side !== s.side || whyNot(s, side, d) || !strikeTargets(s, side, d).includes(t)) return null;
    s.cp[side] -= costOf(s, side, d);
    const ev = [{ t: 'fire', d: d.id, side, from: [t.x, side ? -2 : H + 1], to: [t.x, t.y], big: true, tid: t.id }];
    const ad = interceptors(s, d, side, t)[0];
    if (ad) { ad.charge = false; ev.push({ t: 'stop', x: t.x, y: t.y, by: ad.id, from: [ad.x, ad.y], d: d.id }); return ev; }
    const near = s.units.filter(o => o.side === t.side && o !== t && dist(o, t) === 1 && canHit(d, o));
    hurt(s, t, damage(s, d, 1, t), ev, d.id);
    near.forEach(o => hurt(s, o, damage(s, d, 1, o, .4), ev, d.id));
    return ev;
}

// ── TURNS ──
// Ukraine has far fewer cards to choose from, so allied aid makes up the difference (tuned with tests/simulate.js)
const AID = { UA: 1, RU: 0 };
const income = (s, side) => BASE_INCOME + AID[s.factions[side]] + HUB_INCOME * s.hubs.filter(o => o === side).length + (side === 1 ? { easy: -2, normal: 0, hard: 2 }[s.level] : 0);
function endTurn(s) {
    if (s.over) return [];
    const ev = [];
    s.side = 1 - s.side; if (s.side === 0) s.turn++;
    const me = s.side, m = mapOf(s);
    s.cp[me] = Math.min(30, s.cp[me] + income(s, me));
    s.vp[me] += s.hubs.filter(o => o === me).length;
    for (const u of s.units) if (u.side === me) {
        u.moved = u.acted = false; u.mp = defOf(u).move; u.charge = true;
        const home = tile(s, u.x, u.y) === 'T' || m.hubs.some(([x, y], i) => s.hubs[i] === me && x === u.x && y === u.y);
        if (home && defOf(u).dom === 'ground' && u.hp < defOf(u).maxHp) { u.hp = Math.min(defOf(u).maxHp, u.hp + 15); ev.push({ t: 'heal', id: u.id, x: u.x, y: u.y, hp: u.hp, side: me }); }
    } else u.mark = false;
    const [hx, hy] = m.hqs[1 - me], k = unitAt(s, hx, hy);
    if (k && k.side === me && defOf(k).dom === 'ground') s.over = { winner: me, why: 'hq' };
    else if (s.vp[me] >= WIN_POINTS) s.over = { winner: me, why: 'points' };
    else if (s.turn > TURN_LIMIT) s.over = { winner: s.vp[0] >= s.vp[1] ? 0 : 1, why: 'time' };
    ev.unshift({ t: 'turn', side: me });
    return ev;
}

// ── COMPUTER PLAYER ── plays by the same fog of war as you do. One action per call; null when it is finished.
function threatAt(s, u, x, y, foes) {
    let sum = 0;
    for (const f of foes) {
        const fd = defOf(f);
        if (!canHit(fd, u)) continue;
        const r = Math.abs(f.x - x) + Math.abs(f.y - y);
        if (r <= fd.range + (fd.heavy ? 0 : fd.move * .7) && r >= fd.min) sum += damage(s, fd, frac(f), { ...u, x, y }) / defOf(u).maxHp;
    }
    return Math.min(sum, 1.4) * defOf(u).cost;
}
function aiAttackValue(s, u, t) {
    const f = forecast(s, u, t), td = defOf(t), d = defOf(u);
    let v = f.dmg / td.maxHp * td.cost + (f.kill ? td.cost * .6 + 1 : 0) - f.counter / d.maxHp * d.cost;
    if (mapOf(s).hubs.some(([x, y]) => x === t.x && y === t.y)) v += 2;
    if (mapOf(s).hqs[u.side].join() === [t.x, t.y].join()) v += 20;
    if (d.role === 'recon') v += 1.5;
    if (d.oneWay) v = (f.risk ? v * .3 : v) - d.cost * .55;
    return v;
}
function aiStep(s) {
    const me = s.side;
    if (s.over) return null;
    const vis = visibleTiles(s, me), foes = s.units.filter(t => t.side !== me && canSee(s, me, t, vis));
    const m = mapOf(s), order = { recon: 0, arty: 1, sub: 1, kami: 2, usv: 2, jet: 3, heli: 3, ucav: 3, tank: 4, ifv: 5, ad: 6 };

    // Missile strikes first, when they clearly pay
    const f = s.factions[me];
    let bestS = null;
    if (foes.length) for (const d of roster(f)) if (d.role === 'strike' && !whyNot(s, me, d)) for (const t of strikeTargets(s, me, d)) {
        const k = strikeForecast(s, me, d, t), td = defOf(t);
        const v = (k.dmg / td.maxHp * td.cost + (k.kill ? td.cost * .5 : 0) + k.near * 2) * (k.risk ? .3 : 1) - costOf(s, me, d) * 1.05;
        if (v > 0 && (!bestS || v > bestS.v)) bestS = { v, d, t };
    }
    if (bestS) return doStrike(s, me, bestS.d, bestS.t);

    const mine = s.units.filter(u => u.side === me && !u.acted && !u.aiDone).sort((a, b) => order[defOf(a).role] - order[defOf(b).role]);
    for (const u of mine) {
        const d = defOf(u);
        if (u.moved) { // already moved: fire if anything is worth it
            u.aiDone = true;
            const t = targets(s, u).map(t => [aiAttackValue(s, u, t), t]).sort((a, b) => b[0] - a[0])[0];
            if (t && t[0] > 0) return doAttack(s, u, t[1]);
            continue;
        }
        const ehq = { x: m.hqs[1 - me][0], y: m.hqs[1 - me][1] };
        const hubs = m.hubs.map(([x, y], i) => ({ x, y, i }));
        const free = hubs.filter(h => s.hubs[h.i] !== me && !s.units.some(o => o !== u && o.side === me && defOf(o).dom === 'ground' && dist(o, h) < dist(u, h)));
        const goal = (d.dom === 'ground' && free.length ? free : [...hubs.filter(h => s.hubs[h.i] !== me), ehq, ...hubs]).slice().sort((a, b) => dist(u, a) - dist(u, b))[0];
        const lead = d.role === 'ad' || d.role === 'arty' ? 2 : d.dom !== 'ground' ? 3 : 0;
        const home = m.hqs[me], raid = foes.find(t => defOf(t).dom === 'ground' && dist(t, { x: home[0], y: home[1] }) <= 2);
        const g = raid && d.dom === 'ground' ? raid : goal;
        const place = (x, y) => {
            let v = -Math.abs(dist({ x, y }, g) - lead) * .8 - threatAt(s, u, x, y, foes) * (d.role === 'tank' || d.role === 'ifv' ? .25 : .6);
            if (d.dom === 'ground') {
                v += TERRAIN[tile(s, x, y)].cover * 3;
                if (hubs.some(h => h.x === x && h.y === y)) v += s.hubs[hubs.find(h => h.x === x && h.y === y).i] === me ? 1.2 : d.role === 'arty' ? 3 : 7;
                if (x === ehq.x && y === ehq.y) v += 25;
            }
            return v;
        };
        let best = { v: place(u.x, u.y), x: u.x, y: u.y };
        for (const t of targets(s, u)) { const v = aiAttackValue(s, u, t) + (d.oneWay ? place(u.x, u.y) : place(u.x, u.y)); if (v > best.v) best = { v, x: u.x, y: u.y, t }; }
        for (const e of reach(s, u).values()) {
            if (e.pass || (e.x === u.x && e.y === u.y)) continue;
            const o = unitAt(s, e.x, e.y); if (o) continue;
            const base = place(e.x, e.y);
            if (base > best.v) best = { v: base, x: e.x, y: e.y };
            if (!d.heavy) for (const t of foes) if (canHit(d, t) && inRange(d, e, t)) {
                const ox = u.x, oy = u.y; u.x = e.x; u.y = e.y;
                const v = base + aiAttackValue(s, u, t); u.x = ox; u.y = oy;
                if (v > best.v) best = { v, x: e.x, y: e.y, t };
            }
        }
        if (best.t && best.x === u.x && best.y === u.y) { u.aiDone = true; return doAttack(s, u, best.t); }
        if (best.x !== u.x || best.y !== u.y) { const ev = doMove(s, u, best.x, best.y); if (ev) return ev; }
        u.aiDone = true;
    }

    // Reinforce
    const count = r => s.units.filter(u => u.side === me && defOf(u).role === r).length;
    const foeAir = foes.filter(t => defOf(t).dom === 'air').length;
    const want = { tank: 5, ifv: count('ifv') < 2 ? 5 : 1, arty: count('arty') < 2 ? 3 : 0, ad: count('ad') < 1 ? 2 + foeAir * 2 : foeAir, heli: count('heli') < 1 ? 2 : .5, jet: count('jet') < 1 ? 1.5 : 0, ucav: count('ucav') < 2 ? 2 : 0, recon: count('recon') < 1 ? 2.5 : 0, kami: foes.length ? 2.5 : 1, sub: count('sub') < 1 ? 1 : 0, usv: foes.some(t => defOf(t).dom === 'naval') ? 4 : .2, strike: 0 };
    const all = roster(f).filter(d => want[d.role] > 0);
    const can = all.filter(d => !whyNot(s, me, d));
    const weight = d => want[d.role] * Math.sqrt(d.cost) / can.filter(o => o.role === d.role).length;
    // Sometimes bank supply for something bigger instead of spending every turn
    if (!can.length || (s.aiSaving !== s.turn && s.cp[me] < 9 && s.units.filter(u => u.side === me).length >= 4 && Math.random() < .35)) return null;
    s.aiSaving = s.turn;
    let roll = Math.random() * can.reduce((a, d) => a + weight(d), 0), pick = can[0];
    for (const d of can) { roll -= weight(d); if (roll <= 0) { pick = d; break; } }
    const spots = deployTiles(s, me, pick), front = p => (me ? p.y : H - 1 - p.y) * 1 - Math.abs(p.x - 4) * .3 + Math.random();
    const p = spots.sort((a, b) => front(b) - front(a))[0];
    return doDeploy(s, me, pick, p.x, p.y);
}
function aiFinish(s) { s.units.forEach(u => delete u.aiDone); }
