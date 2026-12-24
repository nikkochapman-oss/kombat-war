// Kombat-War core — moving. A unit spends metres; rough or steep ground costs more than one metre per metre.

// Cost of one metre by kind of ground, in the order of G. 0 means no way through.
//                 field mud  woods trench road bridge water building obstacle
const TOLL = {
    track:        [1,    1.5, 2.4,  1.6,   .7,  .7,    0,    0,       0],
    wheel:        [1.2,  2.8, 3.5,  3,     .5,  .5,    0,    0,       0],
    foot:         [1,    1.5, 1.25, 1,     .9,  .9,    0,    0,       0],
    air:          [1,    1,   1,    1,     1,   1,     1,    1,       1],
};
const SWIM_TOLL = 3;
const NO_WAY = 1e9;
const MIN_MOVE = 3;            // metres a unit must have left to move at all
const LEG_STEP = 2.5;          // a leg's cost is sampled this often
const WALK_STEP = 7.5;         // while walking, a unit looks where it is going this often
const STRAIGHTEN = 1.02;       // a straight line may cost 2% more than the winding path it replaces

// ── Cost of ground ──

const tollKey = kind => kind.air ? 'air' : kind.drive + (kind.swims ? '+' : '');
const tolls = perMap(() => ({})); // cost of every cell, worked out once per way of moving

function makeTolls(kind) {
    const slopeWeight = kind.drive === 'foot' ? 1 : 1.8;
    return Float32Array.from(kindMap, (under, cell) => {
        if (kind.air) return 1;
        if (under === G.WATER && kind.swims) return SWIM_TOLL;
        return TOLL[kind.drive][under] * (1 + steep[cell] * slopeWeight);
    });
}

const tollsFor = kind => tolls()[tollKey(kind)] ||= makeTolls(kind);
const tollAt = (kind, cell) => tollsFor(kind)[cell];

/** Cost of a straight line between points a and b ([x, z]), or NO_WAY if something is in the way. */
function legCost(kind, a, b, tolls = tollsFor(kind)) {
    const dx = b[0] - a[0], dz = b[1] - a[1], length = Math.hypot(dx, dz), samples = Math.max(1, Math.ceil(length / LEG_STEP));
    let sum = 0;
    for (let i = 0; i < samples; i++) {
        const t = (i + .5) / samples, toll = tolls[cellAt(a[0] + dx * t, a[1] + dz * t)];
        if (!toll) return NO_WAY;
        sum += toll;
    }
    return sum * length / samples;
}

/** Is (x, z) too close to another unit to stop there? Drones only crowd drones. */
function crowded(state, unit, x, z) {
    const kind = KINDS[unit.k];
    return state.units.some(other => {
        const otherKind = KINDS[other.k];
        return other !== unit && !otherKind.air === !kind.air && Math.hypot(other.x - x, other.z - z) < otherKind.size + kind.size;
    });
}

// ── How far a unit can get ──

// Sixteen directions keep the reach round: [cells across, cells down, length in cells].
const DIRS = [
    [1, 0, 1], [-1, 0, 1], [0, 1, 1], [0, -1, 1],
    [1, 1, 1.414], [1, -1, 1.414], [-1, 1, 1.414], [-1, -1, 1.414],
    [2, 1, 2.236], [2, -1, 2.236], [-2, 1, 2.236], [-2, -1, 2.236], [1, 2, 2.236], [1, -2, 2.236], [-1, 2, 2.236], [-1, -2, 2.236],
];
const FIRST_DIAGONAL = 4, FIRST_LONG = 8; // where the diagonal and the knight's-move directions start in DIRS

/** Close every cell that a visible enemy stands on, so that one tank can hold a bridge. */
function withEnemiesInTheWay(state, unit, limit, open, start) {
    const kind = KINDS[unit.k];
    let tolls = open;
    for (const enemy of state.units) {
        const radius = (KINDS[enemy.k].size + kind.size) * .9;
        if (enemy.side === unit.side || KINDS[enemy.k].air || gap(enemy, unit) > limit * 2 + radius || !seen(state, unit.side, enemy)) continue;
        if (tolls === open) tolls = open.slice(); // the shared table must stay as it is
        for (let z = enemy.z - radius; z <= enemy.z + radius; z += 2) for (let x = enemy.x - radius; x <= enemy.x + radius; x += 2) {
            const cell = cellAt(x, z);
            if (cell !== start && Math.hypot(cellX(cell) - enemy.x, cellZ(cell) - enemy.z) < radius) tolls[cell] = 0;
        }
    }
    return tolls;
}

