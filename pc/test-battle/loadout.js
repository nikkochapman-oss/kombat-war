// Who carries what, before a mission begins. The suggestion is filled in already, so one tap is enough.
/* global Client */
Client.createLoadout = ({ ask, sheet, nameOf, onBegin }) => {
    const { element } = Client;
    const button = (text, onclick, attributes = {}) => element('button', { type: 'button', onclick, ...attributes }, text);
    const count = (number, name) => (number > 1 ? `${number} × ${name}` : name);

    /** The weight in words: a soldier feels nothing of a fighting load, and pays for everything beyond it. */
    function weightWords({ kilograms, comfortable, points, most, tooHeavyFor }) {
        const lost = most - points;
        if (tooHeavyFor.length) return `Far too heavy: cannot fire ${tooHeavyFor.join(' or ')}`;
        if (lost > 0) return `Heavy: ${lost} AP less each turn`;
        return kilograms > comfortable * 0.85 ? 'A full load, and still as fast as ever' : 'Light';
    }

    function weightBar(person) {
        const { kilograms, comfortable, points, most } = person;
        const bar = element('span', { class: `weight ${points < most ? 'heavy' : ''}`, title: `${Math.round(kilograms)} kg` }, element('i'));
        bar.firstChild.style.width = `${Math.min(100, (kilograms / comfortable) * 60)}%`; // the mark at 60 % is what he carries without feeling it
        return bar;
    }

    function show(mission) {
        let packed = ask(`kits ${mission.id}`);
        let open = -1;

        function change(answer) {
            packed = answer;
            draw();
        }

        function stepper(who, load) {
            const { has, strange } = packed.people[who];
            const now = has[load.id];
            const give = (by, sign, label) => button(sign, () => change(ask(`pack ${who + 1} ${load.id} ${now + by}`)), { 'aria-label': `${label}: ${load.name}`, disabled: now + by < 0 || now + by > load.most });
            const tip = strange.includes(load.id) ? `${load.tip} Without training it goes worse.` : load.tip;
            return element('li', { class: now ? 'has' : '' }, element('div', {}, element('b', {}, load.name), element('small', {}, tip)), give(-1, '−', 'One less'), element('output', {}, now), give(1, '+', 'One more'));
        }

        function person(someone, who) {
            const carried = packed.loads.filter(({ id }) => someone.has[id]).map(({ id, name }) => count(someone.has[id], name));
            const isOpen = open === who;
            const toggle = () => {
                open = isOpen ? -1 : who;
                draw();
            };
            return element(
                'section',
                { class: isOpen ? 'open' : '' },
                element('header', {}, element('h2', {}, someone.name, element('small', {}, nameOf(someone.kind))), button(isOpen ? 'Done' : 'Change', toggle, { 'aria-expanded': String(isOpen) })),
                weightBar(someone),
                element('p', { class: 'weight-words' }, weightWords(someone)),
                element('p', {}, carried.join(', ')),
                isOpen ? element('ul', {}, packed.loads.map(load => stepper(who, load))) : null
            );
        }

        function draw() {
            const { scrollTop } = Client.byId('sheet');
            sheet(
                element('h1', {}, 'What they take along'),
                element('p', {}, 'This is a sensible mix for the mission. Change what you like: any mix is allowed.'),
                mission.gear ? element('p', {}, mission.gear) : null,
                element('div', { class: 'kits' }, packed.people.map(person)),
                element('div', { class: 'go sticky' }, button('Begin', () => onBegin(mission.id)), button('Back to the suggestion', () => change(ask(`kits ${mission.id}`))))
            );
            Client.byId('sheet').scrollTop = scrollTop;
        }

        draw();
        Client.byId('sheet').scrollTop = 0;
    }

    return { show };
};
