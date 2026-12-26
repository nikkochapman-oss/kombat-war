// Kombat-War core — the computer commander. It plays by the same orders as the player and uses no dice.
//
// Everything is weighed in one currency: how much of whose worth is won or lost.
// It knows only what its side can see, with one exception: a howitzer that fired gives away roughly where it is.

const WORTH = { t64: 10, t90: 11, btr: 7, mtlb: 5, bohdana: 9, fpv: 2.5, ghoul: 2.5, lancet: 3.5, uaSquad: 5, ruSquad: 5,
    bradley: 8.5, bmd4: 8, gepard: 7, msta: 9, leleka: 4, zala: 4, stugna: 5, kornet: 5, verba: 4, fpvTeam: 6, ghoulTeam: 6, lancetTeam: 6, lelekaTeam: 5, zalaTeam: 5 };
const WORTH_FIRING = .12; // a shot must promise at least this much
const isStill = kind => kind.weapons.some(weapon => weapon.still && weapon.arc); // artillery, which must stand still to fire

// ── What is a shot worth? ──

function valueOf(state, unit, weapon, target) {
    const result = expectedResult(state, unit, weapon, target);
    if (result.why) return -1;
    const share = (t, n) => (t.men ? n / t.men.length : n / KINDS[t.k].hp * (n >= t.hp ? 1.6 : 1)) * WORTH[t.k]; // finishing a vehicle off counts extra
    let value = 0;
    if (result.dmg) value += result.p * share(target, Math.min(target.hp, result.dmg * result.shots));
    if (result.men) value += share(target, result.men);
    const blastOdds = weapon.scatter > 10 ? .55 : result.p || .9;
    for (const { t, n } of result.foes) if (!(t === target && result.dmg)) value += share(t, n) * blastOdds;
    for (const { t, n } of result.own) value -= 2 * share(t, n);
    if (weapon.suicide) value -= WORTH[unit.k] * .5;
    if (weapon.ammo) value -= weapon.ammo <= 2 ? .8 : .25; // save the few missiles for what deserves them
    return value;
}

/** Best weapon and target from where the unit stands: { v, w, p }, or null if nothing is worth it. */
function bestShot(state, unit, slot, foes) {
    const kind = KINDS[unit.k], inView = foes.map(foe => hasLine(state, unit, foe));
    let best = null;
    const consider = (v, w, p) => { if (v > WORTH_FIRING && (!best || v > best.v)) best = { v, w, p }; };
    for (const weapon of kind.weapons) {
        if (weapon.slot !== slot || weapon.clouds || whyNoWeapon(state, unit, weapon)) continue;
        foes.forEach((foe, i) => {
            if (weapon.need === 'los' && !inView[i] || gap(unit, foe) > weapon.range + .5) return;
            consider(valueOf(state, unit, weapon, foe), weapon, foe);
            if (!weapon.area || KINDS[foe.k].air) return;
            const spot = { x: foe.x, z: foe.z }; // aiming at the ground beside a squad never misses outright
            consider(valueOf(state, unit, weapon, spot) * .98, weapon, spot);
        });
    }
    return best;
}

// ── How dangerous is a place? ──

/** Share of `unit` that `foe` could destroy in one turn, given a clear shot. */
function menace(state, foe, unit) {
    const kind = KINDS[unit.k], distance = gap(foe, unit);
    let worst = 0;
    for (const weapon of KINDS[foe.k].weapons) {
        if (weapon.slot !== 'main' || weapon.clouds || weapon.suicide || weapon.arc || whyNoMatch(weapon, kind)) continue;
        if (distance > weapon.range || distance < (weapon.min || 0)) continue;
        const chance = hitChance(state, foe, weapon, unit);
        let loss;
        if (!kind.inf) loss = chance * hullHit(weapon, plateOf(foe, unit, weapon)[0]) * (weapon.perMan ? alive(foe) * weapon.perMan : weapon.shots) / unit.hp;
        else if (weapon.perMan) loss = alive(foe) * weapon.perMan * .8 * chance / alive(unit);
        else if (weapon.blast) loss = weapon.blast[1] / 40 * (1 - coverOf(state, unit, weapon) * .85) * weapon.acc;
        else loss = chance * weapon.shots * .8 / alive(unit);
        worst = Math.max(worst, loss);
    }
    return Math.min(1, worst);
}

const eyes = hasLine; // (state, foe, unit)

// ── Smoke ──

/** Where to aim smoke so that it lands between a unit and the foe that threatens it. */
function screenPoint(weapon, unit, foe) {
    const distance = gap(unit, foe), ahead = weapon.throwTo || Math.min(weapon.still ? 70 : 28, distance / 2), t = ahead / distance;
    return { x: unit.x + (foe.x - unit.x) * t, z: unit.z + (foe.z - unit.z) * t };
}

