// Kombat-War core — the battlefield: terrain shapes, heights and what kind of ground lies where.
//
// Distances are metres. x runs across the map, z runs down it, and heights are above the river bed.
// Every shape is listed once and repeated turned halfway round, so both sides get exactly the same ground.
// This file is the machinery; the maps themselves are in maps.js.

const MW = 1000, MH = 1400;             // map width and height
const CELL = 5;                         // lookup tables hold one value per 5 x 5 m cell
const GX = MW / CELL, GZ = MH / CELL;   // cells across and down
const GOAL_WIN = 5;                     // rounds of holding the goal alone that win a single battle

const mid = (value, low, high) => Math.max(low, Math.min(high, value));
const gap = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const flip = ([x, z, ...rest]) => [MW - x, MH - z, ...rest];
const both = shapes => [...shapes, ...shapes.map(flip)];

// ── The map in play ── maps.js describes the maps, and useMap() puts one of them in place for all the rules

let MAP;       // the description from MAPS
let GOAL;      // { x, z, r, n }: the place both sides fight for in a single battle
let RIVERS;    // true if a river crosses the map
let BRIDGES, ROADS, WOODS, MUD, HILLS, HEAPS, LINES, TRENCHES, HOUSES, PROPS;

const RIVER_W = 17; // from the middle of the river to its bank
const BRIDGE_HALF_WIDTH = 8, BRIDGE_HALF_LENGTH = 36;
const ROAD_HALF_WIDTH = 6;
const TREE_LINE_HALF_WIDTH = 7, TRENCH_HALF_WIDTH = 4;
const FAR = 1e4;    // further away than anything on the map

const riverZ = x => MAP.river(x);
const roadX = z => MAP.road(z);
const withTurned = lines => lines.flatMap(line => [line, line.map(point => flip(point))]);

/**
 * Things that lie about, by kind: n name, w and l half width and length, h height, all in real metres. Soldiers take cover
 * behind them. Vehicles go round the solid ones, and everybody goes round big ones. A PC version puts its own model
 * at the same place, no bigger than this times PROP_SCALE.
 */
const PROP_SCALE = 1.6; // like the vehicles, they are a good deal larger than life, or they would be specks on a phone
const PROP_KINDS = {
    car: { n: 'a wrecked car', w: 1, l: 2.2, h: 1.4, solid: 1 },
    bus: { n: 'a wrecked bus', w: 1.4, l: 4.2, h: 2.9, solid: 1 },
    wreck: { n: 'a burnt-out tank', w: 1.8, l: 3.4, h: 2.2, solid: 1 },
    tractor: { n: 'a tractor', w: 1.2, l: 2, h: 2.4, solid: 1 },
    sandbags: { n: 'sandbags', w: 3, l: .7, h: 1.2, solid: 1 },
    blocks: { n: 'concrete blocks', w: 2.6, l: .7, h: 1.1, solid: 1 },
    hedgehog: { n: 'a tank trap', w: 1, l: 1, h: 1.3, solid: 1 },
    logs: { n: 'a log pile', w: 2.6, l: 1.2, h: 1.5, solid: 1 },
    bales: { n: 'straw bales', w: 2.4, l: 1.3, h: 1.6, solid: 1 },
    barrels: { n: 'barrels', w: 1.4, l: 1.1, h: 1.1, solid: 1 },
    crates: { n: 'crates', w: 1.6, l: 1.2, h: 1.6, solid: 1 },
    rubble: { n: 'rubble', w: 3, l: 2.4, h: 1.2, solid: 1 },
    cart: { n: 'a mine cart', w: .9, l: 1.6, h: 1.4, solid: 1 },
    well: { n: 'a well', w: .9, l: .9, h: 2.2, solid: 1 },
    crater: { n: 'a shell crater', w: 2.4, l: 2.4, h: 0, solid: 0 }, // men lie inside it
};

/** Something worked out from the map, once for each map, the first time it is asked for. */
function perMap(work) {
    const results = new Map();
    return () => {
        if (!results.has(MAP.id)) results.set(MAP.id, work());
        return results.get(MAP.id);
    };
}

// ── Distances to shapes ──

/** Distance from (px, pz) to the straight line between points a and b. */
function segD(px, pz, a, b) {
    const dx = b[0] - a[0], dz = b[1] - a[1];
    const along = mid(((px - a[0]) * dx + (pz - a[1]) * dz) / (dx * dx + dz * dz), 0, 1);
    return Math.hypot(px - a[0] - dx * along, pz - a[1] - dz * along);
}

