// Kombat-War core — the people: who mans each unit, what its leader is good at, and who gets out alive.
//
// unit.crew    names, leader first, in the order of JOBS. In a squad, name number i belongs to unit.men[i].
//              A squad that starts a battle short of men has fewer names. Drones have none, they have a pilot (see pilots.js)
// unit.trait   what the leader is good at, a key of TRAITS. It is lost with him
// unit.relief  true once the first man of a weapon or drone team has fallen and somebody else does his job
// state.fallen    everyone killed so far: { side, k, n: name, job }
// state.escaped   crews that got out of a destroyed vehicle: { side, uid, crew, trait }
//
// All names are invented. They have dice of their own, so that a name never changes the course of a battle.

const TRAITS = {
    eyes: { n: 'Sharp eyes', tip: 'Acts sooner: +2 initiative.' },
    aim: { n: 'Steady hands', tip: '10% more likely to hit.' },
    legs: { n: 'Fast mover', tip: 'Gets 15% further each turn.' },
    calm: { n: 'Cool head', tip: 'Is never surprised.' },
    out: { n: 'Quick way out', tip: 'The whole crew gets out if the vehicle is destroyed.' },
};
const EYES_BONUS = 2, AIM_BONUS = .1, LEGS_BONUS = .15;
const RELIEF_AIM = .2;      // how much worse the man shoots or flies who takes over
const CREW_ESCAPE = .6;     // chance for each of the crew to get out of a destroyed vehicle

const TANK_CREW = ['Commander', 'Gunner', 'Driver'], SQUAD = tube => ['Squad leader', tube, 'Machine gunner', 'Medic', 'Soldier', 'Soldier'];
const PILOTS = ['Drone pilot', 'Assistant pilot'], MISSILE_CREW = ['Missile gunner', 'Loader', 'Lookout'];
const JOBS = {
    t64: TANK_CREW, t90: TANK_CREW, bradley: TANK_CREW, bmd4: TANK_CREW, btr: TANK_CREW, gepard: TANK_CREW, mtlb: ['Driver', 'Gunner'],
    bohdana: ['Gun chief', 'Gunner', 'Loader', 'Driver'], msta: ['Gun chief', 'Gunner', 'Loader', 'Loader', 'Driver'],
    uaSquad: SQUAD('NLAW gunner'), ruSquad: SQUAD('RPG gunner'), stugna: MISSILE_CREW, kornet: MISSILE_CREW, verba: ['Missile gunner', 'Loader'],
    fpvTeam: PILOTS, ghoulTeam: PILOTS, lancetTeam: PILOTS, lelekaTeam: PILOTS, zalaTeam: PILOTS,
};

/** The first leader of each kind of unit has a story. */
const HEROES = {
    UA: {
        t64: { n: 'Marko Hrytsenko', trait: 'eyes', bio: 'Drove a tram in Kharkiv. Talks to the tank and swears that it listens.' },
        mtlb: { n: 'Petro Lysenko', trait: 'legs', bio: 'Mended tractors for thirty years. There is nothing on tracks that he cannot start.' },
        bradley: { n: 'Iryna Koval', trait: 'calm', bio: 'Taught maths. Counts everyone in and counts everyone out.' },
        bohdana: { n: 'Danylo Shevchuk', trait: 'aim', bio: 'Surveyed roads before the war. Still measures every distance twice.' },
        gepard: { n: 'Oksana Bondar', trait: 'eyes', bio: 'Guided airliners in to land. Hears a drone before the radar does.' },
        stugna: { n: 'Taras Melnyk', trait: 'aim', bio: 'Photographed weddings. Knows how to wait for the right moment.' },
        uaSquad: { n: 'Olena Savchuk', trait: 'calm', bio: 'Ran the village shop. The squad does what she says, and so did the customers.' },
        fpvTeam: { n: 'Nadia Kravets', trait: 'aim', bio: 'An electrician. Flies through windows that others would miss.' },
        lelekaTeam: { n: 'Yurii Tkachenko', trait: 'legs', bio: 'Used to watch birds. Now he flies one.' },
    },
    RU: {
        t90: { n: 'Viktor Sorokin', trait: 'eyes', bio: 'Their best tank commander. When a fight turns against him he leaves, and he comes back for the next one.' },
    },
};
const HUNTER = HEROES.RU.t90;
const heroOf = name => Object.values(HEROES).flatMap(side => Object.values(side)).find(hero => hero.n === name);

