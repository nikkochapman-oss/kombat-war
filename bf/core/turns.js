// Kombat-War core — setting up a battle, the turn order, victory, and replaying a battle from its orders.
//
// The state is plain data (it survives JSON), so saving, undo and replays are simple copies:
//   map           id of its map in MAPS. The rules work on one map at a time: call useMap(state.map) before going on with a saved battle
//   size          'skirmish' or 'full'
//   plan          null, or what campaign.js laid down for this battle: { stage, goal, forces }
//   goal          the place to hold: { n: name, x, z, r, win: rounds each side needs (0: cannot win so), limit: last round, holder: who wins then }
//   seed, rng     where the dice started and where they are now
//   sides         faction of side 0 (bottom of the map) and side 1 (top)
//   setup         true while the player is still placing his units, see deploy.js
//   turn, side    round number, and the side whose group is acting
//   order, at     this round's turn order, and where the acting group starts in it
//   units         living units only, without squads riding in a vehicle (see carrier.riders); smokes, scars and wrecks lie on the map
//   fallen, escaped   who was killed, and which crews got out of their vehicles, see crews.js
//   hold          rounds each side has held the bridge
//   orders        every order given so far, enough to replay the battle from its seed
//   over          null, or { winner, why }

const ROUND_LIMIT = 25;
const HIGH_GROUND = 13;

// ── Dice ──

/** Next random number from 0 up to 1 (mulberry32). All the rules' luck comes from here, never from Math.random. */
function random(state) {
    state.rng = (state.rng + 0x6D2B79F5) >>> 0;
    let t = state.rng;
    t = Math.imul(t ^ t >>> 15, t | 1);
    t ^= t + Math.imul(t ^ t >>> 7, t | 61);
    return ((t ^ t >>> 14) >>> 0) / 4294967296;
}

const spread = state => .85 + random(state) * .3; // damage varies by 15% either way

// ── Setting up ──

/** Start a battle with `faction` as side 0, as a 'skirmish' or a 'full' battle, or with the forces and goal of a campaign's plan, on one of the MAPS. The same seed and orders always give the same battle. */
function newBattle(faction, seed = Math.random() * 4294967296 >>> 0, size = 'full', plan = null, map = 'river') {
    useMap(plan ? plan.map : map);
    const state = {
        v: 8, map: MAP.id, size, plan, goal: plan ? plan.goal : { ...GOAL, win: [GOAL_WIN, GOAL_WIN], limit: ROUND_LIMIT }, seed: seed >>> 0, rng: seed >>> 0, setup: false, sides: [faction, faction === 'UA' ? 'RU' : 'UA'], turn: 1, side: 0,
        units: [], smokes: [], scars: [], wrecks: [], hold: [0, 0], fallen: [], escaped: [], nid: 1, over: null, order: [], at: 0, orders: [],
    };
    if (plan) plan.forces.forEach((force, side) => force.forEach(entry => addPlanned(state, side, entry)));
    const forceOf = side => plan ? [] : lineUp([...FORCES[side], ...(size === 'full' ? REINFORCEMENTS[side] : [])]);
    for (const side of [0, 1]) for (const [kind, x, z] of forceOf(state.sides[side])) addUnit(state, side, kind, ...(side ? flip([x, z]) : [x, z]));
    nameCrews(state);
    for (const unit of state.units) refresh(unit); // now that it is known who moves faster
    sendFlankers(state, 1);
    rollOrder(state);
    startGroup(state);
    return state;
}

/** A unit of a campaign, which may start with its own crew, losses, experience, and an id (uid) that lets its army find it again. */
function addPlanned(state, side, { k, x, z, id, hp, crew, trait, drones, skill }) {
    const unit = addUnit(state, side, k, ...(side ? flip([x, z]) : [x, z]));
    unit.skill = skill;
    if (id !== undefined) unit.uid = id;
    if (!crew) return; // one of the enemy's
    Object.assign(unit, { crew: [...crew], trait });
    if (unit.men) unit.men.forEach((man, i) => { if (i >= crew.length) man.hp = 0; });
    else unit.hp = hp;
    if (unit.drones !== undefined) unit.drones = drones;
}

