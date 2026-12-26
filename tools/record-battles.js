// Records battles, computer against computer, for the C++ rules of the PC version to repeat. See pc/tests/README.md.
//   node tools/record-battles.js                     the small set that is kept in pc/tests/records
//   node tools/record-battles.js build/records all   every map, side, size and way of playing, and whole campaigns
//
// In half of the battles the computer decides everything. In the other half ("hand") it is mixed with orders drawn by lot,
// allowed or not, so that everything a player can do turns up: the set-up phase, squad shapes, recalled drones and so on.
//
// A record is text, one thing on each line. Words are separated by spaces, and _ stands for a space within one.
// A number with ~ in front may differ in its last digits; everything else must be the same.
//   battle <map> <faction> <seed> <size>      starts a battle
//   campaign <seed>                           or a campaign
// After that come steps. Each begins with one of
//   ai                      the computer gave the orders below
//   idle                    the computer had nothing left to order
//   do <order>, no <order>  an order that was carried out, and one that was refused
//   hq <action> <result>    recruit, repair, dismiss, march or settle in a campaign
// and goes on with what came of it:
//   why <text>              the reason why a shot is refused
//   sees <forecast>         what was expected of a shot before it was fired
//   log <order>             an order added to the battle's list
//   event <event>           what happened, in this order
//   = <key> <values>, - <key>   a line of the state that has changed or gone. Lines that are not mentioned are as they were
const fs = require('fs'), path = require('path');
const { rules, ROOT } = require('../tests/core/load');
const { KINDS, MAPS, SHAPES, MW, MH, newBattle, applyOrder, aiStep, active, seen, forecast, whyNoWeapon, whyNoShot, nearestPlace, flankOf, newCampaign, march, settle, offers, recruit, repair, dismiss, repairCost, isActive } = rules;

const ROUNDS_BY_HAND = 9; // after these the computer finishes the battle alone

// ── Writing ──

const word = text => String(text).replaceAll(' ', '_') || '_';
const real = number => '~' + number;
const point = ({ x, z }) => `${real(x)} ${real(z)}`;
const flag = value => value ? 1 : 0;
const orNone = value => value ?? '-';
const words = (...values) => values.flat(Infinity).join(' ');

function orderLine({ do: what, unit, x, z, shape, face, carrier, weapon, target }) {
    const at = point({ x, z });
    switch (what) {
        case 'place': return words(what, unit, at);
        case 'move': return words(what, unit, at, orNone(shape));
        case 'form': return words(what, unit, shape, face === undefined ? '-' : real(face));
        case 'board': return words(what, unit, carrier);
        case 'unload': return words(what, unit, at);
        case 'launch': case 'recall': return words(what, unit);
        case 'fire': return target === undefined ? words(what, unit, weapon, 'at', at) : words(what, unit, weapon, target);
        default: return what;
    }
}

const EVENTS = {
    move: ({ id, pts }) => [id, pts.map(([x, z]) => point({ x, z }))],
    say: ({ id, x, z, text }) => id === undefined ? [word(text), point({ x, z })] : [word(text), id],
    shot: e => [e.id, e.k, e.w, e.icon, point(e.from), point(e), flag(e.hit), orNone(e.by), flag(e.up), flag(e.quick), flag(e.arc), flag(e.suicide), flag(e.shotDown)],
    smoke: ({ id, from, x, z, r, arc }) => [id, point(from), point({ x, z }), real(r), flag(arc)],
    blast: ({ x, z, r, air }) => [point({ x, z }), r.map(real), flag(air)],
    hurt: ({ id, n, x, z }) => [id, n, point({ x, z })],
    down: ({ id, man, n }) => [id, man, word(n)],
    dead: ({ id, k, side, x, z, adrift }) => [id, k, side, point({ x, z }), flag(adrift)],
    crew: ({ x, z, side, out, lost }) => [point({ x, z }), side, out.length, out.map(word), lost.map(word)],
    launch: ({ id, team }) => [id, team],
    recall: ({ id, team }) => [id, team],
    form: ({ id }) => [id],
    board: ({ id, carrier }) => [id, carrier],
    unload: ({ id, carrier, x, z }) => [id, carrier, point({ x, z })],
    bail: ({ id, side, x, z, n }) => [id, side, point({ x, z }), n],
    round: () => [],
};
const eventLine = event => words(event.t, EVENTS[event.t](event));