/** Nothing slows a drone, so its reach is a plain circle. */
function flyingReach(start, limit, cost, from) {
    const startI = start % GX, startJ = start / GX | 0, radius = Math.ceil(limit / CELL);
    for (let j = Math.max(0, startJ - radius); j <= Math.min(GZ - 1, startJ + radius); j++) {
        for (let i = Math.max(0, startI - radius); i <= Math.min(GX - 1, startI + radius); i++) {
            const distance = Math.hypot(i - startI, j - startJ) * CELL;
            if (distance <= limit) { cost[j * GX + i] = distance; from[j * GX + i] = start; }
        }
    }
    cost[start] = 0; from[start] = -1;
}

/** May a unit step from cell (i, j) in direction `m`? It may not cut the corner of something solid. */
function cutsCorner(tolls, i, j, m) {
    const [di, dj] = DIRS[m];
    if (m < FIRST_DIAGONAL) return false;
    if (m < FIRST_LONG) return !tolls[j * GX + i + di] || !tolls[(j + dj) * GX + i];
    return !tolls[(j + (dj / 2 | 0)) * GX + i + (di / 2 | 0)] || !tolls[(j + Math.sign(dj)) * GX + i + Math.sign(di)];
}

/** Spread outwards from the start, cheapest cells first (Dijkstra, sorted into bins 2 m wide). */
function drivingReach(start, limit, tolls, cost, from) {
    const bins = [[start]];
    cost[start] = 0;
    for (let b = 0; b < bins.length; b++) for (let q = 0; bins[b] && q < bins[b].length; q++) {
        const cell = bins[b][q], here = cost[cell];
        if ((here / 2 | 0) !== b) continue; // a cheaper way was found since this was noted down
        const i = cell % GX, j = cell / GX | 0, toll = tolls[cell] || 1;
        for (let m = 0; m < DIRS.length; m++) {
            const nextI = i + DIRS[m][0], nextJ = j + DIRS[m][1];
            if (nextI < 0 || nextJ < 0 || nextI >= GX || nextJ >= GZ) continue;
            const next = nextJ * GX + nextI, nextToll = tolls[next];
            if (!nextToll) continue;
            const total = here + DIRS[m][2] * CELL * (toll + nextToll) / 2;
            if (total > limit || total >= cost[next] - .01 || cutsCorner(tolls, i, j, m)) continue;
            cost[next] = total; from[next] = cell;
            (bins[total / 2 | 0] ||= []).push(next);
        }
    }
}

/**
 * How far this unit can get for `limit` metres.
 * Returns { cost, from, start, limit, toll }: metres to reach each cell, the cell before it, and the ground costs used.
 * Pass the state so that visible enemies block the way.
 */
function flood(unit, limit, state) {
    const kind = KINDS[unit.k], start = cellAt(unit.x, unit.z);
    const cost = new Float32Array(GX * GZ).fill(NO_WAY), from = new Int32Array(GX * GZ).fill(-1);
    let toll = tollsFor(kind);
    if (kind.air) flyingReach(start, limit, cost, from);
    else {
        if (state) toll = withEnemiesInTheWay(state, unit, limit, toll, start);
        drivingReach(start, limit, toll, cost, from);
    }
    return { cost, from, start, limit, toll };
}

// ── The path there ──

/** The cell to head for: the one asked for, or else the nearest one the unit can reach and stop in. */
function nearestStop(state, unit, reach, x, z) {
    const wanted = cellAt(x, z);
    if (reach.cost[wanted] <= reach.limit && !crowded(state, unit, x, z)) return wanted;
    let best = -1, bestDistance = NO_WAY;
    for (let cell = 0; cell < reach.cost.length; cell++) {
        if (reach.cost[cell] > reach.limit) continue;
        const cx = cellX(cell), cz = cellZ(cell), distance = (cx - x) ** 2 + (cz - z) ** 2;
        if (distance < bestDistance && !crowded(state, unit, cx, cz)) { bestDistance = distance; best = cell; }
    }
    return best;
}

/** Replace a winding path over cell centres by the longest straight legs that cost no more. */
function straighten(kind, points, cells, reach) {
    const costTo = [0];
    for (let i = 1; i < points.length; i++) costTo.push(costTo[i - 1] + legCost(kind, points[i - 1], points[i], reach.toll));
    const legs = [points[0]];
    let cost = 0;
    for (let i = 0; i < points.length - 1;) {
        let j = Math.min(points.length - 1, i + 60), leg = NO_WAY;
        for (; j > i + 1; j--) {
            leg = legCost(kind, points[i], points[j], reach.toll);
            if (leg < NO_WAY / 10 && leg <= (costTo[j] - costTo[i]) * STRAIGHTEN + .5) break;
        }
        if (j === i + 1) leg = costTo[j] - costTo[i];
        if (leg > NO_WAY / 10) leg = reach.cost[cells[j]] - reach.cost[cells[i]]; // brushes a corner between two open cells
        cost += leg; legs.push(points[j]); i = j;
    }
    return { legs, cost };
}

