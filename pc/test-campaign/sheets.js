// The sheets that lie over the map: the beginning, a new commander, the news of a battle, and the end.
/* global Client */
window.createSheets = ({ teller, faultOf }) => {
    const { byId, element } = Client;
    const { words, told, book, say, about, number, listed, dateText, placeName, personOf, firstName, traitOf } = teller;
    const paragraph = (text, look = '') => element('p', { class: look }, text);
    const heading = text => element('h2', {}, text);
    const button = (text, onclick, look = '') => element('button', { type: 'button', class: look, onclick }, text);

    function open(...content) {
        byId('paper').replaceChildren(...content.flat().filter(Boolean));
        byId('sheet').hidden = false;
        byId('message').hidden = true;
        byId('sheet').scrollTop = 0;
    }
    const close = () => (byId('sheet').hidden = true);

    /** One of a few, as buttons. */
    function pickOne(options, onPick) {
        const row = element('div', { class: 'row' });
        const draw = current => {
            onPick(current);
            row.replaceChildren(...options.map(({ value, text, tip }) => button(tip ? [text, element('small', {}, tip)] : text, () => draw(value), value === current ? 'on' : '')));
        };
        draw(options[0].value);
        return row;
    }

    const schoolOptions = () => book.schools.map(value => ({ value, text: words.school[value].name, tip: words.school[value].tip }));

    // ── The beginning ──

    /** Traits that his people could speak of. The player makes his commander out of those. */
    const speakable = kind => Object.keys(told.whatTheySay[kind]);

    const sergeant = { name: '', isWoman: told.people.sergeant.gender === 'f' };

    function commanderForm(onReady) {
        const plan = { zakhar: 'saved', school: book.schools[0], traits: new Set(), flaws: new Set() };
        const fault = element('p', { class: 'known', role: 'status' });
        const lines = element('div');
        const lineOf = () => [plan.school, plan.traits.size, ...plan.traits, ...plan.flaws].join(' ');
        const begin = button(say('begin'), () => faultOf(lineOf()) === 'none' && onReady(`${plan.zakhar} ${lineOf()}`), 'main');
        function redraw() {
            const what = faultOf(lineOf());
            fault.textContent = words.commanderFault[what];
            begin.setAttribute('aria-disabled', String(what !== 'none'));
            const { schools, traits, flaws } = told.whatTheySay;
            lines.replaceChildren(...[schools[plan.school], ...[...plan.traits].map(key => traits[key]), ...[...plan.flaws].map(key => flaws[key])].map(text => element('blockquote', {}, text)));
        }
        const pickMany = (keys, chosen) => {
            const row = element('div', { class: 'row' });
            const draw = () =>
                row.replaceChildren(
                    ...keys.map(key => {
                        const weight = book.flaws[key] ? ` (${say(book.flaws[key] > 1 ? 'nasty' : 'mild')})` : '';
                        const toggle = () => {
                            if (!chosen.delete(key)) chosen.add(key);
                            draw();
                            redraw();
                        };
                        return button([`${traitOf(key).name}${weight}`, element('small', {}, about(traitOf(key).tip, sergeant))], toggle, chosen.has(key) ? 'on' : '');
                    })
                );
            draw();
            return row;
        };
        const set = change => {
            Object.assign(plan, change);
            redraw();
        };
        return [
            heading(say('morning')),
            paragraph(say('morningText')),
            pickOne([{ value: 'saved', text: say('zakharSaved') }, { value: 'lost', text: say('zakharLost') }], zakhar => set({ zakhar })),
            heading(say('makeCommander')),
            paragraph(say('bestAt'), 'soft'),
            pickOne(schoolOptions(), school => set({ school })),
            heading(say('strengths')),
            paragraph(say('strengthsText'), 'soft'),
            pickMany(speakable('traits'), plan.traits),
            heading(say('weaknesses')),
            pickMany(speakable('flaws'), plan.flaws),
            heading(say('whatTheySay')),
            lines,
            fault,
            element('div', { class: 'go' }, begin),
        ];
    }

    function showStart({ canGoOn, onGoOn, onBegin }) {
        open(
            element('h1', {}, say('title')),
            canGoOn && element('div', { class: 'go' }, button(say('goOn'), onGoOn, 'main')),
            told.toTheEast.everyone.map(text => paragraph(text)),
            paragraph(say('onPaper'), 'known'),
            commanderForm(onBegin)
        );
    }

    /** What happened to Zakhar, and what waits in the east. */
    function showArrival(isZakharSaved, onClose) {
        const { zakharSaved, zakharLost, arrival } = told.toTheEast;
        const texts = [...(isZakharSaved ? zakharSaved : zakharLost), arrival[0], words.phase.armour.text];
        open(element('h1', {}, say('title')), texts.map(text => paragraph(text)), element('div', { class: 'go' }, button(say('back'), onClose, 'main')));
    }

    function showPhase(picture, onClose) {
        const { name, text } = words.phase[picture.phase];
        open(element('h1', {}, name), paragraph(dateText(picture.date), 'soft'), paragraph(text), element('div', { class: 'go' }, button(say('back'), onClose, 'main')));
    }

    /** The one who commands over there speaks to us. */
    function showRival({ meetings, expects }, onClose) {
        const { title, meetings: greetings, expects: learned } = words.rival;
        open(element('h1', {}, title), element('blockquote', {}, greetings[meetings - 1]), element('blockquote', {}, learned[expects]), element('div', { class: 'go' }, button(say('back'), onClose, 'main')));
    }

    // ── Somebody has to lead ──

    function showAppointment(picture, onAppoint) {
        let school = null;
        const people = picture.people.filter(person => person.whereabouts === 'ready');
        open(
            element('h1', {}, say('needsCommander')),
            paragraph(say('needsCommanderText')),
            people.map(person => element('div', { class: 'candidate' }, element('b', {}, person.name), paragraph(`${words.grade[person.grade]}, ${words.experience[person.experience]}. ${about(words.leading[person.leading], person)}`), button(about(words.page.lead, person), () => onAppoint(person.id, school)))),
            paragraph(say('school'), 'soft'),
            pickOne(schoolOptions(), value => (school = value))
        );
    }

    // ── After a battle ──

    function faredText({ id, fate, savedBy }) {
        const person = personOf(id);
        const saved = savedBy ? ` ${about(words.page.broughtOut, person, { other: firstName(personOf(savedBy)) })}` : '';
        return `${about(words.fate[fate], person)}${saved}`;
    }

    /** The team is there. Whoever comes back to the page finds this again. */
    function askHow({ operation }, { isRefused, hasBegun }, { onFight, onPaper }) {
        const { name, does } = words.operation[operation.kind];
        open(
            element('h1', {}, teller.fill(name, { place: placeName(operation.target) })),
            paragraph(does),
            paragraph(say(isRefused ? 'cannotFight' : hasBegun ? 'hasBegun' : 'howToGoOn')),
            element('div', { class: 'go' }, button(say(hasBegun ? 'backToBattle' : 'fightIt'), onFight, 'main'), (isRefused || !hasBegun) && button(say('settleOnPaper'), onPaper))
        );
    }

    function showOutcome({ operation, sent, isWon, isWithdrawn, people, alliesLost, prisoners, taken, target }, how, news, onClose) {
        const hurt = people.filter(({ fate }) => fate !== 'unhurt');
        const areOthersUnhurt = hurt.filter(({ id }) => !operation.sought.includes(id)).length < sent;
        const place = placeName(operation.target);
        const { name, changes } = words.operation[operation.kind];
        const found = [];
        const isHunt = operation.kind === 'killOrCapture';
        if (isHunt && !isWithdrawn) found.push(words.targetFate[target]);
        if (isWon && !isHunt) found.push(teller.fill(changes, { place }));
        if (alliesLost) found.push(say(alliesLost > 1 ? 'alliesLost' : 'allyLost', { count: number(alliesLost) }));
        if (prisoners) found.push(say(prisoners > 1 ? 'prisonersTaken' : 'prisonerTaken', { count: number(prisoners) }));
        for (const what of taken) found.push(say('vehicleTaken', { what }));
        open(
            element('h1', {}, say(isWon ? 'won' : isWithdrawn ? 'withdrew' : 'lost')),
            paragraph(teller.fill(name, { place }), 'soft'),
            element('ul', { class: 'fates' }, hurt.map(fared => element('li', { class: fared.fate }, faredText(fared)))),
            areOthersUnhurt && paragraph(say(hurt.length ? 'allBack' : 'everybodyBack')),
            (found.length || news.length) && [heading(say('whatCame')), element('ul', {}, [...found, ...news].map(text => element('li', {}, text)))],
            how && paragraph(say(how), 'known'),
            element('div', { class: 'go' }, button(say('back'), onClose, 'main'))
        );
    }

    /** What a prisoner has told one of us, or somebody at brigade. */
    function showTold(texts, onClose) {
        open(element('h1', {}, say('whatHeSaid')), texts.map(text => paragraph(text)), element('div', { class: 'go' }, button(say('back'), onClose, 'main')));
    }

    /** He attacks today, and the player is about to end the day. */
    function askBeforeNight(place, onEnd) {
        open(paragraph(say('endDayAsk', { place: placeName(place) })), element('div', { class: 'go' }, button(say('back'), close, 'main'), button(say('endAnyway'), onEnd)));
    }

    // ── The end ──

    /** What became of the campaign: the last fight, the ground, and the name they have made for themselves. */
    function chapterOf({ front, last, wereThere, won, lost, heart, opinion, isFirstCommander, knownFor, isWrittenUp }) {
        const { ending } = words;
        const places = list => listed(list.map(placeName));
        return [
            [teller.fill(ending.last[wereThere ? last.kind : 'withoutUs'][front], { place: placeName(last.target) }), ending.front[front]],
            [won.length && teller.fill(ending.won, { what: places(won) }), lost.length && teller.fill(ending.lost, { what: places(lost) }), heart && teller.fill(ending.heart, { place: placeName(heart) })],
            [...knownFor.map(fame => ending.fame[fame]), ending.opinion[opinion], !isFirstCommander && ending.commanders, isWrittenUp && ending.writtenUp],
        ].map(sentences => sentences.filter(Boolean).join(' '));
    }

    /** One line for the commander, and one for all who are in the same place. The dead have their own list. */
    function whereTheyAre(people, commanderId) {
        const { commander, commanderFell, commanderAway, person: becameOf } = words.ending;
        const leader = personOf(commanderId);
        const isInCommand = leader.whereabouts === 'ready';
        const lines = Object.entries(becameOf).map(([whereabouts, { one, many }]) => {
            const those = people.filter(person => person.whereabouts === whereabouts && !(isInCommand && person === leader));
            if (!those.length) return '';
            return those.length > 1 ? teller.fill(many, { names: listed(those.map(({ name }) => name)) }) : about(one, those[0], { name: those[0].name });
        });
        const ofLeader = isInCommand ? commander : leader.whereabouts === 'dead' ? commanderFell : commanderAway;
        return [about(ofLeader, leader, { name: leader.name }), ...lines.filter(Boolean)];
    }

    function showEnd(picture, onAgain) {
        const { epilogue } = picture;
        const { friends, memento, fell } = words.ending;
        const pairText = (texts, [a, b], i) => paragraph(teller.fill(texts[i % texts.length], { name: firstName(personOf(a)), other: firstName(personOf(b)) }));
        const fallen = epilogue.dead.map(personOf);
        open(
            element('h1', {}, say('end')),
            paragraph(dateText(picture.date), 'soft'),
            chapterOf(epilogue).map(text => paragraph(text)),
            heading(say('peopleEnd')),
            whereTheyAre(picture.people, epilogue.commander).map(text => paragraph(text)),
            epilogue.friends.map((pair, i) => pairText(friends, pair, i)),
            epilogue.mementoes.map((pair, i) => pairText(memento, pair, i)),
            heading(say('deadEnd')),
            fallen.length ? element('ul', { class: 'names' }, fallen.map(person => element('li', {}, teller.fill(fell, { name: person.name, date: dateText(person.since), place: placeOfDeath(person) })))) : paragraph(say('nobodyDied')),
            paragraph(say('onPaper'), 'known'),
            element('div', { class: 'go' }, button(say('again'), onAgain, 'main'))
        );
    }
    const placeOfDeath = person => (person.lastSeen ? placeName(person.lastSeen) : told.firstMorningTown);

    return { close, showStart, showArrival, showPhase, showRival, showAppointment, askHow, showOutcome, showTold, askBeforeNight, showEnd };
};
