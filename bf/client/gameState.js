// The one place that knows what is going on: the battle (plain rules data from bf/core/), the phase of play, what the
// player has picked so far, and the moves he can take back. No drawing and no page elements in here.
/* global Client, active, flood, isActive, spottersOf */

/** What the game is doing. Orders are only taken in ORDERS. */
Client.Phase = Object.freeze({
    MENU: 'menu', // no battle yet; the field behind the menu is only a backdrop
    SETUP: 'setup', // the player is placing his units before the first round
    ORDERS: 'orders', // waiting for the player
    ACTION: 'action', // showing an order of the player
    ENEMY: 'enemy', // the turn passes on: groups change over and the computer plays
    OVER: 'over', // somebody won
});

/** What the player has picked. The other fields of `choice` depend on it. */
Client.Mode = Object.freeze({
    NOTHING: 'nothing',
    INSPECT: 'inspect', // an enemy: { unitId }
    UNIT: 'unit', // one of his own: { unitId }
    MOVE: 'move', // with a planned path: { unitId, plan }
    AIM: 'aim', // with a weapon and perhaps a target: { unitId, weapon, aim: null | { unitId } | { x, z } }
    FORM: 'form', // a squad about to change shape on the spot: { unitId, shape, face: undefined | radians }
    BOARD: 'board', // a squad about to get into a vehicle: { unitId, carrierId: null | id }
    UNLOAD: 'unload', // a vehicle about to let its squad out: { unitId, spot: null | { x, z } }
});

Client.createGameState = () => {
    const { Phase, Mode } = Client;
    const MOST_UNDO = 10;
    const NOTHING = Object.freeze({ mode: Mode.NOTHING });

    let phase = Phase.MENU;
    let battle = null;
    let choice = NOTHING;
    let undoStack = [];
    let reachCache = null; // { unitId, field } for the battle as it is now

    const unitBy = id => battle?.units.find(unit => unit.id === id);
    const isOwnChoice = () => choice.mode !== Mode.NOTHING && choice.mode !== Mode.INSPECT;
    const selectedUnit = () => (isOwnChoice() ? unitBy(choice.unitId) : undefined);
    const inspectedUnit = () => (choice.mode === Mode.INSPECT ? unitBy(choice.unitId) : undefined);

    /** What the chosen weapon points at: a unit, a spot { x, z } or null. */
    function target() {
        if (choice.mode !== Mode.AIM || !choice.aim) return null;
        return choice.aim.unitId ? unitBy(choice.aim.unitId) || null : choice.aim;
    }

    /**
     * The player's units that see an enemy, nearest first. One pair of eyes is enough for all: a unit at the front
     * finds targets for howitzers and drones far behind it.
     */
    const spottersFor = enemy => spottersOf(battle, Client.PLAYER, enemy);

    /** Puts another battle in place and forgets everything about the last one. */
    function reset(nextBattle, nextPhase) {
        battle = nextBattle;
        phase = nextPhase;
        choice = NOTHING;
        undoStack = [];
        reachCache = null;
    }

    /** Call after every change of the battle by the rules. */
    function rulesChanged() {
        reachCache = null;
        if (choice.unitId && !unitBy(choice.unitId)) choice = NOTHING;
        if (choice.aim?.unitId && !unitBy(choice.aim.unitId)) choice = { ...choice, aim: null };
    }

    /** How far the selected unit can still get, as a field of costs from flood(), or null if it cannot move. */
    function reach() {
        const unit = selectedUnit();
        if (!unit || unit.left < 3 || !isActive(battle, unit)) return null;
        if (reachCache?.unitId !== unit.id)
            reachCache = { unitId: unit.id, field: flood(unit, unit.left, battle) };
        return reachCache.field;
    }

    function takeBack() {
        battle = undoStack.pop();
        dropPlans();
        rulesChanged();
    }

    /** Keeps the picked unit, but drops its planned path or weapon. */
    function dropPlans() {
        if (isOwnChoice()) choice = { mode: Mode.UNIT, unitId: choice.unitId };
    }

    return {
        get battle() {
            return battle;
        },
        get phase() {
            return phase;
        },
        get choice() {
            return choice;
        },
        unitBy,
        selectedUnit,
        inspectedUnit,
        target,
        reach,
        spottersFor,
        reset,
        rulesChanged,

        enter: nextPhase => (phase = nextPhase),
        /** True while something plays and orders have to wait. */
        isBusy: () => phase === Phase.ACTION || phase === Phase.ENEMY,
        isSettingUp: () => phase === Phase.SETUP,
        takesOrders: () => phase === Phase.SETUP || (phase === Phase.ORDERS && battle.side === Client.PLAYER),
        ownActiveUnits: () => active(battle).filter(unit => unit.side === Client.PLAYER),

        pickNothing: () => (choice = NOTHING),
        inspect: unitId => (choice = { mode: Mode.INSPECT, unitId }),
        pickUnit: unitId => (choice = { mode: Mode.UNIT, unitId }),
        /** `shape` is what a squad does when it gets there; it stays while the player tries other spots. */
        planMove: (plan, shape = choice.shape) =>
            (choice = { mode: Mode.MOVE, unitId: choice.unitId, plan, shape }),
        planForm: (shape, face) => (choice = { mode: Mode.FORM, unitId: choice.unitId, shape, face }),
        planBoarding: carrierId => (choice = { mode: Mode.BOARD, unitId: choice.unitId, carrierId }),
        planUnloading: spot => (choice = { mode: Mode.UNLOAD, unitId: choice.unitId, spot }),
        pickWeapon: (weapon, aim = null) => (choice = { mode: Mode.AIM, unitId: choice.unitId, weapon, aim }),
        aimAt: aim => (choice = { ...choice, aim }),
        dropPlans,

        canUndo: () => undoStack.length > 0,
        rememberForUndo: earlier => (undoStack = [...undoStack, earlier].slice(-MOST_UNDO)),
        forgetUndo: () => (undoStack = []),
        takeBack,
    };
};