/** Distance from (x, z) to a line of many points. */
function lineD(x, z, line) {
    let nearest = 1e9;
    for (let i = 1; i < line.length; i++) nearest = Math.min(nearest, segD(x, z, line[i - 1], line[i]));
    return nearest;
}

/** Below 1 inside a wood or mud patch. The edge waves in and out so it does not look like a drawn oval. */
function inOval(x, z, [cx, cz, across, down]) {
    const wave = 1 + .13 * Math.cos(Math.atan2(z - cz, x - cx) * 6 + Math.min(cx, MW - cx));
    return ((x - cx) / (across * wave)) ** 2 + ((z - cz) / (down * wave)) ** 2;
}

/** Rough distance to the middle of the river; .87 allows for the slant of its course. */
const riverD = (x, z) => RIVERS ? Math.abs(z - riverZ(x)) * .87 : FAR;

function insideHouse(x, z, [cx, cz, halfWidth, halfLength, turn]) {
    const dx = x - cx, dz = z - cz, cos = Math.cos(turn), sin = Math.sin(turn);
    return Math.abs(dx * cos + dz * sin) < halfWidth && Math.abs(-dx * sin + dz * cos) < halfLength;
}

const onBridge = (x, z) => BRIDGES.some(b => Math.abs(x - b.x) < BRIDGE_HALF_WIDTH && Math.abs(z - b.z) < BRIDGE_HALF_LENGTH);

// ── Height and ground, worked out from the shapes ──

function rawHeight(x, z) {
    let height = 6 + 1.6 * Math.cos((x - 500) / 61) * Math.cos((z - 700) / 83) + 1.1 * Math.cos((x - 500 + (z - 700) * .7) / 37);
    for (const [cx, cz, radius, rise] of HILLS) height += rise * Math.exp(-((x - cx) ** 2 + (z - cz) ** 2) / (radius * radius));
    // Slag heaps are steep cones with a blunt top.
    for (const [cx, cz, radius, rise] of HEAPS) {
        const up = mid(1.12 - Math.hypot(x - cx, z - cz) / radius, 0, 1);
        height += rise * (up < .12 ? up * up / .24 : up - .06);
    }
    // The land eases down to the river over 60 m, then drops into its bed.
    const fromRiver = riverD(x, z), t = mid((fromRiver - RIVER_W) / 60, 0, 1), ease = t * t * (3 - 2 * t);
    const bed = fromRiver < RIVER_W + 4 ? 3.4 * mid((RIVER_W + 4 - fromRiver) / 8, 0, 1) : 0;
    return (2.2 + (height - 2.2) * ease) - bed;
}

const G = { FIELD: 0, MUD: 1, WOODS: 2, TRENCH: 3, ROAD: 4, BRIDGE: 5, WATER: 6, HOUSE: 7, OBSTACLE: 8 };
const GROUND_NAME = ['open field', 'mud', 'woods', 'a trench', 'road', 'a bridge', 'water', 'a building', 'an obstacle'];

// Asking every line about every cell would take seconds, so their segments are sorted into squares of the map first.
const PATCH = 40;
const patchOf = (x, z) => Math.floor(z / PATCH) * 1000 + Math.floor(x / PATCH);
function sortLines(lines, reach) {
    const patches = new Map();
    for (const line of lines) for (let i = 1; i < line.length; i++) {
        const [ax, az] = line[i - 1], [bx, bz] = line[i], low = v => Math.floor((v - reach) / PATCH), high = v => Math.floor((v + reach) / PATCH);
        for (let q = low(Math.min(az, bz)); q <= high(Math.max(az, bz)); q++) for (let p = low(Math.min(ax, bx)); p <= high(Math.max(ax, bx)); p++) {
            const key = q * 1000 + p;
            if (!patches.has(key)) patches.set(key, []);
            patches.get(key).push([line[i - 1], line[i]]);
        }
    }
    return patches;
}
const lineTables = perMap(() => ({ roads: sortLines(ROADS, ROAD_HALF_WIDTH), trenches: sortLines(TRENCHES, TRENCH_HALF_WIDTH), treeLines: sortLines(LINES, TREE_LINE_HALF_WIDTH) }));
const onLine = (patches, x, z, halfWidth) => (patches.get(patchOf(x, z)) || []).some(([a, b]) => segD(x, z, a, b) < halfWidth);

