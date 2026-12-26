// The full card of a unit: as a sheet (press and hold, or the button) and as a panel under the mouse on a PC.
/* global Client, KINDS, GROUND_NAME, JOBS, TRAITS, alive, coverOf, droneOf, heroOf, kindAt, moveOf */
Client.createCards = ({ thumbnail }) => {
    const { element, byId } = Client;
    const NARROWEST_HOVER = 700; // pixels; below this the hover card would cover the whole field
    const WHOLE_MAP = 1500; // metres
    const STAT_NAMES = { fp: 'Firepower', def: 'Defense', spd: 'Speed', rng: 'Range', tec: 'Tech level' };

    const sheet = byId('sheet');
    const sheetBody = byId('sheet-body');
    const hover = byId('hover');
    let hoverId = null;

    // ── The parts of a card ──

    const photoName = name =>
        name
            .toLowerCase()
            .replace(/[^a-z0-9]+/g, '-')
            .replace(/^-|-$/g, '');

    /** A photo of the vehicle. Squads have none, and when a photo cannot load the drawn model takes its place. */
    function picture(kind) {
        const drawn = () => element('img', { class: 'draw', src: thumbnail(kind), alt: '' });
        if (KINDS[kind].inf) return drawn();
        const photo = element('img', { src: `photos/${photoName(KINDS[kind].info.name)}.jpg`, alt: '' });
        photo.addEventListener('error', () => photo.replaceWith(drawn()), { once: true });
        return photo;
    }

    function title({ name, type, nato, country }) {
        const hasNatoName = nato && nato !== 'N/A';
        return element(
            'div',
            {},
            element('h2', {}, name),
            element('p', { class: 'sub' }, type + (hasNatoName ? ` · NATO: ${nato}` : '')),
            element('p', { class: country }, Client.FACTIONS[country]?.flagged)
        );
    }

    function condition(kind, battle, unit) {
        const { inf, air, hp } = KINDS[kind];
        const cover = coverOf(battle, unit);
        const place = air ? 'Flying' : `On ${GROUND_NAME[kindAt(unit.x, unit.z)]}`;
        const strength = inf
            ? `${alive(unit)} of ${unit.men.length} soldiers standing`
            : `Strength ${Math.ceil(unit.hp)} of ${hp}`;
        const shelter = cover ? `, ${Math.round(cover * 100)}% harder to hit` : '';
        const [riders] = (unit.side === Client.PLAYER && unit.riders) || []; // nobody can see into an enemy's vehicle
        const load = riders ? `. Carries ${alive(riders)} soldiers` : '';
        return element('p', {}, element('b', {}, strength), element('br'), place + shelter + load);
    }

    function weaponLine(weapon, unit) {
        const facts = [];
        if (weapon.suicide) facts.push(`Strikes up to ${weapon.range} m away`);
        else facts.push(`Up to ${weapon.range >= WHOLE_MAP ? 'the whole map' : `${weapon.range} m`}`);
        if (weapon.antiAir) facts.push('covers 280 m around it against diving drones');
        if (weapon.blast) facts.push(`blast ${weapon.blast.join(' / ')} m`);
        if (weapon.ammo) {
            const isOwn = unit?.side === Client.PLAYER; // what an enemy has left is not for the player to know
            facts.push(isOwn ? `${unit.ammo[weapon.id] ?? 0} left` : `${weapon.ammo} carried`);
        }
        return element(
            'li',
            {},
            element('b', {}, weapon.n),
            facts.join(' · '),
            element('br'),
            element('span', { class: 'sub' }, weapon.tip)
        );
    }

    /**
     * Who they are, one line each. `members` is a unit in battle or at headquarters. Of the enemy's people the player
     * knows only the famous one.
     */
    function crewSection(kind, members) {
        const { crew = [], trait, men, side } = members || {};
        const isOwn = side !== Client.ENEMY;
        const lines = crew.map((name, i) => {
            const hero = heroOf(name);
            if (!isOwn && !hero) return null;
            const isDown = men && men[i].hp <= 0;
            return element(
                'li',
                { class: isDown ? 'fallen' : null },
                element('b', {}, name),
                ` · ${JOBS[kind][i]}${isDown ? ', killed' : ''}`,
                hero && element('span', { class: 'sub' }, element('br'), hero.bio)
            );
        });
        if (!lines.some(Boolean)) return null;
        const talent = isOwn && trait && element('p', {}, element('b', {}, `${TRAITS[trait].n}.`), ` ${TRAITS[trait].tip}`);
        return section(crew.length > 1 && isOwn ? 'Crew' : 'Commander', talent, element('ul', { class: 'crew' }, lines.filter(Boolean)));
    }

    const section = (heading, ...content) => element('div', {}, element('h3', {}, heading), content);

    function statBar(name, value) {
        const fill = element('u');
        fill.style.width = `${value}%`;
        return element(
            'div',
            {},
            element('span', {}, STAT_NAMES[name] || name),
            element('i', {}, fill),
            element('b', {}, value)
        );
    }

    /** `unit` may be missing, for a card about the kind in general. `members` are its people, as for crewSection(). */
    function build(kind, battle, unit, members = unit) {
        const { weapons, drones, sight, swims, seats, radar, high, sense, senseNote, info } = KINDS[kind];
        const { stats, specs, description, citation } = info;
        const facts = Object.entries(specs || {});
        const guns = weapons.map(weapon => weaponLine(weapon, unit));
        return element(
            'article',
            { class: 'card' },
            picture(kind),
            title(info),
            unit && condition(kind, battle, unit),
            crewSection(kind, members),
            section('Weapons', element('ul', { class: 'guns' }, guns)),
            element('p', {}, `Moves ${members ? moveOf(members) : KINDS[kind].move} m a turn · sees ${sight} m${swims ? ' · can swim' : ''}${seats ? ` · seats ${seats} soldiers` : ''}${radar ? ` · finds drones at ${radar} m` : ''}`),
            drones && element('p', {}, `Flies ${KINDS[drones.k].info.name}, one at a time. ${unit && unit.side === Client.PLAYER ? `${unit.drones} of ${drones.n} left` : `Brings ${drones.n}`}${unit && droneOf(battle, unit) ? ', one in the air' : ''}.`),
            senseNote && element('p', {}, element('b', {}, `Sensors +${sense}.`), ` ${senseNote}`),
            high && element('p', {}, 'Unarmed. Artillery lands closer to whatever it watches. Flies too high for anything but anti-air weapons.'),
            stats &&
                element(
                    'div',
                    { class: 'bars' },
                    Object.entries(stats).map(([name, value]) => statBar(name, value))
                ),
            facts.length > 0 &&
                section(
                    'Specifications',
                    element(
                        'dl',
                        {},
                        facts.flatMap(([name, value]) => [element('dt', {}, name), element('dd', {}, value)])
                    )
                ),
            section('About this unit', element('p', {}, description)),
            citation && element('p', { class: 'cite' }, `Source: ${citation}`)
        );
    }

    // ── Showing it ──

    /** `isOverPage` opens the card on top of another dialog, where it was asked for by a button. */
    function open(kind, battle, unit, { isOverPage = false, members } = {}) {
        hideHover();
        if (!isOverPage && document.querySelector('dialog[open]')) return;
        sheetBody.replaceChildren(build(kind, battle, unit, members));
        sheet.showModal();
        sheet.scrollTop = 0;
    }

    function showHover(kind, battle, unit) {
        if (hoverId === unit.id) return;
        hoverId = unit.id;
        hover.hidden = window.innerWidth < NARROWEST_HOVER;
        if (!hover.hidden) hover.replaceChildren(build(kind, battle, unit));
    }

    function hideHover() {
        hoverId = null;
        hover.hidden = true;
    }

    Client.closeOnBackdrop(sheet);
    byId('b-close').addEventListener('click', () => sheet.close());

    return { open, showHover, hideHover };
};
