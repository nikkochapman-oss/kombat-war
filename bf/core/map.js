// Kombat-War core — the battlefield: terrain shapes, heights and what kind of ground lies where.
//
// Distances are metres. x runs across the map, z runs down it, and heights are above the river bed.
// Every shape is listed once and repeated turned halfway round, so both sides get exactly the same ground.

const MW = 1000, MH = 1400;             // map width and height
const CELL = 5;                         // lookup tables hold one value per 5 x 5 m cell
const GX = MW / CELL, GZ = MH / CELL;   // cells across and down
const GOAL = { x: 500, z: 700, r: 75 }; // the bridge both sides fight for
const GOAL_WIN = 5;                     // rounds of holding it alone that win the battle

const mid = (value, low, high) => Math.max(low, Math.min(high, value));
const gap = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const flip = ([x, z, ...rest]) => [MW - x, MH - z, ...rest];
const both = shapes => [...shapes, ...shapes.map(flip)];

// ── Shapes ──

const RIVER_W = 17; // from the middle of the river to its bank
const riverZ = x => 700 + (x - 500) * .42 + 55 * Math.sin((x - 500) / 135);
const BRIDGES = [500, 190, 810].map(x => ({ x, z: riverZ(x) }));
const BRIDGE_HALF_WIDTH = 8, BRIDGE_HALF_LENGTH = 36;

const roadX = z => 500 + 80 * Math.sin((z - 700) / 175);
const ROAD_HALF_WIDTH = 6;
const ROADS = (() => {
    const main = [];
    for (let z = 0; z <= MH; z += 20) main.push([roadX(z), z]);
    const west = [[190, 575], [185, 640], [200, 740], [235, 850], [300, 960], [380, 1040], [roadX(1080), 1080]];
    const lane = [[roadX(1080), 1080], [640, 1050], [760, 1040], [880, 1080], [1000, 1090]];
    const track = [[190, 575], [180, 480], [130, 380], [60, 300], [0, 280]];
    const turned = line => line.map(point => flip(point));
    return [main, west, turned(west), lane, turned(lane), track, turned(track)];
})();

// Woods, mud and hills: [x, z, radius across, radius down] or [x, z, radius, height].
const WOODS = both([
    [250, 1130, 95, 60], [130, 980, 70, 95], [820, 1190, 110, 65], [330, 830, 60, 45], [690, 860, 62, 48],
    [900, 930, 60, 50], [90, 760, 55, 60], [470, 960, 34, 26], [560, 1290, 45, 26],
]);
const MUD = both([[440, 790, 55, 30], [280, 700, 50, 34], [740, 1110, 48, 34], [620, 800, 36, 24], [380, 1000, 40, 26]]);
const HILLS = both([[180, 1090, 130, 14], [860, 1090, 150, 17], [600, 1160, 120, 7], [400, 900, 110, 8], [760, 880, 90, 11], [60, 880, 110, 12]]);

// Tree lines and trenches are lines of [x, z] points.
const withTurned = lines => lines.flatMap(line => [line, line.map(point => flip(point))]);
const LINES = withTurned([[[420, 1160], [700, 1175]], [[60, 1240], [330, 1265]], [[700, 960], [840, 985]], [[575, 850], [640, 940]]]);
const TRENCHES = withTurned([[[360, 905], [400, 890], [430, 900], [470, 885]], [[590, 1000], [625, 985], [660, 1000]]]);
const TREE_LINE_HALF_WIDTH = 7, TRENCH_HALF_WIDTH = 4;

// Buildings: [x, z, half width, half length, turn in radians, storeys]
const HOUSES = both([
    [455, 745, 13, 9, .3, 1], [503, 769, 10, 15, .2, 1], [432, 778, 9, 13, .1, 1], [569, 801, 14, 10, -.2, 2],
    [440, 710, 10, 12, .5, 1], [521, 803, 11, 9, 0, 1], [608, 744, 9, 12, .4, 1], [585, 718, 10, 10, .1, 2],
    [338, 969, 14, 10, .6, 1], [340, 1028, 9, 9, .6, 1], [800, 1020, 18, 11, .1, 1], [835, 1010, 9, 12, .1, 1], [650, 1025, 12, 9, -.1, 1],
]);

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
const riverD = (x, z) => Math.abs(z - riverZ(x)) * .87;