function forecastLine(state, unit, weapon, target) {
    const { why, p, men, dmg, shots, plate, inView, shooters, spotter, corrector, guarded, foes, own } = forecast(state, unit, weapon, target);
    const harm = list => [list.length, list.map(({ t, n }) => [t.id, real(n)])];
    return words(word(why), p === undefined ? '-' : real(p), real(men || 0), real(dmg || 0), shots || 0, orNone(plate), inView || 0, shooters || 0, orNone(spotter), orNone(corrector), flag(guarded), harm(foes), harm(own));
}

// ── The state as lines, by key ──

function unitLines(unit, lines) {
    const limited = KINDS[unit.k].weapons.filter(weapon => weapon.ammo).map(weapon => `${weapon.id}=${unit.ammo[weapon.id]}`);
    lines.set(`unit${unit.id}`, words(unit.side, unit.k, point(unit), real(unit.face), real(unit.aim), real(unit.hp), real(unit.left), flag(unit.main), flag(unit.bonus), flag(unit.moved), flag(unit.loud),
        unit.acted || 0, unit.kills || 0, unit.drones || 0, unit.pilot || 0, orNone(unit.uid), unit.skill || 0, flag(unit.relief), orNone(unit.trait), limited, 'riders', (unit.riders || []).map(({ id }) => id)));
    lines.set(`crew${unit.id}`, words(unit.crew.map(word)));
    if (unit.men) lines.set(`men${unit.id}`, words(unit.shape, unit.men.map(man => [point(man), real(man.hp)])));
    for (const rider of unit.riders || []) unitLines(rider, lines);
}

function battleLines(state, lines) {
    const { goal, over } = state, all = (list, write) => words(list.map(write));
    lines.set('battle', words(state.map, state.size, state.seed, state.sides, word(goal.n), point(goal), real(goal.r), goal.win, goal.limit, orNone(goal.holder)));
    lines.set('round', words(state.turn, state.side, state.at, flag(state.setup), state.rng, state.hold, state.nid, over ? [over.winner, over.why] : '-'));
    lines.set('order', all(state.order, ({ id, side, score, why }) => [id, side, score, why.map(word)]));
    lines.set('smokes', all(state.smokes, ({ x, z, r, t }) => [point({ x, z }), real(r), t]));
    lines.set('scars', all(state.scars, ([x, z, r]) => [point({ x, z }), real(r)]));
    lines.set('wrecks', all(state.wrecks, ({ k, x, z, face }) => [k, point({ x, z }), real(face)]));
    lines.set('fallen', all(state.fallen, ({ side, k, n, job }) => [side, k, word(n), word(job)]));
    lines.set('escaped', all(state.escaped, ({ side, uid, crew, trait }) => [side, orNone(uid), crew.map(word), orNone(trait)]));
    lines.set('units', all(state.units, ({ id }) => id));
    for (const unit of state.units) unitLines(unit, lines);
}

function campaignLines(campaign, lines) {
    const { report } = campaign, all = (list, write) => words(list.map(write));
    lines.set('campaign', words(campaign.stage, campaign.fights, campaign.losses, campaign.points, campaign.nid, campaign.named, flag(campaign.hunter), orNone(campaign.fighting), orNone(campaign.over)));
    lines.set('army', all(campaign.army, ({ id, k, hp, crew, trait, xp, drones }) => [id, k, real(hp), xp, drones || 0, orNone(trait), crew.map(word)]));
    lines.set('crews', all(campaign.crews, ({ crew, trait, xp }) => [xp, orNone(trait), crew.map(word)]));
    lines.set('wall', all(campaign.wall, ({ n, job, k, stage }) => [word(n), word(job), k, stage]));
    lines.set('issued', words(campaign.issued));
    lines.set('offers', words(offers(campaign)));
    lines.set('report', report ? words(report.stage, flag(report.won), report.why, report.points, orNone(report.hunter), 'lost', report.lost, 'destroyed', report.destroyed, 'fallen', report.fallen.map(word), 'escaped', report.escaped.map(word),
        'promoted', report.promoted.map(({ n, k, rank }) => [word(n), k, rank])) : '-');
}

/** Writes down a battle or a campaign, step by step. */
class Recorder {
    constructor(firstLine) {
        this.text = [firstLine];
        this.known = new Map();
        this.campaign = null;
        this.state = null;
    }

