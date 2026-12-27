// Everything that is text: the six people, the dock with their orders, the cards, the briefing and the end.
/* global Client */
Client.createScreen = ({ book, onSelect, onAction, onCall, onEnd, onStart }) => {
    const { byId, element } = Client;
    const POSTURE_NAMES = { stand: 'Standing', crouch: 'Crouching', prone: 'Lying down' };
    const ALERT_WORDS = {
        ready: 'Gun loaded: can fire a snap shot on the other side’s turn',
        covering: 'Covers a sector: fires on the first who moves into it',
        reloading: 'Reloading: cannot react now, a good moment to cross',
        holding: 'Holds fire',
        spent: 'Has already fired: cannot react until the next turn',
    };
    const FATES = {
        unhurt: 'came through unhurt',
        light: 'lightly wounded, stays with the group',
        serious: 'seriously wounded, gone for some time',
        crippled: 'crippled, goes home for good',
        dead: 'killed',
        missing: 'left behind on the field',
    };
    const firstName = name => name.split(' ')[0];
    const jobOf = kind => book.kinds[kind].name;

    // ── Top ──

    function showRound(state) {
        const { goal } = book;
        byId('round').textContent = `Round ${Math.min(state.turn, goal.limit)} of ${goal.limit}`;
        const square = byId('square');
        square.classList.toggle('bad', state.held > 0);
        square.textContent = state.held > 0 ? `Enemy on the square, ${state.held} of ${goal.hold} rounds` : 'The square is clear of the enemy';
    }

    function banner(text, isEnemy = false) {
        const node = byId('banner');
        node.hidden = !text;
        node.textContent = text || '';
        node.classList.toggle('enemy', isEnemy);
    }

    // ── The six ──

    function lineFor(unit, casualty) {
        if (casualty) return casualty.dead ? 'Dead' : casualty.safe ? 'Off the field' : casualty.carrier ? 'Being carried' : casualty.stable ? 'Down, bleeding stopped' : 'Down, bleeding';
        if (!unit) return 'Dead';
        if (unit.flying) return 'Flying';
        if (unit.pinned) return 'Pinned down';
        if (unit.sector) return unit.sector.final ? 'Final line' : 'Covers a sector';
        return `${unit.main ? 'Can act' : 'Has acted'} · ${Math.floor(unit.left)} m`;
    }

    function showGroup(state, selectedId) {
        const buttons = book.people.map((person, i) => {
            const unit = state.units.find(({ uid }) => uid === i + 1);
            const casualty = state.casualties.find(({ uid }) => uid === i + 1);
            const isDone = unit && !unit.main && unit.left < 2;
            const look = casualty && !casualty.safe ? 'down' : !unit ? 'gone' : isDone ? 'done' : '';
            const button = element(
                'button',
                { type: 'button', class: `${look} ${unit && unit.id === selectedId ? 'on' : ''}`, onclick: () => onSelect(unit || casualty) },
                element('b', {}, firstName(person.name)),
                element('small', {}, jobOf(person.kind)),
                element('small', {}, lineFor(unit, casualty))
            );
            if (unit) {
                const bar = element('span', { class: 'press', title: 'Pressure: fire that passes close' }, element('i'));
                bar.firstChild.style.width = `${Math.round(unit.pressure)}%`;
                button.append(bar);
            }
            return button;
        });
        const drones = state.units.filter(unit => unit.side === 0 && unit.pilot);
        for (const drone of drones)
            buttons.push(element('button', { type: 'button', class: drone.id === selectedId ? 'on' : '', onclick: () => onSelect(drone) }, element('b', {}, 'FPV drone'), element('small', {}, `In the air · ${Math.floor(drone.left)} m`)));
        const group = byId('group');
        const { scrollLeft } = group;
        group.replaceChildren(...buttons);
        group.scrollLeft = scrollLeft;
    }

    // ── The dock ──

    function pressureWord({ pressure, pinned }) {
        if (pinned) return 'pinned down';
        return pressure >= 35 ? 'under pressure' : pressure >= 10 ? 'uneasy' : 'steady';
    }

    function showWho(unit) {
        const who = byId('who');
        if (!unit) return who.replaceChildren(element('b', {}, 'Nobody chosen'), element('span', {}, 'Choose somebody'));
        const isPerson = Boolean(unit.uid);
        const trouble = [unit.hurt && 'wounded', unit.pinned && 'pinned down', unit.carrying && 'carrying somebody'].filter(Boolean);
        const lines = [
            element('b', {}, isPerson ? unit.name : jobOf(unit.kind)),
            element('span', {}, isPerson ? `${jobOf(unit.kind)}, ${unit.rank.toLowerCase()}` : 'One way: gone when it hits'),
            element('span', {}, `${Math.floor(unit.left)} m left${isPerson ? `, ${pressureWord(unit)}` : ''}`),
        ];
        if (trouble.length) lines.push(element('span', { class: 'warn' }, trouble.join(', ')));
        return who.replaceChildren(...lines);
    }

    function actionButton({ text, note, why, isOn, action }) {
        return element(
            'button',
            { type: 'button', class: isOn ? 'on' : '', 'aria-disabled': why ? 'true' : null, title: why || null, onclick: () => (why ? hint(why, true) : onAction(action)) },
            text,
            note ? element('small', {}, note) : null
        );
    }

    /** Buttons for everything that the selected unit can do. `mode` is what the next tap on the field will mean. */
    function showActions(unit, options, mode) {
        const nodes = [];
        const add = button => nodes.push(actionButton(button));
        const gap = () => nodes.push(element('span', { class: 'gap' }));
        if (unit) {
            const { weapons } = book.kinds[unit.kind];
            weapons.forEach((weapon, i) => {
                const { ammo, why } = options.weapons[i];
                const isOn = mode.kind === 'fire' && mode.weapon === weapon.id;
                const note = weapon.suicide ? 'dives into it' : ammo < 0 ? `${weapon.range} m` : `${ammo} left, ${weapon.range} m`;
                add({ text: weapon.short, note, why, isOn, action: { kind: 'fire', weapon: weapon.id } });
            });
            const [main] = weapons;
            const [first] = options.weapons;
            if (book.kinds[unit.kind].soldier) {
                gap();
                add({ text: 'Sector of fire', note: 'covers an arc', why: first.sector, isOn: mode.kind === 'sector', action: { kind: 'sector', weapon: main.id } });
                if (main.id === 'pk') add({ text: 'Final line', note: 'stops all who cross', why: first.final, isOn: mode.kind === 'final', action: { kind: 'final', weapon: main.id } });
                if (first.suppresses) add({ text: 'Suppress', note: 'keeps heads down', why: first.why, isOn: mode.kind === 'suppress', action: { kind: 'suppress', weapon: main.id } });
                gap();
                for (const casualty of options.aid) {
                    const name = firstName(casualty.name);
                    if (casualty.id !== unit.carrying) {
                        add({ text: `Treat ${name}`, note: 'stop the bleeding', why: casualty.treat, action: { order: `treat ${unit.id} ${casualty.id}` } });
                        add({ text: `Carry ${name}`, note: 'needs both hands', why: casualty.lift, action: { order: `lift ${unit.id} ${casualty.id}` } });
                    }
                }
                if (unit.carrying) add({ text: 'Put down', action: { order: `setdown ${unit.id}` } });
                if (unit.drones > 0) add({ text: 'Launch FPV', note: `${unit.drones} left`, why: options.launch, action: { order: `launch ${unit.id}` } });
                book.postures.forEach(({ id, name, tip }, i) => {
                    const isNow = unit.posture === id;
                    add({ text: name, note: isNow ? 'now' : null, why: isNow ? tip : options.postures[i], isOn: isNow, action: { order: `pose ${unit.id} ${id}` } });
                });
                add({ text: unit.holdsFire ? 'Fire at will' : 'Hold fire', why: '', action: { order: `hold ${unit.id} ${unit.holdsFire ? 0 : 1}` } });
            } else if (options.recall !== undefined) {
                add({ text: 'Bring it back', why: options.recall, action: { order: `recall ${unit.id}` } });
            }
        }
        const actions = byId('actions');
        const { scrollLeft } = actions;
        actions.replaceChildren(...nodes);
        actions.scrollLeft = scrollLeft;
    }

    function hint(text, isBad = false) {
        const node = byId('hint');
        node.textContent = text || '';
        node.classList.toggle('bad', isBad);
    }

    function showCalls(mode, current) {
        const CALLS = ['Allies: hold here', 'Allies: push here'];
        byId('calls').replaceChildren(
            ...CALLS.map((text, kind) => {
                const isOn = mode.kind === 'call' && mode.call === kind;
                const isStanding = current?.kind === kind;
                return element('button', { type: 'button', class: isOn ? 'on' : '', onclick: () => onCall(kind) }, isStanding ? `${text} ✓` : text);
            })
        );
    }

    // ── Cards ──

    function showCard(unit) {
        const card = byId('card');
        card.hidden = !unit;
        if (!unit) return;
        card.classList.toggle('enemy', unit.side === 1);
        const kind = book.kinds[unit.kind];
        const person = book.people[unit.uid - 1];
        const state = [];
        if (kind.soldier) state.push(POSTURE_NAMES[unit.posture], pressureWord(unit));
        else if (unit.hp !== undefined) state.push(`Hull ${Math.round(unit.hp * 100)}%`, ...unit.faults);
        if (unit.hurt) state.push('wounded');
        card.replaceChildren(
            element('h2', {}, unit.uid ? unit.name : kind.name),
            element('p', { class: 'state' }, [unit.uid ? kind.name : kind.type, ...[unit.rank, ...state].map(word => (word || '').toLowerCase())].filter(Boolean).join(', ')),
            element('p', {}, ALERT_WORDS[unit.alert]),
            ...(person ? [element('p', {}, person.story)] : []),
            element('p', {}, kind.text),
            element('ul', {}, kind.weapons.map(weapon => element('li', {}, `${weapon.name}, ${weapon.range} m`, element('span', {}, weapon.tip))))
        );
    }

    // ── Sheets ──

    function sheet(...children) {
        byId('paper').replaceChildren(...children);
        byId('sheet').hidden = false;
        byId('sheet').scrollTop = 0;
    }
    const closeSheet = () => (byId('sheet').hidden = true);

    const goButton = (text, onclick) => element('button', { type: 'button', onclick }, text);

    const howTo = () => [
        element('h2', {}, 'How to play'),
        element(
            'ul',
            {},
            element('li', {}, 'Choose somebody, then choose a spot: the line shows the way, the metres and who could fire at you on it. On a phone, tap the same spot again to go.'),
            element('li', {}, 'Everybody has metres to walk and one main action. Shooting, covering a sector, suppressing and treating are main actions. Grenades and smoke are extra.'),
            element('li', {}, 'A loaded gun fires at whoever moves in front of it, on both sides. Tags say who is reloading or has fired: that is the moment to cross.'),
            element('li', {}, 'Fire that passes close puts pressure on people. Under pressure they aim and move worse, and in the end they are pinned.'),
            element('li', {}, 'Somebody who is down bleeds. Get the medic to him, or carry him off at the bottom edge of the map.'),
            element('li', {}, 'The tank and the squad next to you think for themselves. You can only call to them.')
        ),
        element('p', {}, 'Mouse: left button to choose and act, drag to move the map, wheel to zoom, right button to turn. Keys: W A S D, Q and E to turn, Tab for the next person, Enter to end the turn, Esc to cancel. Phone: drag, pinch, twist; hold a finger on somebody to read about him.'),
    ];

    function showBriefing(isRunning = false) {
        sheet(
            element('h1', {}, 'Hold the village'),
            element('p', {}, `Your six hold the square until the end of round ${book.goal.limit}. A T-64 and a squad on your left are led by the computer. The enemy takes the village if he stands on the square alone for ${book.goal.hold} rounds.`),
            element('p', {}, 'Expect untrained men first, sent over the open ground to find out where you are. The ones who follow know what they are doing.'),
            element('div', { class: 'go' }, goButton(isRunning ? 'Back to the battle' : 'Begin', isRunning ? closeSheet : onStart)),
            element('h2', {}, 'Your people'),
            element('dl', {}, book.people.map(person => element('div', {}, element('dt', {}, person.name, element('span', {}, ` ${jobOf(person.kind)}, ${person.rank.toLowerCase()}`)), element('dd', {}, person.story)))),
            ...howTo()
        );
    }

    function showEnd(state) {
        const { won, why, fates } = state.over;
        const reasons = {
            time: 'The square is still yours, and he has nobody left to send tonight.',
            wiped: won ? 'Nobody is left to attack the village.' : 'None of your six is left standing.',
            goal: 'He stands on the square, and you are gone from it.',
        };
        const kills = state.units.concat().filter(({ uid }) => uid);
        const report = [
            `Test battle: ${won ? 'held' : 'lost'} in round ${state.turn}`,
            ...book.people.map((person, i) => `${person.name}: ${FATES[fates[i]]}`),
        ].join('\n');
        const copy = goButton('Copy the result', async () => {
            try {
                await navigator.clipboard.writeText(report);
                copy.textContent = 'Copied';
            } catch {
                copy.textContent = 'Could not copy';
            }
        });
        sheet(
            element('h1', {}, won ? 'The village held' : 'The village is lost'),
            element('p', {}, reasons[why]),
            element(
                'dl',
                {},
                book.people.map((person, i) => {
                    const count = kills.find(({ uid }) => uid === i + 1)?.kills || 0;
                    return element('div', { class: ['unhurt', 'light'].includes(fates[i]) ? '' : 'lost' }, element('dt', {}, person.name), element('dd', {}, `${FATES[fates[i]]}${count ? `, ${count} put out of action` : ''}`));
                })
            ),
            element('h2', {}, 'What I would like to know'),
            element('ul', {}, element('li', {}, 'Did you care who got hit?'), element('li', {}, 'Was there a moment when you had to think about what to do next?'), element('li', {}, 'What felt slow, unfair or confusing?')),
            element('div', { class: 'go' }, goButton('Play again', onStart), copy, goButton('Look at the field', closeSheet))
        );
    }

    byId('end').addEventListener('click', onEnd);
    byId('help').addEventListener('click', () => showBriefing(true));

    return { showRound, banner, showGroup, showWho, showActions, showCalls, hint, showCard, showBriefing, showEnd, closeSheet, sheet };
};
