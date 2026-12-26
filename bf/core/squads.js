// Kombat-War core — soldiers as people: where each one stands, what hides him, and riding in vehicles.
//
// A squad has a middle (unit.x, unit.z) and six men at offsets from it. Every man has his own cover and can be seen
// and shot at only where he stands. The squad's shape decides how the men arrange themselves around a place:
//   cover    along a trench, behind walls or among trees, whatever is near; in the open it is a loose line
//   line     side by side, all guns forward
//   spread   far apart, so that one blast cannot catch everyone
//   stack    tight along the sheltered side of a building, or in a narrow column

const SHAPES = {
    cover: { n: 'Take cover', tip: 'Spreads along a trench, or shelters behind walls and trees.' },
    line: { n: 'Firing line', tip: 'Side by side, so every rifle can fire forward.' },
    spread: { n: 'Spread out', tip: 'Far apart, so one blast cannot catch everyone.' },
    stack: { n: 'Stack up', tip: 'Tight against the sheltered side of a building.' },
};
const FORM_COST = 10;       // metres of movement to change shape
const SHELTER_REACH = 18;   // men look for shelter this far from the place they were sent to
const WALL_COVER_RANGE = 4; // this close to a wall a man can use it
const PROP_COVER_RANGE = 3; // and this close to a wrecked car, sandbags and the like
const MAN_HEIGHT = 1.3;
const BOARD_COST = 15, BOARD_RANGE = 30, UNLOAD_RANGE = 25;
const BAIL_OUT_CHANCE = .5; // for each man when his vehicle is destroyed

// ── Shelter on the map, listed once ──

const canStand = (x, z) => x > 1 && z > 1 && x < MW - 1 && z < MH - 1 && TOLL.foot[kindAt(x, z)] > 0;

/** Points every `step` metres along a line of [x, z] points. */
function pointsAlong(line, step) {
    const points = [];
    let carry = 0;
    for (let i = 1; i < line.length; i++) {
        const [ax, az] = line[i - 1], [bx, bz] = line[i], length = Math.hypot(bx - ax, bz - az);
        let at = carry;
        for (; at < length; at += step) points.push({ x: ax + (bx - ax) * at / length, z: az + (bz - az) * at / length });
        carry = at - length;
    }
    return points;
}
const trenchPosts = perMap(() => TRENCHES.flatMap(line => pointsAlong(line, 3.2)));

/** Places to stand against the walls of a building, or behind something smaller: { x, z, outX, outZ }, with the direction that faces away from the wall. */
function wallPosts([cx, cz, halfWidth, halfLength, turn]) {
    const cos = Math.cos(turn), sin = Math.sin(turn), posts = [];
    const add = (u, v, outU, outV) => {
        const outX = outU * cos - outV * sin, outZ = outU * sin + outV * cos;
        // The lookup table is coarser than the wall, so step out until the ground counts as free.
        for (let off = 1.2; off < 6; off += .4) {
            const x = cx + (u + outU * off) * cos - (v + outV * off) * sin, z = cz + (u + outU * off) * sin + (v + outV * off) * cos;
            if (canStand(x, z)) { posts.push({ x, z, outX, outZ }); return; }
        }
    };
    for (let u = -halfWidth + .8; u <= halfWidth - .8; u += 1.9) { add(u, halfLength, 0, 1); add(u, -halfLength, 0, -1); }
    for (let v = -halfLength + .8; v <= halfLength - .8; v += 1.9) { add(halfWidth, v, 1, 0); add(-halfWidth, v, -1, 0); }
    return posts;
}
const boxOf = ({ k, x, z, turn }) => [x, z, PROP_KINDS[k].w * PROP_SCALE, PROP_KINDS[k].l * PROP_SCALE, turn];
const shelterPosts = perMap(() => [...HOUSES, ...PROPS.filter(prop => PROP_KINDS[prop.k].solid).map(boxOf)].map(wallPosts).filter(posts => posts.length));
const craters = perMap(() => PROPS.filter(prop => !PROP_KINDS[prop.k].solid));

// ── Arranging the men ──

/** Turn (to the right, forward) into an offset on the map for a squad that faces `face`. */
const facing = (right, forward, face) => ({ x: right * Math.cos(face) + forward * Math.sin(face), z: right * Math.sin(face) - forward * Math.cos(face) });

const OPEN_ORDER = {
    cover: [[-9, 0], [-5.4, 1.5], [-1.8, 0], [1.8, 1.5], [5.4, 0], [9, 1.5]],
    line: [[-10, 0], [-6, 0], [-2, 0], [2, 0], [6, 0], [10, 0]],
    spread: [[-14, 2], [-7, -7], [-4, 7], [4, -5], [8, 6], [15, -1]],
    stack: [[-.8, 2.6], [.8, 1.6], [-.8, .4], [.8, -.6], [-.8, -1.8], [.8, -2.8]],
};

