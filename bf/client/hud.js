// The panels: score at the top; turn order, the picked unit and its weapons in the dock at the bottom.
// render() rebuilds them from the game state. It runs after each step of play, never per frame.
/* global Client, KINDS, SHAPES, BOARD_COST, BOARD_RANGE, FORM_COST, GROUND_NAME, RANKS, TRAITS, alive, canOrder, coverOf, droneOf, flankOf, flankers, FLANK_ROOM, forecast, gap, health, heroOf, isActive,
   kindAt, manCover, moveOf, pilotOf, previewSquad, seatsOf, seen, spotOf, whyNoBoarding, whyNoLaunch, whyNoRecall, whyNoWeapon */
Client.createHud = ({
    state,
    thumbnail,
    onUnit,
    onWeapon,
    onTask,
    onShape,
    onConfirm,
    onCancel,
    onCard,
    onUndo,
    onEndTurn,
}) => {
    const { element, byId, Mode, Phase, PLAYER, ENEMY } = Client;
    const STRIP_PIPS = 6;
    const BOUNCE_DAMAGE = 3; // a hit that does no more than this is called a bounce

    // Each icon is one path on a 24 x 24 field.
    const WEAPON_ICONS = {
        ap: 'M3 12h13M16 8l5 4-5 4zM5 9l-2 3 2 3',
        heat: 'M4 8h9l7 4-7 4H4zM8 8v8',
        he: 'M12 3v4M12 17v4M3 12h4M17 12h4M6 6l3 3M15 15l3 3M18 6l-3 3M9 15l-3 3',
        missile: 'M4 20l4-4M8 16L18 6l2-2-2 6L11 17zM6 12l-2 1M12 18l-1 2',
        mg: 'M3 9h7M13 9h2M18 9h3M3 15h2M8 15h7M18 15h3',
        // four men each: along a wall, abreast, apart, in a column
        cover: 'M3 6h18M5 12h2M10 12h2M15 12h2M7 17h2M13 17h2',
        line: 'M4 12h2M9 12h2M14 12h2M19 12h2M12 8V4M9.5 6.5L12 4l2.5 2.5',
        spread: 'M4 5h2M18 6h2M11 12h2M4 19h2M18 18h2',
        stack: 'M5 4v16M9 6h2M9 11h2M9 16h2M14 8h2M14 13h2',
        board: 'M3 17V10l4-3h12l2 5v5zM12 2v4M10 4.5L12 6.5l2-2',
        unload: 'M3 12V6l4-2h12l2 4v4zM12 14v7M9.5 18.5L12 21l2.5-2.5',
        launch: 'M12 21V11M8.5 14L12 10.5 15.5 14M3 5h6M15 5h6M6 5l3 3h6l3-3',
        recall: 'M12 10v10M8.5 17L12 20.5 15.5 17M3 4h6M15 4h6M6 4l3 3h6l3-3',
        flank: 'M20 20H9a4 4 0 0 1-4-4V5M1.5 8.5L5 5l3.5 3.5',
        back: 'M20 12H5M11 6l-6 6 6 6',
        smoke: 'M7 18a4 4 0 0 1-.5-8A5 5 0 0 1 16 8.5 4.5 4.5 0 0 1 17 18z',
    };

    const strip = byId('team');
    const info = byId('info');
    const weaponBar = byId('bar');
    let stripGroup = ''; // the group that the strip was last scrolled to

    const bold = text => element('b', {}, text);
    const warning = text => element('span', { class: 'bad' }, text);
    const nameOf = unit => KINDS[unit.k].info.name;
    /** Who leads a unit, or flies a drone. Of the enemy's people the player knows only the famous one. */
    function leaderOf(unit) {
        const { crew, men } = pilotOf(state.battle, unit) || unit;
        const name = men ? crew.find((_, i) => men[i].hp > 0) : crew[0];
        return name && (unit.side === PLAYER || heroOf(name)) ? name : '';
    }
    const titleOf = unit => [shortNameOf(unit), leaderOf(unit)].filter(Boolean).join(' · ');
    /** "Veteran · Sharp eyes" */
    const talentOf = unit => [unit.skill && RANKS[unit.skill].n, unit.trait && TRAITS[unit.trait].n].filter(Boolean).join(' · ');
    const shortNameOf = unit => nameOf(unit).replace(/ (motor )?rifle squad/, ' squad');

    /** "T-64BV, Ukrainian squad ×2": each name once, in the order given. */
    function listNames(units) {
        const counts = new Map();
        for (const name of units.map(shortNameOf)) counts.set(name, (counts.get(name) || 0) + 1);
        return [...counts].map(([name, count]) => (count > 1 ? `${name} ×${count}` : name)).join(', ');
    }

    const pips = (count, lit) =>
        Array.from({ length: count }, (_, i) => element('i', { class: i < lit ? 'on' : null }));

    /** Puts a dot between the parts of a line. */
    const dotted = parts => parts.flatMap((part, i) => (i ? [' · ', part] : [part])).flat();

    // ── Top ──

    function renderScore() {
        const { sides, hold, turn, goal, plan } = state.battle;
        for (const side of [PLAYER, ENEMY]) {
            byId(`s${side}`).replaceChildren(
                element('b', { class: sides[side] }, Client.FACTIONS[sides[side]].name),
                element('div', { class: `pips ${sides[side]}` }, pips(goal.win[side], hold[side]))
            );
        }
        byId('turn').textContent = state.battle.setup ? 'Set-up' : `Turn ${turn}${plan ? ` of ${goal.limit}` : ''}`;
        byId('goal').textContent = `${goal.win[PLAYER] ? 'Hold' : 'Defend'} ${goal.n}`;
    }

    // ── Turn order ──

    function stripButton(entry, index) {
        const { battle, choice } = state;
        const unit = state.unitBy(entry.id);
        if (!unit) return null;
        const isTurn = canOrder(battle, unit);
        const isKnown = unit.side === PLAYER || seen(battle, PLAYER, unit);
        const faction = battle.sides[unit.side];
        const classes = [faction, isTurn && 'on', index < battle.at && !isTurn && 'gone'].filter(Boolean);
        const lit = Math.ceil(health(unit) * STRIP_PIPS - 0.01);
        const attributes = {
            class: classes.join(' '),
            'data-id': isKnown ? unit.id : 0,
            'aria-label': isKnown ? nameOf(unit) : 'Unseen enemy',
            'aria-pressed': String(unit.id === choice.unitId),
        };
        if (!isKnown) return element('button', attributes, bold('?'));
        return element(
            'button',
            attributes,
            element('img', { src: thumbnail(unit.k), alt: '' }),
            element('div', { class: `hp ${faction}` }, pips(STRIP_PIPS, lit))
        );
    }

    /** The turn order, or in the set-up phase simply all of the player's units. */
    function renderStrip() {
        const { order, turn, at, setup, units } = state.battle;
        const entries = setup ? units.filter(unit => unit.side === PLAYER) : order;
        strip.replaceChildren(...entries.map(stripButton).filter(Boolean));
        const group = `${turn}:${at}`;
        const first = strip.querySelector('.on');
        if (!first || group === stripGroup) return;
        stripGroup = group;
        strip.scrollLeft = Math.max(0, first.offsetLeft - 70);
    }

    // ── The picked unit ──

    /** Why the unit acts when it does. */
    function initiative(unit) {
        const entry = state.battle.order.find(({ id }) => id === unit.id);
        if (!entry) return '';
        return `Initiative ${entry.score}${entry.why?.length ? `: ${entry.why.join(', ')}` : ''}`;
    }

    const underFoot = unit => GROUND_NAME[kindAt(unit.x, unit.z)];

    function describeEnemy(unit) {
        const { inf, air, hp } = KINDS[unit.k];
        const strength = inf ? `${alive(unit)} soldiers` : `Strength ${Math.ceil(unit.hp)} of ${hp}`;
        const place = air ? 'flying' : `on ${underFoot(unit)}`;
        const text = [`${strength} · ${place}`, element('br'), initiative(unit)];
        const spotters = state.spottersFor(unit);
        if (spotters.length) text.push(element('br'), `Seen by ${listNames(spotters)}`);
        return { title: titleOf(unit), text };
    }

    /** A unit that the player is placing before the battle. */
    function describePlacing(unit) {
        const [riders] = unit.riders || [];
        const place = unit.men ? coverNote(unit) : ` · on ${underFoot(unit)}`;
        return {
            title: titleOf(unit),
            text: [
                bold('Tap the yellow area to place it.'),
                element('br'),
                `Now ${flankers(state.battle, PLAYER).includes(unit) ? 'on the flank' : 'at the rear'}${KINDS[unit.k].air ? '' : place}`,
                riders && ` · carries ${alive(riders)} soldiers`,
            ],
        };
    }

    function describeUnit(unit) {
        const { battle } = state;
        const { inf, hp, high, drones } = KINDS[unit.k];
        const drone = droneOf(battle, unit);
        if (drone) return { title: titleOf(unit), text: [bold(`Flying the ${nameOf(drone)}.`), ' Tap the drone to steer it. The team can do nothing else until it is gone or back.'] };
        if (!isActive(battle, unit)) {
            const hasActed = battle.order.findIndex(({ id }) => id === unit.id) < battle.at;
            const when = hasActed ? 'Has acted this round.' : 'Acts later this round.';
            return { title: titleOf(unit), text: [bold(when), element('br'), initiative(unit)] };
        }
        const strength = inf ? `${alive(unit)} soldiers` : `strength ${Math.ceil(unit.hp)}/${hp}`;
        const cover = inf ? coverNote(unit) : coverOf(battle, unit) ? ' · in cover' : '';
        const [riders] = unit.riders || [];
        return {
            title: titleOf(unit),
            text: [
                bold(`${Math.round(unit.left)} m`),
                ` of ${moveOf(unit)} m left · ${strength}${cover}`,
                drones && bold(` · ${unit.drones} of ${drones.n} drones`),
                riders && bold(` · carries ${alive(riders)} soldiers`),
                element('br'),
                high ? 'Unarmed. Finds targets, and your artillery lands closer to what it watches.' : [talentOf(unit), initiative(unit)].filter(Boolean).join(' · '),
            ],
        };
    }

    /** " · 4 in cover", for the men of a squad where they stand, or would stand. */
    function coverNote(unit, spots = unit.men.filter(man => man.hp > 0).map(man => spotOf(unit, man))) {
        const covered = spots.filter(({ x, z }) => manCover(x, z)).length;
        if (!covered) return ' · in the open';
        return covered === spots.length ? ' · all in cover' : ` · ${covered} in cover`;
    }

    function describeForming(unit, { shape, face }) {
        const spots = previewSquad(state.battle, unit, unit.x, unit.z, shape, face);
        return {
            title: SHAPES[shape].n,
            text: [`${SHAPES[shape].tip}${state.battle.setup ? '' : ` Costs ${FORM_COST} m`}${coverNote(unit, spots)}. `, bold('Tap the map to face that way.')],
            confirm: 'Form up',
        };
    }

    function describeBoarding(unit, carrier) {
        if (!carrier) return { title: 'Board a vehicle', text: ['Tap one of your vehicles.'] };
        const metres = Math.round(gap(unit, carrier));
        const walk = Math.max(0, metres - BOARD_RANGE);
        const isNear = state.battle.setup || walk + BOARD_COST <= unit.left;
        return {
            title: `Board ${nameOf(carrier)}`,
            text: [
                isNear
                    ? `${state.battle.setup ? '' : `${metres} m away. `}Safe from rifles inside, but if the vehicle is destroyed only about half get out.`
                    : `${metres} m away: too far for this turn. The squad walks towards it.`,
            ],
            confirm: isNear ? 'Board' : 'Go there',
        };
    }

    function describeUnloading(carrier, spot) {
        const [squad] = carrier.riders;
        if (!spot) return { title: 'Let the squad out', text: ['Tap a spot inside the ring.'] };
        return {
            title: 'Let the squad out',
            text: [`${alive(squad)} soldiers${coverNote(squad, previewSquad(state.battle, squad, spot.x, spot.z))}`],
            confirm: 'Get out',
        };
    }

    function describeMove(unit, plan) {
        const { shape } = state.choice;
        const place = unit.men
            ? coverNote(unit, previewSquad(state.battle, unit, plan.x, plan.z, shape))
            : KINDS[unit.k].air
              ? ' · ends in the air'
              : ` · ends on ${GROUND_NAME[kindAt(plan.x, plan.z)]}`;
        const left = bold(`${Math.round(unit.left - plan.cost)} m`);
        return {
            title: `Move ${Math.round(plan.cost)} m`,
            text: ['Leaves ', left, place],
            confirm: 'Move',
        };
    }

    function describeWeapon(weapon) {
        const canAimAtGround = weapon.area || weapon.clouds;
        const hint = weapon.throwTo
            ? 'Tap the direction.'
            : canAimAtGround
              ? 'Tap an enemy or the ground.'
              : 'Tap an enemy.';
        return { title: weapon.n, text: [`${weapon.tip} `, bold(hint)] };
    }

    function blastVictim({ t: unit, n }) {
        return `${shortNameOf(unit)} ${unit.men ? `~${n.toFixed(1)} soldiers` : `−${n}`}`;
    }

    /** What the shot would do, as the parts of one line. */
    function expectations(weapon, target, cast) {
        const { p, dmg, plate, shots, men, foes, own, inView, guarded } = cast;
        const parts = [];
        if (p) parts.push(bold(`${Math.round(p * 100)}% to hit`));
        if (dmg && dmg <= BOUNCE_DAMAGE) parts.push(warning(`likely to bounce off the ${plate}`));
        else if (dmg)
            parts.push([bold(`${shots > 1 ? `${shots} × ` : ''}${dmg}`), ` damage to the ${plate}`]);
        if (men) parts.push(['about ', bold(men.toFixed(1)), ` of ${alive(target)} soldiers`]);
        if (inView && inView < alive(target)) parts.push(`only ${inView} in view`);
        const corrector = cast.corrector && state.unitBy(cast.corrector);
        if (weapon.scatter > 10 && !target.k) parts.push(`lands within ${corrector ? weapon.scatter / 2 : weapon.scatter} m`);
        if (corrector) parts.push(['corrected by ', bold(nameOf(corrector))]);
        if (guarded) parts.push(warning('covered by air defence'));
        const alsoHit = foes.filter(foe => !(foe.t === target && dmg));
        if (alsoHit.length) parts.push(`blast: ${alsoHit.map(blastVictim).join(', ')}`);
        if (own.length) parts.push(warning(`also hits your own ${own.map(({ t }) => nameOf(t)).join(', ')}`));
        return parts;
    }

    function describeShot(unit, weapon, target) {
        const cast = forecast(state.battle, unit, weapon, target);
        const parts = cast.why ? [warning(cast.why)] : expectations(weapon, target, cast);
        const spotter = cast.spotter && state.unitBy(cast.spotter);
        if (spotter) parts.push(['Spotted by ', bold(nameOf(spotter))]);
        return {
            title: `${weapon.short || weapon.n} → ${target.k ? nameOf(target) : 'this spot'}`,
            text: parts.length ? dotted(parts) : [weapon.tip],
            confirm: cast.why ? null : 'Fire',
        };
    }

    function describeChoice(unit) {
        const { mode, weapon, plan } = state.choice;
        if (mode === Mode.MOVE) return describeMove(unit, plan);
        if (mode === Mode.FORM) return describeForming(unit, state.choice);
        if (mode === Mode.BOARD) return describeBoarding(unit, state.unitBy(state.choice.carrierId));
        if (mode === Mode.UNLOAD) return describeUnloading(unit, state.choice.spot);
        if (state.battle.setup) return describePlacing(unit);
        if (mode !== Mode.AIM) return describeUnit(unit);
        const target = state.target();
        return target ? describeShot(unit, weapon, target) : describeWeapon(weapon);
    }

    function describeSetup() {
        const flank = flankOf(PLAYER);
        const used = flankers(state.battle, PLAYER).length;
        return {
            title: 'Place your units',
            text: flank
                ? [
                      'Tap a unit, then the yellow area. ',
                      bold(`Flank ${used} of ${FLANK_ROOM}`),
                      `: squads or vehicles can start ${flank.n}. The enemy may come from the red ring.`,
                  ]
                : ['Tap a unit, then a spot in the yellow area.'],
        };
    }

    function describeWaiting() {
        if (state.battle.setup) return describeSetup();
        const count = state.ownActiveUnits().length;
        return {
            title: count > 1 ? `${count} of your units can act` : 'Your unit can act',
            text: ['The strip above is the turn order. Tap a bright unit to give it orders.'],
        };
    }

    const infoText = ({ title, text }) =>
        element('div', {}, element('h2', {}, title), text && element('p', {}, text));

    function choiceButton(unit, confirm) {
        if (confirm) return element('button', { class: 'go', id: 'b-do', onclick: onConfirm }, confirm);
        if (state.choice.mode === Mode.AIM || state.choice.mode === Mode.UNLOAD)
            return element('button', { id: 'b-cancel', onclick: onCancel }, 'Cancel');
        const label = ['Full', element('br'), 'card'];
        return element('button', { id: 'b-card', onclick: () => onCard(unit) }, label);
    }

    function renderInfo() {
        const unit = state.selectedUnit();
        const enemy = state.inspectedUnit();
        if (state.battle.side === ENEMY) {
            info.replaceChildren(infoText({ title: 'Enemy is moving' }));
        } else if (state.isBusy() && !unit) {
            info.replaceChildren(infoText({ title: '' }));
        } else if (enemy) {
            const button = element('button', { id: 'b-card', onclick: () => onCard(enemy) }, 'Full card');
            info.replaceChildren(infoText(describeEnemy(enemy)), button);
        } else if (unit) {
            const description = describeChoice(unit);
            info.replaceChildren(infoText(description), choiceButton(unit, description.confirm));
        } else {
            info.replaceChildren(infoText(describeWaiting()));
        }
    }

    // ── Weapons ──

    function icon(path) {
        const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
        const line = document.createElementNS('http://www.w3.org/2000/svg', 'path');
        svg.setAttribute('viewBox', '0 0 24 24');
        line.setAttribute('d', path);
        svg.append(line);
        return svg;
    }

    function weaponButton(unit, weapon) {
        const reason = isActive(state.battle, unit)
            ? whyNoWeapon(state.battle, unit, weapon)
            : 'Not its turn';
        const label = (weapon.short || weapon.n).replace(/ (coaxial|remote gun|roof gun|turret gun)$/, '');
        const attributes = {
            class: weapon.slot,
            'data-w': weapon.id,
            'aria-pressed': String(state.choice.weapon === weapon),
            disabled: Boolean(reason) || state.isBusy(),
            title: weapon.n + (reason ? `: ${reason}` : ''),
        };
        const ammo = weapon.ammo && element('em', {}, unit.ammo[weapon.id] ?? 0);
        return element('button', attributes, icon(WEAPON_ICONS[weapon.icon]), label, ammo);
    }

    function taskButton(task, label, attributes) {
        const { path = task, ...rest } = attributes;
        const isPressed = state.choice.mode === task;
        return element(
            'button',
            { class: 'task', 'data-task': task, 'aria-pressed': String(isPressed), ...rest },
            icon(WEAPON_ICONS[path]),
            label
        );
    }

    /** What a unit can do besides shooting: a squad takes shape or gets into a vehicle, a vehicle lets a squad out. */
    function taskButtons(unit) {
        const { battle } = state;
        const cannotAct = !canOrder(battle, unit) || state.isBusy();
        if (unit.riders?.length) return [taskButton(Mode.UNLOAD, 'Get out', { disabled: cannotAct })];
        if (unit.pilot) {
            const reason = whyNoRecall(battle, unit);
            return [taskButton('recall', 'Fly home', { disabled: cannotAct || Boolean(reason), title: reason })];
        }
        if (!unit.men) return [];
        const buttons = [
            KINDS[unit.k].drones && !battle.setup && launchButton(unit, cannotAct),
            taskButton(Mode.FORM, 'Formation', { path: unit.shape, disabled: cannotAct || unit.left < FORM_COST }),
        ];
        const hasVehicle = battle.units.some(other => other.side === unit.side && seatsOf(other));
        const canBoard = battle.units.some(other => !whyNoBoarding(battle, unit, other));
        if (hasVehicle) buttons.push(taskButton(Mode.BOARD, 'Board', { disabled: cannotAct || !canBoard }));
        return buttons.filter(Boolean);
    }

    function launchButton(unit, cannotAct) {
        const reason = whyNoLaunch(state.battle, unit);
        const button = taskButton('launch', 'Launch drone', { disabled: cannotAct || Boolean(reason), title: reason });
        button.append(element('em', {}, unit.drones));
        return button;
    }

    function shapeButtons(unit) {
        const chosen = state.choice.shape || unit.shape;
        const shapes = Object.entries(SHAPES).map(([shape, { n, tip }]) =>
            element(
                'button',
                { class: 'task', 'data-shape': shape, 'aria-pressed': String(shape === chosen), title: tip },
                icon(WEAPON_ICONS[shape]),
                n
            )
        );
        return [...shapes, taskButton('back', 'Back', {})];
    }

    function renderWeapons() {
        const unit = state.battle.side === PLAYER ? state.selectedUnit() : null;
        const { mode } = state.choice;
        const canFlank = state.battle.setup && flankOf(PLAYER);
        const flankButton = canFlank ? [taskButton('flank', 'Flank or rear', { disabled: state.isBusy() })] : [];
        const isShaping = unit?.men && (mode === Mode.MOVE || mode === Mode.FORM);
        if (!unit) weaponBar.replaceChildren(...flankButton);
        else if (isShaping) weaponBar.replaceChildren(...shapeButtons(unit));
        else
            weaponBar.replaceChildren(
                ...flankButton,
                ...taskButtons(unit),
                ...(state.battle.setup ? [] : KINDS[unit.k].weapons.map(weapon => weaponButton(unit, weapon)))
            );
    }

    function render() {
        renderScore();
        renderStrip();
        renderInfo();
        renderWeapons();
        byId('b-undo').textContent = state.battle.setup ? 'Undo' : 'Undo move';
        byId('b-end').textContent = state.battle.setup ? 'Start battle' : 'End turn';
        byId('b-undo').disabled = !state.canUndo() || state.isBusy();
        byId('b-end').disabled = state.isBusy() || state.phase === Phase.OVER;
    }

    // ── Buttons that stay ──

    const pressedIn = (container, action) =>
        container.addEventListener('click', event => {
            const button = event.target.closest('button');
            if (button && !button.disabled && !state.isBusy()) action(button.dataset);
        });
    pressedIn(strip, ({ id }) => onUnit(Number(id)));
    pressedIn(weaponBar, ({ w, task, shape }) => {
        if (w) onWeapon(w);
        else if (shape) onShape(shape);
        else onTask(task);
    });
    byId('b-undo').addEventListener('click', onUndo);
    byId('b-end').addEventListener('click', onEndTurn);

    return { render };
};
