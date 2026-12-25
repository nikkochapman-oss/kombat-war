// Starting, resuming and finishing battles. Everything that belongs to one battle is set up and cleared away here.
/* global Client, KINDS, MAPS, doRetreat, doSetup, newBattle, useMap */
Client.createBattles = ({ state, storage, settings, picture, audio, banner, turns, menu, headquarters, refresh }) => {
    const { Phase, PLAYER } = Client;
    const OPENING_DISTANCE = 430; // metres; shows most of the player's force
    const SETUP_DISTANCE = 600; // a wider view, to choose places in
    const { timeline, camera, terrain, effects, labels, views, fog } = picture;

    /**
     * Drawing another map takes a moment in which nothing moves, so a notice comes up first. On the map that is already
     * there, and while the page itself is still opening, `action` starts at once.
     */
    function onMap(id, action) {
        if (terrain.isEmpty || terrain.isShown(id)) return action();
        const notice = Client.byId('loading');
        notice.textContent = MAPS[id].n;
        notice.hidden = false;
        return new Promise(done => {
            // The notice is on the screen once the second frame begins.
            requestAnimationFrame(() =>
                setTimeout(() => {
                    done(action());
                    notice.hidden = true;
                }, 30)
            );
        });
    }

    /** Takes the last battle off the field and frees its models. */
    function clearField() {
        timeline.reset(); // first, so that nothing of the old battle reacts to what follows
        audio.stopEngines();
        effects.clearAll();
        labels.clear();
        views.clear();
        fog.clear();
        banner.hide();
    }

    function setUpField(battle, phase) {
        clearField();
        useMap(battle.map);
        picture.setMood(MAPS[battle.map].mood);
        terrain.show();
        terrain.clearScars();
        state.reset(battle, phase);
        terrain.setGoal(battle.goal);
        for (const [x, z, radius] of battle.scars) terrain.addScar(x, z, radius);
        views.addWrecks(battle.wrecks);
        turns.showBattle();
        refresh();
        lookAtOwnForce(battle);
    }

    function lookAtOwnForce({ units, goal, setup }) {
        const force = units.filter(unit => unit.side === PLAYER && !KINDS[unit.k].air);
        const middle = axis => force.reduce((sum, unit) => sum + unit[axis], 0) / force.length;
        camera.stopGlide();
        camera.pose.x = force.length ? middle('x') : goal.x;
        camera.pose.z = force.length ? middle('z') : goal.z;
        camera.pose.distance = setup ? SETUP_DISTANCE : OPENING_DISTANCE;
        camera.pose.yaw = 0;
        camera.apply();
    }

    /** Starts a battle, or takes up a saved one where it was left. */
    function begin(battle) {
        setUpField(battle, Phase.ENEMY); // no orders until carryOn() has worked out whose turn it is
        battle.started = true;
        turns.save();
        return turns.carryOn();
    }

    /** Starts a new battle with the player placing his units. */
    function prepare(battle) {
        doSetup(battle);
        return begin(battle);
    }

    /** Notes what the player is busy with, so that the page opens there the next time. */
    function remember(isCampaign) {
        if (settings.isCampaign === isCampaign) return;
        settings.isCampaign = isCampaign;
        storage.saveSettings(settings);
    }

    function startNew() {
        remember(false);
        audio.startAmbience();
        onMap(settings.map, () => prepare(newBattle(settings.side, undefined, settings.size, null, settings.map)));
    }

    /** Goes on with the campaign where it stands: in the middle of a battle or at headquarters. */
    function resumeCampaign() {
        remember(true);
        const saved = storage.loadCampaignBattle();
        if (!headquarters.isFighting(saved)) {
            showBackdrop();
            headquarters.open();
        } else if (saved.over) {
            showBackdrop();
            headquarters.comeHome(saved); // the page was closed before the army came home
        } else {
            onMap(saved.map, () => begin(saved));
        }
    }

    function startCampaignBattle(battle) {
        audio.startAmbience();
        onMap(battle.map, () => prepare(battle));
    }

    /** Gives up a campaign battle to save what is left of the army. */
    function retreat() {
        if (!state.takesOrders() || !doRetreat(state.battle)) return;
        turns.save();
        showResult(state.battle);
    }

    /** A field without a battle behind the menu and headquarters. It stays on the map that is up. */
    const showBackdrop = () => {
        const map = Object.keys(MAPS).find(terrain.isShown) || settings.map;
        setUpField(newBattle(settings.side, undefined, settings.size, null, map), Phase.MENU);
    };

    /** For the opening of the page: the campaign or battle played last, or else a fresh field behind the menu. */
    function resumeOrOfferMenu() {
        if (settings.isCampaign && headquarters.progress()) return resumeCampaign();
        const saved = storage.loadBattle();
        if (saved) return begin(saved);
        showBackdrop();
        return menu.open();
    }

    function showResult(battle) {
        const { over, turn, plan, goal } = battle;
        const isWin = over.winner === PLAYER;
        const reasons = {
            wiped: isWin ? 'Every enemy ground unit is gone.' : 'You have no ground units left.',
            goal: `${isWin ? 'You' : 'The enemy'} held ${goal.n}.`,
            time: 'Time ran out, so the longer hold decided it.',
        };
        audio.play(isWin ? 'win' : 'lose');
        if (plan) {
            showBackdrop();
            return headquarters.comeHome(battle);
        }
        return menu.open({ title: `${isWin ? 'Victory' : 'Defeat'} on turn ${turn}`, message: reasons[over.why] });
    }

    return { begin, startNew, startCampaignBattle, resumeCampaign, retreat, resumeOrOfferMenu, showResult };
};
