// Everything that is text: the six people, the dock with their orders, the cards, the briefing and the end.
/* global Client */
Client.createScreen = ({ book, ask, onSelect, onEnd, onStart, operation = null, onBreakOff, onLeave }) => {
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
    const NO_LIMIT = 1000; // rounds, as in Kombat/TestBattle.h
    const { firstName } = book;

    // ── The missions ──

    const squareNews = state => (state.held > 0 ? `Enemy on the square, ${state.held} of ${book.goal.hold} rounds` : 'The square is clear of the enemy');
    /** `gear` is what helps to choose the loadout, `news` is the line at the top. The headings and `reasons` are for the end. */
    const MISSIONS = [
        {
            id: 'assault',
            name: 'Take the square',
            needsAllies: true,
            gear: 'Nobody has seen an enemy drone here. The 82 mm mortars and the howitzers have time for one call each.',
            text: 'The enemy is dug in round the village square. The pictures of yesterday show his trenches as rings, but not who is in them. You will not see most of them until they fire or you are close, so look with the drone first. You start behind a house at the west end, where nobody sees you, with a T-64 and a squad beside you that the computer leads. Go from house to house, and never all at once over open ground. Kill enough of them and the rest fall back. His BTR-82A is on its way from the east, so have the NLAW ready. Do not sit and wait for long: he will use the time to bring up more people and to look for you. After round 30 brigade calls the attack off.',
            news: state => (state.beaten ? `${state.beaten} of them out of the fight` : 'Drive them out of the village'),
            won: 'The village is yours',
            lost: 'The attack has failed',
            reasons: { time: 'It has taken too long, and brigade calls it off.' },
        },
        {
            id: 'hold',
            name: 'Hold the square',
            gear: 'Nobody has seen an enemy drone here. The 82 mm mortars have time for two calls.',
            text: 'You are dug in. Hold for eight rounds, then you may go. He sends untrained men first, a few at a time, to find out who shoots. The ones who follow know what they are doing. Until you may go, he takes the village if he stands on the square alone for three rounds. You may also stay: he has only so many people, and when three quarters of them are lost the rest give up. A T-64 and a squad on your left are led by the computer. They stay where they are and let the enemy come close, unless you call them.',
            news: state => (state.mayLeave ? 'You have held long enough. Go, or stay and beat them' : squareNews(state)),
            won: 'The village held',
            lost: 'The village is lost',
            reasons: { goal: 'He stands on the square, and you are gone from it.', away: 'You held as long as you were asked to, and everybody who lives is out.' },
        },
        {
            id: 'raid',
            name: 'Raid on a howitzer',
            gear: 'Nobody has seen an enemy drone here. No guns can help you this far out.',
            text: 'A howitzer stands in a yard behind the houses, under a net, while its crew sleeps. A few men guard it. Destroy it with a rocket or a drone, or end a round inside the ring round it with no enemy near, and then get everybody out: along your own edge of the map or the near part of either side. Better men will be here from round 12 on, and you have no tank with you.',
            news: state => (state.mayLeave ? 'The howitzer is gone. Get everybody out' : 'Destroy the howitzer'),
            won: 'The howitzer is gone',
            lost: 'The raid has failed',
            reasons: { time: 'It took too long. The village is full of them now.', away: 'Everybody who lives is out.' },
        },
        {
            id: 'contact',
            name: 'First contact',
            gear: 'This is all there is on the first morning: no plates, no drones, and nobody to call.',
            text: 'The first morning of the war. There are four of you, and none has been in a fight before. A reconnaissance vehicle is coming down the road ahead of the column, with a few men on foot beside it. They do not expect anybody here. The one with the launcher should watch the road.',
            news: squareNews,
            won: 'They will not report back',
            lost: 'The road is open',
            reasons: { broken: 'Most of them are down, and the rest have turned back.', time: 'They did not get through.', goal: 'They stand on the square, and you are gone from it.' },
        },
        {
            id: 'drones',
            name: 'Under their drones',
            text: 'There are only a few of them, but they have a drone team. One pilot looks from above, and two others send attack drones to whatever he finds. Stand on the square for four rounds with no enemy on it, while at least three of you can still fight, or take his attack drones away: find the pilots behind the northern houses, or bring the drones down until he has none left. You will hear an attack drone before it strikes. Then get into a trench or beside a wall, lie flat and keep still, shoot at it, or switch the jammer on. When one is gone, the next one takes them a few rounds, so that is when to move.',
            gear: 'The jammer stops drones on radio, not those on a fibre. The shotgun is the last chance, close by. The 82 mm mortars have time for one call.',
            news: state => (!state.canHold ? 'Too few of you to hold the square. Stop their drones' : state.holding ? `On the square for ${state.holding} of ${book.goal.take} rounds` : 'Get to the square, or stop their drones'),
            won: 'The sky is quiet',
            lost: 'They still own the sky',
            reasons: { goal: 'You stood on the square, and they could not get you off it.', broken: 'They have no attack drones left, and the rest have gone.', time: 'It took too long. More drones are on their way to them.' },
        },
    ];
    const missionOf = state => operation?.mission || MISSIONS.find(({ id }) => id === state.mission);

    // ── Top ──

    function showRound(state) {
        const { goal } = book;
        byId('round').textContent = goal.limit < NO_LIMIT ? `Round ${Math.min(state.turn, goal.limit)} of ${goal.limit}` : `Round ${state.turn}`;
        const square = byId('square');
        square.classList.toggle('bad', !state.canHold || (goal.hold > 0 && !state.mayLeave && state.held > 0));
        square.classList.toggle('news', Boolean(state.beaten || (goal.take && state.holding)) || state.mayLeave || state.brokenOff);
        square.textContent = missionOf(state).news(state);
    }

    function banner(text, isEnemy = false) {
        const node = byId('banner');
        node.hidden = !text;
        node.textContent = text || '';
        node.classList.toggle('enemy', isEnemy);
    }

    const DIRECTIONS = ['north', 'north-east', 'east', 'south-east', 'south', 'south-west', 'west', 'north-west'];
    const directionOf = face => DIRECTIONS[(Math.round((face / (2 * Math.PI)) * 8) + 8) % 8];

    /** Every drone of the enemy that somebody hears, for as long as he hears it. */
    function showSky({ heard }) {
        const lines = heard.map(({ name, face, close, attack }) => element('span', { class: attack ? 'attack' : '' }, `${attack ? 'Attack drone' : 'Something hums'}${close ? ', close' : ''}, ${directionOf(face)} of ${firstName(name)}`));
        byId('sky').replaceChildren(...lines);
    }

    // ── The six ──

    function lineFor(unit, casualty, isAway) {
        if (isAway) return 'Out';
        if (casualty) return casualty.dead ? 'Dead' : casualty.safe ? 'Safe in the rear' : casualty.collected ? 'At the collection point' : casualty.carrier ? 'Being carried' : casualty.stable ? 'Down, bleeding stopped' : 'Down, bleeding';
        if (!unit) return 'Dead';
        if (unit.flying) return 'Flying';
        if (unit.wild) return 'Off the leash';
        if (unit.pinned) return 'Pinned down';
        const points = Math.floor(unit.points + 0.05);
        if (unit.sector) return unit.sector.final ? 'Final line' : 'Covers a sector';
        return `${points} of ${unit.pool} AP`;
    }

    function showGroup(state, selectedId) {
        const buttons = book.people.map((person, i) => {
            const unit = state.units.find(({ uid }) => uid === i + 1);
            const casualty = state.casualties.find(({ uid }) => uid === i + 1);
            const isDone = unit && unit.points < 1;
            const look = casualty && !casualty.safe ? 'down' : !unit ? 'gone' : isDone ? 'done' : '';
            const button = element(
                'button',
                { type: 'button', class: `${look} ${unit && unit.id === selectedId ? 'on' : ''}`, onclick: () => onSelect(unit || casualty) },
                element('b', {}, firstName(person.name)),
                element('small', {}, book.nameOf(person.kind)),
                element('small', {}, lineFor(unit, casualty, state.away.some(({ uid }) => uid === i + 1)))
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
            buttons.push(element('button', { type: 'button', class: drone.id === selectedId ? 'on' : '', onclick: () => onSelect(drone) }, element('b', {}, book.nameOf(drone.kind)), element('small', {}, `In the air · ${Math.floor(drone.left)} m`)));
        const group = byId('group');
        const { scrollLeft } = group;
        group.replaceChildren(...buttons);
        group.scrollLeft = scrollLeft;
    }

    // ── Allies ──

    /** Where the player attacks beside others, not much comes of it without them. */
    const isWaitingForCall = state => Boolean(missionOf(state).needsAllies) && state.units.some(unit => unit.waiting);

    // ── Cards ──

    function showCard(unit) {
        const card = byId('card');
        card.hidden = !unit;
        if (!unit) return;
        card.classList.toggle('enemy', unit.side === 1);
        const kind = book.kinds[unit.kind];
        const person = book.people[unit.uid - 1];
        const state = [];
        if (kind.soldier) state.push(POSTURE_NAMES[unit.posture], book.moodOf(unit));
        else if (unit.hp !== undefined) state.push(`Hull ${Math.round(unit.hp * 100)}%`, ...unit.faults);
        if (unit.hurt) state.push('wounded');
        card.replaceChildren(
            element('h2', {}, unit.uid ? unit.name : kind.name),
            element('p', { class: 'state' }, [unit.uid ? kind.name : kind.type, ...[unit.rank, ...state].map(word => (word || '').toLowerCase())].filter(Boolean).join(', ')),
            element('p', {}, ALERT_WORDS[unit.alert]),
            ...(person ? [element('p', {}, person.story)] : []),
            element('p', {}, kind.text),
            element('ul', {}, [...kind.weapons, ...(unit.extras || []).map(id => book.extras[id])].map(weapon => element('li', {}, `${weapon.name}, ${weapon.range} m`, element('span', {}, weapon.tip))))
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

    const loadout = Client.createLoadout({ ask, sheet, nameOf: book.nameOf, onBegin: onStart });

    const howTo = () => [
        element('h2', {}, 'How to play'),
        element(
            'ul',
            {},
            element('li', {}, 'Choose somebody, then choose a spot: the line shows the way, the metres and who could fire at you on it. On a phone, tap the same spot again to go.'),
            element('li', {}, 'Everybody has action points (AP), and everything he does costs some: walking, shooting, throwing, lying down. Experience gives more of them. Nothing is kept for the next turn, except a sector of fire: it takes all he has left, and the more that is, the more often he fires.'),
            element('li', {}, 'A snap shot is cheap. A burst is best against somebody in the open. An aimed shot costs most, and is best far away or against somebody behind cover.'),
            element('li', {}, 'A loaded gun fires at whoever moves in front of it, on both sides. Tags say who is reloading or has fired: that is the moment to cross.'),
            element('li', {}, 'Fire that passes close puts pressure on people. Under pressure they aim and move worse, and in the end they are pinned.'),
            element('li', {}, 'Magazines run out. Everybody changes an empty one at the start of his turn, which costs points. Spare rounds can be handed to somebody right beside you.'),
            element('li', {}, 'If a good leader goes down, the others may run at the enemy without listening to anybody. A red line shows where each of them will go. Another leader can call one back if he comes before him in the order, and it takes his whole turn.'),
            element('li', {}, 'Somebody who is down bleeds. The rear collection point is far back, and whoever gets there is safe for good. The medic can set up others further forward, where the bleeding stops, but the enemy takes such a point if he gets to it and nobody defends it. If the medic is down, the leader can do it.'),
            element('li', {}, 'Where others fight beside you, they stay where they are until you call them. Then they think for themselves.'),
            element('li', {}, 'Drones: a camera finds whoever walks in the open from far away, and whoever lies still in a trench or beside a house only from close by. A coloured wedge shows where somebody heard one take off. The pilot sits in there, and where two wedges cross you have him. A drone on a fibre leaves a thread on the ground that leads to him.'),
            element('li', {}, 'Fire from above needs somebody who sees the place: with his own eyes, or on the screen of a drone when he is beside the pilot. The first rounds fall wide, and every correction helps. Call again for the same place to correct a mortar.')
        ),
        element('p', {}, 'Mouse: left button to choose and act, drag to move the map, wheel to zoom, right button to turn. Keys: W A S D, Q and E to turn, Tab for the next person, Enter to end the turn, Esc to cancel. Phone: drag, pinch, twist; hold a finger on somebody to read about him.'),
    ];

    /** What the campaign has told us about this battle, and the ways out of it. */
    function showOrders(isRunning) {
        const { mission, words } = operation;
        sheet(
            element('h1', {}, mission.name),
            element('p', {}, mission.text),
            element('div', { class: 'go' }, isRunning ? goButton('Back to the battle', closeSheet) : goButton(operation.played.length ? 'Back to the battle' : 'Begin', () => onStart(mission.id)), goButton(words.later, onLeave)),
            ...(isRunning ? [element('p', {}, words.breakOffMeans), element('div', { class: 'go' }, goButton(words.breakOff, () => (closeSheet(), onBreakOff())))] : []),
            element('h2', {}, 'Your people'),
            element('dl', {}, book.people.map(person => element('div', {}, element('dt', {}, person.name, element('span', {}, ` ${book.nameOf(person.kind)}, ${person.rank.toLowerCase()}`)), element('dd', {}, ...person.traits.map(({ name, tip }) => element('div', {}, element('b', {}, name), `. ${tip}`)))))),
            ...howTo()
        );
    }

    function showBriefing(isRunning = false) {
        if (operation) return void showOrders(isRunning);
        sheet(
            element('h1', {}, 'Fight for the village'),
            element(
                'div',
                { class: 'missions' },
                MISSIONS.map(mission =>
                    element(
                        'div',
                        {},
                        element('h2', {}, mission.name),
                        element('p', {}, mission.text),
                        goButton(isRunning ? 'Start again' : 'Begin', () => onStart(mission.id)),
                        element('button', { type: 'button', class: 'second', onclick: () => loadout.show(mission, () => showBriefing(isRunning)) }, 'Who carries what')
                    )
                )
            ),
            ...(isRunning ? [element('div', { class: 'go' }, goButton('Back to the battle', closeSheet))] : []),
            element('h2', {}, 'Your people'),
            element('dl', {}, book.people.map(person => element('div', {}, element('dt', {}, person.name, element('span', {}, ` ${book.nameOf(person.kind)}, ${person.rank.toLowerCase()}`)), element('dd', {}, person.story, ...person.traits.map(({ name, tip }) => element('div', {}, element('b', {}, name), `. ${tip}`)))))),
            ...howTo()
        );
    }

    function showEnd(state) {
        const { won, why, fates } = state.over;
        const mission = missionOf(state);
        const reasons = {
            broken: 'He has lost too many, and the rest of them are falling back.',
            wiped: won ? 'None of them is left here.' : 'None of your people is left standing.',
            ...mission.reasons,
        };
        const survivors = [...state.units, ...state.away];
        const report = [
            `Test battle, ${mission.name}: ${won ? 'won' : 'lost'} in round ${state.turn}`,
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
            element('h1', {}, won ? mission.won : mission.lost),
            element('p', {}, reasons[why]),
            element(
                'dl',
                {},
                book.people.map((person, i) => {
                    const count = survivors.find(({ uid }) => uid === i + 1)?.kills || 0;
                    return element('div', { class: ['unhurt', 'light'].includes(fates[i]) ? '' : 'lost' }, element('dt', {}, person.name), element('dd', {}, `${FATES[fates[i]]}${count ? `, ${count} put out of action` : ''}`));
                })
            ),
            ...(operation ? [element('div', { class: 'go' }, goButton(operation.words.back, onLeave), goButton('Look at the field', closeSheet))] : [
            element('h2', {}, 'What I would like to know'),
            element('ul', {}, element('li', {}, 'Did you care who got hit?'), element('li', {}, 'Was there a moment when you had to think about what to do next?'), element('li', {}, 'What felt slow, unfair or confusing?')),
            element('div', { class: 'go' }, goButton('Play again', () => onStart(mission.id)), goButton('Another battle', () => showBriefing()), copy, goButton('Look at the field', closeSheet))])
        );
    }

    byId('end').addEventListener('click', onEnd);
    byId('help').addEventListener('click', () => showBriefing(true));

    return { showRound, showSky, directionOf, banner, showGroup, isWaitingForCall, showCard, showBriefing, showEnd, closeSheet };
};
