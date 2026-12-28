// The panels beside the map: a place, what can be done today, the people, and brigade.
/* global Client */
window.createPanels = ({ teller, can, whoGoes, decide, launch, tell }) => {
    const { byId, element } = Client;
    const { words, book, say, about, capital, number, listed, placeName, personOf, firstName, traitOf } = teller;
    let picture = null;
    let chosen = null; // the place whose card is open

    const heading = text => element('h2', {}, text);
    const paragraph = (text, look = '') => element('p', { class: look }, text);
    const teamName = team => say('team', { team: number(team + 1) });
    const readyIn = team => picture.people.filter(person => person.team === team);
    const isReady = person => person.whereabouts === 'ready';

    /** A button for one decision. If it is not possible, it says why. */
    function orderButton(text, line, look = '') {
        const why = can(line);
        return element('button', { type: 'button', class: look, 'aria-disabled': why ? 'true' : null, title: why || null, onclick: () => (why ? tell(why) : decide(line)) }, text);
    }

    /** One of several, and a button to do it. Nothing if there is nothing to choose. */
    function orderWithChoice(text, options) {
        const possible = options.filter(({ line }) => !can(line));
        if (!possible.length) return null;
        const select = element('select', { 'aria-label': text }, possible.map((option, i) => element('option', { value: i }, option.text)));
        return element('span', { class: 'choice' }, select, element('button', { type: 'button', onclick: () => decide(possible[select.value].line) }, text));
    }
    const placesFor = lineFor => Object.keys(book.places).map(place => ({ text: placeName(place), line: lineFor(place) }));

    /** A card that opens. Whatever the player has opened stays open when the page is drawn again. */
    const opened = new Set();
    function card(id, head, body, look = '') {
        const node = element('details', { class: `card ${look}`, open: opened.has(id) }, element('summary', {}, head));
        const fill = () => node.childElementCount === 1 && node.append(...body().filter(Boolean));
        if (node.open) fill();
        node.addEventListener('toggle', () => {
            if (node.open) opened.add(id);
            else opened.delete(id);
            if (node.open) fill();
        });
        return node;
    }

    // ── A place ──

    function knownAbout(place) {
        const report = teller.newestReport(place);
        const warnings = picture.warnings.filter(warning => warning.target === place).map(teller.warningText);
        return [report ? teller.reportText(report) : say('neverSeen'), ...warnings];
    }

    function showPlace() {
        const node = byId('place');
        if (!chosen) return node.replaceChildren(paragraph(say('tapPlace'), 'soft'));
        const { use } = book.places[chosen];
        const { holder, isSupplied, company, works } = picture.places[chosen];
        const isOurs = holder === 'us';
        const locals = picture.people.filter(person => person.home === chosen && person.isWithUs);
        const lines = isOurs ? [say('standsWith', { what: words.company[company] }), capital(`${say('dug', { what: words.works[works] })}.`), ...picture.warnings.filter(({ target }) => target === chosen).map(teller.warningText)] : knownAbout(chosen);
        const here = picture.teams.flatMap((team, i) => (team.leader && team.at === chosen ? [teamName(i)] : []));
        if (here.length) lines.unshift(say('standsHere', { what: listed(here) }));
        const teams = picture.teams.map((team, i) => i).filter(i => picture.teams[i].leader);
        const orders = isOurs
            ? [
                  ...teams.filter(i => !can(`march ${i} ${chosen}`)).map(i => orderButton(say('teamMarches', { team: number(i + 1), place: placeName(chosen) }), `march ${i} ${chosen}`)),
                  !can(`ask holdGround ${chosen}`) && orderButton(say('holdThis'), `ask holdGround ${chosen}`),
                  !can(`headquarters ${chosen}`) && orderButton(say('moveHere'), `headquarters ${chosen}`),
              ]
            : teams.filter(i => !can(`duty ${i} scout ${chosen}`) && picture.teams[i].scouts !== chosen).map(i => orderButton(say('teamWatches', { team: number(i + 1), place: placeName(chosen) }), `duty ${i} scout ${chosen}`));
        return node.replaceChildren(
            heading(placeName(chosen)),
            paragraph(`${words.placeUse[use].name}. ${words.holder[holder]}. ${words.placeUse[use].gives}`),
            ...(isSupplied ? [] : [paragraph(say('cutOff'), 'bad')]),
            ...lines.map(line => paragraph(line)),
            ...locals.map(person => paragraph(say('homeOf', { name: firstName(person) }), 'soft')),
            element('div', { class: 'orders' }, orders.filter(Boolean)),
            element('div', {}, picture.operations.flatMap((operation, i) => (operation.target === chosen ? [operationCard(operation, i)] : [])))
        );
    }

    // ── Operations ──

    /** What the player has chosen for each operation, until the day is over. */
    let plans = new Map();
    function planFor(index) {
        if (!plans.has(index)) plans.set(index, { team: null, support: null, isNight: false, vehicle: null, reporter: null, staying: new Set() });
        return plans.get(index);
    }
    const lineFor = (index, { team, support, isNight, vehicle, reporter, staying }) => ['launch', index, team, support ?? '-', isNight ? 'night' : 'day', vehicle ?? '-', reporter ?? '-', ...staying].join(' ');

    const choiceRow = (options, current, onPick) =>
        element(
            'div',
            { class: 'row' },
            options.map(({ value, text, why }) => element('button', { type: 'button', class: value === current ? 'on' : '', 'aria-pressed': String(value === current), 'aria-disabled': why ? 'true' : null, title: why || null, onclick: () => (why ? tell(why) : onPick(value)) }, text))
        );

    /** Whoever goes stands out. A second team may bring more people than there is room for. */
    function peopleRow(operation, plan, line, teams, redraw) {
        const going = whoGoes(line);
        return element(
            'div',
            { class: 'row' },
            teams.flatMap(readyIn).map(person => {
                const isUnwilling = operation.isRisky && person.refuses;
                const isGoing = going.includes(person.id);
                const hasNoRoom = !isGoing && !plan.staying.has(person.id);
                const toggle = () => {
                    if (hasNoRoom) return tell(say('groupFull', { count: number(going.length) }));
                    if (!plan.staying.delete(person.id)) plan.staying.add(person.id);
                    return redraw();
                };
                return element(
                    'button',
                    { type: 'button', class: isGoing ? 'on' : '', 'aria-pressed': String(isGoing), 'aria-disabled': isUnwilling ? 'true' : null, onclick: () => !isUnwilling && toggle() },
                    firstName(person),
                    element('small', {}, isUnwilling ? say('refuses') : words.rest[person.rest])
                );
            })
        );
    }

    function launchForm(operation, index) {
        const node = element('div', { class: 'launch' });
        const plan = planFor(index);
        const set = change => {
            Object.assign(plan, change);
            draw();
        };
        function draw() {
            const teams = picture.teams.map((team, i) => i).filter(i => picture.teams[i].leader);
            const ofTeams = teams.map(team => ({ value: team, text: `${teamName(team)}, ${placeName(picture.teams[team].at)}`, why: can(lineFor(index, { ...plan, team, support: null, vehicle: null, staying: [] })) }));
            plan.team ??= ofTeams.find(({ why }) => !why)?.value ?? null;
            const rows = [paragraph(say('choose'), 'soft'), choiceRow(ofTeams, plan.team, team => set({ team, support: null, staying: new Set() }))];
            if (plan.team !== null) {
                const supports = teams.filter(support => support !== plan.team && !can(lineFor(index, { ...plan, support })));
                const vehicles = picture.vehicles.filter(({ id }) => !can(lineFor(index, { ...plan, vehicle: id })));
                rows.push(choiceRow([{ value: false, text: say('byDay') }, { value: true, text: say('atNight') }], plan.isNight, isNight => set({ isNight })), paragraph(say(plan.isNight ? 'atNightMeans' : 'byDayMeans'), 'soft'));
                if (supports.length) rows.push(choiceRow([{ value: null, text: say('alone') }, ...supports.map(value => ({ value, text: say('withTeam', { team: number(value + 1) }) }))], plan.support, support => set({ support })));
                if (vehicles.length) rows.push(choiceRow([{ value: null, text: say('onFoot') }, ...vehicles.map(({ id, name }) => ({ value: id, text: `${say('with')} ${name}` }))], plan.vehicle, vehicle => set({ vehicle })));
                if (picture.hasReporter) rows.push(paragraph(say('reporter'), 'soft'), choiceRow([{ value: null, text: say('staysHere') }, ...book.closeness.map(value => ({ value, text: words.closeness[value] }))], plan.reporter, reporter => set({ reporter })), paragraph(say('reporterMeans'), 'soft'));
                rows.push(paragraph(say('whoGoes'), 'soft'), peopleRow(operation, plan, lineFor(index, plan), [plan.team, plan.support].filter(team => team !== null), draw));
            }
            const line = lineFor(index, plan);
            const why = plan.team === null ? ofTeams[0]?.why || say('needsCommanderText') : can(line);
            rows.push(element('button', { type: 'button', class: 'main', 'aria-disabled': why ? 'true' : null, onclick: () => (why ? tell(why) : launch(line)) }, say('go')));
            if (why) rows.push(paragraph(why, 'bad'));
            node.replaceChildren(...rows);
        }
        draw();
        return node;
    }

    function operationCard(operation, index) {
        const place = placeName(operation.target);
        const { name, does, changes } = words.operation[operation.kind];
        const texts = [does, teller.fill(changes, { place })];
        const isHold = operation.kind === 'hold';
        const extra = [];
        if (operation.isLast) extra.push(say('isLast'));
        if (isHold) extra.push(words.holdOrder[operation.order], say('ifNobodyGoes'));
        if (operation.team !== undefined) extra.push(say('ourTeamCutOff', { team: number(operation.team + 1) }));
        if (operation.kind === 'rescue') extra.push(operation.sought.length ? say('lookingFor', { names: listed(operation.sought.map(id => personOf(id).name)) }) : say('droneCrew'));
        if (operation.kind === 'killOrCapture') extra.push(teller.tipText());
        if (!isHold) extra.push(...knownAbout(operation.target));
        return card(
            `${operation.kind} ${operation.target}`,
            element('b', {}, teller.fill(name, { place })),
            () => [...texts.map(text => paragraph(text)), ...extra.map(text => paragraph(text, 'known')), picture.hasFought ? paragraph(say('alreadyFought'), 'soft') : launchForm(operation, index)],
            isHold ? 'urgent' : ''
        );
    }

    function showToday() {
        const news = [...picture.news.map(teller.newsText), ...picture.warnings.map(teller.warningText)];
        const idle = picture.people.filter(person => isReady(person) && person.team === undefined).map(firstName);
        if (idle.length) news.push(say(idle.length > 1 ? 'withoutTeamMany' : 'withoutTeamOne', { names: listed(idle) }));
        const guns = picture.guns ? [paragraph(say('promisedGuns', { what: words.guns[picture.guns.kind], count: number(picture.guns.calls) }))] : [];
        byId('today').replaceChildren(
            heading(say('thisMorning')),
            ...(news.length ? [element('ul', {}, news.map(text => element('li', {}, text)))] : [paragraph(say('nothingNew'), 'soft')]),
            heading(say('lookToday')),
            ...(picture.hasFought ? [] : [paragraph(say('oneADay'), 'soft')]),
            ...guns,
            ...picture.operations.map(operationCard)
        );
    }

    // ── People ──

    const stateOf = person => `${words.mood[person.mood]}, ${words.rest[person.rest]}.`;

    function personText(person) {
        const lines = [person.age ? `${say('ageAndTrade', { what: person.trade, count: String(person.age) })}.` : `${capital(person.trade)}.`];
        if (person.home) lines.push(say('fromHere', { place: placeName(person.home) }));
        lines.push(`${words.grade[person.grade]}, ${words.experience[person.experience]}.`);
        lines.push(about(words.leading[person.leading], person));
        if (person.isYoung) lines.push(about(words.page.young, person));
        return lines.join(' ');
    }

    function bondsOf(person) {
        const texts = person.ties.map(({ other, tie }) => teller.fill(words.tie[tie], { other: firstName(personOf(other)) }));
        if (person.carriesOf) texts.push(say('carries', { other: firstName(personOf(person.carriesOf)) }));
        return texts;
    }

    const traitList = traits => element('dl', {}, traits.map(({ name, tip, isFlaw }) => element('div', { class: isFlaw ? 'flaw' : '' }, element('dt', {}, name), element('dd', {}, tip))));

    function traitsOf(person) {
        if (!person.traits.length) return paragraph(about(words.page.nobodyKnows, person), 'soft');
        return traitList(person.traits.map(key => ({ name: traitOf(key).name, tip: about(traitOf(key).tip, person), isFlaw: Boolean(book.flaws[key]) })));
    }

    const warningsOf = person => [person.wantsOut && about(words.page.wantsOut, person), !person.wantsOut && person.refuses && about(words.page.refusesRisk, person)].filter(Boolean);

    function personBody(person) {
        const spoken = teller.lineOf(person, picture.isMourning ? 'loss' : 'rest');
        const { id } = person;
        const orders = isReady(person)
            ? [
                  ...picture.teams.map((team, i) => i !== person.team && orderButton(say('toTeam', { team: number(i + 1) }), `assign ${id} ${i}`)),
                  person.team !== undefined && orderButton(say('toHeadquarters'), `assign ${id} -`),
                  !can(`promote ${id}`) && orderButton(say('promote'), `promote ${id}`),
                  id !== picture.commander && orderButton(say('leave'), `leave ${id}`),
                  person.wantsOut && orderButton(about(words.page.letGo, person), `letGo ${id}`),
              ]
            : [];
        return [
            paragraph(personText(person)),
            ...warningsOf(person).map(text => paragraph(text, 'bad')),
            traitsOf(person),
            ...bondsOf(person).map(text => paragraph(text)),
            spoken && element('blockquote', {}, spoken),
            element('div', { class: 'orders' }, orders.filter(Boolean)),
        ];
    }

    function personCard(person) {
        const isInTrouble = person.wantsOut || person.refuses;
        const role = person.id === picture.commander ? say('commander') : words.speciality[person.speciality];
        const state = isReady(person) ? stateOf(person) : words.whereabouts[person.whereabouts];
        return card(`person ${person.id}`, [element('b', {}, person.name), element('span', {}, role), element('small', { class: isInTrouble ? 'bad' : '' }, state)], () => personBody(person), 'person');
    }

    function teamPart(team, i) {
        const members = readyIn(i);
        if (!members.length) return element('section', { class: 'team' }, heading(teamName(i)), paragraph(say('teamEmpty'), 'soft'));
        const where = [say('teamAt', { place: placeName(team.at) }), say('ledBy', { name: firstName(personOf(team.leader)) })];
        if (team.duty === 'scout') where.push(say('watches', { place: placeName(team.scouts) }));
        if (team.hasActed) where.push(say('teamActed'));
        const watch = orderWithChoice(say('watchPlace'), placesFor(place => `duty ${i} scout ${place}`));
        return element(
            'section',
            { class: 'team' },
            heading(teamName(i)),
            paragraph(where.join(' ')),
            team.traits.length ? traitList(team.traits.map(key => ({ ...words.teamTrait[key], isFlaw: key === 'wornThin' }))) : null,
            element(
                'div',
                { class: 'orders' },
                ['hold', 'rest'].map(duty => orderButton(words.duty[duty].name, `duty ${i} ${duty}`, team.duty === duty ? 'on' : '')),
                watch,
                orderWithChoice(say('marchTo'), placesFor(place => `march ${i} ${place}`))
            ),
            paragraph(words.duty[team.duty].tip, 'soft'),
            members.map(personCard)
        );
    }

    function metCard(person) {
        return card(`met ${person.id}`, [element('b', {}, person.name), element('span', {}, words.speciality[person.speciality])], () => [
            paragraph(personText(person)),
            traitsOf(person),
            teller.lineOf(person, 'meet') && element('blockquote', {}, teller.lineOf(person, 'meet')),
            element('div', { class: 'orders' }, orderButton(about(words.page.welcome, person), `welcome ${person.id}`), orderButton(say('turnAway'), `turnAway ${person.id}`)),
        ], 'person');
    }

    function goneText(person) {
        const place = person.lastSeen ? ` ${say('lastSeen', { place: placeName(person.lastSeen) })}` : '';
        return `${person.name}. ${words.whereabouts[person.whereabouts]}, ${teller.dateText(person.since)}.${person.whereabouts === 'missing' ? place : ''}`;
    }

    function showPeople() {
        const { people } = picture;
        const section = (title, list, show) => (list.length ? [heading(title), ...list.map(show)] : []);
        const gone = people.filter(person => ['missing', 'captured', 'wentHome', 'transferred'].includes(person.whereabouts));
        byId('people').replaceChildren(
            ...section(say('met'), people.filter(person => person.whereabouts === 'met'), metCard),
            ...picture.teams.map(teamPart),
            ...section(say('waiting'), people.filter(person => person.isWithUs && person.team === undefined), personCard),
            ...section(say('wall'), people.filter(person => person.whereabouts === 'dead'), person => paragraph(goneText(person))),
            ...(picture.isMourning ? [element('div', { class: 'orders' }, orderButton(say('memorial'), 'memorial')), paragraph(say('memorialText'), 'soft')] : []),
            ...section(say('gone'), gone, person => paragraph(goneText(person)))
        );
    }

    // ── Brigade ──

    function captiveCard(captive) {
        const title = `${words.prisonerRank[captive.rank]}, ${words.prisonerRole[captive.role]}`;
        const askers = picture.people.filter(isReady).map(person => ({ text: firstName(person), line: `question ${captive.id} ${person.id}` }));
        const canBeAsked = askers.some(({ line }) => !can(line));
        const next = captive.isDone ? 'saysNoMore' : !canBeAsked ? 'askedEnough' : captive.seems ? 'askSecond' : 'askFirst';
        return card(`captive ${captive.id}`, element('b', {}, title), () => [
            paragraph(say('prisonerFrom', { place: placeName(captive.takenAt) })),
            captive.seems && paragraph(words.prisonerNature[captive.seems]),
            paragraph(say(next), 'soft'),
            element('div', { class: 'orders' }, orderWithChoice(say('question'), askers), orderButton(say('handOver'), `handOver ${captive.id}`)),
        ]);
    }

    function requestLine({ what, state, where }) {
        const place = where ? ` (${placeName(where)})` : '';
        return element('li', {}, `${words.capability[what].name}${place}. ${words.requestState[state]}.`);
    }

    function askRow(capability) {
        const { name, tip } = words.capability[capability];
        const button = capability === 'holdGround' ? orderWithChoice(name, placesFor(place => `ask holdGround ${place}`)) : orderButton(name, `ask ${capability}`);
        return button && element('li', {}, button, element('small', {}, tip));
    }

    function showBrigade() {
        const stores = Object.entries(picture.stores).filter(([, count]) => count > 0);
        byId('brigade').replaceChildren(
            heading(say('opinionTitle')),
            paragraph(words.opinion[picture.opinion]),
            ...(picture.captives.length ? [heading(say('prisoners')), paragraph(say('handOverText'), 'soft'), ...picture.captives.map(captiveCard)] : []),
            ...(picture.requests.length ? [heading(say('askedFor')), element('ul', {}, picture.requests.map(requestLine))] : []),
            heading(say('askFor')),
            element('ul', { class: 'asks' }, book.capabilities.map(askRow)),
            heading(say('stores')),
            paragraph(stores.length ? `${capital(listed(stores.map(([key, count]) => teller.supplyText(key, count))))}.` : say('noStores')),
            ...(picture.vehicles.length ? [heading(say('vehicles')), element('ul', {}, picture.vehicles.map(({ name, state }) => element('li', {}, `${name}, ${words.vehicleState[state]}.`)))] : []),
            heading(say('headquarters')),
            paragraph(say('teamAt', { place: placeName(picture.headquarters) })),
            element('div', { class: 'orders' }, orderWithChoice(say('moveHeadquarters'), placesFor(place => `headquarters ${place}`))),
            paragraph(say('moveText'), 'soft')
        );
    }

    return {
        show(newPicture) {
            picture = newPicture;
            showPlace();
            showToday();
            showPeople();
            showBrigade();
        },
        choose(place) {
            chosen = place;
            showPlace();
        },
        chosen: () => chosen,
        /** A new day: nothing that was planned is still true, because the list of operations is another one. */
        forgetPlans() {
            plans = new Map();
        },
    };
};
