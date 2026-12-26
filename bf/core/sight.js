// Kombat-War core — who can see what. Sight decides targets, surprise and the turn order.

const SIGHT_STEP = 6;           // a sight line is tested every 6 m
const TREE_HEIGHT = 9;
const LEAVES_LIMIT = 32;        // metres of wood that a sight line can pass through
const SMOKE_HEIGHT = 25;        // smoke hides the line if either end is below this
const SQUAD_REACH = 20;         // no soldier stands further than this from the middle of his squad
const SMALL_IN_SKY = .5;        // share of its sight at which a unit without radar notices a drone
const SMOKE_DENSE = .85;        // the thin outer edge of a cloud can be seen through

/** Height above the ground of the point that others look and aim at. */
const bodyHeight = kind => kind.high ? 60 : kind.air ? 20 : kind.inf ? 1.3 : 2;

function smokeBlocks(state, a, b, lowerEnd) {
    if (!state.smokes.length || lowerEnd >= SMOKE_HEIGHT || a.x === b.x && a.z === b.z) return false;
    return state.smokes.some(cloud => segD(cloud.x, cloud.z, [a.x, a.z], [b.x, b.z]) < cloud.r * SMOKE_DENSE);
}

/**
 * Can a straight line pass from `eyeHeight` above point a to `targetHeight` above point b?
 * Hills, buildings and smoke stop it at once; woods stop it after LEAVES_LIMIT metres.
 * The height lookup repeats ground() in place because this is the busiest loop in the game.
 */
function clear(state, a, eyeHeight, b, targetHeight) {
    const dx = b.x - a.x, dz = b.z - a.z, distance = Math.hypot(dx, dz), steps = Math.max(1, Math.ceil(distance / SIGHT_STEP));
    const startY = surface(a.x, a.z) + eyeHeight, endY = surface(b.x, b.z) + targetHeight;
    if (smokeBlocks(state, a, b, Math.min(startY, endY))) return false;
    let leaves = 0;
    for (let step = 1; step < steps; step++) {
        const t = step / steps, gx = (a.x + dx * t) / CELL, gz = (a.z + dz * t) / CELL, y = startY + (endY - startY) * t;
        const i = Math.max(0, Math.min(GX - 1, gx | 0)), j = Math.max(0, Math.min(GZ - 1, gz | 0)), u = gx - i, v = gz - j;
        const top = j * (GX + 1) + i, bottom = top + GX + 1;
        const land = (highMap[top] * (1 - u) + highMap[top + 1] * u) * (1 - v) + (highMap[bottom] * (1 - u) + highMap[bottom + 1] * u) * v;
        if (y < land - .3) return false;
        const cell = j * GX + i, kind = kindMap[cell];
        if (kind === G.HOUSE && y < land + tallMap[cell]) return false;
        if (kind === G.WOODS && y < land + TREE_HEIGHT && (leaves += distance / steps) > LEAVES_LIMIT) return false;
    }
    return true;
}

// Metres within which something hidden is found, by an observer on the ground and by a camera in the air.
const FOUND = { manInWoods: [90, 150], vehicleInWoods: [160, 260], manInTrench: [130, 300] };

/** Distance within which a hidden unit is found, or 0 if it is in the open. Firing gives it away. */
function hides(unit, fromAir = false) {
    const kind = KINDS[unit.k], under = kindAt(unit.x, unit.z);
    if (kind.air || unit.loud) return 0;
    if (under === G.WOODS) return FOUND[kind.inf ? 'manInWoods' : 'vehicleInWoods'][+fromAir];
    return under === G.TRENCH && kind.inf ? FOUND.manInTrench[+fromAir] : 0;
}

/** Would `observer`, standing at (x, z), see `target`? */
function spotsFrom(state, observer, x, z, target) {
    const kind = KINDS[observer.k], targetKind = KINDS[target.k], fromAir = Boolean(kind.air);
    const range = targetKind.air ? kind.radar || kind.sight * SMALL_IN_SKY : kind.sight;
    if (Math.hypot(target.x - x, target.z - z) > range + (target.men ? SQUAD_REACH : 0)) return false;
    const eyes = observer.men && x === observer.x && z === observer.z ? eyesOf(observer, target) : [{ x, z }];
    if (!target.men) {
        const limit = Math.min(range, hides(target, fromAir) || Infinity);
        return eyes.some(from => gap(from, target) <= limit && clear(state, from, kind.eye, target, bodyHeight(targetKind)));
    }
    // A squad is found as soon as one of its men is.
    return target.men.some(man => {
        if (man.hp <= 0) return false;
        const spot = spotOf(target, man), limit = Math.min(range, manHides(target, spot.x, spot.z, fromAir));
        return eyes.some(from => gap(from, spot) <= limit && clear(state, from, kind.eye, spot, MAN_HEIGHT));
    });
}

// While the computer weighs up places it could go, it may only use the enemies it had already found.
let KNOWN = null;
function withKnown(units, work) {
    KNOWN = units;
    try { return work(); } finally { KNOWN = null; }
}

/** Can anyone on `side` see `target`? A side shares everything its units see. */
function seen(state, side, target) {
    if (target.side === side) return true;
    if (KNOWN) return KNOWN.has(target);
    return state.units.some(unit => unit.side === side && spotsFrom(state, unit, unit.x, unit.z, target));
}

/** Units on `side` that can see `target` right now, nearest to it first. This is who is spotting for the artillery. */
function spottersOf(state, side, target) {
    return state.units.filter(unit => unit !== target && unit.side === side && spotsFrom(state, unit, unit.x, unit.z, target))
        .sort((a, b) => gap(a, target) - gap(b, target));
}