/** Kind of ground at a point. The order matters: a road through a wood is a road. */
function rawKind(x, z) {
    const { roads, trenches, treeLines } = lineTables();
    if (HOUSES.some(house => insideHouse(x, z, house))) return G.HOUSE;
    if (onBridge(x, z)) return G.BRIDGE;
    if (riverD(x, z) < RIVER_W) return G.WATER;
    if (onLine(roads, x, z, ROAD_HALF_WIDTH)) return G.ROAD;
    if (onLine(trenches, x, z, TRENCH_HALF_WIDTH)) return G.TRENCH;
    if (WOODS.some(wood => inOval(x, z, wood) < 1)) return G.WOODS;
    if (onLine(treeLines, x, z, TREE_LINE_HALF_WIDTH)) return G.WOODS;
    if (MUD.some(patch => inOval(x, z, patch) < 1)) return G.MUD;
    return G.FIELD;
}

// ── Lookup tables, filled once for each map: the rules read these thousands of times a turn ──

let kindMap;   // kind of ground at each cell's centre
let highMap;   // height at each cell's corners
let steep;     // slope at each cell's centre, metres up per metre along
let tallMap;   // height of the building on each cell, 0 where there is none

const cellAt = (x, z) => mid(z / CELL | 0, 0, GZ - 1) * GX + mid(x / CELL | 0, 0, GX - 1);
const cellX = cell => (cell % GX + .5) * CELL;
const cellZ = cell => ((cell / GX | 0) + .5) * CELL;
const kindAt = (x, z) => kindMap[cellAt(x, z)];

/** Terrain height, blended smoothly between the four corners of the cell. */
function ground(x, z) {
    const gx = mid(x / CELL, 0, GX - .001), gz = mid(z / CELL, 0, GZ - .001);
    const i = gx | 0, j = gz | 0, u = gx - i, v = gz - j, top = j * (GX + 1) + i, bottom = top + GX + 1;
    return (highMap[top] * (1 - u) + highMap[top + 1] * u) * (1 - v) + (highMap[bottom] * (1 - u) + highMap[bottom + 1] * u) * v;
}

const BRIDGE_DECK = 3.6, WATER_LEVEL = 1.2;

/** Height that a unit stands at: the bridge deck, the water's surface or the ground. */
function surface(x, z) {
    const kind = kindAt(x, z);
    return kind === G.BRIDGE ? BRIDGE_DECK : kind === G.WATER ? WATER_LEVEL : ground(x, z);
}

const wallHeight = storeys => storeys > 2 ? storeys * 3 + 2 : 8;

function fillTables() {
    kindMap = new Uint8Array(GX * GZ); tallMap = new Uint8Array(GX * GZ); steep = new Float32Array(GX * GZ);
    highMap = new Float32Array((GX + 1) * (GZ + 1));
    for (let j = 0; j <= GZ; j++) for (let i = 0; i <= GX; i++) highMap[j * (GX + 1) + i] = rawHeight(i * CELL, j * CELL);
    for (let cell = 0; cell < GX * GZ; cell++) {
        const x = cellX(cell), z = cellZ(cell);
        kindMap[cell] = rawKind(x, z);
        if (kindMap[cell] === G.HOUSE) tallMap[cell] = Math.max(...HOUSES.filter(house => insideHouse(x, z, house)).map(house => wallHeight(house[5])));
        steep[cell] = Math.hypot(ground(x + 5, z) - ground(x - 5, z), ground(x, z + 5) - ground(x, z - 5)) / 10;
    }
    for (const { k, x, z, turn } of PROPS) if (PROP_KINDS[k].solid) {
        // The cell it stands on, and for long things also the cells under both ends.
        const reach = Math.max(0, PROP_KINDS[k].l * PROP_SCALE - 2.5);
        for (const along of reach ? [-reach, 0, reach] : [0]) {
            const cell = cellAt(x - Math.sin(turn) * along, z + Math.cos(turn) * along);
            if (kindMap[cell] !== G.HOUSE && kindMap[cell] !== G.WATER) kindMap[cell] = G.OBSTACLE;
        }
    }
}

const madeMaps = new Map(); // tables of the maps used so far, by id

/** Put a map in place. Every rule works on it from now on, until another one is chosen. */
function useMap(id) {
    if (MAP && MAP.id === id) return MAP;
    MAP = MAPS[id];
    GOAL = MAP.goal; RIVERS = !!MAP.river;
    ({ BRIDGES, ROADS, WOODS, MUD, HILLS, HEAPS, LINES, TRENCHES, HOUSES, PROPS } = MAP.shapes);
    const made = madeMaps.get(id);
    if (made) ({ kindMap, highMap, steep, tallMap } = made);
    else {
        fillTables();
        madeMaps.set(id, { kindMap, highMap, steep, tallMap });
    }
    return MAP;
}

/** A usable map position: real numbers, inside the map. */
const isPoint = p => !!p && Number.isFinite(p.x) && Number.isFinite(p.z) && p.x >= 0 && p.x <= MW && p.z >= 0 && p.z <= MH;