/** Best posts first, each at least its own `room` away from those already taken. */
function takePosts(posts, count) {
    const taken = [];
    for (const post of posts.sort((a, b) => b.worth - a.worth)) {
        if (taken.length === count) break;
        if (taken.every(other => Math.hypot(other.x - post.x, other.z - post.z) >= Math.min(post.room, other.room))) taken.push(post);
    }
    return taken;
}

/** Posts near (x, z) that shelter a man from fire coming from direction `face`. */
function sheltersNear(x, z, face, wallsOnly) {
    const threatX = Math.sin(face), threatZ = -Math.cos(face), posts = [];
    const add = (post, worth, room) => {
        const distance = Math.hypot(post.x - x, post.z - z);
        if (distance <= SHELTER_REACH) posts.push({ x: post.x, z: post.z, worth: worth - distance * .06, room });
    };
    for (const wall of shelterPosts()) {
        if (Math.hypot(wall[0].x - x, wall[0].z - z) > 60) continue;
        // The wall must stand between the man and the threat.
        for (const post of wall) if (post.outX * threatX + post.outZ * threatZ < -.35) add(post, 2.6, 1.8);
    }
    if (wallsOnly) return posts;
    for (const post of trenchPosts()) add(post, 3, 3);
    for (const { x: cx, z: cz } of craters()) for (const side of [-1.6, 1.6]) add({ x: cx + side, z: cz }, 2.3, 3);
    for (let dz = -12; dz <= 12; dz += 4) for (let dx = -12; dx <= 12; dx += 4) if (kindAt(x + dx, z + dz) === G.WOODS) add({ x: x + dx, z: z + dz }, 2, 3.5);
    return posts;
}

/** Where `count` men stand on the map when a squad takes this shape around (x, z), facing `face`. */
function formation(shape, x, z, face, count = 6) {
    const posts = shape === 'cover' || shape === 'stack' ? takePosts(sheltersNear(x, z, face, shape === 'stack'), count) : [];
    // One or two sheltered men and the rest in the open is no shape at all.
    const spots = posts.length >= count / 2 ? posts.map(({ x: px, z: pz }) => ({ x: px, z: pz })) : [];
    for (const [right, forward] of OPEN_ORDER[shape]) {
        if (spots.length === count) break;
        let { x: dx, z: dz } = facing(right, forward, face), pull = 1;
        while (pull > .05 && !canStand(x + dx * pull, z + dz * pull)) pull -= .1; // come in from water or a wall
        spots.push({ x: x + dx * pull, z: z + dz * pull });
    }
    return spots;
}

/** Direction the men should guard: the nearest enemy they know of, else the bridge, else the enemy's side of the map. */
function guardFace(state, unit, x, z) {
    let nearest = null, best = 600;
    for (const other of state.units) {
        const distance = Math.hypot(other.x - x, other.z - z);
        if (other.side !== unit.side && !KINDS[other.k].air && distance < best && seen(state, unit.side, other)) { best = distance; nearest = other; }
    }
    const ahead = nearest || (Math.hypot(state.goal.x - x, state.goal.z - z) > 90 ? state.goal : { x, z: unit.side ? MH : 0 });
    return Math.atan2(ahead.x - x, z - ahead.z);
}

/** Put the squad's men around (x, z). The squad's middle becomes the man nearest to their centre, so it is always a place where someone stands. */
function placeSquad(unit, x, z, face, shape = unit.shape) {
    const standing = unit.men.filter(man => man.hp > 0), spots = formation(shape, x, z, face, standing.length);
    let middle = { x, z };
    if (shape === 'cover' || shape === 'stack') {
        const centreX = spots.reduce((sum, spot) => sum + spot.x, 0) / spots.length, centreZ = spots.reduce((sum, spot) => sum + spot.z, 0) / spots.length;
        middle = spots.reduce((a, b) => Math.hypot(b.x - centreX, b.z - centreZ) < Math.hypot(a.x - centreX, a.z - centreZ) ? b : a);
    }
    unit.x = middle.x; unit.z = middle.z; unit.face = face; unit.shape = shape;
    standing.forEach((man, i) => { man.x = spots[i].x - middle.x; man.z = spots[i].z - middle.z; });
}

/** Where the men would stand after a move to (x, z), for the player to see beforehand. */
const previewSquad = (state, unit, x, z, shape = unit.shape, face = guardFace(state, unit, x, z)) => formation(shape, x, z, face, alive(unit));

