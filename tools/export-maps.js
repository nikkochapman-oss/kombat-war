// Writes every map in a form that another engine can read, for the PC version.
//   node tools/export-maps.js [folder = build/maps]
//
// For each map:
//   <id>.json        size, goal, light, and every shape with its place in metres: roads, trenches, tree lines, woods,
//                    buildings and things { kind, x, y, z, turn, size }. x runs east, z south, y up; turn is clockwise from above.
//   <id>-height.r16  height as 16-bit little-endian numbers, 1009 x 1009, as Unreal's landscape import wants it.
//                    0 is `heightRange[0]` metres, 65535 is `heightRange[1]`. The picture covers the whole map,
//                    so scale it to 1000 m across and 1400 m down.
//   <id>-ground.r8   kind of ground, one byte per 5 x 5 m cell, 200 x 280, numbered as in `groundNames`
const fs = require('fs'), path = require('path');
const { rules } = require('../tests/core/load');
const { MAPS, MISSIONS, PROP_KINDS, PROP_SCALE, GROUND_NAME, MW, MH, useMap, ground } = rules;
const folder = path.resolve(process.argv[2] || path.join(__dirname, '..', 'build', 'maps')), SIDE = 1009, HEIGHT = [-5, 95];

const round = value => typeof value === 'number' ? +value.toFixed(3) : value;
const lines = list => list.map(line => line.map(([x, z]) => ({ x: round(x), y: round(ground(x, z)), z: round(z) })));
const ovals = list => list.map(([x, z, across, down]) => ({ x, z, across, down }));

fs.mkdirSync(folder, { recursive: true });
for (const id of Object.keys(MAPS)) {
    const { n, text, goal, mood, shapes, road } = useMap(id), first = road ? 1 : 0;
    const heights = Buffer.alloc(SIDE * SIDE * 2);
    for (let j = 0; j < SIDE; j++) for (let i = 0; i < SIDE; i++) {
        const share = (ground(i / (SIDE - 1) * MW, j / (SIDE - 1) * MH) - HEIGHT[0]) / (HEIGHT[1] - HEIGHT[0]);
        if (share < 0 || share > 1) throw new Error(`${id} is higher or lower than HEIGHT allows`);
        heights.writeUInt16LE(Math.round(share * 65535), (j * SIDE + i) * 2);
    }
    const description = {
        id, name: n, look: text, size: { x: MW, z: MH }, heightRange: HEIGHT, groundNames: GROUND_NAME, mood,
        goals: [goal, ...MISSIONS.filter(mission => mission.map === id).map(mission => mission.goal)].map(({ n: name, x, z, r }) => ({ name, x: round(x), z: round(z), r })),
        mainRoad: road ? lines([shapes.ROADS[0]])[0] : null, streets: lines(shapes.ROADS.slice(first, first + shapes.streets)), dirtRoads: lines(shapes.ROADS.slice(first + shapes.streets)),
        bridges: shapes.BRIDGES, trenches: lines(shapes.TRENCHES), treeLines: lines(shapes.LINES), rails: lines(shapes.RAILS), woods: ovals(shapes.WOODS), mud: ovals(shapes.MUD),
        buildings: shapes.HOUSES.map(([x, z, w, l, turn, storeys, style = 'house']) => ({ kind: style, x: round(x), y: round(ground(x, z)), z: round(z), turn: round(turn), size: { x: round(w * 2), z: round(l * 2) }, storeys })),
        things: shapes.PROPS.map(({ k, x, z, turn }) => ({ kind: k, name: PROP_KINDS[k].n, x, y: round(ground(x, z)), z, turn, size: { x: round(PROP_KINDS[k].w * 2 * PROP_SCALE), y: round(PROP_KINDS[k].h * PROP_SCALE), z: round(PROP_KINDS[k].l * 2 * PROP_SCALE) } })),
        yards: shapes.YARDS.map(([x, z, w, l, turn, surface]) => ({ surface, x, z, turn, size: { x: w * 2, z: l * 2 } })),
    };
    fs.writeFileSync(path.join(folder, `${id}.json`), JSON.stringify(description, null, 1));
    fs.writeFileSync(path.join(folder, `${id}-height.r16`), heights);
    fs.writeFileSync(path.join(folder, `${id}-ground.r8`), Buffer.from(rules.kindMap));
    console.log(`${id}: ${description.buildings.length} buildings, ${description.things.length} things`);
}
