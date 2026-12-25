// Kombat-War core — the campaign: eight linked battles with one Ukrainian army that is carried from each to the next.
//
// A campaign is plain data, like a battle:
//   v, seed     rules version, and where the luck of its battles comes from
//   stage       number of the next battle in MISSIONS, from 0
//   fights      battles fought so far, won or lost; losses   lost in a row
//   points      to spend on recruits and repairs
//   army        [{ id, k, hp, crew, trait, xp, drones }]   hp for vehicles; crew: names, leader first, for a squad those still
//               standing; trait: what the leader is good at, see crews.js; drones: how many a drone team has left
//   crews       [{ crew, trait, xp }]   crews that lost their vehicle and wait for another one
//   wall        [{ n: name, job, k, stage }]   everyone who was killed
//   named       how many times names were drawn, so that new people get new ones
//   hunter      false once Viktor Sorokin is dead. Until then he commands the first T-90 of every battle
//   issued      every kind of vehicle the army ever had. Each exists once, so one that is destroyed is gone for good
//   fighting    seed of the battle being fought, or null at headquarters
//   report      what the last battle brought, for the player to read
//   over        null, 'won' or 'lost'

const CAMPAIGN_VERSION = 2;
const ARMY_LIMIT = 12;
const LOSSES_ALLOWED = 2;      // this many lost battles in a row end the campaign
const REPAIR_SHARE = .5;       // a full repair costs this share of the price of a new one
const NEW_VEHICLE_XP = .5;      // share of its experience that a crew can use in another vehicle
const LAST_RESERVE = 8;        // points that a beaten army always gets, enough for two rifle squads

const PRICE = {
    fpvTeam: 5, lelekaTeam: 5, uaSquad: 4, stugna: 6,
    mtlb: 5, btr: 8, gepard: 8, bohdana: 9, bmd4: 10, bradley: 11, msta: 11, t64: 12, t90: 15,
    ghoulTeam: 5, zalaTeam: 4, ruSquad: 4, kornet: 6, verba: 4, lancetTeam: 6,
};
const DRONE_PRICE = { fpv: .5, leleka: 1 };

/** What headquarters offers, and after how many battles won. Vehicles of the other side were captured. */
const RECRUITS = [
    { k: 'uaSquad', from: 0 }, { k: 'fpvTeam', from: 0 }, { k: 'lelekaTeam', from: 1 }, { k: 'stugna', from: 1 },
    { k: 'mtlb', from: 0 }, { k: 't64', from: 0 }, { k: 'bohdana', from: 1 }, { k: 'btr', from: 2 }, { k: 'bradley', from: 2 },
    { k: 'gepard', from: 3 }, { k: 'bmd4', from: 4 }, { k: 'msta', from: 5 }, { k: 't90', from: 6 },
];
/** Soldiers can be recruited again and again; each vehicle comes only once. */
const isUnique = kind => !KINDS[kind].inf;

const RANKS = [{ n: 'Regular', xp: 0 }, { n: 'Seasoned', xp: 4 }, { n: 'Veteran', xp: 9 }, { n: 'Elite', xp: 16 }];
const XP = { survived: 1, won: 1, kill: 2 };
const rankOf = xp => RANKS.reduce((best, { xp: needed }, i) => xp >= needed ? i : best, 0);

// ── The battles ──
// map: one of MAPS. goal.win = [yours, theirs]: rounds of holding the place alone that win; 0 means that side cannot win that way.
// limit: last round. holder: who wins when it has passed, 0 for you, 1 for the enemy, or missing for the longer hold.

