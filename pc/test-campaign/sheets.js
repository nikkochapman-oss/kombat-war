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
                        return button([`${traitOf(key).name}${weight}`, element('small', {}, traitOf(key).tip)], toggle, chosen.has(key) ? 'on' : '');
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

    function showOutcome({ operation, isWon, isWithdrawn, people, prisoners, taken, target }, news, onClose) {
        const hurt = people.filter(({ fate }) => fate !== 'unhurt');
        const place = placeName(operation.target);
        const { name, changes } = words.operation[operation.kind];
        const found = [];
        if (isWon) found.push(operation.kind === 'killOrCapture' ? words.targetFate[target] : teller.fill(changes, { place }));
        if (prisoners) found.push(say(prisoners > 1 ? 'prisonersTaken' : 'prisonerTaken', { count: number(prisoners) }));
        for (const what of taken) found.push(say('vehicleTaken', { what }));
        open(
            element('h1', {}, say(isWon ? 'won' : isWithdrawn ? 'withdrew' : 'lost')),
            paragraph(teller.fill(name, { place }), 'soft'),
            element('ul', { class: 'fates' }, hurt.map(fared => element('li', { class: fared.fate }, faredText(fared)))),
            paragraph(say(hurt.length ? 'allBack' : 'everybodyBack')),
            (found.length || news.length) && [heading(say('whatCame')), element('ul', {}, [...found, ...news].map(text => element('li', {}, text)))],
            paragraph(say('onPaper'), 'known'),
            element('div', { class: 'go' }, button(say('back'), onClose, 'main'))
        );
    }

    /** He attacks today, and the player is about to end the day. */
    function askBeforeNight(place, onEnd) {
        open(paragraph(say('endDayAsk', { place: placeName(place) })), element('div', { class: 'go' }, button(say('back'), close, 'main'), button(say('endAnyway'), onEnd)));
    }

    // ── The end ──

    function showEnd(picture, onAgain) {
        const { front, last, won, lost, heart, opinion, commander, isFirstCommander, knownFor, dead, friends, mementoes, isWrittenUp } = picture.epilogue;
        const { ending } = words;
        const name = id => firstName(personOf(id));
        const places = list => listed(list.map(placeName));
        const chapter = [
            teller.fill(ending.last[last.kind], { place: placeName(last.target) }),
            ending.front[front],
            won.length ? teller.fill(ending.won, { what: places(won) }) : '',
            lost.length ? teller.fill(ending.lost, { what: places(lost) }) : '',
            heart ? teller.fill(ending.heart, { place: placeName(heart) }) : '',
            ...knownFor.map(fame => ending.fame[fame]),
            ending.opinion[opinion],
            isFirstCommander ? '' : ending.commanders,
            isWrittenUp ? ending.writtenUp : '',
        ].filter(Boolean);
        const people = picture.people.filter(person => !['met', 'wentAway', 'dead'].includes(person.whereabouts));
        const roles = person => (person.id === commander ? `${say('commander')}. ` : '');
        open(
            element('h1', {}, say('end')),
            paragraph(dateText(picture.date), 'soft'),
            chapter.map(text => paragraph(text)),
            heading(say('peopleEnd')),
            element('ul', {}, people.map(person => element('li', {}, `${roles(person)}${about(ending.person[person.whereabouts], person, { name: person.name })}`))),
            friends.map(([a, b]) => paragraph(teller.fill(ending.friends, { name: name(a), other: name(b) }))),
            mementoes.map(([carrier, of]) => paragraph(teller.fill(ending.memento, { name: name(carrier), other: name(of) }))),
            heading(say('deadEnd')),
            dead.length ? element('ul', { class: 'names' }, dead.map(id => element('li', {}, teller.fill(ending.fell, { name: personOf(id).name, date: dateText(personOf(id).since), place: placeOfDeath(personOf(id)) })))) : paragraph(say('nobodyDied')),
            paragraph(say('onPaper'), 'known'),
            element('div', { class: 'go' }, button(say('again'), onAgain, 'main'))
        );
    }
    const placeOfDeath = person => (person.lastSeen ? placeName(person.lastSeen) : told.firstMorningTown);

    return { close, showStart, showArrival, showPhase, showRival, showAppointment, showOutcome, askBeforeNight, showEnd };
};
