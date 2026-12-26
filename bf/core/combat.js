// Kombat-War core — firing: who can be hit, how hard, and what a blast does to everything around it.
//
// A target `p` is either a unit or a spare point { x, z } on the ground.

const isUnit = target => target.k !== undefined;

const FRONT_ARC = .9, SIDE_ARC = 2.3; // radians away from straight ahead
const SKILL_AIM = .05;                // each rank of experience adds this share to the chance to hit
const WALL_LEAK = .15;                // share of a blast that gets past a building
const AIR_DEFENCE_AIM = .7;           // share of its chance to hit that an anti-air weapon keeps against something as small as a drone
const DRONE_AIM = .15;                // the same for every other weapon
const DRONE_REACH = 200;              // and those can only try this close, in metres
const AIR_GUARD = .7, MG_SCREEN = .96; // what each defender near the target leaves of a dive's chance to hit
const DOWNED = .25;                   // share of missed dives that end in the air instead of beside the target
const MG_SCREEN_RANGE = 130;          // machine guns this close to a diving drone's target shoot at it
const AIR_GUARD_RANGE = 280;          // anti-air weapons cover everything this close to them against diving drones
const CORRECTED = .5;                 // share of its scatter that artillery keeps when a spotter drone watches the target
const SMOKE_ROUNDS = 2;               // rest of this round and all of the next
const SCAR_LIMIT = 40;

// ── May it fire? Each returns the reason why not, or '' ──

function whyNoWeapon(state, unit, weapon) {
    if (!unit[weapon.slot]) return weapon.slot === 'main' ? 'Action used' : 'Bonus action used';
    if (weapon.ammo && !unit.ammo[weapon.id]) return 'None left';
    if (weapon.still && unit.moved) return 'Can’t fire after moving';
    if (weapon.setup && unit.left < weapon.setup) return `Setting up takes ${weapon.setup} m of movement`;
    return '';
}

/** Only machine guns, quick guns and anti-air weapons can hit something as small as a drone. */
const canHitDrones = weapon => weapon.antiAir || !weapon.suicide && !weapon.arc && (weapon.icon === 'mg' || weapon.shots !== 1);

/** Why this weapon can never hit this kind of unit, or ''. */
function whyNoMatch(weapon, kind) {
    if (!kind.air) return weapon.airOnly ? 'Only hits drones' : '';
    if (!canHitDrones(weapon)) return 'Can’t hit a drone';
    return kind.high && !weapon.antiAir ? 'Flies too high' : '';
}

function whyNoShot(state, unit, weapon, target) {
    const aimsAtUnit = isUnit(target), distance = gap(unit, target);
    if (!aimsAtUnit && !isPoint(target)) return 'Off the map';
    if (distance > weapon.range + .5) return 'Out of range';
    if (weapon.min && distance < weapon.min) return 'Too close';
    if (!aimsAtUnit && !weapon.area) return 'Needs a target';
    if (aimsAtUnit && target.side === unit.side && !weapon.clouds) return 'Own unit';
    if (aimsAtUnit && !seen(state, unit.side, target)) return 'Not in sight';
    const mismatch = aimsAtUnit && !weapon.clouds && whyNoMatch(weapon, KINDS[target.k]);
    if (mismatch) return mismatch;
    if (aimsAtUnit && KINDS[target.k].air && !weapon.antiAir && !weapon.clouds && distance > DRONE_REACH) return 'Too far to hit a drone';
    if (weapon.need === 'los' && !hasLine(state, unit, target)) return 'Line of fire blocked';
    return '';
}

// ── Cover and armour ──

/** Share of fire that the ground stops, 0 to 1. For a squad it is the average over `men`, or over everyone standing. */
function coverOf(state, target, weapon = {}, men = null) {
    const kind = KINDS[target.k], under = kindAt(target.x, target.z);
    if (kind.air) return 0;
    if (!kind.inf) return under === G.WOODS ? .2 : 0;
    const counted = men ? men.map(i => target.men[i]) : target.men.filter(man => man.hp > 0);
    return counted.reduce((sum, man) => sum + manCover(target.x + man.x, target.z + man.z, weapon), 0) / (counted.length || 1);
}