const [CENTRE_BRIDGE, WEST_BRIDGE] = MAPS.river.shapes.BRIDGES;
const MISSIONS = [
    { map: 'river', n: 'First contact', text: 'A Russian patrol is feeling its way towards a farm on our side of the river. Keep them out of it.',
        goal: { n: 'the farm', x: 340, z: 1000, r: 80, win: [0, 2] }, limit: 11, holder: 0, skill: 0, enemy: ['btr', 'ruSquad', 'ruSquad'] },
    { map: 'river', n: 'The west bridge', text: 'The patrol came over the western bridge. Take it before they bring more across.',
        goal: { n: 'the west bridge', x: WEST_BRIDGE.x, z: WEST_BRIDGE.z, r: 75, win: [3, 5] }, limit: 18, skill: 0, enemy: ['btr', 'ruSquad', 'ruSquad', 'ghoulTeam'] },
    { map: 'treelines', n: 'Trench line', text: 'They have dug in among the tree lines. Break into their trench and hold it. They will not leave by themselves.',
        goal: { n: 'the trench', x: 528, z: 576, r: 75, win: [2, 0] }, limit: 18, holder: 1, skill: 0, enemy: ['bmd4', 'ruSquad', 'ruSquad', 'kornet', 'ghoulTeam'] },
    { map: 'village', n: 'The village', text: 'Tanks are reported for the first time. They are coming down the village street. Hold the square until relief arrives.',
        goal: { n: 'the village square', x: 500, z: 700, r: 75, win: [0, 2] }, limit: 15, holder: 0, skill: 0, enemy: ['t90', 'btr', 'bmd4', 'ruSquad', 'ruSquad', 'ghoulTeam', 'lancetTeam', 'zalaTeam'] },
    { map: 'river', n: 'The main bridge', text: 'Whoever holds the main bridge decides where this war goes next. Both sides know it.',
        goal: { n: 'the bridge', x: CENTRE_BRIDGE.x, z: CENTRE_BRIDGE.z, r: 75, win: [4, 5] }, limit: 25, skill: 0, enemy: ['t90', 'bmd4', 'btr', 'ruSquad', 'ruSquad', 'msta', 'ghoulTeam', 'zalaTeam'] },
    { map: 'mine', n: 'Slag heaps', text: 'Their observers sit on the northern slag heap and see everything we do. Take it from them, and expect air defence.',
        goal: { n: 'the northern slag heap', x: 708, z: 598, r: 80, win: [2, 0] }, limit: 23, holder: 1, skill: 0, enemy: ['bmd4', 'btr', 'ruSquad', 'ruSquad', 'kornet', 'verba', 'msta', 'lancetTeam'] },
    { map: 'river', n: 'Counterattack', text: 'They have thrown in everything they could find to win the bridge back. Do not let them have it.',
        goal: { n: 'the bridge', x: CENTRE_BRIDGE.x, z: CENTRE_BRIDGE.z, r: 75, win: [0, 2] }, limit: 18, holder: 0, skill: 1, enemy: ['t90', 't90', 'bmd4', 'btr', 'ruSquad', 'ruSquad', 'ruSquad', 'msta', 'ghoulTeam', 'lancetTeam', 'zalaTeam'] },
    { map: 'town', n: 'Headquarters', text: 'Their command post is in the factory at the northern end of town. Fight through the streets, take it, and the front collapses.',
        goal: { n: 'the command post', x: 392, z: 588, r: 80, win: [2, 0] }, limit: 30, holder: 1, skill: 1, enemy: ['t90', 'bmd4', 'btr', 'ruSquad', 'ruSquad', 'kornet', 'verba', 'msta', 'lancetTeam', 'zalaTeam'] },
];

const REWARD = { base: 11, perStage: 3, beaten: 7, bounty: .25 }; // bounty: share of the price of each enemy destroyed

// ── The army ──

function newCampaign(seed = Math.random() * 4294967296 >>> 0) {
    const campaign = { v: CAMPAIGN_VERSION, seed: seed >>> 0, stage: 0, fights: 0, losses: 0, points: 6, nid: 1, army: [], crews: [], wall: [], named: 0, hunter: true, issued: [], fighting: null, report: null, over: null };
    for (const kind of ['t64', 'mtlb', 'uaSquad', 'uaSquad', 'fpvTeam']) enlist(campaign, kind);
    return campaign;
}

/** Brings a crew up to its full number: { crew, trait }. */
function muster(campaign, kind, crew, trait) {
    const taken = new Set([...campaign.army, ...campaign.crews].flatMap(member => member.crew).concat(campaign.wall.map(({ n }) => n), crew || []));
    return fillCrew({ rng: campaign.seed + ++campaign.named * 7919 }, 'UA', kind, taken, crew, trait);
}

/** The crew that would get the next vehicle: the most experienced one without. */
const nextCrew = campaign => campaign.crews.reduce((best, waiting) => !best || waiting.xp > best.xp ? waiting : best, null);