/** Best smoke screen: { v, w, p }, or null if the shots it would spoil are worth more than the danger it takes away. */
function smokePlan(state, unit, foes) {
    const kind = KINDS[unit.k], weapon = kind.weapons.find(w => w.clouds && !whyNoWeapon(state, unit, w));
    if (!weapon) return null;
    const grounded = foes.filter(foe => !KINDS[foe.k].air);
    // Launchers and hand grenades cover the unit itself; artillery smoke covers its friends.
    const covered = weapon.still ? state.units.filter(u => u.side === unit.side && u !== unit && !KINDS[u.k].air) : [unit];
    const threats = [];
    for (const friend of covered) for (const foe of grounded) {
        if (eyes(state, foe, friend)) threats.push({ friend, foe, loss: menace(state, foe, friend) * WORTH[friend.k] * (.5 + health(friend) / 2) });
    }
    let best = null;
    for (const { friend, foe, loss } of threats) {
        if (loss < .8 || gap(friend, foe) < 60) continue;
        const p = screenPoint(weapon, friend, foe);
        if (!weapon.throwTo && whyNoShot(state, unit, weapon, p)) continue;
        const screened = { smokes: cloudSpots(friend, weapon, p).map(spot => ({ ...spot, r: weapon.cloudR })) };
        const saved = threats.reduce((sum, threat) => sum + (eyes(screened, threat.foe, threat.friend) ? 0 : threat.loss), 0);
        const v = saved - .6 * nextShotValue(state, friend, grounded);
        if (v > 1 && (!best || v > best.v)) best = { v, w: weapon, p };
    }
    return best;
}

/** What the unit's main weapon could do from here once it has its action back. */
function nextShotValue(state, unit, foes) {
    const { main } = unit;
    unit.main = 1;
    const shot = bestShot(state, unit, 'main', foes);
    unit.main = main;
    return shot ? shot.v : 0;
}

// ── Where to go ──

// Places along the trenches, since random picks often miss something so narrow.
const trenchSpots = perMap(() => TRENCHES.flatMap(line => line.slice(1).flatMap(([bx, bz], i) => {
    const [ax, az] = line[i];
    return [.05, .35, .65, .95].map(t => [ax + (bx - ax) * t, az + (bz - az) * t]);
})));

/** Must this side take the goal now, whatever it costs? */
function pressing({ goal, hold, turn }, side) {
    const theirs = goal.win[1 - side];
    return theirs > 0 && hold[1 - side] >= theirs - 2 || turn > goal.limit - 9 && goal.holder !== side;
}

/** The place a unit is drawn towards. */
function destination(state, unit) {
    const { goal } = state, kind = KINDS[unit.k], forward = unit.side ? 1 : -1; // side 0 starts at the bottom and attacks up the map
    if (unit.k === 'lancet') { // hunts howitzers, as the real one does
        const gun = state.units.find(other => other.side !== unit.side && isStill(KINDS[other.k]) && other.loud);
        if (gun) return { x: gun.x, z: gun.z - forward * 150 };
    }
    if (kind.high) return { x: goal.x, z: goal.z - forward * kind.post };
    if (kind.air) return { x: goal.x + (unit.x < 500 ? -150 : 150), z: goal.z - forward * 60 };
    if (kind.post && !(kind.drones && !unit.drones)) return { x: mid(unit.x, goal.x - 120, goal.x + 120), z: goal.z - forward * kind.post };
    return isStill(kind) ? { x: 500, z: unit.side ? 100 : 1300 } : goal;
}

/** A spiral of places all round, with extra ones that suit the unit. */
function candidates(unit, foes) {
    const kind = KINDS[unit.k], count = 56, spots = [];
    const radius = unit.left * (kind.air ? 1 : kind.drive === 'wheel' ? 1.8 : 1.35); // roads take a unit further than its metres
    for (let i = 0; i < count; i++) {
        const angle = i * 2.4 + (unit.side ? Math.PI : 0), r = Math.sqrt((i + 1) / count) * radius;
        spots.push([unit.x + Math.cos(angle) * r, unit.z + Math.sin(angle) * r]);
    }
    if (kind.inf) spots.push(...trenchSpots().filter(([x, z]) => Math.hypot(x - unit.x, z - unit.z) < unit.left));
    else if (!kind.air && !isStill(kind)) spots.push(...flanks(foes));
    return spots.map(([x, z]) => ({ x: mid(x, 8, MW - 8), z: mid(z, 8, MH - 8) }));
}