function addUnit(state, side, k, x, z) {
    const kind = KINDS[k];
    const unit = { id: state.nid++, side, k, x, z, face: side ? Math.PI : 0, aim: 0, hp: kind.hp, left: kind.move, main: 1, bonus: 1, moved: 0, loud: 0, ammo: {}, crew: [] };
    if (kind.seats) unit.riders = [];
    if (kind.drones) unit.drones = kind.drones.n;
    if (kind.inf) {
        unit.men = Array.from({ length: kind.men }, () => ({ x: 0, z: 0, hp: 100 }));
        placeSquad(unit, x, z, unit.face, 'cover');
    }
    for (const weapon of kind.weapons) if (weapon.ammo) unit.ammo[weapon.id] = weapon.ammo;
    state.units.push(unit);
    return unit;
}

function refresh(unit) {
    unit.left = moveOf(unit); unit.main = 1; unit.bonus = 1; unit.moved = 0; unit.loud = 0;
}

const alive = unit => unit.men ? unit.men.filter(man => man.hp > 0).length : unit.hp > 0 ? 1 : 0;
const health = unit => unit.men ? alive(unit) / unit.men.length : unit.hp / KINDS[unit.k].hp;

// ── Turn order: whoever sees first acts first ──

/** Initiative of one unit: { id, side, score, why }, with every reason spelled out for the player. */
function readiness(state, unit) {
    const kind = KINDS[unit.k], foes = state.units.filter(other => other.side !== unit.side), why = [];
    let score = 0;
    const add = (points, reason) => { score += points; why.push(reason + (points < 0 ? ' \u2212' : ' +') + Math.abs(points)); };

    add(kind.sense, 'Sensors');
    if (unit.skill) add(unit.skill, 'Experience');
    if (unit.trait === 'eyes') add(EYES_BONUS, TRAITS.eyes.n);
    add(1 + (random(state) * 4 | 0), 'Roll');
    if (foes.some(foe => spotsFrom(state, unit, unit.x, unit.z, foe))) add(4, 'Eyes on');
    else if (foes.some(foe => seen(state, unit.side, foe))) add(2, 'Shared spot');
    const watchers = foes.filter(foe => spotsFrom(state, foe, foe.x, foe.z, unit));
    if (watchers.length && unit.trait !== 'calm' && !watchers.some(foe => seen(state, unit.side, foe))) add(-4, 'Surprised');
    if (state.smokes.some(cloud => gap(cloud, unit) < cloud.r + 8)) add(-2, 'In smoke');
    if (!kind.air && ground(unit.x, unit.z) > HIGH_GROUND) add(1, 'High ground');
    return { id: unit.id, side: unit.side, score, why };
}

/** Roll a new round's order, high to low. A second roll settles equal scores. A team that flies a drone leaves its turn to the drone. */
function rollOrder(state) {
    const rolls = state.units.filter(unit => !isFlying(state, unit)).map(unit => ({ entry: readiness(state, unit), tie: random(state) }));
    rolls.sort((a, b) => b.entry.score - a.entry.score || b.tie - a.tie);
    state.order = rolls.map(roll => roll.entry);
    state.at = 0;
    if (state.order.length) state.side = state.order[0].side;
    return state.order;
}

/** Neighbours in the order from the same side act together. Entries of the dead stay, so a group never grows mid-turn. */
function groupEnd(state) {
    let end = state.at;
    while (end < state.order.length && state.order[end].side === state.order[state.at].side) end++;
    return end;
}

/** Living units of the group whose turn it is, without teams that have just launched a drone. Empty if the group has lost its last unit. */
function active(state) {
    return state.order.slice(state.at, groupEnd(state)).map(entry => state.units.find(unit => unit.id === entry.id)).filter(unit => unit && !isFlying(state, unit));
}
const isActive = (state, unit) => active(state).includes(unit);

/** Let a unit that has just come onto the field act with the current group, at half its movement. */
function joinGroup(state, unit, companion, why) {
    const { score } = state.order.find(entry => entry.id === companion.id);
    state.order = state.order.filter((entry, i) => entry.id !== unit.id || i < state.at);
    state.order.splice(groupEnd(state), 0, { id: unit.id, side: unit.side, score, why: [why] });
    refresh(unit);
    unit.left /= 2; unit.acted = state.turn;
}