const NAMES = {
    UA: {
        first: ['Andrii', 'Bohdan', 'Vasyl', 'Denys', 'Yevhen', 'Ivan', 'Kyrylo', 'Mykola', 'Maksym', 'Nazar', 'Oleh', 'Pavlo', 'Roman', 'Serhii', 'Stepan', 'Tymofii', 'Artem', 'Hryhorii', 'Halyna', 'Kateryna', 'Larysa', 'Mariia', 'Sofiia', 'Yuliia'],
        last: ['Boiko', 'Vasylenko', 'Havryliuk', 'Didenko', 'Yurchenko', 'Zinchenko', 'Karpenko', 'Klymenko', 'Kovalchuk', 'Marchenko', 'Moroz', 'Oliinyk', 'Panchenko', 'Polishchuk', 'Romaniuk', 'Rudenko', 'Sydorenko', 'Shapoval', 'Lytvyn', 'Kushnir', 'Hnatiuk', 'Pavlenko', 'Stetsenko', 'Yarema'],
    },
    RU: {
        first: ['Aleksei', 'Anton', 'Boris', 'Vadim', 'Gleb', 'Dmitri', 'Yegor', 'Igor', 'Kirill', 'Leonid', 'Maksim', 'Nikita', 'Oleg', 'Pavel', 'Ruslan', 'Semyon', 'Timur', 'Fyodor', 'Yakov', 'Artyom'],
        last: ['Abramov', 'Belov', 'Vlasov', 'Gusev', 'Yermakov', 'Zhukov', 'Zaitsev', 'Kiselyov', 'Krylov', 'Lapin', 'Medvedkin', 'Nosov', 'Orlov', 'Panin', 'Rybakov', 'Sobolev', 'Titov', 'Filatov', 'Shubin', 'Yashin'],
    },
};

// ── Putting a crew together ──

const crewSize = kind => JOBS[kind]?.length || 0;
const pickFrom = (dice, list) => list[random(dice) * list.length | 0];

/** A name that is not in the Set `taken` yet, and is from now on. `dice` is any object with a number `rng`. */
function newName(dice, faction, taken) {
    const { first, last } = NAMES[faction];
    let name;
    do name = `${pickFrom(dice, first)} ${pickFrom(dice, last)}`; while (taken.has(name));
    taken.add(name);
    return name;
}

/** Traits that are of any use to a kind of unit. */
function traitsFor(kind) {
    const { inf, drones } = KINDS[kind], isArmed = KINDS[drones ? drones.k : kind].weapons.length > 0;
    return ['eyes', 'legs', 'calm', isArmed && 'aim', !inf && 'out'].filter(Boolean);
}

/**
 * Fills the empty places of a crew with new people: { crew, trait }. Whoever comes first in `crew` leads, and keeps
 * `trait` if there is one. A crew made from nothing is led by the kind's hero if he is still free.
 */
function fillCrew(dice, faction, kind, taken, crew = [], trait) {
    const hero = HEROES[faction][kind], full = crew.slice(0, crewSize(kind));
    if (!full.length && hero && !taken.has(hero.n)) { full.push(hero.n); taken.add(hero.n); trait = hero.trait; }
    while (full.length < crewSize(kind)) full.push(newName(dice, faction, taken));
    return { crew: full, trait: trait || pickFrom(dice, traitsFor(kind)) };
}

/** Gives a crew to every unit of a battle that has none. A campaign's plan lists the names that must not turn up: `absent`. */
function nameCrews(state) {
    const dice = { rng: state.seed ^ 0x5EED }, everyone = state.units.flatMap(unit => [unit, ...(unit.riders || [])]);
    const taken = new Set([...everyone.flatMap(unit => unit.crew), ...(state.plan?.absent || [])]);
    for (const unit of everyone) if (!unit.crew.length && crewSize(unit.k)) Object.assign(unit, fillCrew(dice, state.sides[unit.side], unit.k, taken));
}

// ── What they are good for ──

/** Metres a unit can move in a turn. */
const moveOf = unit => Math.round(KINDS[unit.k].move * (unit.trait === 'legs' ? 1 + LEGS_BONUS : 1));

/** Factor on the chance to hit from whoever pulls the trigger. */
const handsOf = unit => 1 + SKILL_AIM * (unit.skill || 0) + (unit.trait === 'aim' ? AIM_BONUS : 0) - (unit.relief ? RELIEF_AIM : 0);

// ── Losing them ──

function remember(state, unit, man) {
    if (unit.crew[man]) state.fallen.push({ side: unit.side, k: unit.k, n: unit.crew[man], job: JOBS[unit.k][man] });
}

/** Soldier number `man` of a squad is dead. With the leader goes what he was good at; in a small team somebody has to take his place. */
function fall(state, unit, man) {
    unit.men[man].hp = 0;
    remember(state, unit, man);
    if (man) return;
    for (const loser of [unit, droneOf(state, unit)]) if (loser) {
        delete loser.trait;
        if (KINDS[unit.k].team) loser.relief = true;
    }
}

/** The crew of a vehicle that has just been destroyed tries to get out. */
function abandon(state, unit, events) {
    if (!unit.crew.length) return;
    const isOut = unit.crew.map(() => unit.trait === 'out' || random(state) < CREW_ESCAPE), crew = unit.crew.filter((_, i) => isOut[i]);
    unit.crew.forEach((_, i) => { if (!isOut[i]) remember(state, unit, i); });
    if (crew.length) state.escaped.push({ side: unit.side, uid: unit.uid, crew, trait: isOut[0] ? unit.trait : undefined });
    events.push({ t: 'crew', x: unit.x, z: unit.z, side: unit.side, out: crew, lost: unit.crew.filter((_, i) => !isOut[i]) });
}
