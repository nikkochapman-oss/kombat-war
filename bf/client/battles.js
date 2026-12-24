// Starting, resuming and finishing battles. Everything that belongs to one battle is set up and cleared away here.
/* global Client, KINDS, doRetreat, newBattle */
Client.createBattles = ({ state, storage, settings, picture, audio, banner, turns, menu, headquarters, refresh }) => {
    const { Phase, PLAYER } = Client;
    const OPENING_DISTANCE = 430; // metres; shows most of the player's force
    const { timeline, camera, terrain, effects, labels, views, fog } = picture;

    /** Takes the last battle off the field and frees its models. */
    function clearField() {
        timeline.reset(); // first, so that nothing of the old battle reacts to what follows
        audio.stopEngines();
        effects.clearAll();
        labels.clear();
        views.clear();
        fog.clear();
        banner.hide();
        terrain.clearScars();
    }

    function setUpField(battle, phase) {
        clearField();
        state.reset(battle, phase);
        terrain.setGoal(battle.goal);
        for (const [x, z, radius] of battle.scars) terrain.addScar(x, z, radius);
        views.addWrecks(battle.wrecks);
        turns.showBattle();
        refresh();
        lookAtOwnForce(battle);
    }

    function lookAtOwnForce({ units, goal }) {
        const force = units.filter(unit => unit.side === PLAYER && !KINDS[unit.k].air);
        const middle = axis => force.reduce((sum, unit) => sum + unit[axis], 0) / force.length;
        camera.stopGlide();
        camera.pose.x = force.length ? middle('x') : goal.x;
        camera.pose.z = force.length ? middle('z') : goal.z;
        camera.pose.distance = OPENING_DISTANCE;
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

    /** Notes what the player is busy with, so that the page opens there the next time. */
    function remember(isCampaign) {
        if (settings.isCampaign === isCampaign) return;
        settings.isCampaign = isCampaign;
        storage.saveSettings(settings);
    }

    function startNew() {
        remember(false);
        audio.startAmbience();
        begin(newBattle(settings.side, undefined, settings.size));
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
            begin(saved);
        }
    }

    function startCampaignBattle(battle) {
        audio.startAmbience();
        begin(battle);
    }

    /** Gives up a campaign battle to save what is left of the army. */
    function retreat() {
        if (!state.takesOrders() || !doRetreat(state.battle)) return;
        turns.save();
        showResult(state.battle);
    }

    const showBackdrop = () => setUpField(newBattle(settings.side, undefined, settings.size), Phase.MENU);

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