/** Give the group at state.at its turn. Returns how many of its units are still alive. */
function startGroup(state) {
    if (state.order[state.at]) state.side = state.order[state.at].side;
    const group = active(state);
    for (const unit of group) { refresh(unit); unit.acted = state.turn; }
    return group.length;
}

function endRound(state) {
    state.turn++;
    for (const cloud of state.smokes) cloud.t--;
    state.smokes = state.smokes.filter(cloud => cloud.t > 0);
    const [ours, theirs] = [0, 1].map(side => state.units.some(unit => unit.side === side && !KINDS[unit.k].air && gap(unit, state.goal) < state.goal.r));
    if (ours !== theirs) state.hold[ours ? 0 : 1]++;
    check(state);
}

/** End the acting group's turn and start the next group with anyone left in it. Returns [{ t: 'round' }] if a new round began. */
function endSide(state) {
    if (state.over) return [];
    state.orders.push({ do: 'end' });
    const round = state.turn;
    do {
        state.at = groupEnd(state);
        if (state.at >= state.order.length) {
            endRound(state);
            if (state.over) break;
            rollOrder(state);
        }
    } while (!startGroup(state));
    return state.turn > round ? [{ t: 'round' }] : [];
}

// ── Victory ──

/** Bridge rounds first, then whoever has more left. */
const standing = (state, side) => state.hold[side] * 100 + state.units.reduce((sum, unit) => sum + (unit.side === side ? health(unit) : 0), 0);

function check(state) {
    if (state.over) return;
    const { win, limit, holder } = state.goal;
    for (const side of [0, 1]) {
        const canFight = state.units.some(unit => unit.side === side && !KINDS[unit.k].air); // drones alone hold nothing
        if (!canFight) state.over = { winner: 1 - side, why: 'wiped' };
        else if (win[side] && state.hold[side] >= win[side]) state.over = { winner: side, why: 'goal' };
    }
    if (!state.over && state.turn > limit) state.over = { winner: holder ?? (standing(state, 0) >= standing(state, 1) ? 0 : 1), why: 'time' };
}

// ── Orders as data ──

/**
 * Carry out one recorded order. Returns its events, or null if it is not allowed.
 *   { do: 'form', unit, shape, face? }   { do: 'board', unit, carrier }   { do: 'unload', unit: carrier, x, z }
 *   { do: 'move', unit, x, z, shape? }   { do: 'fire', unit, weapon, target } or { do: 'fire', unit, weapon, x, z }   { do: 'end' }
 *   { do: 'launch', unit: team }   { do: 'recall', unit: drone }   see pilots.js
 *   { do: 'retreat' }   campaign only
 *   { do: 'setup' }   { do: 'place', unit, x, z }   { do: 'begin' }   before the first round, see deploy.js
 */
function applyOrder(state, order) {
    if (state.over || !order) return null;
    if (order.do === 'setup') return doSetup(state);
    if (order.do === 'begin') return doBegin(state);
    if (order.do === 'end') return state.setup ? null : endSide(state);
    if (order.do === 'retreat') return doRetreat(state);
    const unit = state.units.find(u => u.id === order.unit);
    if (!unit) return null;
    if (order.do === 'move') return doMove(state, unit, order.x, order.z, order.shape);
    if (order.do === 'place') return doPlace(state, unit, order.x, order.z);
    if (order.do === 'form') return doForm(state, unit, order.shape, order.face);
    if (order.do === 'launch') return doLaunch(state, unit);
    if (order.do === 'recall') return doRecall(state, unit);
    if (order.do === 'board') return doBoard(state, unit, state.units.find(u => u.id === order.carrier));
    if (order.do === 'unload') return doUnload(state, unit, { x: order.x, z: order.z });
    if (order.do !== 'fire') return null;
    const weapon = KINDS[unit.k].weapons.find(w => w.id === order.weapon);
    const target = order.target === undefined ? { x: order.x, z: order.z } : state.units.find(u => u.id === order.target);
    return doFire(state, unit, weapon, target);
}

/** Play a battle again from its first faction, seed and orders. */
function replay(faction, seed, orders, size, plan, map) {
    const state = newBattle(faction, seed, size, plan, map);
    orders.forEach((order, i) => { if (!applyOrder(state, order)) throw new Error('order ' + i + ' was refused'); });
    return state;
}