    /** What has changed in the state since the last step. */
    writeChanges() {
        const lines = new Map();
        if (this.campaign) campaignLines(this.campaign, lines);
        if (this.state) battleLines(this.state, lines);
        for (const [key, line] of lines) if (this.known.get(key) !== line) this.text.push(`= ${key} ${line}`);
        for (const key of this.known.keys()) if (!lines.has(key)) this.text.push(`- ${key}`);
        this.known = lines;
    }

    writeStep(first, given, events) {
        this.text.push(first, ...given.map(order => `log ${orderLine(order)}`), ...(events || []).map(event => `event ${eventLine(event)}`));
        this.writeChanges();
    }

    /** One order of the computer. Returns false if it had none left. */
    letComputer() {
        const before = this.state.orders.length, events = aiStep(this.state);
        this.writeStep(events ? 'ai' : 'idle', this.state.orders.slice(before), events);
        return Boolean(events);
    }

    /** An order by hand, allowed or not. */
    give(order) {
        const { state } = this, before = state.orders.length, preview = order.do === 'fire' ? this.previewShot(order) : [];
        const events = applyOrder(state, order);
        this.writeStep([`${events ? 'do' : 'no'} ${orderLine(order)}`, ...preview].join('\n'), state.orders.slice(before), events);
        return events;
    }

    previewShot(order) {
        const { state } = this, unit = state.units.find(({ id }) => id === order.unit), weapon = unit && KINDS[unit.k].weapons.find(({ id }) => id === order.weapon);
        const target = order.target === undefined ? { x: order.x, z: order.z } : state.units.find(({ id }) => id === order.target);
        if (!weapon || !target || !isActive(state, unit)) return [];
        return [`why ${word(whyNoWeapon(state, unit, weapon) || whyNoShot(state, unit, weapon, target))}`, `sees ${forecastLine(state, unit, weapon, target)}`];
    }

    save(folder, name) { fs.writeFileSync(path.join(folder, name + '.txt'), this.text.join('\n') + '\n'); }
}

// ── Orders by lot ──

/** Dice of the recorder's own, so that a record can be made again. */
class Lot {
    constructor(seed) { this.rng = seed; }
    share() { return rules.random(this); }
    chance(share) { return this.share() < share; }
    between(low, high) { return low + this.share() * (high - low); }
    pick(list) { return list[Math.floor(this.share() * list.length)]; }
}

/** One of everything that a player might try with a unit, sensible or not. */
function randomOrder(state, unit, lot) {
    const { left } = unit, own = state.units.filter(({ side }) => side === unit.side), foes = state.units.filter(({ side }) => side !== unit.side), inSight = foes.filter(foe => seen(state, unit.side, foe)), weapon = lot.pick(KINDS[unit.k].weapons);
    const around = reach => ({ x: unit.x + lot.between(-reach, reach), z: unit.z + lot.between(-reach, reach) });
    const options = [
        () => ({ do: 'move', unit: unit.id, ...around(left), ...(lot.chance(.4) ? { shape: lot.pick(Object.keys(SHAPES)) } : {}) }),
        () => ({ do: 'move', unit: unit.id, x: lot.between(300, 700), z: lot.between(450, 950) }),
        () => ({ do: 'form', unit: unit.id, shape: lot.pick(Object.keys(SHAPES)), ...(lot.chance(.5) ? { face: lot.between(-7, 7) } : {}) }),
        () => ({ do: 'launch', unit: unit.id }),
        () => ({ do: 'recall', unit: unit.id }),
        () => ({ do: 'board', unit: unit.id, carrier: (own.find(other => other.riders && lot.chance(.7)) || lot.pick(own)).id }),
        () => ({ do: 'unload', unit: unit.id, ...around(20) }),
        ...(weapon ? [
            () => ({ do: 'fire', unit: unit.id, weapon: weapon.id, target: lot.pick(foes).id }),
            () => ({ do: 'fire', unit: unit.id, weapon: weapon.id, target: lot.pick(inSight.length ? inSight : foes).id }),
            () => ({ do: 'fire', unit: unit.id, weapon: weapon.id, target: lot.pick(inSight.length ? inSight : foes).id }),
            () => ({ do: 'fire', unit: unit.id, weapon: weapon.id, target: lot.pick(own).id }),
            () => ({ do: 'fire', unit: unit.id, weapon: weapon.id, ...around(weapon.range * .7) }),
        ] : []),
    ];
    return lot.pick(options)();
}