function enlist(campaign, kind) {
    const { hp, drones } = KINDS[kind], waiting = isUnique(kind) ? nextCrew(campaign) : null, size = crewSize(kind);
    if (waiting) {
        campaign.crews.splice(campaign.crews.indexOf(waiting), 1);
        const spare = waiting.crew.slice(size); // a smaller vehicle leaves some of them behind
        if (spare.length) campaign.crews.push({ crew: spare, trait: undefined, xp: waiting.xp });
    }
    const known = waiting ? Math.min(1, waiting.crew.length / size) : 0;
    campaign.army.push({
        id: campaign.nid++, k: kind, hp, ...muster(campaign, kind, waiting?.crew, waiting?.trait),
        xp: waiting ? Math.floor(waiting.xp * known * NEW_VEHICLE_XP) : 0, ...(drones ? { drones: drones.n } : {}),
    });
    if (isUnique(kind) && !campaign.issued.includes(kind)) campaign.issued.push(kind);
}

const missionOf = campaign => MISSIONS[Math.min(campaign.stage, MISSIONS.length - 1)];
const atHeadquarters = campaign => !campaign.fighting && !campaign.over;

/** Kinds on offer now. A vehicle that the army has, or had and lost, is not among them. */
const offers = campaign => RECRUITS.filter(({ k, from }) => campaign.stage >= from && !(isUnique(k) && campaign.issued.includes(k))).map(({ k }) => k);

function whyNoRecruit(campaign, kind) {
    if (!atHeadquarters(campaign)) return 'Not now';
    if (!offers(campaign).includes(kind)) return 'Not on offer';
    if (campaign.army.length >= ARMY_LIMIT) return `${ARMY_LIMIT} units is the limit`;
    return campaign.points < PRICE[kind] ? 'Not enough points' : '';
}

function recruit(campaign, kind) {
    if (whyNoRecruit(campaign, kind)) return false;
    campaign.points -= PRICE[kind];
    enlist(campaign, kind);
    return true;
}

/** Share of its full strength that a unit of the army has, 0 to 1. */
const strengthOf = ({ k, hp, crew }) => KINDS[k].men ? crew.length / KINDS[k].men : hp / KINDS[k].hp;

const dronesMissing = ({ k, drones }) => KINDS[k].drones ? KINDS[k].drones.n - drones : 0;

/** Points to make up for all damage, losses and used drones. */
function repairCost(unit) {
    const damage = 1 - strengthOf(unit), missing = dronesMissing(unit);
    return (damage > 0 ? Math.max(1, Math.round(PRICE[unit.k] * REPAIR_SHARE * damage)) : 0) + (missing ? Math.ceil(missing * DRONE_PRICE[KINDS[unit.k].drones.k]) : 0);
}

/** Repair a vehicle, bring a squad back to full numbers, or give a drone team new drones. */
function repair(campaign, id) {
    const unit = campaign.army.find(other => other.id === id);
    if (!unit || !atHeadquarters(campaign)) return false;
    const cost = repairCost(unit);
    if (!cost || cost > campaign.points) return false;
    campaign.points -= cost;
    const { hp, drones } = KINDS[unit.k];
    unit.hp = hp;
    if (drones) unit.drones = drones.n;
    if (strengthOf(unit) < 1) Object.assign(unit, muster(campaign, unit.k, unit.crew, unit.trait));
    return true;
}

/** Send a unit away to make room. Nothing is paid back, and a vehicle does not return. */
function dismiss(campaign, id) {
    const index = campaign.army.findIndex(unit => unit.id === id);
    if (index < 0 || !atHeadquarters(campaign)) return false;
    campaign.army.splice(index, 1);
    return true;
}

// ── Into battle ──

/** Everything that newBattle needs to set up the next battle, as plain data. */
function planBattle(campaign) {
    const { map, goal, limit, holder, skill, enemy } = missionOf(campaign);
    useMap(map); // the starting places depend on it
    const own = lineUp(campaign.army.map(unit => unit.k)).map(([k, x, z], i) => {
        const { id, hp, crew, trait, drones, xp } = campaign.army[i];
        return { k, x, z, id, hp, crew, trait, drones, skill: rankOf(xp) };
    });
    const foes = lineUp(enemy).map(([k, x, z]) => ({ k, x, z, skill }));
    return { map, stage: campaign.stage, absent: campaign.hunter ? [] : [HUNTER.n], goal: { ...goal, limit, ...(holder === undefined ? {} : { holder }) }, forces: [own, foes] };
}

const canMarch = campaign => atHeadquarters(campaign) && campaign.army.some(unit => !KINDS[unit.k].air);

