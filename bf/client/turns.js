// The flow of a battle: playing out orders, passing the turn on, the computer's groups, and the end.
//
// The battle is saved each time the rules have changed it, before anything is shown. So a page that is closed at any
// moment, even halfway through the enemy's turn, comes back to exactly that point, and reloading never gives a
// second roll of the dice.
/* global Client, active, aiStep, doBegin, endSide, seen */
Client.createTurns = ({
    state,
    storage,
    timeline,
    camera,
    views,
    fog,
    effects,
    audio,
    playback,
    banner,
    refresh,
    onOver,
}) => {
    const { Phase, PLAYER, ENEMY } = Client;
    const MOST_ENEMY_ORDERS = 40; // per group; the computer never needs this many

    const save = () => storage.saveBattle(state.battle);

    /** Makes the whole picture match the rules. */
    function showBattle() {
        views.sync(state.battle);
        effects.syncSmokes(state.battle.smokes);
        fog.update(state.battle);
    }

    async function play(events) {
        try {
            await playback.perform(state.battle, events);
        } catch (error) {
            // The rules are already past this point. A broken animation is a pity, a stuck game is worse.
            Client.reportError(error);
        }
        showBattle();
    }

    // ── The player's side ──

    /** Plays out what an order of the player did, then gives the turn back to him or passes it on. */
    async function act(events) {
        state.enter(Phase.ACTION);
        state.dropPlans();
        state.rulesChanged();
        save();
        refresh();
        await play(events);
        await carryOn();
    }

    function startSetup() {
        state.enter(Phase.SETUP);
        refresh();
    }

    /** The player's units are in place: the first round begins. */
    async function startFirstRound() {
        if (!doBegin(state.battle)) return;
        state.enter(Phase.ENEMY); // until carryOn() has worked out who comes first
        state.pickNothing();
        state.forgetUndo();
        state.rulesChanged();
        save();
        showBattle();
        refresh();
        audio.play('turn');
        await banner.show('Round 1', 650);
        await carryOn();
    }

    /** The big button: ends the set-up phase or the turn. */
    const goOn = () => (state.isSettingUp() ? startFirstRound() : endGroup());

    function startOrders() {
        state.enter(Phase.ORDERS);
        const [first] = state.ownActiveUnits();
        state.pickUnit(first.id);
        refresh();
        camera.lookAt(first.x, first.z, { distance: camera.pose.distance > 420 ? 300 : null, ms: 400 });
    }

    /** Decides what comes next from the battle alone, so it also works for one that was just loaded. */
    async function carryOn() {
        const { battle } = state;
        if (battle.over) return finish();
        if (battle.setup) return startSetup();
        if (battle.side === ENEMY) return playEnemyGroups();
        // The last unit of a group can go down with its own attack, as a drone does.
        if (!active(battle).length) return endGroup();
        if (state.phase !== Phase.ACTION) return startOrders();
        state.enter(Phase.ORDERS);
        return refresh();
    }

    // ── Passing the turn on ──

    async function endGroup() {
        state.enter(Phase.ENEMY);
        state.pickNothing();
        state.forgetUndo();
        refresh();
        await startNextGroup();
        await playEnemyGroups();
    }

    async function startNextGroup() {
        const { battle } = state;
        const heldBefore = [...battle.hold];
        const events = endSide(battle);
        state.rulesChanged();
        save();
        showBattle();
        refresh();
        if (!battle.over && events.some(event => event.t === 'round')) await announceRound(heldBefore);
    }

    async function announceRound(heldBefore) {
        const { hold, sides, turn, goal } = state.battle;
        const scorer = [PLAYER, ENEMY].find(side => hold[side] !== heldBefore[side]);
        if (scorer === undefined) {
            audio.play('turn');
            await banner.show(`Round ${turn}`, 650);
        } else {
            audio.play('hub');
            await banner.show(`${Client.FACTIONS[sides[scorer]].name} holds ${goal.n}`, 950);
        }
    }

    /** Plays every group of the computer until one of the player's comes up. */
    async function playEnemyGroups() {
        const { battle } = state;
        state.enter(Phase.ENEMY);
        refresh();
        while (!battle.over && battle.side === ENEMY) {
            await playEnemyGroup(battle);
            if (!battle.over) await startNextGroup();
        }
        if (battle.over) return finish();
        audio.play('select');
        return startOrders();
    }

    async function playEnemyGroup(battle) {
        const visible = active(battle).find(unit => seen(battle, PLAYER, unit));
        if (visible) await camera.bringIntoView(visible.x, visible.z);
        for (let i = 0; i < MOST_ENEMY_ORDERS && !battle.over; i++) {
            await timeline.wait(16); // lets the last picture out before the computer thinks
            const events = aiStep(battle);
            if (!events) return;
            state.rulesChanged();
            save();
            await play(events);
            refresh();
        }
    }

    function finish() {
        state.enter(Phase.OVER);
        refresh();
        onOver(state.battle);
    }

    return { act, carryOn, endGroup, goOn, showBattle, save };
};
