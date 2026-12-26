// Writes every map in a form that another engine can read, for the PC version.
//   node tools/export-maps.js [folder = build/maps]
//
// For each map:
//   <id>.json        size, goal, light, and every shape with its place in metres: roads, trenches, tree lines, woods,
//                    buildings and things { kind, x, y, z, turn, size }. x runs east, z south, y up; turn is clockwise from above.
//                    fields { crop, rows, corners }, rows being the direction of the plants, and plants { kind, x, y, z, turn, size },
//                    where size 1 is a full-grown plant, as the phone game lays them out.
//   <id>-land.f32    height in metres, 32-bit little-endian numbers, one every 5 m, row by row from the north-west. It reaches
//                    `land.margin` metres beyond the map on every side, so that a camera never sees the edge of the world.
//   <id>-ground.r8   kind of ground, one byte per 5 x 5 m cell, 200 x 280, numbered as in `groundNames`
const fs = require('fs'), path = require('path');
const { rules, loadTerrain } = require('../tests/core/load');
const { MAPS, MISSIONS, PROP_KINDS, PROP_SCALE, GROUND_NAME, MW, MH, useMap, ground, rawHeight, CELL } = rules;
const folder = path.resolve(process.argv[2] || path.join(__dirname, '..', 'build', 'maps')), MARGIN = 250;

const round = value => typeof value === 'number' ? +value.toFixed(3) : value;
const lines = list => list.map(line => line.map(([x, z]) => ({ x: round(x), y: round(ground(x, z)), z: round(z) })));
const ovals = list => list.map(([x, z, across, down]) => ({ x, z, across, down }));

const TREES = ['oak', 'poplar', 'birch', 'pine'];
const Terrain = loadTerrain();

/** Fields and plants. A plot counts only on its own side of the main road and the river, so it is cut off there. */
function growing(map) {
    const { fields, trees, bushes, bales } = Terrain.layout(), inPlay = field => field.p.some(([x, z]) => x > -MARGIN && z > -MARGIN && x < MW + MARGIN && z < MH + MARGIN);
    const plants = (kind, list) => list.map(({ x, z, s, turn }) => ({ kind, x: round(x), y: round(ground(x, z)), z: round(z), turn: round(turn), size: round(s) }));
    return {
        borders: { eastOf: line(z => [map.eastOf(z), z], MH), southOf: line(x => [x, map.southOf(x)], MW) },
        fields: fields.filter(inPlay).map(({ kind, A, east, south, p }) => ({ crop: kind, rows: round(A), east, south, corners: p.map(point => point.map(round)) })),
        plants: [...trees.flatMap((list, i) => plants(TREES[i], list)), ...plants('bush', bushes), ...plants('bales', bales)],
    };
}
const land = { margin: MARGIN, step: CELL, across: (MW + 2 * MARGIN) / CELL + 1, down: (MH + 2 * MARGIN) / CELL + 1 };
function landHeights() {
    const heights = new Float32Array(land.across * land.down);
    for (let j = 0; j < land.down; j++) for (let i = 0; i < land.across; i++) heights[j * land.across + i] = rawHeight(i * CELL - MARGIN, j * CELL - MARGIN);
    return Buffer.from(heights.buffer);
}

const line = (at, length) => Array.from({ length: length / 10 + 1 }, (_, i) => at(i * 10).map(round));

fs.mkdirSync(folder, { recursive: true });
for (const id of Object.keys(MAPS)) {
    const map = useMap(id), { n, text, goal, mood, shapes, road } = map, first = road ? 1 : 0;
    const description = {
        id, name: n, look: text, size: { x: MW, z: MH }, land, groundNames: GROUND_NAME, mood,
        goals: [goal, ...MISSIONS.filter(mission => mission.map === id).map(mission => mission.goal)].map(({ n: name, x, z, r }) => ({ name, x: round(x), z: round(z), r })),
        mainRoad: road ? lines([shapes.ROADS[0]])[0] : null, streets: lines(shapes.ROADS.slice(first, first + shapes.streets)), dirtRoads: lines(shapes.ROADS.slice(first + shapes.streets)),
        bridges: shapes.BRIDGES, trenches: lines(shapes.TRENCHES), treeLines: lines(shapes.LINES), rails: lines(shapes.RAILS), woods: ovals(shapes.WOODS), mud: ovals(shapes.MUD),
        buildings: shapes.HOUSES.map(([x, z, w, l, turn, storeys, style = 'house']) => ({ kind: style, x: round(x), y: round(ground(x, z)), z: round(z), turn: round(turn), size: { x: round(w * 2), z: round(l * 2) }, storeys })),
        things: shapes.PROPS.map(({ k, x, z, turn }) => ({ kind: k, name: PROP_KINDS[k].n, x, y: round(ground(x, z)), z, turn, size: { x: round(PROP_KINDS[k].w * 2 * PROP_SCALE), y: round(PROP_KINDS[k].h * PROP_SCALE), z: round(PROP_KINDS[k].l * 2 * PROP_SCALE) } })),
        yards: shapes.YARDS.map(([x, z, w, l, turn, surface]) => ({ surface, x, z, turn, size: { x: w * 2, z: l * 2 } })),
        ...growing(map),
    };
    fs.writeFileSync(path.join(folder, `${id}.json`), JSON.stringify(description, null, 1));
    fs.writeFileSync(path.join(folder, `${id}-land.f32`), landHeights());
    fs.writeFileSync(path.join(folder, `${id}-ground.r8`), Buffer.from(rules.kindMap));
    console.log(`${id}: ${description.buildings.length} buildings, ${description.things.length} things`);
}