/** Armour that a hit meets: [thickness, 'front' | 'side' | 'rear' | 'roof']. It depends on the hull's facing, not the turret's. */
function plateOf(unit, target, weapon) {
    const [front, side, rear, roof] = KINDS[target.k].armour;
    if (weapon.top || weapon.arc) return [roof, 'roof'];
    const bearing = Math.atan2(unit.x - target.x, target.z - unit.z), turn = 2 * Math.PI;
    const offNose = Math.abs(((bearing - target.face) % turn + 3 * Math.PI) % turn - Math.PI);
    return offNose < FRONT_ARC ? [front, 'front'] : offNose < SIDE_ARC ? [side, 'side'] : [rear, 'rear'];
}

/** Share of its damage that a hit does through armour. Far too weak a hit just bounces. */
const bite = (pen, armour) => pen <= armour * .7 ? .04 : mid(.35 + (pen - armour) / 60, .1, 1);
const BOUNCE = .06;

/** Average hull damage of one hit. A dart passes straight through thin armour and wrecks less inside. */
const hullHit = (weapon, armour) => weapon.dmg * bite(weapon.pen, armour) * (weapon.dart && armour < 20 ? .7 : 1);

// ── Chance to hit ──

function hitChance(state, unit, weapon, target) {
    const kind = KINDS[target.k];
    const falloff = weapon.flat ? 0 : .45 * Math.pow(gap(unit, target) / weapon.range, 1.6); // guided weapons keep their aim
    const men = target.men && weapon.need === 'los' ? exposedMen(state, unit, target) : null; // only those in view are shot at
    let chance = weapon.acc * handsOf(unit) * (1 - falloff) * (1 - coverOf(state, target, weapon, men) * (weapon.flat ? .4 : 1));
    if (kind.air) chance *= weapon.antiAir ? AIR_DEFENCE_AIM : DRONE_AIM;
    if (weapon.arc && !weapon.flat && correctorOf(state, unit.side, target)) chance *= 1.4;
    if (kind.inf && weapon.shots === 1 && !weapon.blast) chance *= .5; // one dart against spread-out soldiers
    if (weapon.suicide) for (const other of state.units) {
        if (guardsAir(other, unit.side, target)) chance *= AIR_GUARD;
        else if (screens(other, unit.side, target)) chance *= MG_SCREEN;
    }
    return mid(chance, kind.air ? .02 : .05, .95);
}

/** Is this one of the machine guns that shoot at a drone diving on `target`? */
function screens(other, attackingSide, target) {
    return other.side !== attackingSide && !KINDS[other.k].air && gap(other, target) < MG_SCREEN_RANGE && KINDS[other.k].weapons.some(w => w.icon === 'mg');
}

/** Does this unit's anti-air weapon cover `target` against a diving drone? */
function guardsAir(other, attackingSide, target) {
    return other.side !== attackingSide && gap(other, target) < AIR_GUARD_RANGE && KINDS[other.k].weapons.some(w => w.antiAir && (!w.ammo || other.ammo[w.id]));
}

/** A spotter drone of this side that watches a unit or a point, and so corrects artillery fire on it. */
function correctorOf(state, side, target) {
    return state.units.find(unit => unit.side === side && KINDS[unit.k].high && gap(unit, target) <= KINDS[unit.k].sight
        && clear(state, unit, KINDS[unit.k].eye, target, isUnit(target) ? bodyHeight(KINDS[target.k]) : 1));
}

// ── Blast ──

/** Strength of a blast at a distance: 1 in the lethal ring, falling to .45 at the severe ring and .08 at the light ring. */
function ringDamage([lethal, severe, light], distance) {
    if (distance <= lethal) return 1;
    if (distance <= severe) return 1 - (distance - lethal) / (severe - lethal) * .55;
    if (distance <= light) return .45 - (distance - severe) / (light - severe) * .37;
    return 0;
}

/** Share of a blast at (x, z) that reaches (toX, toZ): most of it stops at a building. */
function pastWalls(x, z, toX, toZ) {
    const steps = Math.ceil(Math.hypot(toX - x, toZ - z) / 3);
    for (let i = 1; i < steps; i++) if (kindAt(x + (toX - x) * i / steps, z + (toZ - z) * i / steps) === G.HOUSE) return WALL_LEAK;
    return 1;
}

