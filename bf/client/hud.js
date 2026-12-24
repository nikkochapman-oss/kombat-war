// The panels: score at the top; turn order, the picked unit and its weapons in the dock at the bottom.
// render() rebuilds them from the game state. It runs after each step of play, never per frame.
/* global Client, KINDS, GOAL_WIN, GROUND_NAME, alive, coverOf, forecast, health, isActive, kindAt, seen, whyNoWeapon */
Client.createHud = ({
    state,
    thumbnail,
    onUnit,
    onWeapon,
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
        smoke: 'M7 18a4 4 0 0 1-.5-8A5 5 0 0 1 16 8.5 4.5 4.5 0 0 1 17 18z',
    };

    const strip = byId('team');
    const info = byId('info');
    const weaponBar = byId('bar');
    let stripGroup = ''; // the group that the strip was last scrolled to

    const bold = text => element('b', {}, text);
    const warning = text => element('span', { class: 'bad' }, text);
    const nameOf = unit => KINDS[unit.k].info.name;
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
        const { sides, hold, turn } = state.battle;
        for (const side of [PLAYER, ENEMY]) {
            byId(`s${side}`).replaceChildren(
                element('b', { class: sides[side] }, Client.FACTIONS[sides[side]].name),
                element('div', { class: `pips ${sides[side]}` }, pips(GOAL_WIN, hold[side]))
            );
        }
        byId('turn').textContent = `Turn ${turn}`;
    }

    // ── Turn order ──

    function stripButton(entry, index) {
        const { battle, choice } = state;
        const unit = state.unitBy(entry.id);
        if (!unit) return null;
        const isTurn = isActive(battle, unit);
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

    function renderStrip() {
        const { order, turn, at } = state.battle;
        strip.replaceChildren(...order.map(stripButton).filter(Boolean));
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
        return { title: nameOf(unit), text };
    }

    function describeUnit(unit) {
        const { battle } = state;
        const { inf, move, hp } = KINDS[unit.k];
        if (!isActive(battle, unit)) {
            const hasActed = battle.order.findIndex(({ id }) => id === unit.id) < battle.at;
            const when = hasActed ? 'Has acted this round.' : 'Acts later this round.';
            return { title: nameOf(unit), text: [bold(when), element('br'), initiative(unit)] };
        }
        const strength = inf ? `${alive(unit)} soldiers` : `strength ${Math.ceil(unit.hp)}/${hp}`;
        const cover = coverOf(battle, unit) ? ' · in cover' : '';
        return {
            title: nameOf(unit),
            text: [
                bold(`${Math.round(unit.left)} m`),
                ` of ${move} m left · ${strength}${cover}`,
                element('br'),
                initiative(unit),
            ],
        };
    }

    function describeMove(unit, plan) {
        const place = KINDS[unit.k].air ? 'in the air' : `on ${GROUND_NAME[kindAt(plan.x, plan.z)]}`;
        const left = bold(`${Math.round(unit.left - plan.cost)} m`);
        return {
            title: `Move ${Math.round(plan.cost)} m`,
            text: ['Leaves ', left, ` · ends ${place}`],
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
        const { p, dmg, plate, shots, men, foes, own } = cast;
        const parts = [];
        if (p) parts.push(bold(`${Math.round(p * 100)}% to hit`));
        if (dmg && dmg <= BOUNCE_DAMAGE) parts.push(warning(`likely to bounce off the ${plate}`));
        else if (dmg)
            parts.push([bold(`${shots > 1 ? `${shots} × ` : ''}${dmg}`), ` damage to the ${plate}`]);
        if (men) parts.push(['about ', bold(men.toFixed(1)), ` of ${alive(target)} soldiers`]);
        if (weapon.scatter > 10 && !target.k) parts.push(`lands within ${weapon.scatter} m`);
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
        if (mode !== Mode.AIM) return describeUnit(unit);
        const target = state.target();
        return target ? describeShot(unit, weapon, target) : describeWeapon(weapon);
    }

    function describeWaiting() {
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
        if (state.choice.mode === Mode.AIM)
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

    function renderWeapons() {
        const unit = state.battle.side === PLAYER ? state.selectedUnit() : null;
        weaponBar.replaceChildren(
            ...(unit ? KINDS[unit.k].weapons.map(weapon => weaponButton(unit, weapon)) : [])
        );
    }

    function render() {
        renderScore();
        renderStrip();
        renderInfo();
        renderWeapons();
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
    pressedIn(weaponBar, ({ w }) => onWeapon(w));
    byId('b-undo').addEventListener('click', onUndo);
    byId('b-end').addEventListener('click', onEndTurn);

    return { render };
};
