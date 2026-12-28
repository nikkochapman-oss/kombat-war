// Who carries what, before a mission begins. The suggestion is filled in already, so one tap is enough.
/* global Client */
Client.createLoadout = ({ ask, sheet, nameOf, onBegin }) => {
    const { element } = Client;
    const button = (text, onclick, attributes = {}) => element('button', { type: 'button', onclick, ...attributes }, text);
    const capital = text => text[0].toUpperCase() + text.slice(1);
    const nameFor = ({ one, many, count }) => (count > 1 ? `${count} ${many}` : one);

    /** The weight in words: a soldier feels nothing of a fighting load, and pays for everything beyond it. */
    function weightWords({ kilograms, comfortable, points, most, tooHeavyFor }) {
        const lost = most - points;
        if (tooHeavyFor.length) return `Far too heavy: only ${points} AP are left, not enough for ${tooHeavyFor.join(' or ')}`;
        if (lost > 0) return `Heavy: ${lost} AP less each turn`;
        return kilograms > comfortable * 0.85 ? 'A full load, and still as fast as ever' : 'Light';
    }

    function weightBar(person) {
        const { kilograms, comfortable, points, most } = person;
        const bar = element('span', { class: `weight ${points < most ? 'heavy' : ''}`, title: `${Math.round(kilograms)} kg` }, element('i'));
        bar.firstChild.style.width = `${Math.min(100, (kilograms / comfortable) * 60)}%`; // the mark at 60 % is what he carries without feeling it
        return bar;
    }

    /** `onBack` closes it without a battle. What has been chosen stays chosen for the next time. */
    function show(mission, onBack) {
        let people = ask(`kits ${mission.id}`);
        let open = -1;

        function change(answer) {
            people = answer;
            draw();
        }

        function stepper(who, { id, one, many, tip, count, most, trained }) {
            const name = most > 1 ? many : one;
            const give = (by, sign, label) => button(sign, () => change(ask(`pack ${mission.id} ${who + 1} ${id} ${count + by}`)), { 'aria-label': `${label}: ${name}`, disabled: count + by < 0 || count + by > most });
            const words = trained ? tip : `${tip} Harder without training.`;
            return element('li', { class: count ? 'has' : '' }, element('div', {}, element('b', {}, capital(name)), element('small', {}, words)), give(-1, '−', 'One less'), element('output', {}, count), give(1, '+', 'One more'));
        }

        function person(someone, who) {
            const carried = someone.loads.filter(({ count }) => count).map(nameFor);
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
                element('p', {}, carried.length ? capital(carried.join(', ')) : 'Only a weapon with what is in it'),
                isOpen ? element('ul', {}, someone.loads.map(load => stepper(who, load))) : null
            );
        }

        function draw() {
            const { scrollTop } = Client.byId('sheet');
            sheet(
                element('h1', {}, 'What they take along'),
                element('p', {}, 'The suggestion is a sensible mix for the mission. Change what you like: any mix is allowed.'),
                element('p', {}, mission.gear),
                element('div', { class: 'kits' }, people.map(person)),
                element('div', { class: 'go sticky' }, button('Begin', () => onBegin(mission.id)), button('As suggested', () => change(ask(`suggest ${mission.id}`))), button('Back', onBack))
            );
            Client.byId('sheet').scrollTop = scrollTop;
        }

        draw();
        Client.byId('sheet').scrollTop = 0;
    }

    return { show };
};
