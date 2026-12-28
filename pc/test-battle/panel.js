// The panel of whoever is chosen. Each kind of choice has a place, a shape and a picture of its own, see docs/PC_PANEL.md:
// how he is, the weapon in his hands, fire on an area, his pouch, what only sometimes applies, and the radio.
/* global Client */
Client.createPanel = ({ book, onAction }) => {
    const { byId, element, picture } = Client;
    const HELD_AFTER = 450; // ms that a finger stays on something to read about it
    const LEADER = 1; // uid
    const BACK = { kind: 'move' }; // what a tap on the field means when nothing else has been chosen
    const { firstName } = book;
    const left = unit => Math.floor(unit.points + 0.05);

    /** Is something chosen that needs a place on the map next? */
    const isPlacing = ({ kind }) => ['fire', 'sector', 'final', 'suppress', 'call', 'callfire'].includes(kind);

    /** On a phone the map needs the room while a place is chosen: only what has been chosen stays, and a way back to the rest. See style.css. */
    const fold = isFolded => byId('dock').classList.toggle('folded', isFolded);

    // ── The line that explains ──

    function write(node, text, isBad) {
        node.textContent = text;
        node.classList.toggle('bad', isBad);
    }

    function hint(text, isBad = false) {
        write(byId('hint'), text || '', isBad);
        hush();
    }

    /** Lies over the line, so that no button moves away while somebody points at it. */
    function tell(text, isBad) {
        write(byId('about'), text, isBad);
        byId('about').hidden = false;
    }
    const hush = () => (byId('about').hidden = true);

    /** Pointing at something, or holding a finger on it, tells its name, what it costs and why it is not possible now. */
    function explain(node, { name, cost, orMore, tip, why }) {
        const price = cost ? `, ${cost} AP${orMore ? ' or more' : ''}` : '';
        const say = () => tell(`${name}${price}. ${why || tip || ''}`.trim(), Boolean(why));
        let timer = 0;
        let isHeld = false;
        node.addEventListener('pointerenter', ({ pointerType }) => pointerType === 'mouse' && say());
        node.addEventListener('pointerleave', ({ pointerType }) => {
            clearTimeout(timer);
            if (pointerType === 'mouse') hush();
        });
        node.addEventListener('pointerdown', ({ pointerType }) => {
            isHeld = false;
            if (pointerType === 'mouse') return;
            timer = setTimeout(() => {
                isHeld = true;
                say();
            }, HELD_AFTER);
        });
        node.addEventListener('pointerup', () => clearTimeout(timer));
        node.addEventListener('contextmenu', event => event.preventDefault());
        return { wasHeld: () => isHeld };
    }

    // ── What all of them are made of ──

    /** What something costs: one small mark for each action point, in the same place on everything. */
    const costMarks = ({ cost, orMore }) => element('span', { class: 'cost', 'aria-hidden': 'true' }, Array.from({ length: cost || 0 }, () => element('i')), orMore ? '+' : null);

    /** `name` is said and read out, and `word` written on it, if anything. */
    function control(look, choice, ...content) {
        const { name, word, count, why, isOn, action, role } = choice;
        const isAimed = isOn && isPlacing(action); // it waits for a place on the map
        const node = element(
            'button',
            { type: 'button', class: [look, isOn && 'on', isAimed && 'aimed'].filter(Boolean).join(' '), 'aria-label': name, 'aria-disabled': why ? 'true' : null, role, 'aria-checked': role && String(Boolean(isOn)) },
            ...content,
            word ? element('span', { class: 'word' }, word) : null,
            count === undefined ? null : element('span', { class: 'count' }, count),
            costMarks(choice)
        );
        const held = explain(node, choice);
        node.addEventListener('click', () => {
            if (held.wasHeld()) return;
            if (why) hint(`${name}: ${why}`, true);
            else onAction(action);
        });
        return node;
    }

    const block = (look, name, ...children) => element('div', { class: look, role: 'group', 'aria-label': name }, ...children);

    // ── How he is ──

    /** One mark for each action point, filled while he still has it. */
    const pips = unit => element('span', { class: 'pips', title: `${left(unit)} of ${unit.pool} action points` }, Array.from({ length: unit.pool }, (_, i) => element('i', { class: i < left(unit) ? 'on' : '' })), element('b', {}, `${left(unit)} AP`));

    function stance(unit, options) {
        const figures = book.postures.map(({ id, name, tip }, i) => {
            const isNow = unit.posture === id;
            const choice = { name, cost: isNow ? 0 : options.costs.pose, tip, why: isNow ? '' : options.postures[i], isOn: isNow, role: 'radio', action: isNow ? BACK : { order: `pose ${unit.id} ${id}` } };
            return control('figure', choice, picture(id));
        });
        return element('div', { class: 'stance', role: 'radiogroup', 'aria-label': 'Posture' }, figures);
    }

    let known = {}; // the options of whoever was chosen last. They stay in the picture while an order is played out

    function showWho(unit) {
        const who = byId('who');
        const options = unit && known.unit === unit.id ? known.options : null;
        if (!unit) return who.replaceChildren(element('b', {}, 'Nobody chosen'), element('span', {}, 'Choose somebody'));
        const isPerson = Boolean(unit.uid);
        const trouble = [unit.wild && 'off the leash', unit.hurt && 'wounded', unit.pinned && 'pinned down', unit.carrying && 'carrying somebody'].filter(Boolean);
        const what = isPerson ? `${book.nameOf(unit.kind)}, ${unit.rank.toLowerCase()}` : book.kinds[unit.kind].weapons.length ? 'One way: gone when it hits' : 'Only looks: finds people and helps to aim';
        const title = element('div', {}, element('b', {}, isPerson ? unit.name : book.nameOf(unit.kind)), element('span', {}, what));
        const metres = Math.floor(unit.left);
        const lines = isPerson ? [pips(unit), element('span', {}, `walks ${metres} m, ${book.moodOf(unit)}`)] : [element('span', {}, `${metres} m left`)];
        if (trouble.length) lines.push(element('span', { class: 'warn' }, trouble.join(', ')));
        const unfold = control('unfold', { name: 'Show the rest', tip: 'Nothing has been ordered yet.', action: BACK }, picture('unfold'));
        return who.replaceChildren(title, ...(isPerson && options ? [stance(unit, options)] : []), unfold, element('div', { class: 'shape' }, ...lines));
    }

    // ── The weapon in his hands ──

    const OUTLINES = { 'AK-74': 'ak74', 'AKS-74U': 'aks74u', PKM: 'pkm' };

    function reloadChoice(unit, weapon, { full, magazines, reload, reloadCost }) {
        return { name: `Reload ${weapon.short}`, cost: reloadCost, tip: `${magazines} left.`, why: full ? 'Nothing is missing from it' : reload, count: magazines, action: { order: `reload ${unit.id} ${weapon.id}` } };
    }

    /** One tile: its outline with what is loaded, the ways to fire it as one strip, and a new magazine. */
    function gun(unit, weapon, option, mode) {
        const isAiming = mode.kind === 'fire' && mode.weapon === weapon.id;
        const loaded = element('span', { class: 'loaded', title: `${option.loaded} of ${weapon.magazine} rounds in it` }, element('i'));
        loaded.firstChild.style.width = `${(100 * option.loaded) / weapon.magazine}%`;
        const ways = weapon.modes.map(({ id, name, tip, points }, i) =>
            control('way', { name, word: name.replace(' shot', ''), cost: points, tip, why: option.modes[i], isOn: isAiming && mode.way === id, action: { kind: 'fire', weapon: weapon.id, way: id } })
        );
        return block('gun', weapon.name, element('div', { class: 'outline' }, picture(OUTLINES[weapon.short] || 'gun'), element('small', {}, `${weapon.short} · ${option.loaded}`), loaded), element('div', { class: 'ways' }, ways), control('refill', reloadChoice(unit, weapon, option), picture('reload')));
    }

    // ── Fire on an area ──

    function area(weapon, option, mode) {
        const choices = [
            { kind: 'sector', name: 'Sector of fire', word: 'Sector', why: option.sector, orMore: true, tip: 'Fires at whoever moves in there on the enemy’s turn, with all the points he has left.' },
            ...(weapon.id === 'pk' ? [{ kind: 'final', name: 'Final line', word: 'Line', why: option.final, orMore: true, tip: 'Fires at whoever crosses one narrow line on the enemy’s turn, again and again.' }] : []),
            ...(option.suppresses ? [{ kind: 'suppress', name: 'Suppress', word: 'Suppress', why: option.suppress, tip: 'Few hits, but everybody in the circle aims and moves worse.' }] : []),
        ];
        return block('area', 'Fire on an area', choices.map(choice => control('patch', { ...choice, cost: weapon.points, isOn: mode.kind === choice.kind, action: { kind: choice.kind, weapon: weapon.id } }, picture(choice.kind))));
    }

    // ── The pouch ──

    const slot = (choice, name) => control('slot', choice, picture(name));

    function weaponSlot(unit, weapon, { ammo, loaded = ammo, why }, mode) {
        const isOn = mode.kind === 'fire' && mode.weapon === weapon.id;
        const drawing = weapon.suicide ? 'dive' : Client.hasPicture(weapon.id) ? weapon.id : 'gun';
        return slot({ name: weapon.short, cost: weapon.points, count: weapon.suicide ? undefined : loaded, tip: weapon.tip, why, isOn, action: { kind: 'fire', weapon: weapon.id, way: 'burst' } }, drawing);
    }

    function callChoice({ battery, smoke, short, tip, left: stock, points, why, carried, running }, mode) {
        const isOn = mode.battery === battery && mode.isSmoke === smoke;
        return { name: short, cost: points, count: stock, tip: running ? `Shifts the fire. ${tip}` : tip, why, isOn, action: { kind: 'callfire', battery, carried, isSmoke: smoke } };
    }

    function pouch(unit, arms, options, mode) {
        const slots = arms.map(([weapon, option]) => weaponSlot(unit, weapon, option, mode));
        for (const call of options.calls) if (call.carried) slots.push(slot(callChoice(call, mode), call.smoke ? 'mortar60Smoke' : 'mortar60'));
        if (unit.drones > 0) {
            const drone = book.kinds[unit.flies];
            slots.push(slot({ name: `Launch ${book.nameOf(unit.flies)}`, cost: options.costs.launch, count: unit.drones, tip: 'He sees nothing else while it flies.', why: options.launch, action: { order: `launch ${unit.id}` } }, drone.weapons.length ? 'fpv' : 'quad'));
        }
        if (options.jam !== undefined) {
            const tip = `Cuts off drones on radio within ${book.jammer} m, and every radio of ours as well.`;
            slots.push(slot({ name: unit.jamming ? 'Jammer off' : 'Jammer on', cost: options.costs.jam, tip, isOn: unit.jamming, why: options.jam, action: { order: `jam ${unit.id} ${unit.jamming ? 0 : 1}` } }, 'jammer'));
        }
        return slots.length ? block('pouch', 'From the pouch', slots) : null;
    }

    // ── What only sometimes applies ──

    const deed = (drawing, choice) => control('deed', { word: choice.name, ...choice }, picture(drawing));

    function deeds(unit, arms, options) {
        const { costs } = options;
        const list = [];
        for (const { id, name, why } of options.runaways) list.push(deed('callback', { name: `Call back ${firstName(name)}`, cost: unit.pool, tip: 'It takes his whole turn.', why, action: { order: `callback ${unit.id} ${id}` } }));
        for (const casualty of options.aid) {
            if (casualty.id === unit.carrying) continue;
            const name = firstName(casualty.name);
            list.push(deed('treat', { name: `Treat ${name}`, cost: costs.treat, why: casualty.treat, action: { order: `treat ${unit.id} ${casualty.id}` } }));
            list.push(deed('lift', { name: `Carry ${name}`, cost: costs.lift, why: casualty.lift, action: { order: `lift ${unit.id} ${casualty.id}` } }));
        }
        if (unit.carrying) list.push(deed('setdown', { name: 'Put down', action: { order: `setdown ${unit.id}` } }));
        if (unit.kind === 'uaMedic' || (unit.uid === LEADER && !options.establish.startsWith('Takes'))) list.push(deed('point', { name: 'Collection point', cost: costs.establish, tip: 'The bleeding stops there.', why: options.establish, action: { order: `establish ${unit.id}` } }));
        for (const { to, name, weapon, short, why } of options.handovers) list.push(deed('handover', { name: `${short} to ${firstName(name)}`, cost: costs.handover, why, action: { order: `handover ${unit.id} ${weapon} ${to}` } }));
        for (const [weapon, option] of arms) if (option.full === false) list.push(deed('reload', { ...reloadChoice(unit, weapon, option), count: undefined }));
        if (options.dig !== 'Already dug in') list.push(deed('dig', { name: 'Dig in', cost: left(unit), tip: 'A shallow scrape, with all he has left. It takes about two turns, and helps whoever lies in it.', why: options.dig, action: { order: `dig ${unit.id}` } }));
        const quiet = { name: 'Hold fire', word: 'Hold fire', isOn: unit.holdsFire, role: 'switch', tip: 'He fires no snap shots on the enemy’s turn, and does not give himself away.', action: { order: `hold ${unit.id} ${unit.holdsFire ? 0 : 1}` } };
        list.push(control('switch', quiet, element('span', { class: 'knob' })));
        return block('deeds', 'What else he can do', list);
    }

    // ── The radio ──

    const PUSH = 1; // number of the call, see Call::Kind
    const ALLIES = [
        { name: 'Allies: hold here', word: 'Hold', drawing: 'hold', tip: 'Whoever fights beside you stays at a place and defends it.' },
        { name: 'Allies: push here', word: 'Push', drawing: 'push', tip: 'Whoever fights beside you attacks a place.' },
    ];

    const key = (drawing, choice) => control(`key ${choice.isWanted ? 'wanted' : ''}`, choice, picture(drawing));

    /** What is on the air now: the guns and the allies, or one thing after another once the guns have been called. */
    function radioKeys(unit, options, mode, state, isWaiting) {
        if (mode.kind === 'confirm') return [key('yes', { name: 'Yes, fire', word: 'Yes, fire', tip: `${mode.names} could be hit.`, action: { order: mode.order } }), key('no', { name: 'No, another place', word: 'No', action: mode.call })];
        const calls = options ? options.calls.filter(call => !call.carried) : [];
        const cease = options?.cease;
        if (mode.kind === 'radio' || calls.some(call => mode.battery === call.battery)) {
            return [
                ...calls.map(call => key(call.smoke ? 'smokeGuns' : 'guns', { ...callChoice(call, mode), word: call.short.replace(/ mm.*/, '') })),
                ...(cease === undefined ? [] : [key('cease', { name: 'Cease fire', word: 'Cease', tip: 'Ends what he has called.', why: cease, action: { order: `cease ${unit.id}` } })]),
                key('back', { name: 'Back', word: 'Back', action: BACK }),
            ];
        }
        const keys = [];
        if (calls.length) keys.push(key('guns', { name: 'Call for fire', word: 'Guns', tip: 'Mortars and howitzers far behind you.', why: cease === undefined && calls.every(({ why }) => why) ? calls[0].why : '', action: { kind: 'radio' } }));
        if (!state.units.some(other => other.allied && !other.unarmed)) return keys;
        ALLIES.forEach(({ drawing, ...choice }, kind) => {
            const isStanding = state.call?.kind === kind;
            keys.push(key(drawing, { ...choice, word: isStanding ? `${choice.word} ✓` : choice.word, isOn: mode.kind === 'call' && mode.call === kind, isWanted: isWaiting && kind === PUSH, action: { kind: 'call', call: kind } }));
        });
        return keys;
    }

    // ── All of it ──

    /** `mode` is what the next tap on the field will mean, `options` what the chosen unit can do, or nothing. */
    function show(unit, options, mode, state, isWaiting) {
        known = { unit: unit?.id, options };
        fold(isPlacing(mode));
        showWho(unit);
        const blocks = [];
        if (options) {
            const arms = options.weapons.map(option => [book.weapon(unit.kind, option.id), option]);
            const inHands = unit.uid && arms.shift();
            if (inHands) blocks.push(gun(unit, ...inHands, mode), area(...inHands, mode));
            blocks.push(pouch(unit, arms, options, mode));
            if (unit.uid) blocks.push(deeds(unit, arms, options));
            else if (options.recall !== undefined) blocks.push(block('deeds', 'What else it can do', deed('recall', { name: 'Bring it back', why: options.recall, action: { order: `recall ${unit.id}` } })));
        }
        byId('tools').replaceChildren(...blocks.filter(Boolean));
        const keys = radioKeys(unit, options, mode, state, isWaiting);
        byId('radio-set').replaceChildren(...keys);
        byId('radio-set').hidden = !keys.length;
    }

    return { show, showWho, hint, fold };
};
