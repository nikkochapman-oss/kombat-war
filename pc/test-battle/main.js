// The test battle in a browser: a quick view on the PC rules, to find out whether they are fun. The real game is made in
// Unreal and shares nothing with this page but the rules.
/* global Client, Effects, Terrain, useMap, surface, GX, GZ */
(async () => {
    const { byId } = Client;
    const FARTHEST_VIEW = 330; // metres from the camera to the ground
    const SAME_SPOT = 5; // metres within which a second tap means yes
    const settings = { mute: false };
    let isFast = false;

    if (!document.createElement('canvas').getContext('webgl2')) {
        byId('loading').textContent = 'This browser cannot draw in 3D (WebGL 2). Try Chrome, Edge or Safari, up to date.';
        return;
    }

    const loop = Client.createFrameLoop({ draw, onTooSlow: () => stage.lowerDetail() && loop.request() });
    const requestFrame = loop.request;
    const stage = Client.createStage({ canvas: byId('view') });
    const { renderer, scene, viewport } = stage;
    const timeline = Client.createTimeline({ requestFrame });

    let terrain = null;
    let effects = null;
    let labels = null;
    let figures = null;

    let camera = null;
    camera = Client.createCamera({
        viewport,
        timeline,
        nearest: 32,
        farthest: FARTHEST_VIEW,
        onMove(x, y, z, distance) {
            stage.lightAround(x, y, z, distance);
            requestFrame();
        },
    });

    function draw(now, dt) {
        if (!figures) return false;
        let isMoving = timeline.tick(now);
        isMoving = slideByKeys(dt) || isMoving;
        isMoving = camera.step(now) || isMoving;
        isMoving = effects.update(dt, camera.lens) || isMoving;
        isMoving = terrain.update(now / 1000) || isMoving;
        isMoving = figures.step(now / 1000, dt) || isMoving;
        isMoving = camera.stepShake(dt) || isMoving;
        renderer.render(scene, camera.lens);
        return labels.step(now) || isMoving;
    }

    // ── Loading ──

    let rules;
    let operation; // of the campaign, if that has opened this page
    try {
        rules = await window.createRules();
        operation = await window.askForOperation();
        useMap(operation ? rules.ask(operation.line) : 'village');
        terrain = Terrain.create(scene, { quality: Math.min(screen.width, screen.height) < 600 ? 0.6 : 1 });
        terrain.show();
    } catch (error) {
        byId('loading').textContent = `This browser cannot show the battlefield. Try Chrome, Edge or Safari, up to date. (${error.message})`;
        Client.reportError(error);
        return;
    }

    const startLine = mission => (operation ? 'begin' : `start ${mission} ${newSeed()}`);
    let state = rules.ask(startLine('assault'));
    const book = rules.ask('book');
    const SHORT_NAMES = { uaRocket: 'Rocket gunner', fpv: 'FPV on a fibre', uaRadioFpv: 'FPV on radio', ghoul: 'FPV on radio', quad: 'Quadcopter' };
    /** Short enough for a button or a tag. */
    book.nameOf = kind => SHORT_NAMES[kind] || book.kinds[kind].name;
    /** What they call each other. */
    book.firstName = name => name.split(' ')[0];
    /** What the fire that passes close does to somebody, in words. */
    book.moodOf = ({ pressure, pinned }) => (pinned ? 'pinned down' : pressure >= 35 ? 'under pressure' : pressure >= 10 ? 'uneasy' : 'steady');
    /** A weapon by its id, as it is in the hands of this kind of unit: his own, or one that he has taken along. */
    book.weapon = (kind, id) => book.kinds[kind].weapons.find(weapon => weapon.id === id) || book.extras[id];
    terrain.setGoal(book.goal);
    effects = Effects.create(scene);
    const audio = Client.createAudio({ camera, settings });
    const marks = Client.createGroundMarks({ scene, requestFrame });
    const plans = Client.createGroundMarks({ scene, requestFrame }); // cleared with every new preview, the rings are not
    const standing = Client.createGroundMarks({ scene, requestFrame });
    labels = Client.createLabels({ layer: byId('tags'), camera, requestFrame });
    figures = Client.createFigures({ scene, camera, labels, marks, effects, book, requestFrame });
    const aiming = Client.createAiming({ rules, book, scene, marks: plans, standing, labels, figures, requestFrame });
    const playback = Client.createPlayback({ timeline, camera, effects, audio, labels, figures, terrain, book, requestFrame, pace: () => (isFast ? 0.45 : 1) });
    const radio = Client.createRadio({ layer: byId('radio') });
    const ui = Client.createScreen({ book, ask: rules.ask, onSelect: choose, onEnd: endTurn, onStart: start, operation, onBreakOff: () => give('retreat'), onLeave: () => operation.close(state.over && rules.ask('result')) });
    const panel = Client.createPanel({ book, onAction: act });

    function newSeed() {
        return Number(new URLSearchParams(location.search).get('seed')) || Math.floor(Math.random() * 2 ** 31);
    }

    // ── What the player is doing ──

    let isRunning = false;
    let isBusy = false;
    let isReminded = false; // that the allies wait for a call
    let selected = 0; // id of a unit
    let mode = { kind: 'move' }; // what the next tap on the field means
    let plan = null; // { order, why, at } of the preview on the ground
    let isMouse = false;

    const unitOf = id => state.units.find(unit => unit.id === id);
    const isMine = unit => unit.side === 0 && !unit.allied;
    const current = () => unitOf(selected);
    const weaponOf = (unit, id) => book.weapon(unit.kind, id);
    const { firstName } = book;

    const HINTS = {
        move: 'Choose a spot to go to, or an enemy to fire at.',
        sector: 'Choose the direction to cover.',
        final: 'Choose where the line runs.',
        suppress: 'Choose the ground to keep under fire.',
        call: 'Choose a place for your allies.',
        radio: 'Choose what to call for.',
    };

    function hintFor() {
        const unit = current();
        if (mode.kind === 'call') return HINTS.call;
        if (mode.kind === 'confirm') return `${mode.names} could be hit. They will get down first.`;
        if (!unit) return 'Choose one of your people.';
        if (unit.wild) return `${firstName(unit.name)} is off the leash and listens to nobody. The red line shows the way he will run.`;
        if (mode.kind === 'callfire') return `Choose where it should fall. ${mode.carried ? 'Somebody' : unit.name ? firstName(unit.name) : 'The drone'} has to see the place.`;
        if (mode.kind === 'fire') {
            const weapon = weaponOf(unit, mode.weapon);
            return weapon.arc ? 'Choose where it should land.' : 'Choose a target. The numbers are your chances to hit.';
        }
        if (mode.kind === 'move' && unit.uid && unit.points < 1) return `${firstName(unit.name)} is done for this turn.`;
        if (mode.kind === 'move' && !book.kinds[unit.kind].weapons.length) return 'Choose a spot to fly to.';
        return HINTS[mode.kind];
    }

    /** Puts everything on the screen in line with the state and with what the player is doing. */
    function refresh() {
        plan = null;
        aiming.clear();
        if (selected && !unitOf(selected)) selected = 0;
        const unit = current();
        document.body.classList.toggle('busy', isBusy);
        ui.showRound(state);
        ui.showSky(state);
        ui.showGroup(state, selected);
        // While an order is played out, the rules are already ahead of the picture: ask them nothing.
        if (isBusy) panel.showWho(unit);
        else panel.show(unit, unit && !unit.wild ? rules.ask(`options ${unit.id}`) : null, mode, state, ui.isWaitingForCall(state));
        figures.highlight(selected);
        const canPlan = isRunning && !isBusy && !state.over;
        terrain.setReach(canPlan && unit && !unit.wild && mode.kind === 'move' && unit.left >= 1 ? rules.reachOf(unit.id) : null);
        const weapon = canPlan && unit && mode.kind === 'fire' ? weaponOf(unit, mode.weapon) : null;
        figures.showOdds(weapon ? aiming.oddsFor(unit, weapon, mode.way, state) : undefined);
        aiming.showSectors(state);
        aiming.showStanding(state);
        panel.hint(canPlan ? hintFor() : '', mode.kind === 'confirm');
        fitDock();
        requestFrame();
    }

    /** The light of the hour and the weather. */
    function light() {
        const { ground, ...mood } = Client.lightFor(book.sky);
        stage.setMood(mood);
        scene.getObjectByName('ground').material.color.set(ground);
    }

    function updateLight() {
        terrain.setFog(rules.light(), GX, GZ);
    }

    function fitDock() {
        const dock = byId('dock');
        const height = window.innerHeight - dock.getBoundingClientRect().top;
        if (height === viewport.dock || dock.classList.contains('folded')) return; // the map must not slip away under a finger
        viewport.dock = height;
        camera.apply();
    }

    function choose(unit) {
        if (!unit) return;
        camera.bringIntoView(unit.x, unit.z);
        if (isBusy || !unitOf(unit.id) || !isMine(unit)) return;
        selected = unit.id;
        mode = { kind: 'move' };
        audio.play('select');
        ui.showCard(null);
        refresh();
    }

    function chooseNext() {
        const mine = state.units.filter(isMine);
        const waiting = mine.filter(unit => (unit.uid ? unit.points >= 1 && !unit.flying && !unit.wild : unit.main));
        const list = waiting.length ? waiting : mine;
        const at = list.findIndex(unit => unit.id === selected);
        choose(list[(at + 1) % list.length]);
    }

    /** A button in the dock: either an order that can go at once, or what the next tap on the field will mean. */
    function act(action) {
        if (isBusy || state.over) return;
        if (action.order) {
            give(action.order);
            return;
        }
        const isSame = ['kind', 'weapon', 'way', 'battery', 'isSmoke', 'call'].every(part => mode[part] === action[part]);
        mode = isSame ? { kind: 'move' } : action;
        refresh();
    }

    // ── Previews and taps ──

    /** How to fire the main weapon if the player has not said: a burst if there is time for it, else a snap shot. */
    function firstWay(unit, weapon) {
        const [first] = rules.ask(`options ${unit.id}`).weapons;
        if (!first) return null;
        const { why, modes } = first;
        if (!why) return 'burst';
        const snap = weapon.modes.findIndex(({ id }) => id === 'snap');
        return snap >= 0 && !modes[snap] ? 'snap' : null;
    }

    function planAt(screenX, screenY) {
        const unit = current();
        const at = camera.groundAt(screenX, screenY);
        const foe = figures.pick(screenX, screenY, figure => figure.unit.side === 1)?.unit;
        if (mode.kind === 'call') return at && { ...aiming.call(mode.call, at), at };
        if (!unit || unit.wild || mode.kind === 'radio' || mode.kind === 'confirm') return null;
        const weapon = mode.weapon && weaponOf(unit, mode.weapon);
        const spot = foe || at;
        if (!spot) return null;
        const place = { x: spot.x, z: spot.z };
        if (mode.kind === 'callfire') return { ...aiming.callFire(unit, mode, place), at: place };
        if (mode.kind === 'sector' || mode.kind === 'final') return { ...aiming.sector(unit, weapon, place, mode.kind === 'final'), at: place };
        if (mode.kind === 'suppress') return { ...aiming.suppress(unit, weapon, place), at: place };
        if (mode.kind === 'fire') {
            if (weapon.arc || weapon.smoke) return { ...aiming.fireAtGround(unit, weapon, place), at: place };
            if (foe) return { ...aiming.fireAtUnit(unit, weapon, mode.way, foe), at: place, target: foe.id };
            if (weapon.area) return { ...aiming.fireAtGround(unit, weapon, place), at: place };
            aiming.clear();
            return null;
        }
        if (foe) return null;
        return { ...aiming.move(unit, place, isWatchedFromAbove()), at: place };
    }

    const isWatchedFromAbove = () => state.bearings.length > 0 || state.heard.length > 0;

    const known = new Set(); // ids of the drones that somebody has called out

    /** Somebody calls out a drone that he has not heard before: first one that attacks. */
    function callOutDrones() {
        const fresh = state.heard.filter(({ id }) => !known.has(id));
        const [first] = fresh.sort((a, b) => Number(b.attack) - Number(a.attack));
        for (const { id } of fresh) known.add(id);
        if (!first) return;
        radio.say('battle', first.attack ? 'fpvClose' : 'droneWatching', firstName(first.name), { direction: ui.directionOf(first.face) });
        audio.loop('drone', true);
        setTimeout(() => audio.loop('drone', false), 1500);
    }

    function showPlan(next) {
        plan = next;
        if (next?.order && !isMouse) panel.fold(true); // a finger has to say yes, and should see where
        if (!next) panel.hint(hintFor());
        else panel.hint(next.why || next.words || hintFor(), Boolean(next.why || next.isRisky));
    }

    const isSamePlan = (a, b) => a && b && a.order && b.order && (a.target ? a.target === b.target : !b.target && Math.hypot(a.at.x - b.at.x, a.at.z - b.at.z) < SAME_SPOT);

    function onTap(x, y) {
        ui.showCard(null);
        if (!isRunning || isBusy || state.over) return;
        const figure = figures.pick(x, y);
        const isPlainTap = mode.kind === 'move';
        if (isPlainTap && figure && isMine(figure.unit)) return void choose(figure.unit);
        if (isPlainTap && figure?.unit.side === 1) {
            const unit = current();
            const [weapon] = unit ? book.kinds[unit.kind].weapons : [];
            const way = weapon && !unit.wild && firstWay(unit, weapon);
            if (!way) return void ui.showCard(figure.unit);
            mode = { kind: 'fire', weapon: weapon.id, way };
            refresh();
            return void showPlan(planAt(x, y));
        }
        if (isPlainTap && figure) return void ui.showCard(figure.unit);
        const next = planAt(x, y);
        // With a mouse the preview was already there before the click. A finger has to say yes a second time.
        const isAgreed = next?.order && (isMouse || isSamePlan(plan, next));
        // Go where the first tap said, not a metre beside it.
        const order = isMouse ? next?.order : plan?.order;
        if (isAgreed) return void give(order);
        showPlan(next);
        if (next?.order) panel.hint(`${next.words || ''} Tap there again to do it.`.trim(), next.isRisky);
        if (next?.why) audio.play('denied');
    }

    function onHover(x, y) {
        isMouse = true;
        if (!isRunning || isBusy || state.over) return;
        const figure = figures.pick(x, y);
        ui.showCard(figure?.unit);
        if (mode.kind === 'move' && figure) {
            aiming.clear();
            showPlan(null);
            return;
        }
        if (current() || mode.kind === 'call') showPlan(planAt(x, y));
    }

    function onLongPress(x, y) {
        const figure = figures.pick(x, y);
        if (figure) ui.showCard(figure.unit);
        return Boolean(figure);
    }

    // ── Orders ──

    /** Every line that changes the battle goes through here, so that a battle of the campaign can go on where it was left. */
    function play(line) {
        operation?.keep(line);
        return rules.ask(line);
    }

    async function carryOut(outcome) {
        await playback.play(outcome.events, outcome.state);
        ({ state } = outcome);
        figures.sync(state);
        updateLight();
    }

    /** Own people are close to the place, so the first answer is a question. Nothing has happened yet, and the plan stays on the ground. */
    function askAgain(order, { id, names, allies, carried, battery, x, z }) {
        const inside = [...names.map(firstName), ...(allies ? ['your allies'] : [])];
        const last = inside.pop();
        const call = { kind: 'callfire', battery, carried, isSmoke: false };
        mode = { kind: 'confirm', order: `${order} 1`, names: inside.length ? `${inside.join(', ')} and ${last}` : last, call };
        refresh();
        aiming.callFire(unitOf(id), call, { x, z });
        if (carried) radio.say('battle', 'mortarClose', firstName(unitOf(id).name));
        else radio.say('net', 'dangerClose');
    }

    async function give(order) {
        const outcome = play(`order ${order}`);
        const danger = outcome.events.find(event => event.t === 'dangerclose');
        if (danger) return void askAgain(order, danger);
        if (!outcome.ok) {
            audio.play('denied');
            panel.hint('That is not possible now.', true);
            return;
        }
        audio.play('confirm');
        isBusy = true;
        const before = new Set(state.units.map(unit => unit.id));
        const { distance } = camera.pose;
        const pilot = current()?.pilot;
        refresh();
        if (outcome.events.some(event => event.t === 'firecalled' && !event.carried)) radio.say('net', 'fireComing');
        await carryOut(outcome);
        isBusy = false;
        const drone = order.startsWith('launch') && state.units.find(unit => unit.side === 0 && !before.has(unit.id));
        if (drone) selected = drone.id;
        mode = { kind: 'move' };
        if (pilot && !unitOf(selected)) selected = pilot; // his drone is gone
        refresh();
        if (state.over) return void finish();
        // A long shot has zoomed out to show both ends of it. Come back once the player has seen what it did.
        const unit = current();
        if (unit && camera.pose.distance > distance * 1.15) {
            await timeline.wait(700);
            if (!isBusy && selected === unit.id) camera.lookAt(unit.x, unit.z, { distance });
        }
    }

    /** Lets the computer act until it has nothing more to do. */
    async function letAct(who) {
        for (;;) {
            const outcome = play(who);
            if (!outcome.ok) return;
            await carryOut(outcome);
            ui.showRound(state);
            ui.showGroup(state, selected);
            if (state.over) return;
        }
    }

    async function endTurn() {
        if (!isRunning || isBusy || state.over) return;
        if (ui.isWaitingForCall(state) && !isReminded) {
            isReminded = true;
            audio.play('denied');
            panel.hint('Your allies still wait for your call. Send them with “Allies: push here”, or end the turn again to go on without them.', true);
            return;
        }
        isBusy = true;
        radio.hush();
        const { distance } = camera.pose; // long shots zoom out, so come back to this afterwards
        mode = { kind: 'move' };
        refresh();
        ui.banner('Your allies');
        await letAct('allies');
        if (!state.over) {
            await carryOut(play('order end'));
            audio.play('turn');
            await letEnemyAct();
        }
        beginTurn(distance);
    }

    async function letEnemyAct() {
        ui.banner('The enemy', true);
        await timeline.wait(500);
        await letAct('enemy');
        // The rules pass over the enemy while he has nobody on the field, and then it is the player's turn already.
        if (!state.over && state.side === 1) await carryOut(play('order end'));
    }

    function beginTurn(distance) {
        ui.banner('');
        isBusy = false;
        if (state.over) {
            refresh();
            finish();
            return;
        }
        audio.play('turn');
        if (!unitOf(selected)) selected = state.units.find(isMine)?.id || 0;
        ui.banner(`Round ${state.turn}`);
        setTimeout(() => ui.banner(''), 1400);
        const unit = current();
        if (unit) camera.lookAt(unit.x, unit.z, { distance });
        refresh();
        callOutDrones();
    }

    /** The player left in the middle of it. If that was while the enemy moved, he goes on first. */
    async function goOn() {
        if (state.over) return void finish();
        if (state.side === 0) return;
        isBusy = true;
        refresh();
        await letEnemyAct();
        beginTurn(camera.pose.distance);
    }

    async function finish() {
        terrain.setReach(null);
        await timeline.wait(900);
        audio.play(state.over.won ? 'win' : 'lose');
        ui.showEnd(state);
    }

    function start(mission) {
        timeline.reset();
        audio.unlock();
        audio.startAmbience();
        state = rules.ask(startLine(mission));
        Object.assign(book, rules.ask('book')); // the goal and the people are others
        const isGoingOn = Boolean(operation?.played.length);
        if (isGoingOn) {
            for (const line of operation.played) rules.ask(line);
            state = rules.ask('state');
        }
        light();
        terrain.setGoal(book.goal);
        effects.clearAll();
        terrain.clearScars();
        figures.clear();
        figures.sync(state);
        updateLight();
        ui.closeSheet();
        ui.banner('');
        radio.hush();
        byId('hud').hidden = false;
        isRunning = true;
        isBusy = false;
        mode = { kind: 'move' };
        selected = state.units.find(isMine)?.id || 0;
        refresh();
        // Look towards the enemy: north in the defence, east in the assault.
        camera.pose.yaw = state.mission === 'assault' && !operation ? 1.2 : 0;
        if (selected) showGroup();
        isReminded = false;
        known.clear();
        if (isGoingOn) return void goOn();
        if (ui.isWaitingForCall(state)) radio.say('net', 'alliesWaiting');
    }

    /** Looks at the whole group, from as near as it fits between the panels. */
    function showGroup() {
        const people = state.units.filter(isMine);
        const list = byId('group').getBoundingClientRect();
        const isPhone = viewport.width <= 760; // as in style.css
        const margin = { left: isPhone ? 30 : list.right + 45, right: 45, top: isPhone ? list.bottom + 50 : 110, bottom: 30 };
        const middle = part => people.reduce((sum, unit) => sum + unit[part], 0) / people.length;
        const isSeen = ({ x, z }) => camera.isInView(x, surface(x, z), z, margin);
        Object.assign(camera.pose, { x: middle('x'), z: middle('z'), distance: viewport.width < 600 ? 110 : 85 });
        for (; camera.pose.distance < FARTHEST_VIEW; camera.pose.distance += 8) {
            camera.apply();
            centre(people, margin);
            if (people.every(isSeen)) break;
        }
        requestFrame();
    }

    /** Slides the view until the people stand in the middle of what the panels leave free. */
    function centre(people, { left, right, top, bottom }) {
        const places = people.map(({ x, z }) => ({ ...camera.project(x, surface(x, z), z) }));
        const middle = part => (Math.min(...places.map(at => at[part])) + Math.max(...places.map(at => at[part]))) / 2;
        const from = camera.groundAt(middle('x'), middle('y'));
        const to = camera.groundAt((left + viewport.width - right) / 2, (top + viewport.height - viewport.dock - bottom) / 2);
        if (!from || !to) return;
        camera.pose.x += from.x - to.x;
        camera.pose.z += from.z - to.z;
        camera.apply();
    }

    // ── Input ──

    Client.createInput({
        canvas: byId('view'),
        camera,
        onTouched() {
            audio.unlock();
            loop.wake();
        },
        onTap,
        onLongPress,
        onHover,
        onHoverEnd() {
            isMouse = false;
            if (isBusy || !isRunning) return;
            ui.showCard(null);
        },
        onViewSettled() {},
    });

    const held = new Set();
    function slideByKeys(dt) {
        const right = Number(held.has('KeyD') || held.has('ArrowRight')) - Number(held.has('KeyA') || held.has('ArrowLeft'));
        const down = Number(held.has('KeyS') || held.has('ArrowDown')) - Number(held.has('KeyW') || held.has('ArrowUp'));
        if (!right && !down) return false;
        const speed = camera.pose.distance * 0.7 * dt;
        camera.stopGlide();
        camera.slide(right * speed, down * speed);
        return true;
    }

    const KEYS = {
        KeyQ: () => camera.turn(-Math.PI / 4),
        KeyE: () => camera.turn(Math.PI / 4),
        Tab: chooseNext,
        Enter: endTurn,
        Escape() {
            mode = { kind: 'move' };
            if (!isBusy) refresh();
        },
    };
    window.addEventListener('keydown', event => {
        if (!byId('sheet').hidden || event.ctrlKey || event.metaKey) return;
        held.add(event.code);
        loop.wake();
        requestFrame();
        if (!KEYS[event.code] || event.repeat) return;
        event.preventDefault();
        KEYS[event.code]();
    });
    window.addEventListener('keyup', event => held.delete(event.code));
    window.addEventListener('blur', () => held.clear());

    byId('fast').addEventListener('click', event => {
        isFast = !isFast;
        event.currentTarget.setAttribute('aria-pressed', isFast);
    });
    byId('sound').addEventListener('click', event => {
        settings.mute = !settings.mute;
        event.currentTarget.setAttribute('aria-pressed', !settings.mute);
        audio.applyMute();
    });

    function resize() {
        if (!stage.resize()) return;
        fitDock();
        camera.apply();
        renderer.render(scene, camera.lens);
    }
    new ResizeObserver(resize).observe(byId('view'));
    resize();

    light();
    figures.sync(state);
    updateLight();
    Object.assign(camera.pose, { x: book.goal.x, z: book.goal.z + 60, distance: 190 });
    camera.apply();
    ui.showBriefing();

    // For the test in smoke.py.
    window.TestBattle = { rules, camera, figures, area: book.area, get state() { return state; }, get isBusy() { return isBusy; }, endTurn, choose, give, unitOf };
})();