/** What a blast at (x, z) does to a unit: a list with each soldier's damage, hull damage for a vehicle, or null out of reach. */
function blastOn(state, weapon, x, z, target) {
    const kind = KINDS[target.k], distance = gap({ x, z }, target);
    if (kind.air && !weapon.airburst || distance > weapon.blast[2] + SQUAD_REACH) return null;
    if (target.men) {
        return target.men.map(man => {
            const manX = target.x + man.x, manZ = target.z + man.z;
            return man.hp > 0 ? 100 * ringDamage(weapon.blast, Math.hypot(manX - x, manZ - z)) * pastWalls(x, z, manX, manZ) * (1 - manCover(manX, manZ, weapon) * .85) : 0;
        });
    }
    const lethal = weapon.blast[0], strength = ringDamage(weapon.blast, Math.max(0, distance - kind.size * .6));
    return strength && strength * lethal * 3.2 * bite(lethal * 1.6, kind.armour[3]) * pastWalls(x, z, target.x, target.z);
}

// ── What a shot would do, for the player and the computer ──

/** Soldiers a blast is expected to put down. */
const expectedFallen = (unit, damage) => unit.men.reduce((sum, man, i) => sum + (man.hp > 0 ? Math.min(1, damage[i] / man.hp) : 0), 0);

function forecastBlast(state, unit, weapon, target, out) {
    for (const other of state.units) {
        if (!seen(state, unit.side, other) || other === unit && weapon.suicide) continue;
        const damage = blastOn(state, weapon, target.x, target.z, other);
        if (!damage) continue;
        const n = other.men ? expectedFallen(other, damage) : damage;
        if (n > .15) (other.side === unit.side ? out.own : out.foes).push({ t: other, n: other.men ? n : Math.round(n) });
    }
}

/**
 * Expected result of a shot, before it is fired:
 *   why   reason it is not allowed, or ''        p      chance to hit
 *   men   soldiers it should put down            dmg, shots, plate   hull damage per hit, rounds fired, armour side
 *   foes, own   everyone in the blast as { t: unit, n: soldiers or hull damage }
 *   inView, shooters   for a direct shot at a squad, how many of its men can be hit; for a squad's rifles, how many can fire
 *   corrector   id of the spotter drone that makes artillery more accurate; guarded   anti-air covers the target of a dive
 *   spotter     id of the nearest teammate who sees the target when the firing unit does not, or null
 */
function forecast(state, unit, weapon, target) {
    const corrector = weapon.arc && weapon.scatter && !weapon.flat ? correctorOf(state, unit.side, target) : null;
    const guarded = Boolean(weapon.suicide) && state.units.some(other => seen(state, unit.side, other) && guardsAir(other, unit.side, target));
    return { ...expectedResult(state, unit, weapon, target), spotter: spotterFor(state, unit, target), corrector: corrector ? corrector.id : null, guarded };
}

function spotterFor(state, unit, target) {
    if (!isUnit(target) || target.side === unit.side) return null;
    const spotters = spottersOf(state, unit.side, target);
    return spotters.length && !spotters.includes(unit) ? spotters[0].id : null;
}

/** Rounds in one attack. In a squad only the men with a clear line fire. */
const roundsOf = (state, unit, weapon, target) => weapon.perMan ? Math.round(shootersAt(state, unit, target).length * weapon.perMan) : weapon.shots;

/** The forecast without the spotter, which the computer weighs thousands of times a turn and has no use for. */
function expectedResult(state, unit, weapon, target) {
    const out = { why: whyNoWeapon(state, unit, weapon) || whyNoShot(state, unit, weapon, target), own: [], foes: [] };
    if (weapon.clouds) return out;
    if (isUnit(target)) {
        out.p = hitChance(state, unit, weapon, target);
        if (target.men && weapon.need === 'los') out.inView = exposedMen(state, unit, target).length;
        if (weapon.perMan) out.shooters = shootersAt(state, unit, target).length;
        if (!KINDS[target.k].inf) {
            const [armour, plate] = plateOf(unit, target, weapon);
            out.plate = plate; out.dmg = Math.min(target.hp, Math.round(hullHit(weapon, armour))); out.shots = weapon.shots || 1;
        } else if (!weapon.blast) {
            const rounds = roundsOf(state, unit, weapon, target);
            out.men = Math.min(out.inView, rounds * out.p * (weapon.shots === 1 ? 1 : .8)); // some hits only wound
        }
    }
    if (weapon.blast) forecastBlast(state, unit, weapon, target, out);
    return out;
}

