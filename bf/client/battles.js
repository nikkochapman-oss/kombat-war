// Starting, resuming and finishing battles. Everything that belongs to one battle is set up and cleared away here.
/* global Client, GOAL, KINDS, newBattle */
Client.createBattles = ({ state, storage, settings, picture, audio, banner, turns, menu, refresh }) => {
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
        for (const [x, z, radius] of battle.scars) terrain.addScar(x, z, radius);
        views.addWrecks(battle.wrecks);
        turns.showBattle();
        refresh();
        lookAtOwnForce(battle);
    }

    function lookAtOwnForce({ units }) {
        const force = units.filter(unit => unit.side === PLAYER && !KINDS[unit.k].air);
        const middle = axis => force.reduce((sum, unit) => sum + unit[axis], 0) / force.length;
        camera.stopGlide();
        camera.pose.x = force.length ? middle('x') : GOAL.x;
        camera.pose.z = force.length ? middle('z') : GOAL.z;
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

    function startNew() {
        audio.startAmbience();
        begin(newBattle(settings.side, undefined, settings.size));
    }

    /** For the opening of the page: the saved battle, or else a fresh field behind the menu. */
    function resumeOrOfferMenu() {
        const saved = storage.loadBattle();
        if (saved) {
            begin(saved);
        } else {
            setUpField(newBattle(settings.side, undefined, settings.size), Phase.MENU);
            menu.open();
        }
    }

    function showResult({ over, turn }) {
        const isWin = over.winner === PLAYER;
        const reasons = {
            wiped: isWin ? 'Every enemy ground unit is gone.' : 'You have no ground units left.',
            goal: isWin ? 'You held the bridge.' : 'The enemy held the bridge.',
            time: 'Time ran out, so the bridge count decided it.',
        };
        audio.play(isWin ? 'win' : 'lose');
        menu.open({ title: `${isWin ? 'Victory' : 'Defeat'} on turn ${turn}`, message: reasons[over.why] });
    }

    return { begin, startNew, resumeOrOfferMenu, showResult };
};