/** Path to (x, z), or as near as the unit can get: { pts, cost, x, z }, or null if it would not move. */
function route(state, unit, reach, x, z) {
    const goal = nearestStop(state, unit, reach, x, z);
    if (goal < 0) return null;
    const cells = [];
    for (let cell = goal; cell >= 0; cell = reach.from[cell]) cells.unshift(cell);
    const points = cells.map(cell => [cellX(cell), cellZ(cell)]);
    points[0] = [unit.x, unit.z];
    if (goal === cellAt(x, z) && points.length > 1) points[points.length - 1] = [x, z];
    const { legs, cost } = straighten(KINDS[unit.k], points, cells, reach), [endX, endZ] = legs.at(-1);
    if (legs.length < 2 || Math.hypot(endX - unit.x, endZ - unit.z) < 1.5) return null;
    return { pts: legs, cost: Math.min(cost, reach.limit), x: endX, z: endZ };
}

// ── Carrying out a move ──

/**
 * Walk the path and stop early if a new enemy comes into view or an enemy is in the way.
 * Returns { pts, stopped }, where stopped is '' or what to tell the player; null if it cannot move at all.
 */
function walk(state, unit, path, known) {
    const kind = KINDS[unit.k];
    if (kind.air) return { pts: path, stopped: '' };
    const enemies = state.units.filter(other => other.side !== unit.side), hidden = enemies.filter(enemy => !known.has(enemy.id));
    const blocks = (enemy, x, z) => {
        const distance = Math.hypot(enemy.x - x, enemy.z - z);
        return !KINDS[enemy.k].air && distance < (KINDS[enemy.k].size + kind.size) * .85 && distance < gap(enemy, unit);
    };
    const pts = [path[0]];
    let lastStop = null; // path up to the last place it could stand
    for (let leg = 1; leg < path.length; leg++) {
        const [ax, az] = path[leg - 1], [bx, bz] = path[leg], steps = Math.max(1, Math.ceil(Math.hypot(bx - ax, bz - az) / WALK_STEP));
        for (let step = 1; step <= steps; step++) {
            const x = ax + (bx - ax) * step / steps, z = az + (bz - az) * step / steps, arrived = step === steps && leg === path.length - 1;
            if (enemies.some(enemy => blocks(enemy, x, z))) return lastStop && { pts: lastStop, stopped: 'Way blocked' };
            if (!tollAt(kind, cellAt(x, z)) || crowded(state, unit, x, z)) continue;
            lastStop = [...pts, [x, z]];
            const looks = step % 2 === 0 || step === steps;
            if (!arrived && looks && hidden.some(enemy => spotsFrom(state, unit, x, z, enemy))) return { pts: lastStop, stopped: 'Contact!' };
        }
        pts.push([bx, bz]);
    }
    return { pts, stopped: '' };
}

function pathCost(kind, pts) {
    let cost = 0;
    for (let i = 1; i < pts.length; i++) cost += legCost(kind, pts[i - 1], pts[i]);
    return cost;
}

/**
 * Order a unit to (x, z). Returns the events, or null with nothing changed if the order is not allowed.
 * A place out of reach is allowed: the unit goes as near as it can.
 * `events.revealed` is true if the move uncovered an enemy, so the interface knows it cannot be taken back.
 */
function doMove(state, unit, x, z, shape) {
    if (shape !== undefined && !(unit.men && Object.hasOwn(SHAPES, shape))) return null;
    if (state.over || !isActive(state, unit) || !isPoint({ x, z }) || unit.left < MIN_MOVE) return null;
    const path = route(state, unit, flood(unit, unit.left, state), x, z);
    if (!path) return null;
    const known = knownEnemies(state, unit.side);
    const walked = walk(state, unit, path.pts, known);
    if (!walked) return null;

    const { pts, stopped } = walked, end = pts.at(-1), before = pts.at(-2);
    const spent = stopped ? Math.min(pathCost(KINDS[unit.k], pts), path.cost) : path.cost;
    unit.x = end[0]; unit.z = end[1];
    unit.face = Math.atan2(end[0] - before[0], before[1] - end[1]);
    if (unit.men) placeSquad(unit, unit.x, unit.z, guardFace(state, unit, unit.x, unit.z), shape); // everyone finds his place
    unit.left = Math.max(0, unit.left - spent);
    unit.moved = 1;
    state.orders.push({ do: 'move', unit: unit.id, x, z, ...(shape === undefined ? {} : { shape }) });

    const events = [{ t: 'move', id: unit.id, pts }];
    if (stopped) events.push({ t: 'say', id: unit.id, text: stopped });
    events.revealed = findsNewEnemy(state, unit.side, known);
    return events;
}