// ── Damage ──

/** Hurt a vehicle, or soldier number `man` of a squad. */
function wound(state, target, amount, events, man) {
    if (target.men) {
        const soldier = target.men[man];
        if (soldier.hp <= 0) return;
        soldier.hp -= amount;
        if (soldier.hp <= 0) {
            fall(state, target, man);
            events.push({ t: 'down', id: target.id, man, n: target.crew[man] });
        }
    } else {
        target.hp -= amount;
        events.push({ t: 'hurt', id: target.id, n: Math.round(amount), x: target.x, z: target.z });
    }
    if (!alive(target) && state.units.includes(target)) destroy(state, target, events);
}

/** `adrift`: a drone that falls because nobody flies it any more. */
function destroy(state, unit, events, adrift = false) {
    state.units.splice(state.units.indexOf(unit), 1);
    if (unit.riders?.length) bailOut(state, unit, events);
    if (!unit.men) abandon(state, unit, events);
    if (!unit.men && !KINDS[unit.k].air) state.wrecks.push({ k: unit.k, x: unit.x, z: unit.z, face: unit.face });
    events.push({ t: 'dead', id: unit.id, x: unit.x, z: unit.z, side: unit.side, k: unit.k, adrift });
    const drone = droneOf(state, unit);
    if (drone) destroy(state, drone, events, true);
}

function explode(state, weapon, x, z, events) {
    events.push({ t: 'blast', x, z, r: weapon.blast, air: weapon.airburst });
    if (weapon.blast[0] > 2) {
        state.scars.push([x, z, weapon.blast[0] * .55]);
        if (state.scars.length > SCAR_LIMIT) state.scars.shift();
    }
    for (const unit of [...state.units]) {
        const damage = blastOn(state, weapon, x, z, unit);
        if (!damage) continue;
        if (!unit.men) { if (damage >= 1) wound(state, unit, damage, events); continue; }
        damage.forEach((amount, man) => {
            if (amount <= 1 || !state.units.includes(unit)) return;
            wound(state, unit, amount >= 99 ? 100 : amount * spread(state), events, man); // nobody in the open survives the lethal ring
        });
    }
}

// ── Firing ──

/** Middles of the clouds this weapon would lay when aimed at a point: a fan in front of the vehicle, or one cloud on the spot. */
function cloudSpots(unit, weapon, target) {
    if (!weapon.throwTo) return [{ x: target.x, z: target.z }];
    const aim = Math.atan2(target.x - unit.x, unit.z - target.z), spots = [];
    for (let i = 0; i < weapon.clouds; i++) {
        const angle = aim + (i - (weapon.clouds - 1) / 2) * .55;
        spots.push({ x: unit.x + Math.sin(angle) * weapon.throwTo, z: unit.z - Math.cos(angle) * weapon.throwTo });
    }
    return spots;
}

function laySmoke(state, unit, weapon, target, from) {
    return cloudSpots(unit, weapon, target).map(spot => {
        state.smokes.push({ ...spot, r: weapon.cloudR, t: SMOKE_ROUNDS });
        return { t: 'smoke', id: unit.id, from, ...spot, r: weapon.cloudR, arc: weapon.arc };
    });
}

/** One bullet at a squad: it picks a soldier in view, and a hit usually puts him down. */
function fireAtSoldier(state, target, inView, chance, shot, events) {
    const hit = random(state) < chance, man = inView[random(state) * inView.length | 0];
    let x = target.x + target.men[man].x, z = target.z + target.men[man].z;
    if (!hit) { x += random(state) * 10 - 5; z += random(state) * 10 - 5; }
    events.push({ ...shot, x, z, hit });
    if (hit) wound(state, target, 70 + random(state) * 70, events, man);
}

/** Where a round lands: on the mark, or some way off after a miss or from a weapon that scatters. */
function landing(state, side, weapon, target, hit) {
    if (hit && (isUnit(target) || !weapon.scatter)) return { x: target.x, z: target.z };
    const share = hit && weapon.flat ? .3 : .35 + random(state) * .65, steadied = weapon.arc && !weapon.flat && correctorOf(state, side, target) ? CORRECTED : 1;
    const off = (weapon.scatter || 9) * share * steadied, angle = random(state) * 7;
    return { x: target.x + Math.cos(angle) * off, z: target.z + Math.sin(angle) * off };
}