/** Places with a shot at the side or rear of an enemy vehicle. */
function flanks(foes) {
    const spots = [];
    for (const foe of foes) {
        if (KINDS[foe.k].inf || KINDS[foe.k].air) continue;
        for (const angle of [1.6, -1.6, 2.7]) for (const r of [110, 220]) spots.push([foe.x + Math.sin(foe.face + angle) * r, foe.z - Math.cos(foe.face + angle) * r]);
    }
    return spots;
}

const airDefence = unit => KINDS[unit.k].weapons.some(weapon => weapon.antiAir);

/** How good is it to be where the unit stands now? */
function rateSpot(state, unit, foes, plan) {
    const kind = KINDS[unit.k], { goal, wary, prize, fear, mayFire } = plan;
    let value = -Math.max(wary ? 240 : 0, gap(unit, goal)) / (kind.inf ? 130 : 170);
    if (!kind.air && !kind.post && !isStill(kind) && !wary && gap(unit, state.goal) < state.goal.r) value += prize;
    if (kind.inf) value += coverOf(state, unit) * 2;
    else if (hides(unit)) value += .3;
    if (mayFire) {
        const main = unit.main && bestShot(state, unit, 'main', foes), bonus = unit.bonus && bestShot(state, unit, 'bonus', foes);
        value += (main ? main.v * 1.3 : 0) + (bonus ? bonus.v : 0);
    }
    let danger = 0;
    for (const foe of foes) if (!KINDS[foe.k].air && (!kind.air || airDefence(foe)) && gap(foe, unit) < 750 && eyes(state, foe, unit)) danger += menace(state, foe, unit);
    return value - Math.min(danger, 1.3) * WORTH[unit.k] * fear;
}

/** Best place within reach; the unit's own place if nowhere is clearly better. */
function pickSpot(state, unit, foes, reach) {
    const kind = KINDS[unit.k], { side, x: startX, z: startZ, face, left, moved } = unit, urgent = pressing(state, side), still = isStill(kind);
    const heldByFriend = state.units.some(u => u !== unit && u.side === side && !KINDS[u.k].air && gap(u, state.goal) < state.goal.r);
    const plan = {
        goal: destination(state, unit),
        prize: (heldByFriend ? 1 : 3) * (urgent ? 2 : 1),
        fear: urgent ? .35 : .6,
        // Vehicles wait short of the bridge until someone has found the enemy.
        wary: !kind.air && !kind.inf && !still && state.turn < 4 && !foes.some(foe => !KINDS[foe.k].air),
    };
    const ownMen = unit.men && unit.men.map(man => ({ ...man }));
    const rate = (x, z, cost = 0) => { // stand there for a moment, look round, and step back
        const stays = x === startX && z === startZ;
        unit.x = x; unit.z = z;
        if (!stays) { unit.moved = 1; if (!kind.air) unit.left = left - cost; } // some weapons need the time or a halt
        if (!stays) unit.face = Math.atan2(x - startX, startZ - z);
        if (unit.men && !stays) placeSquad(unit, x, z, guardFace(state, unit, x, z));
        const value = rateSpot(state, unit, foes, { ...plan, mayFire: !still || stays && !moved });
        if (unit.men) unit.men.forEach((man, i) => Object.assign(man, ownMen[i]));
        unit.x = startX; unit.z = startZ; unit.face = face; unit.left = left; unit.moved = moved;
        return value;
    };
    let best = { v: rate(startX, startZ) + .1, x: startX, z: startZ };
    for (const { x, z } of candidates(unit, foes)) {
        if (reach.cost[cellAt(x, z)] > unit.left || crowded(state, unit, x, z)) continue;
        const v = rate(x, z, reach.cost[cellAt(x, z)]);
        if (v > best.v) best = { v, x, z };
    }
    return best;
}

// ── Giving orders ──

// How far the computer has got with each unit this round. It is only a note to itself, so it stays out of the battle state.
const FRESH = 0, ACTED = 1, FINISHED = 2;
const progress = new WeakMap();
const stageOf = (state, unit) => { const note = progress.get(unit); return note && note.turn === state.turn ? note.stage : FRESH; };
const setStage = (state, unit, stage) => progress.set(unit, { turn: state.turn, stage });

/** Drones scout and strike first, then the howitzer, vehicles and squads, so each acts on what the last one found. */
const rank = unit => { const kind = KINDS[unit.k]; return kind.air || kind.drones ? 0 : isStill(kind) ? 1 : kind.inf ? 3 : 2; };

/** What a drone's strike must be worth. Early on it waits for a good target; Lancets wait for a tank or a howitzer. */
function strikeBar(state, unit, lastCall) {
    if (!KINDS[unit.k].air) return 0;
    if (state.turn < 5) return unit.k === 'lancet' ? 4 : lastCall ? .5 : 1.2;
    return lastCall ? .5 : WORTH_FIRING;
}