/** Start the next battle, or null if there is nobody to send on the ground. */
function march(campaign) {
    if (!canMarch(campaign)) return null;
    campaign.fights++;
    const seed = (campaign.seed + campaign.fights * 7919) >>> 0 || 1;
    campaign.fighting = seed;
    campaign.report = null;
    return newBattle('UA', seed, 'full', planBattle(campaign));
}

/** Leave a battle that cannot be won. The units that are left come home, but it counts as lost. */
function doRetreat(state) {
    if (state.over || !state.plan) return null;
    state.orders.push({ do: 'retreat' });
    state.over = { winner: 1, why: 'retreat' };
    return [];
}

// ── Afterwards ──

/** Everyone of a side who is left, including squads inside vehicles. */
const survivorsOf = (state, side) => state.units.filter(unit => unit.side === side).flatMap(unit => [unit, ...(unit.riders || [])]);

/** Take what is left of the army out of a finished battle. Does nothing if that battle was settled before. */
function settle(campaign, state) {
    if (!state?.over || !state.plan || campaign.fighting !== state.seed) return false;
    const won = state.over.winner === 0, mission = missionOf(campaign), report = { stage: campaign.stage, won, why: state.over.why, lost: [], fallen: [], escaped: [], promoted: [], destroyed: [], hunter: null, points: 0 };
    const home = new Map(survivorsOf(state, 0).map(unit => [unit.uid, unit]));

    campaign.army = campaign.army.filter(member => {
        const unit = home.get(member.id);
        if (!unit) {
            const saved = state.escaped.find(({ side, uid }) => side === 0 && uid === member.id);
            if (saved) {
                campaign.crews.push({ crew: saved.crew, trait: saved.trait, xp: member.xp });
                report.escaped.push(...saved.crew);
            }
            report.lost.push(member.k);
            return false;
        }
        const before = rankOf(member.xp);
        if (unit.men) { member.crew = unit.crew.filter((_, i) => unit.men[i].hp > 0); member.trait = unit.trait; }
        else member.hp = Math.max(1, Math.round(unit.hp));
        if (unit.drones !== undefined) member.drones = unit.drones + isFlying(state, unit); // the one in the air comes home too
        member.xp += XP.survived + (won ? XP.won : 0) + (unit.kills || 0) * XP.kill;
        if (rankOf(member.xp) > before) report.promoted.push({ n: member.crew[0], k: member.k, rank: rankOf(member.xp) });
        return true;
    });

    for (const { side, k, n, job } of state.fallen) if (side === 0) { campaign.wall.push({ n, job, k, stage: campaign.stage }); report.fallen.push(n); }
    if (state.fallen.some(({ n }) => n === HUNTER.n)) { campaign.hunter = false; report.hunter = 'dead'; }
    else if (state.escaped.some(({ crew }) => crew.includes(HUNTER.n))) report.hunter = 'escaped';

    const left = survivorsOf(state, 1).map(unit => unit.k);
    for (const kind of mission.enemy) {
        const at = left.indexOf(kind);
        if (at < 0) report.destroyed.push(kind);
        else left.splice(at, 1);
    }
    const bounty = report.destroyed.reduce((sum, kind) => sum + PRICE[kind] * REWARD.bounty, 0);
    report.points = Math.round(bounty + (won ? REWARD.base + campaign.stage * REWARD.perStage : REWARD.beaten));
    campaign.points += report.points;
    campaign.fighting = null;
    campaign.report = report;

    if (won) { campaign.stage++; campaign.losses = 0; } else campaign.losses++;
    if (campaign.stage >= MISSIONS.length) campaign.over = 'won';
    else if (campaign.losses >= LOSSES_ALLOWED) campaign.over = 'lost';
    else if (!campaign.army.some(unit => !KINDS[unit.k].air)) campaign.points = Math.max(campaign.points, LAST_RESERVE);
    return true;
}

/** A campaign from before there were crews and drone pilots: everybody gets a name, and each drone a team to fly it. */
function nameArmy(campaign) {
    const teams = { fpv: 'fpvTeam', leleka: 'lelekaTeam' };
    Object.assign(campaign, { v: CAMPAIGN_VERSION, crews: [], wall: [], named: 0, hunter: true, report: null });
    for (const member of campaign.army) {
        const count = member.men, k = teams[member.k] || member.k, { hp, men, drones } = KINDS[k];
        delete member.men;
        Object.assign(member, { k, hp: men ? hp : member.hp, crew: [] }, muster(campaign, k), drones ? { drones: drones.n } : {});
        if (men && count) member.crew.length = Math.min(men, count);
    }
    return campaign;
}