/** Order a squad to change shape on the spot, facing `face` or whatever it should guard. Free in the set-up phase. Returns events or null. */
function doForm(state, unit, shape, face) {
    if (state.over || !canOrder(state, unit) || !unit.men || !Object.hasOwn(SHAPES, shape) || unit.left < FORM_COST) return null;
    if (face !== undefined && !Number.isFinite(face)) return null;
    const known = knownEnemies(state, unit.side);
    placeSquad(unit, unit.x, unit.z, face ?? guardFace(state, unit, unit.x, unit.z), shape);
    if (!state.setup) unit.left -= FORM_COST;
    state.orders.push({ do: 'form', unit: unit.id, shape, ...(face === undefined ? {} : { face }) });
    const events = [{ t: 'form', id: unit.id }];
    events.revealed = findsNewEnemy(state, unit.side, known);
    return events;
}

const knownEnemies = (state, side) => new Set(state.units.filter(other => other.side !== side && seen(state, side, other)).map(enemy => enemy.id));
const findsNewEnemy = (state, side, known) => state.units.some(other => other.side !== side && !known.has(other.id) && seen(state, side, other));

// ── Each man's own cover and view ──

const spotOf = (unit, man) => ({ x: unit.x + man.x, z: unit.z + man.z });

// Everything that gives cover, sorted into squares of the map so that only what is close has to be tested.
const SQUARE = 50;
const coverSquares = perMap(() => {
    const squares = new Map();
    const boxes = [
        ...HOUSES.map(([x, z, w, l, turn]) => [x, z, w + WALL_COVER_RANGE, l + WALL_COVER_RANGE, turn]),
        ...PROPS.map(prop => { const [x, z, w, l, turn] = boxOf(prop), reach = PROP_KINDS[prop.k].solid ? PROP_COVER_RANGE : 0; return [x, z, w + reach, l + reach, turn]; }),
    ];
    for (const box of boxes) {
        const [x, z, w, l] = box, far = Math.hypot(w, l);
        for (let i = Math.floor((x - far) / SQUARE); i <= (x + far) / SQUARE; i++) for (let j = Math.floor((z - far) / SQUARE); j <= (z + far) / SQUARE; j++) {
            const key = j * 100 + i;
            if (!squares.has(key)) squares.set(key, []);
            squares.get(key).push(box);
        }
    }
    return squares;
});
const nearWall = (x, z) => (coverSquares().get(Math.floor(z / SQUARE) * 100 + Math.floor(x / SQUARE)) || []).some(box => insideHouse(x, z, box));

/** Share of fire that a man at this place avoids, 0 to 1. */
function manCover(x, z, weapon = {}) {
    const under = kindAt(x, z);
    if (under === G.TRENCH) return weapon.airburst ? .3 : .6; // an airburst comes from above
    if (under === G.WOODS) return .4;
    return nearWall(x, z) ? .35 : 0;
}

/** Distance within which a man at this place is found, or Infinity if he is in the open. */
function manHides(unit, x, z, fromAir = false) {
    if (unit.loud) return Infinity;
    const under = kindAt(x, z);
    return under === G.WOODS ? FOUND.manInWoods[+fromAir] : under === G.TRENCH ? FOUND.manInTrench[+fromAir] : Infinity;
}

/** The places a unit looks from. For a squad these are the man nearest to `target` and the one furthest out to the side. */
function eyesOf(unit, target) {
    if (!unit.men) return [unit];
    const spots = unit.men.filter(man => man.hp > 0).map(man => spotOf(unit, man));
    if (spots.length < 2) return spots;
    const nearest = spots.reduce((a, b) => gap(b, target) < gap(a, target) ? b : a);
    const dx = target.x - nearest.x, dz = target.z - nearest.z;
    const aside = spot => Math.abs((spot.x - nearest.x) * dz - (spot.z - nearest.z) * dx);
    return [nearest, spots.reduce((a, b) => aside(b) > aside(a) ? b : a)];
}

// The last answer for each target. Several weapons and rules ask the same question in a row.
const lastExposed = new WeakMap();

/** Who of a unit is on his feet, and where: everything about its men that sight depends on. */
const onFeet = unit => (unit.men || []).flatMap((man, i) => man.hp > 0 ? [i, man.x, man.z] : []);

/** Numbers of the standing men of a squad that `unit` has a clear line to. */
function exposedMen(state, unit, target) {
    const key = [unit.id, unit.x, unit.z, ...onFeet(unit), target.x, target.z, ...onFeet(target), state.smokes.length, state.turn], last = lastExposed.get(target);
    if (last && last.smokes === state.smokes && last.key.length === key.length && last.key.every((value, i) => value === key[i])) return last.men;
    const eyes = eyesOf(unit, target), eye = KINDS[unit.k].eye;
    const men = target.men.map((man, i) => i).filter(i => target.men[i].hp > 0 && eyes.some(from => clear(state, from, eye, spotOf(target, target.men[i]), MAN_HEIGHT)));
    lastExposed.set(target, { key, smokes: state.smokes, men });
    return men;
}