function insideHouse(x, z, [cx, cz, halfWidth, halfLength, turn]) {
    const dx = x - cx, dz = z - cz, cos = Math.cos(turn), sin = Math.sin(turn);
    return Math.abs(dx * cos + dz * sin) < halfWidth && Math.abs(-dx * sin + dz * cos) < halfLength;
}

const onBridge = (x, z) => BRIDGES.some(b => Math.abs(x - b.x) < BRIDGE_HALF_WIDTH && Math.abs(z - b.z) < BRIDGE_HALF_LENGTH);

// ── Height and ground, worked out from the shapes ──

function rawHeight(x, z) {
    let height = 6 + 1.6 * Math.cos((x - 500) / 61) * Math.cos((z - 700) / 83) + 1.1 * Math.cos((x - 500 + (z - 700) * .7) / 37);
    for (const [cx, cz, radius, rise] of HILLS) height += rise * Math.exp(-((x - cx) ** 2 + (z - cz) ** 2) / (radius * radius));
    // The land eases down to the river over 60 m, then drops into its bed.
    const fromRiver = riverD(x, z), t = mid((fromRiver - RIVER_W) / 60, 0, 1), ease = t * t * (3 - 2 * t);
    const bed = fromRiver < RIVER_W + 4 ? 3.4 * mid((RIVER_W + 4 - fromRiver) / 8, 0, 1) : 0;
    return (2.2 + (height - 2.2) * ease) - bed;
}

const G = { FIELD: 0, MUD: 1, WOODS: 2, TRENCH: 3, ROAD: 4, BRIDGE: 5, WATER: 6, HOUSE: 7 };
const GROUND_NAME = ['open field', 'mud', 'woods', 'a trench', 'road', 'a bridge', 'water', 'a building'];

/** Kind of ground at a point. The order matters: a road through a wood is a road. */
function rawKind(x, z) {
    if (HOUSES.some(house => insideHouse(x, z, house))) return G.HOUSE;
    if (onBridge(x, z)) return G.BRIDGE;
    if (riverD(x, z) < RIVER_W) return G.WATER;
    if (ROADS.some(road => lineD(x, z, road) < ROAD_HALF_WIDTH)) return G.ROAD;
    if (TRENCHES.some(trench => lineD(x, z, trench) < TRENCH_HALF_WIDTH)) return G.TRENCH;
    if (WOODS.some(wood => inOval(x, z, wood) < 1)) return G.WOODS;
    if (LINES.some(line => lineD(x, z, line) < TREE_LINE_HALF_WIDTH)) return G.WOODS;
    if (MUD.some(patch => inOval(x, z, patch) < 1)) return G.MUD;
    return G.FIELD;
}

// ── Lookup tables, filled once: the rules read these thousands of times a turn ──

const kindMap = new Uint8Array(GX * GZ);               // kind of ground at each cell's centre
const highMap = new Float32Array((GX + 1) * (GZ + 1)); // height at each cell's corners
const steep = new Float32Array(GX * GZ);               // slope at each cell's centre, metres up per metre along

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

(function fillTables() {
    for (let j = 0; j <= GZ; j++) for (let i = 0; i <= GX; i++) highMap[j * (GX + 1) + i] = rawHeight(i * CELL, j * CELL);
    for (let cell = 0; cell < GX * GZ; cell++) {
        const x = cellX(cell), z = cellZ(cell);
        kindMap[cell] = rawKind(x, z);
        steep[cell] = Math.hypot(ground(x + 5, z) - ground(x - 5, z), ground(x, z + 5) - ground(x, z - 5)) / 10;
    }
})();

/** A usable map position: real numbers, inside the map. */
const isPoint = p => !!p && Number.isFinite(p.x) && Number.isFinite(p.z) && p.x >= 0 && p.x <= MW && p.z >= 0 && p.z <= MH;