function hitHull(state, unit, weapon, target, events) {
    const [armour] = plateOf(unit, target, weapon);
    wound(state, target, hullHit(weapon, armour) * spread(state), events);
    if (bite(weapon.pen, armour) < BOUNCE) events.push({ t: 'say', x: target.x, z: target.z, text: 'Bounced' });
}

/** One shell, rocket, missile or diving drone. Returns false if the drone was shot down on the way in. */
function fireRound(state, unit, weapon, target, chance, shot, events) {
    const hit = random(state) < chance, aimsAtUnit = isUnit(target), { x, z } = landing(state, unit.side, weapon, target, hit);
    if (weapon.suicide && !hit && random(state) < DOWNED) {
        events.push({ ...shot, x: unit.x + (target.x - unit.x) * .8, z: unit.z + (target.z - unit.z) * .8, hit, suicide: 1, shotDown: 1 });
        return false;
    }
    events.push({ ...shot, x, z, hit: hit && aimsAtUnit, arc: weapon.arc, suicide: weapon.suicide });
    if (aimsAtUnit && !hit) events.push({ t: 'say', x, z, text: 'Missed' });
    if (aimsAtUnit && hit && !target.men) hitHull(state, unit, weapon, target, events);
    if (weapon.blast) explode(state, weapon, x, z, events);
    return true;
}

/** Is this a weapon the unit carries and a target that exists? The rest is up to whyNoWeapon and whyNoShot. */
function validShot(state, unit, weapon, target) {
    return isActive(state, unit) && KINDS[unit.k].weapons.includes(weapon) && !!target && (isUnit(target) ? state.units.includes(target) : isPoint(target));
}

/** Order a unit to fire. Returns the events, or null with nothing changed if the order is not allowed. */
function doFire(state, unit, weapon, target) {
    if (state.over || !validShot(state, unit, weapon, target)) return null;
    if (whyNoWeapon(state, unit, weapon) || whyNoShot(state, unit, weapon, target)) return null;
    state.orders.push({ do: 'fire', unit: unit.id, weapon: weapon.id, ...(isUnit(target) ? { target: target.id } : { x: target.x, z: target.z }) });
    unit[weapon.slot] = 0;
    if (weapon.ammo) unit.ammo[weapon.id]--;
    if (weapon.setup) unit.left -= weapon.setup;
    if (!weapon.quiet) unit.loud = 1;
    unit.aim = Math.atan2(target.x - unit.x, unit.z - target.z);
    const from = { x: unit.x, z: unit.z }, events = [];
    if (weapon.clouds) return laySmoke(state, unit, weapon, target, from);

    const foes = state.units.filter(other => other.side !== unit.side);
    const chance = isUnit(target) ? hitChance(state, unit, weapon, target) : 1;
    const rounds = roundsOf(state, unit, weapon, target), gunners = weapon.perMan ? shootersAt(state, unit, target) : [];
    const shot = { t: 'shot', id: unit.id, k: unit.k, w: weapon.id, icon: weapon.icon, from, quick: rounds > 2, up: isUnit(target) && KINDS[target.k].air };
    if (weapon.suicide) state.units.splice(state.units.indexOf(unit), 1); // it is gone, hit or miss
    for (let i = 0; i < rounds; i++) {
        if (isUnit(target) && !state.units.includes(target)) break;
        if (gunners.length) shot.by = gunners[i % gunners.length]; // which soldier fires, for the picture
        if (isUnit(target) && target.men && !weapon.blast) {
            const inView = exposedMen(state, unit, target);
            if (!inView.length) break; // the rest are behind cover
            fireAtSoldier(state, target, inView, chance, shot, events);
        } else if (!fireRound(state, unit, weapon, target, chance, shot, events)) break;
    }
    const kills = foes.filter(foe => !state.units.includes(foe)).length;
    const credited = pilotOf(state, unit) || unit; // a drone's success is its pilot's
    if (kills) credited.kills = (credited.kills || 0) + kills;
    check(state);
    return events;
}