/** Numbers of the men of a squad who have a clear line to the target. */
function shootersAt(state, unit, target) {
    const { eye } = KINDS[unit.k];
    let aim = target, height = target.k ? bodyHeight(KINDS[target.k]) : 1;
    if (target.men) {
        const exposed = exposedMen(state, unit, target);
        if (!exposed.length) return [];
        aim = exposed.map(i => spotOf(target, target.men[i])).reduce((a, b) => gap(b, unit) < gap(a, unit) ? b : a);
    }
    return unit.men.map((man, i) => i).filter(i => unit.men[i].hp > 0 && clear(state, spotOf(unit, unit.men[i]), eye, aim, height));
}

/** Has `unit` a clear line of fire to a unit or a point? */
function hasLine(state, unit, target) {
    if (target.men) return exposedMen(state, unit, target).length > 0;
    const height = target.k ? bodyHeight(KINDS[target.k]) : 1;
    return eyesOf(unit, target).some(from => clear(state, from, KINDS[unit.k].eye, target, height));
}

// ── Riding ── a squad inside a vehicle is in carrier.riders and not in state.units, so nothing can see or hit it

const seatsOf = unit => KINDS[unit.k].seats || 0;

/** Why this squad cannot board this vehicle, or ''. It may still have to walk there first. */
function whyNoBoarding(state, unit, carrier) {
    if (!unit?.men || !carrier || carrier.side !== unit.side || !seatsOf(carrier)) return 'Cannot carry soldiers';
    if (carrier.riders.length) return 'Already full';
    if (alive(unit) > seatsOf(carrier)) return 'Not enough seats';
    if (kindAt(carrier.x, carrier.z) === G.WATER) return 'The vehicle is in the water';
    return unit.left < BOARD_COST ? 'Not enough movement left' : '';
}

/** Order a squad into a vehicle, walking up to it first if need be. In the set-up phase it is simply put inside. Returns events or null. */
function doBoard(state, unit, carrier) {
    if (state.over || !canOrder(state, unit) || whyNoBoarding(state, unit, carrier)) return null;
    let events = [];
    if (!state.setup && gap(unit, carrier) > BOARD_RANGE) {
        events = doMove(state, unit, carrier.x, carrier.z);
        if (!events) return null;
        if (gap(unit, carrier) > BOARD_RANGE || unit.left < BOARD_COST) return events; // held up on the way
    }
    const { revealed } = events;
    if (!state.setup) unit.left -= BOARD_COST;
    state.units.splice(state.units.indexOf(unit), 1);
    carrier.riders.push(unit);
    state.orders.push({ do: 'board', unit: unit.id, carrier: carrier.id });
    events.push({ t: 'board', id: unit.id, carrier: carrier.id });
    events.revealed = Boolean(revealed);
    return events;
}

function whyNoUnloading(state, carrier, point) {
    if (!carrier.riders?.length) return 'Nobody aboard';
    if (!isPoint(point)) return 'Off the map';
    if (gap(carrier, point) > UNLOAD_RANGE) return 'Too far from the vehicle';
    return canStand(point.x, point.z) ? '' : 'No room there';
}

/**
 * Let the squad out at a point beside the vehicle. A squad that has not acted this round joins the vehicle's group at
 * once with half its movement. One that boarded in its own turn this round has no movement left: the ride was its move.
 */
function doUnload(state, carrier, point) {
    if (state.over || !canOrder(state, carrier) || whyNoUnloading(state, carrier, point)) return null;
    const known = knownEnemies(state, carrier.side), squad = carrier.riders.pop();
    placeSquad(squad, point.x, point.z, guardFace(state, squad, point.x, point.z));
    state.units.push(squad);
    if (state.setup) refresh(squad);
    else if (squad.acted === state.turn) squad.left = 0; // the ride was its movement
    else joinGroup(state, squad, carrier, 'Dismounted');
    state.orders.push({ do: 'unload', unit: carrier.id, x: point.x, z: point.z });
    const events = [{ t: 'unload', id: squad.id, carrier: carrier.id, x: squad.x, z: squad.z }];
    events.revealed = findsNewEnemy(state, squad.side, known);
    return events;
}

/** When a vehicle is destroyed, some of the squad inside get out beside the wreck. */
function bailOut(state, carrier, events) {
    for (const squad of carrier.riders || []) {
        for (const man of squad.men) if (man.hp > 0 && random(state) >= BAIL_OUT_CHANCE) fall(state, squad, squad.men.indexOf(man));
        const survivors = alive(squad);
        events.push({ t: 'bail', id: squad.id, x: carrier.x, z: carrier.z, side: squad.side, n: survivors });
        if (!survivors) continue;
        placeSquad(squad, carrier.x, carrier.z, squad.face, 'cover');
        state.units.push(squad);
    }
    carrier.riders = [];
}