function moveToBetterSpot(state, unit, foes, weigh) {
    const reach = flood(unit, unit.left, state), spot = weigh(() => pickSpot(state, unit, foes, reach));
    return spot.x === unit.x && spot.z === unit.z ? null : doMove(state, unit, spot.x, spot.z);
}

// ── Riding ──

const RIDE_BEYOND = 300; // a squad further than this from where it is going looks for a lift
const DROP_WITHIN = 190; // the vehicle lets it out this close to the bridge
const DANGER_WITHIN = 420;

/** Board an empty vehicle close by that has yet to move this round. */
function catchLift(state, unit) {
    if (!unit.men || unit.drones || unit.moved || gap(unit, state.goal) < RIDE_BEYOND) return null;
    const lift = state.units.find(other => other.side === unit.side && seatsOf(other) && gap(other, unit) < 90
        && !whyNoBoarding(state, unit, other) && (other.acted !== state.turn || isActive(state, other) && !other.moved));
    return lift ? doBoard(state, unit, lift) : null;
}

/** Let the squad out near the bridge or before the vehicle is shot at. */
function dropOff(state, unit, foes) {
    if (!unit.riders?.length) return null;
    const inDanger = foes.some(foe => !KINDS[foe.k].air && gap(foe, unit) < DANGER_WITHIN && eyes(state, foe, unit));
    if (!inDanger && gap(unit, state.goal) > DROP_WITHIN) return null;
    const threat = guardFace(state, unit, unit.x, unit.z);
    for (const turn of [Math.PI, 2.4, -2.4, 1.6, -1.6, .8, -.8, 0]) { // the far side of the vehicle first
        const point = { x: unit.x + Math.sin(threat + turn) * 16, z: unit.z - Math.cos(threat + turn) * 16 };
        if (!whyNoUnloading(state, unit, point)) return doUnload(state, unit, point);
    }
    return null;
}

/** First pass: launch a drone, or move, then main weapon, then bonus weapon. */
function act(state, unit, foes, weigh) {
    const first = doLaunch(state, unit) || catchLift(state, unit) || dropOff(state, unit, foes);
    if (first) return first;
    const kind = KINDS[unit.k], shot = unit.main ? weigh(() => bestShot(state, unit, 'main', foes)) : null;
    const ready = shot && shot.v > strikeBar(state, unit, false);
    if (!unit.moved && unit.left > 20 && !isStill(kind) && !(kind.air && ready)) {
        const events = moveToBetterSpot(state, unit, foes, weigh);
        if (events) return events;
    }
    if (ready) {
        const events = doFire(state, unit, shot.w, shot.p);
        if (events) return events;
    }
    const extra = unit.bonus ? weigh(() => bestShot(state, unit, 'bonus', foes)) : null;
    if (!extra) return null;
    const screen = weigh(() => smokePlan(state, unit, foes));
    return screen && screen.v > extra.v ? null : doFire(state, unit, extra.w, extra.p); // keep the bonus action for smoke
}

/** Second pass, once everyone has moved and seen what there is to see: late shots, smoke, and moving a howitzer that was found. */
function finish(state, unit, foes, weigh) {
    const out = dropOff(state, unit, foes);
    if (out) return out;
    const shot = unit.main ? weigh(() => bestShot(state, unit, 'main', foes)) : null;
    if (shot && shot.v > strikeBar(state, unit, true)) {
        const events = doFire(state, unit, shot.w, shot.p);
        if (events) return events;
    }
    const screen = weigh(() => smokePlan(state, unit, foes));
    if (screen) {
        const events = doFire(state, unit, screen.w, screen.p);
        if (events) return events;
    }
    setStage(state, unit, FINISHED);
    const found = isStill(KINDS[unit.k]) && !unit.moved && foes.some(foe => !KINDS[foe.k].air && gap(foe, unit) < 600 && eyes(state, foe, unit));
    return found ? moveToBetterSpot(state, unit, foes, weigh) : null;
}

/** Give one order for the acting group and return its events, or null when the group has nothing left to do. */
function aiStep(state) {
    if (state.over) return null;
    const foes = state.units.filter(unit => unit.side !== state.side && seen(state, state.side, unit)), known = new Set(foes);
    const weigh = work => withKnown(known, work), group = active(state).sort((a, b) => rank(a) - rank(b));
    for (const unit of group) {
        if (stageOf(state, unit) !== FRESH) continue;
        const events = act(state, unit, foes, weigh);
        if (events) return events;
        setStage(state, unit, ACTED);
    }
    for (const unit of group) {
        if (stageOf(state, unit) !== ACTED) continue;
        const events = finish(state, unit, foes, weigh);
        if (events) return events;
    }
    return null;
}
