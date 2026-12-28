// The test battle in a browser: a quick view on the PC rules, to find out whether they are fun. The real game is made in
// Unreal and shares nothing with this page but the rules.
/* global Client, Effects, Terrain, useMap, GX, GZ */
(async () => {
    const { byId } = Client;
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
        farthest: 330,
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
        stage.setMood({ sky: 0xb9c9c4 });
    } catch (error) {
        byId('loading').textContent = `This browser cannot show the battlefield. Try Chrome, Edge or Safari, up to date. (${error.message})`;
        Client.reportError(error);
        return;
    }

    const startLine = mission => (operation ? 'begin' : `start ${mission} ${newSeed()}`);
    let state = rules.ask(startLine('assault'));
    const book = rules.ask('book');
    terrain.setGoal(book.goal);
    effects = Effects.create(scene);
    const audio = Client.createAudio({ camera, settings });
    const marks = Client.createGroundMarks({ scene, requestFrame });
    const plans = Client.createGroundMarks({ scene, requestFrame }); // cleared with every new preview, the rings are not
    const standing = Client.createGroundMarks({ scene, requestFrame });
    labels = Client.createLabels({ layer: byId('tags'), camera, requestFrame });
    figures = Client.createFigures({ scene, camera, labels, marks, effects, book, requestFrame });
    const aiming = Client.createAiming({ rules, scene, marks: plans, standing, labels, figures, requestFrame });
    const playback = Client.createPlayback({ timeline, camera, effects, audio, labels, figures, terrain, book, requestFrame, pace: () => (isFast ? 0.45 : 1) });
    const ui = Client.createScreen({ book, onSelect: choose, onAction: act, onCall: call, onEnd: endTurn, onStart: start, operation, onBreakOff: () => give('retreat'), onLeave: () => operation.close(state.over && rules.ask('result')) });

    function newSeed() {
        return Number(new URLSearchParams(location.search).get('seed')) || Math.floor(Math.random() * 2 ** 31);
    }

    // ── What the player is doing ──

    let isRunning = false;
    let isBusy = false;
    let selected = 0; // id of a unit
    let mode = { kind: 'move' }; // what the next tap on the field means
    let plan = null; // { order, why, at } of the preview on the ground
    let isMouse = false;

    const unitOf = id => state.units.find(unit => unit.id === id);
    const isMine = unit => unit.side === 0 && !unit.allied;
    const current = () => unitOf(selected);
    const weaponOf = (unit, id) => book.kinds[unit.kind].weapons.find(weapon => weapon.id === id);

    const HINTS = {
        move: 'Choose a spot to go to, or an enemy to fire at.',
        sector: 'Choose the direction to cover.',
        final: 'Choose where the line runs.',
        suppress: 'Choose the ground to keep under fire.',
        call: 'Choose a place for your allies.',
    };

    function hintFor() {
        const unit = current();
        if (mode.kind === 'call') return HINTS.call;
        if (!unit) return 'Choose one of your people.';
        if (unit.wild) return `${unit.name.split(' ')[0]} is off the leash and listens to nobody. The red line shows the way he will run.`;
        if (mode.kind === 'fire') {
            const weapon = weaponOf(unit, mode.weapon);
            return weapon.arc ? 'Choose where it should land.' : 'Choose a target. The numbers are your chances to hit.';
        }
        if (mode.kind === 'move' && unit.uid && unit.points < 1) return `${unit.name.split(' ')[0]} is done for this turn.`;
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
        ui.showGroup(state, selected);
        ui.showWho(unit);
        // While an order is played out, the rules are already ahead of the picture: ask them nothing.
        if (!isBusy) ui.showActions(unit?.wild ? null : unit, unit ? rules.ask(`options ${unit.id}`) : null, mode);
        ui.showCalls(mode, state);
        figures.highlight(selected);
        const canPlan = isRunning && !isBusy && !state.over;
        terrain.setReach(canPlan && unit && !unit.wild && mode.kind === 'move' && unit.left >= 1 ? rules.reachOf(unit.id) : null);
        const weapon = canPlan && unit && mode.kind === 'fire' ? weaponOf(unit, mode.weapon) : null;
        figures.showOdds(weapon ? aiming.oddsFor(unit, weapon, mode.way, state) : undefined);
        aiming.showSectors(state);
        aiming.showStanding(state);
        ui.hint(canPlan ? hintFor() : '');
        fitDock();
        requestFrame();
    }

    function updateLight() {
        terrain.setFog(rules.light(), GX, GZ);
    }

    function fitDock() {
        const height = window.innerHeight - byId('dock').getBoundingClientRect().top;
        if (height === viewport.dock) return;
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
        const isSame = mode.kind === action.kind && mode.weapon === action.weapon && mode.way === action.way;
        mode = isSame ? { kind: 'move' } : action;
        refresh();
    }

    function call(kind) {
        if (isBusy || state.over) return;
        mode = mode.kind === 'call' && mode.call === kind ? { kind: 'move' } : { kind: 'call', call: kind };
        refresh();
    }

    // ── Previews and taps ──

    /** How to fire the main weapon if the player has not said: a burst if there is time for it, else a snap shot. */
    function firstWay(unit, weapon) {
        const [{ why, modes }] = rules.ask(`options ${unit.id}`).weapons;
        if (!why) return 'burst';
        const snap = weapon.modes.findIndex(({ id }) => id === 'snap');
        return snap >= 0 && !modes[snap] ? 'snap' : null;
    }

    function planAt(screenX, screenY) {
        const unit = current();
        const at = camera.groundAt(screenX, screenY);
        const foe = figures.pick(screenX, screenY, figure => figure.unit.side === 1)?.unit;
        if (mode.kind === 'call') return at && { ...aiming.call(mode.call, at), at };
        if (!unit || unit.wild) return null;
        const weapon = mode.weapon && weaponOf(unit, mode.weapon);
        const spot = foe || at;
        if (!spot) return null;
        const place = { x: spot.x, z: spot.z };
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
        return { ...aiming.move(unit, place), at: place };
    }

    function showPlan(next) {
        plan = next;
        if (!next) ui.hint(hintFor());
        else ui.hint(next.why || next.words || hintFor(), Boolean(next.why || next.isRisky));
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
        if (next?.order) ui.hint(`${next.words || ''} Tap there again to do it.`.trim(), next.isRisky);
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

    async function carryOut(outcome) {
        await playback.play(outcome.events, outcome.state);
        ({ state } = outcome);
        figures.sync(state);
        updateLight();
    }

    async function give(order) {
        const outcome = rules.ask(`order ${order}`);
        if (!outcome.ok) {
            audio.play('denied');
            ui.hint('That is not possible now.', true);
            return;
        }
        audio.play('confirm');
        isBusy = true;
        const before = new Set(state.units.map(unit => unit.id));
        const { distance } = camera.pose;
        const pilot = current()?.pilot;
        refresh();
        await carryOut(outcome);
        isBusy = false;
        const drone = order.startsWith('launch') && state.units.find(unit => unit.side === 0 && !before.has(unit.id));
        if (drone) selected = drone.id;
        mode = { kind: 'move' };
        if (pilot && !unitOf(selected)) selected = pilot;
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
            const outcome = rules.ask(who);
            if (!outcome.ok) return;
            await carryOut(outcome);
            ui.showRound(state);
            ui.showGroup(state, selected);
            if (state.over) return;
        }
    }

    async function endTurn() {
        if (!isRunning || isBusy || state.over) return;
        isBusy = true;
        const { distance } = camera.pose; // long shots zoom out, so come back to this afterwards
        mode = { kind: 'move' };
        refresh();
        ui.banner('Your allies');
        await letAct('allies');
        if (!state.over) {
            await carryOut(rules.ask('order end'));
            audio.play('turn');
            ui.banner('The enemy', true);
            await timeline.wait(500);
            await letAct('enemy');
            // The rules pass over the enemy while he has nobody on the field, and then it is the player's turn already.
            if (!state.over && state.side === 1) await carryOut(rules.ask('order end'));
        }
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
        terrain.setGoal(book.goal);
        effects.clearAll();
        terrain.clearScars();
        figures.clear();
        figures.sync(state);
        updateLight();
        ui.closeSheet();
        ui.banner('');
        byId('hud').hidden = false;
        isRunning = true;
        isBusy = false;
        mode = { kind: 'move' };
        selected = state.units.find(unit => unit.uid === 1).id;
        refresh();
        // Look towards the enemy: north in the defence, east in the assault.
        camera.pose.yaw = state.mission === 'assault' && !operation ? 1.2 : 0;
        const { x, z } = current();
        camera.lookAt(x + 15 * Math.sin(camera.pose.yaw), z - 15 * Math.cos(camera.pose.yaw), { distance: viewport.width < 600 ? 130 : 105, ms: 900 });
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

    figures.sync(state);
    updateLight();
    Object.assign(camera.pose, { x: book.goal.x, z: book.goal.z + 60, distance: 190 });
    camera.apply();
    ui.showBriefing();

    // For the test in smoke.py.
    window.TestBattle = { rules, camera, figures, area: book.area, get state() { return state; }, get isBusy() { return isBusy; }, endTurn, choose, give, unitOf };
})();
