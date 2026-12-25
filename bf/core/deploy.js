// Kombat-War core — before the first shot: where units start, and the player's set-up phase.
//
// A new battle already has everyone in place and the first group ready, so it can be fought as it is. The set-up phase is
// optional and is made of orders like any other, so it is saved and replayed with the battle:
//   setup    opens it, only as the very first order. Nobody has a turn while it lasts (state.setup is true)
//   place    puts one of the player's units somewhere in his starting area
//   form, board, unload   work as in battle, but cost nothing and need no walking
//   begin    ends it and rolls the first round's turn order
//
// Each side starts in the last eighth of its end of the map. Some maps also have a covered place on the wing, further
// forward, where a few ground units may start: `flank` in maps.js, given for side 0 and turned halfway round for side 1.

const HOME_DEPTH = MH / 8;      // metres
const MAP_MARGIN = 20;          // nobody starts closer to the edge than this
const FLANK_ROOM = 2;           // units a side can start on the flank
const FLANK_CHANCE = .5;        // how often the computer uses its own
const PLACE_SEARCH = 40;        // a tap this close to a free spot finds it

// ── Where a side may start ──

// Rows for each sort of unit, for the side at the bottom of the map: vehicles in front, guns in the rear.
const ROWS = { vehicle: 1242.5, inf: 1287.5, drones: 1332.5, gun: 1367.5 };
const START_SPACING = 40;

const isGun = kind => kind.weapons.some(weapon => weapon.still && weapon.arc);

/** Starting places [kind, x, z] for a list of kinds, each on free ground near the middle of its row. */
function lineUp(kinds) {
    const taken = [];
    return kinds.map(name => {
        const kind = KINDS[name], row = kind.air || kind.drones ? ROWS.drones : kind.inf ? ROWS.inf : isGun(kind) ? ROWS.gun : ROWS.vehicle;
        const isFree = (x, z) => (kind.air || [G.FIELD, G.ROAD].includes(kindAt(x, z))) && taken.every(([, tx, tz]) => Math.hypot(tx - x, tz - z) >= START_SPACING);
        for (let back = 0; back < 60; back += 20) for (let aside = 0; aside < 420; aside += 20) for (const x of [502.5 - aside, 502.5 + aside]) {
            const z = Math.min(row + back, 1377.5);
            if (!isFree(x, z)) continue;
            const place = [name, x, z];
            taken.push(place);
            return place;
        }
        throw new Error('no room for ' + name);
    });
}

/** The flank start of a side on the map in play, { x, z, r, n }, or null. */
function flankOf(side) {
    if (!MAP.flank) return null;
    const { x, z } = MAP.flank;
    return side ? { ...MAP.flank, x: MW - x, z: MH - z } : MAP.flank;
}

function isHome(side, x, z) {
    const depth = side ? z : MH - z;
    return depth >= MAP_MARGIN && depth <= HOME_DEPTH && x >= MAP_MARGIN && x <= MW - MAP_MARGIN;
}

const isOnFlank = (side, { x, z }) => { const flank = flankOf(side); return Boolean(flank) && gap(flank, { x, z }) <= flank.r && !isHome(side, x, z); };
const flankers = (state, side) => state.units.filter(unit => unit.side === side && isOnFlank(side, unit));

/** Why this unit cannot start at (x, z), or ''. */
function whyNoPlace(state, unit, x, z) {
    if (!isPoint({ x, z })) return 'Off the map';
    const kind = KINDS[unit.k];
    if (isOnFlank(unit.side, { x, z })) {
        if (kind.air || isGun(kind)) return 'Only squads and vehicles can flank';
        if (flankers(state, unit.side).filter(other => other !== unit).length >= FLANK_ROOM) return `Only ${FLANK_ROOM} units can flank`;
    } else if (!isHome(unit.side, x, z)) return 'Outside your starting area';
    if (!tollAt(kind, cellAt(x, z)) || kindAt(x, z) === G.WATER && !kind.air) return 'No room there';
    return crowded(state, unit, x, z) ? 'Too close to another unit' : '';
}

/** The nearest place to (x, z) where the unit can start, or null if there is none close by. */
function nearestPlace(state, unit, x, z) {
    for (let away = 0; away <= PLACE_SEARCH; away += 5) {
        const directions = away ? Math.max(8, Math.round(away * .8)) : 1;
        for (let i = 0; i < directions; i++) {
            const angle = i / directions * Math.PI * 2, spot = { x: x + Math.sin(angle) * away, z: z - Math.cos(angle) * away };
            if (!whyNoPlace(state, unit, spot.x, spot.z)) return spot;
        }
    }
    return null;
}

function put(state, unit, x, z) {
    const face = guardFace(state, unit, x, z);
    if (unit.men) placeSquad(unit, x, z, face);
    else { unit.x = x; unit.z = z; unit.face = face; }
}

/** The computer sometimes sends rifle squads round the side. */
function sendFlankers(state, side) {
    const flank = flankOf(side);
    if (!flank || random(state) >= FLANK_CHANCE) return;
    for (const squad of state.units.filter(unit => unit.side === side && unit.men && !KINDS[unit.k].team).slice(0, FLANK_ROOM)) {
        const spot = nearestPlace(state, squad, flank.x, flank.z);
        if (spot) put(state, squad, spot.x, spot.z);
    }
}

// ── The set-up phase ──

/** May the player give this unit orders now? In the set-up phase that goes for all of his units. */
const canOrder = (state, unit) => state.setup ? unit.side === 0 : isActive(state, unit);

/** Open the set-up phase of a battle that has just been made. Returns events or null. */
function doSetup(state) {
    if (state.over || state.setup || state.orders.length) return null;
    state.orders.push({ do: 'setup' });
    state.setup = true;
    state.side = 0; state.order = []; state.at = 0;
    return [];
}

/** Put a unit at (x, z) before the battle. Returns events or null. */
function doPlace(state, unit, x, z) {
    if (state.over || !state.setup || !canOrder(state, unit) || whyNoPlace(state, unit, x, z)) return null;
    put(state, unit, x, z);
    state.orders.push({ do: 'place', unit: unit.id, x, z });
    return [];
}

/** End the set-up phase: the first round begins. Returns events or null. */
function doBegin(state) {
    if (state.over || !state.setup) return null;
    state.orders.push({ do: 'begin' });
    state.setup = false;
    rollOrder(state);
    startGroup(state);
    return [];
}