function setUpByHand(recorder, lot) {
    const { state } = recorder, flank = flankOf(0);
    recorder.give({ do: 'setup' });
    for (let i = 0; i < 30; i++) {
        const unit = lot.pick(state.units.filter(({ side }) => side === 0)), aim = flank && lot.chance(.3) ? flank : { x: lot.between(30, MW - 30), z: lot.between(MH - 170, MH - 25) };
        const spot = lot.chance(.8) && nearestPlace(state, unit, aim.x, aim.z) || aim;
        recorder.give(lot.chance(.6) ? { do: 'place', unit: unit.id, x: spot.x, z: spot.z } : randomOrder(state, unit, lot));
    }
    recorder.give({ do: 'begin' });
}

function playGroupByHand(recorder, lot) {
    const { state } = recorder;
    for (let i = active(state).length * 3; i > 0 && !state.over; i--) {
        const unit = lot.pick(lot.chance(.95) ? active(state) : state.units);
        if (unit) recorder.give(randomOrder(state, unit, lot));
    }
}

/** Fights a battle to its end. With a `lot` some groups are led by hand, and side 0 has a set-up phase. */
function fight(recorder, lot) {
    const { state } = recorder;
    if (lot) setUpByHand(recorder, lot);
    while (!state.over) {
        if (lot && state.turn <= ROUNDS_BY_HAND && lot.chance(.5)) playGroupByHand(recorder, lot);
        while (!state.over && recorder.letComputer());
        if (!state.over) recorder.give({ do: 'end' });
    }
}

// ── What to record ──

function recordBattle(folder, { map, faction, size, seed, isByHand }) {
    const recorder = new Recorder(words('battle', map, faction, seed, size));
    recorder.state = newBattle(faction, seed, size, null, map);
    recorder.writeChanges();
    fight(recorder, isByHand ? new Lot(seed) : null);
    recorder.save(folder, [map, faction, size, isByHand ? 'hand' : 'computer', seed].join('-'));
    return recorder;
}

/** Plays a campaign for a number of battles. What headquarters does is drawn by lot. */
function recordCampaign(folder, seed, battles) {
    const recorder = new Recorder(words('campaign', seed)), campaign = recorder.campaign = newCampaign(seed), lot = new Lot(seed);
    const act = (action, result) => recorder.writeStep(words('hq', action, flag(result)), [], []);
    recorder.writeChanges();
    for (let i = 0; i < battles && !campaign.over; i++) {
        for (const { id } of [...campaign.army]) if (repairCost(campaign.army.find(member => member.id === id)) || lot.chance(.1)) act(['repair', id], repair(campaign, id));
        if (lot.chance(.3)) { const { id } = lot.pick(campaign.army); act(['dismiss', id], dismiss(campaign, id)); }
        for (let tries = 0; tries < 6; tries++) { const kind = lot.pick(lot.chance(.8) ? offers(campaign) : Object.keys(KINDS)); act(['recruit', kind], recruit(campaign, kind)); }
        recorder.state = march(campaign);
        act('march', recorder.state);
        if (!recorder.state) break;
        fight(recorder, lot.chance(.3) ? lot : null);
        const isSettled = settle(campaign, recorder.state);
        recorder.state = null;
        act('settle', isSettled);
    }
    recorder.save(folder, `campaign-${seed}`);
    return recorder;
}

function allBattles() {
    const battles = [];
    for (const map of Object.keys(MAPS)) for (const faction of ['UA', 'RU']) for (const size of ['skirmish', 'full']) for (const isByHand of [false, true]) battles.push({ map, faction, size, isByHand, seed: 100 + battles.length });
    return battles;
}

function main([target = path.join(ROOT, 'pc', 'tests', 'records'), amount = 'few']) {
    const folder = path.resolve(target), isAll = amount === 'all';
    fs.mkdirSync(folder, { recursive: true });
    for (const file of fs.readdirSync(folder)) if (/^(campaign|\w+-(UA|RU)-\w+-\w+)-\d+\.txt$/.test(file)) fs.rmSync(path.join(folder, file)); // records from before
    // The small set has one battle on each map, with every side, size and way of playing among them.
    const battles = isAll ? allBattles() : allBattles().filter((_, i) => i % 9 === 0), report = recorder => console.log(recorder.text[0], '-', recorder.text.length, 'lines');
    for (const battle of battles) report(recordBattle(folder, battle));
    for (const seed of isAll ? [1, 2, 3, 4] : [1]) report(recordCampaign(folder, seed, isAll ? 8 : 1));
}

main(process.argv.slice(2));
