// Builds every part of the client, connects them and starts the game. This is the only file that knows them all.
/* global Client, Effects, Terrain */
(() => {
    const { byId } = Client;

    /** A small screen with little memory gets half the detail in the ground. */
    const isWeakPhone = () =>
        Math.min(screen.width, screen.height) < 600 && (navigator.deviceMemory || 4) < 4;

    /** Everything that is drawn on the canvas, and the loop that draws it. */
    function createPicture() {
        const loop = Client.createFrameLoop({ draw, onTooSlow: lowerDetail });
        const requestFrame = loop.request;
        const stage = Client.createStage({ canvas: byId('view') });
        const { renderer, scene, viewport } = stage;
        const timeline = Client.createTimeline({ requestFrame });
        const camera = Client.createCamera({ viewport, timeline, onMove: followCamera });
        const terrain = Terrain.create(scene, { quality: isWeakPhone() ? 0.5 : 1 });
        const effects = Effects.create(scene);
        const marks = Client.createGroundMarks({ scene, requestFrame });
        const labels = Client.createLabels({ layer: byId('tags'), camera, requestFrame });
        const views = Client.createUnitViews({ scene, camera, labels, marks, effects, requestFrame });
        const fog = Client.createFogOfWar({ terrain });

        /** Moves everything on and draws one frame. Returns true while something still moves. */
        function draw(now, dt) {
            const seconds = now / 1000;
            let isMoving = timeline.tick(now);
            isMoving = camera.step(now) || isMoving;
            isMoving = effects.update(dt, camera.lens) || isMoving;
            isMoving = terrain.update(seconds, camera.lens) || isMoving;
            isMoving = views.step(seconds, dt) || isMoving;
            isMoving = camera.stepShake(dt) || isMoving;
            renderer.render(scene, camera.lens);
            return labels.step(now) || isMoving;
        }

        function followCamera(x, y, z, distance) {
            stage.lightAround(x, y, z, distance);
            requestFrame();
        }

        function lowerDetail() {
            if (stage.lowerDetail()) requestFrame();
        }

        /** Fits the picture to the canvas after the window changed. */
        function resize() {
            if (!stage.resize()) return;
            camera.apply();
            renderer.render(scene, camera.lens); // now, since a resized canvas is blank until it is drawn
        }

        /** Keeps the middle of the view clear of the dock, whose height changes with its text. */
        function makeRoomFor(dockHeight) {
            if (dockHeight === viewport.dock) return;
            viewport.dock = dockHeight;
            camera.apply();
        }

        stage.resize();
        camera.apply();
        renderer.domElement.addEventListener('webglcontextrestored', requestFrame);
        return {
            loop,
            renderer,
            viewport,
            timeline,
            camera,
            terrain,
            effects,
            marks,
            labels,
            views,
            fog,
            resize,
            makeRoomFor,
            setMood: stage.setMood,
        };
    }

    function start() {
        const dock = byId('dock');
        const storage = Client.createStorage();
        const settings = storage.loadSettings();
        const state = Client.createGameState();
        const picture = createPicture();
        const { camera, views, loop, renderer } = picture;

        const overlays = Client.createOverlays({ ...picture, state });
        const audio = Client.createAudio({ camera, settings });
        const banner = Client.createBanner(picture);
        const gunfire = Client.createGunfire({ ...picture, audio });
        const playback = Client.createPlayback({ ...picture, audio, gunfire });
        const thumbnail = Client.createThumbnails({ renderer });
        const cards = Client.createCards({ thumbnail });

        const turns = Client.createTurns({
            ...picture,
            state,
            storage,
            audio,
            playback,
            banner,
            refresh,
            onOver: battle => battles.showResult(battle),
        });
        const orders = Client.createOrders({ ...picture, state, audio, turns, refresh });
        const menu = Client.createMenu({
            settings,
            state,
            onStart: () => battles.startNew(),
            onCampaign: () => battles.resumeCampaign(),
            onRetreat: () => battles.retreat(),
            getProgress: () => headquarters.progress(),
            onSettingsChanged() {
                audio.unlock();
                audio.applyMute();
                audio.startAmbience();
                storage.saveSettings(settings);
            },
        });
        const headquarters = Client.createHeadquarters({
            storage,
            thumbnail,
            audio,
            onMarch: battle => battles.startCampaignBattle(battle),
            onMenu: () => menu.open(),
            onCard: (kind, members) => cards.open(kind, null, null, { isOverPage: true, members }),
        });
        const battles = Client.createBattles({
            state,
            storage,
            settings,
            picture,
            audio,
            banner,
            turns,
            menu,
            headquarters,
            refresh,
        });
        const hud = Client.createHud({
            state,
            thumbnail,
            onUnit: orders.pickFromStrip,
            onWeapon: orders.pickWeapon,
            onTask: orders.pickTask,
            onShape: orders.pickShape,
            onConfirm: orders.confirm,
            onCancel: orders.goBack,
            onCard: unit => cards.open(unit.k, state.battle, unit),
            onUndo: orders.undoMove,
            onEndTurn: () => state.takesOrders() && turns.goOn(),
        });

        /** Shows a change of the game state in the panels and on the ground. */
        function refresh() {
            if (state.isBusy()) cards.hideHover(); // it would go stale, and nothing would close it
            views.highlight(state.selectedUnit()?.id);
            hud.render();
            overlays.draw();
            picture.makeRoomFor(dock.offsetHeight);
        }

        // ── Controls ──

        /** Returns true if there was a unit to show. */
        function openCardAt(screenX, screenY) {
            const view = views.pick(screenX, screenY);
            if (view) cards.open(view.kind, state.battle, state.unitBy(view.id));
            return Boolean(view);
        }

        function hoverAt(screenX, screenY) {
            const view = state.isBusy() ? null : views.pick(screenX, screenY);
            const unit = view && state.unitBy(view.id);
            if (unit) cards.showHover(unit.k, state.battle, unit);
            else cards.hideHover();
        }

        Client.createInput({
            canvas: renderer.domElement,
            camera,
            onTouched() {
                audio.startAmbience();
                loop.wake();
            },
            onTap: orders.tapAt,
            onLongPress: openCardAt,
            onHover: hoverAt,
            onHoverEnd: cards.hideHover,
            onViewSettled: overlays.draw, // line widths depend on the zoom
        });
        Client.createKeyboard({
            camera,
            onTouched: loop.wake,
            onWeaponNumber: number => byId('bar').querySelectorAll('[data-w]')[number - 1]?.click(),
            onConfirm: orders.confirm,
            onBack: orders.goBack,
        });
        byId('b-left').addEventListener('click', () => camera.turn(Math.PI / 4));
        byId('b-goal').addEventListener('click', () => {
            const { x, z } = state.battle.goal;
            camera.lookAt(x, z, { distance: 300 });
        });
        byId('b-menu').addEventListener('click', () => menu.open());
        // A phone opens its speaker when a finger lifts, a PC when a button or key goes down. Every press counts, on the
        // map and on the buttons, because the sound has to start afresh after the page was in the background.
        for (const type of ['pointerdown', 'pointerup', 'touchend', 'click', 'keydown']) {
            document.addEventListener(type, audio.unlock, { capture: true, passive: true });
        }
        for (const type of ['pointerdown', 'pointermove']) {
            document.addEventListener(type, loop.wake, { capture: true, passive: true });
        }

        // The canvas also changes size when a phone settles after turning, the dock when the web fonts arrive.
        new ResizeObserver(picture.resize).observe(renderer.domElement);
        new ResizeObserver(() => picture.makeRoomFor(dock.offsetHeight)).observe(dock);
        window.addEventListener('resize', picture.resize); // a window that moves to a sharper screen

        battles.resumeOrOfferMenu();
        window.KW = Client.createTestHook({ ...picture, state, orders, turns, battles });
    }

    /** The web fonts wait behind media="print", so that a slow or blocked network never holds up the page. */
    function useFontsWhenLoaded() {
        const fonts = byId('fonts');
        const use = () => (fonts.media = 'all');
        if (fonts.sheet) use();
        else fonts.addEventListener('load', use, { once: true });
    }

    useFontsWhenLoaded();
    try {
        start();
        byId('load').remove();
    } catch (error) {
        byId('load').textContent = 'This device or browser cannot show the 3D battlefield.';
        Client.reportError(error);
    }
})();
