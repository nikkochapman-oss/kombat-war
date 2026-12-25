// What the player can do in his turn: pick a unit, plan and make a move, pick a weapon, aim and fire.
// Taps on the map are worked out here, in the light of what is already picked.
/* global Client, KINDS, FORM_COST, bestShot, canOrder, doBoard, doFire, doForm, doLaunch, doMove, doPlace, doRecall, doUnload, droneOf, flankOf, forecast,
   gap, HOME_DEPTH, isActive, MH, MW, nearestPlace, route, whyNoBoarding, whyNoPlace, whyNoUnloading */
Client.createOrders = ({ state, camera, views, audio, labels, turns, refresh }) => {
    const { Mode, PLAYER } = Client;
    const { pose } = camera;

    const isSameSpot = (a, b, metres) => Math.hypot(a.x - b.x, a.z - b.z) < metres;

    function refuse() {
        audio.play('denied');
    }

    /** A change of choice that worked: a click and new panels. */
    function accept(sound = 'tap') {
        audio.play(sound);
        refresh();
    }

    // ── Picking units ──

    function selectUnit(id, { look = false } = {}) {
        state.pickUnit(id);
        accept('select');
        const unit = state.unitBy(id);
        if (look && unit)
            camera.lookAt(unit.x, unit.z, { distance: pose.distance > 420 ? 280 : null, ms: 350 });
    }

    function pickFromStrip(id) {
        const unit = state.unitBy(id);
        if (!unit) return refuse(); // an enemy that nobody has found yet
        if (unit.side === PLAYER) return selectUnit(id, { look: true });
        state.inspect(id);
        accept('select');
        return camera.lookAt(unit.x, unit.z, { ms: 350 });
    }

    // ── Placing units before the battle ──

    /** Puts the picked unit where the player tapped, or on the nearest free spot. */
    function placeAt(unit, spot) {
        const place = nearestPlace(state.battle, unit, spot.x, spot.z);
        if (place) return giveOrder(battle => doPlace(battle, unit, place.x, place.z));
        labels.note(whyNoPlace(state.battle, unit, spot.x, spot.z), spot.x, spot.z);
        return refuse();
    }

    const isLookingAtFlank = () => gap(pose, flankOf(PLAYER)) < flankOf(PLAYER).r * 2;

    /** Moves the view to the flank, or from there back to the rear. */
    function lookAtFlank() {
        const rear = { x: MW / 2, z: MH - HOME_DEPTH / 2 };
        const { x, z } = isLookingAtFlank() ? rear : flankOf(PLAYER);
        accept();
        return camera.lookAt(x, z, { ms: 400 });
    }

    function setupTap(unit, tapped, spot) {
        if (tapped && tapped.id !== unit?.id) return selectUnit(tapped.id);
        if (unit && spot && !tapped) return placeAt(unit, spot);
        state.pickNothing();
        return refresh();
    }

    // ── Moving ──

    function planMove(unit, spot) {
        if (!isActive(state.battle, unit)) return refuse();
        if (unit.left < 3) {
            labels.note('No movement left', unit.x, unit.z);
            return refuse();
        }
        const plan = route(state.battle, unit, state.reach(), spot.x, spot.z);
        if (!plan) {
            state.dropPlans();
            return accept('denied');
        }
        state.planMove(plan);
        return accept();
    }

    /** Carries out an order that can be taken back, as long as it has not found anything out. */
    function giveOrder(order) {
        const before = Client.cloneState(state.battle);
        const events = order(state.battle, state.selectedUnit());
        if (!events) return refuse();
        // What has been seen cannot be unseen: no taking back a move that found something out.
        const learnedSomething = events.revealed || events.some(event => event.t === 'say');
        if (learnedSomething) state.forgetUndo();
        else state.rememberForUndo(before);
        audio.play('confirm');
        return turns.act(events);
    }

    function makeMove() {
        const { plan, shape } = state.choice;
        return giveOrder((battle, unit) => doMove(battle, unit, plan.x, plan.z, shape));
    }

    // ── Squads: shape, and riding in vehicles ──

    /** Vehicles that the squad could get into, nearest first. */
    function carriersFor(unit) {
        const distance = other => Math.hypot(other.x - unit.x, other.z - unit.z);
        return state.battle.units
            .filter(other => !whyNoBoarding(state.battle, unit, other))
            .sort((a, b) => distance(a) - distance(b));
    }

    /** The buttons beside the weapons. Pressing one again puts it away. */
    function pickTask(task) {
        if (task === 'flank') return lookAtFlank();
        const unit = state.selectedUnit();
        if (!unit || !canOrder(state.battle, unit)) return refuse();
        if (task === 'launch') return launch(unit);
        if (task === 'recall') return recall(unit);
        if (state.choice.mode === task || task === 'back') {
            state.dropPlans();
            return accept();
        }
        if (task === Mode.FORM) {
            if (unit.left < FORM_COST) return refuse();
            state.planForm(unit.shape);
        } else if (task === Mode.BOARD) {
            const [nearest] = carriersFor(unit);
            if (!nearest) return refuse();
            state.planBoarding(nearest.id);
            camera.bringIntoView(nearest.x, nearest.z);
        } else if (task === Mode.UNLOAD) {
            state.planUnloading(null);
        }
        return accept();
    }

    /** Shapes are offered both for a planned move and on the spot. */
    function pickShape(shape) {
        const { mode, plan, face } = state.choice;
        if (mode === Mode.MOVE) state.planMove(plan, shape);
        else state.planForm(shape, face);
        accept();
    }

    function boardingTap(unit, tapped) {
        if (!tapped || whyNoBoarding(state.battle, unit, state.unitBy(tapped.id))) return refuse();
        if (state.choice.carrierId === tapped.id) return board();
        state.planBoarding(tapped.id);
        return accept();
    }

    const board = () =>
        giveOrder((battle, unit) => doBoard(battle, unit, state.unitBy(state.choice.carrierId)));

    function unloadingTap(unit, spot) {
        const { spot: chosen } = state.choice;
        if (!spot || whyNoUnloading(state.battle, unit, spot)) return refuse();
        if (chosen && isSameSpot(chosen, spot, 4)) return unload();
        state.planUnloading({ x: spot.x, z: spot.z });
        return accept();
    }

    const unload = () => giveOrder((battle, unit) => doUnload(battle, unit, state.choice.spot));
    const formUp = () =>
        giveOrder((battle, unit) => doForm(battle, unit, state.choice.shape, state.choice.face));

    function formingTap(unit, spot) {
        if (!spot) return refuse();
        state.planForm(state.choice.shape, Math.atan2(spot.x - unit.x, unit.z - spot.z));
        return accept();
    }

    // ── Drone pilots ──

    /** Launches the next drone and hands it to the player at once. */
    async function launch(team) {
        await giveOrder(battle => doLaunch(battle, team));
        const pilot = state.unitBy(team.id);
        const drone = pilot && droneOf(state.battle, pilot);
        if (drone && state.takesOrders()) selectUnit(drone.id);
    }

    /** Brings the drone home and picks its pilot, if there is still something for the player to do. */
    async function recall(drone) {
        const { pilot } = drone;
        await giveOrder(battle => doRecall(battle, drone));
        if (state.unitBy(pilot) && state.takesOrders()) selectUnit(pilot);
    }

    function undoMove() {
        if (!state.canUndo() || !state.takesOrders()) return;
        state.takeBack();
        turns.showBattle();
        turns.save();
        accept();
    }

    // ── Firing ──

    function pickWeapon(weaponId) {
        const unit = state.selectedUnit();
        const weapon = unit && KINDS[unit.k].weapons.find(other => other.id === weaponId);
        if (!weapon) return;
        const { aim, weapon: current } = state.choice;
        if (weapon === current) {
            state.dropPlans();
        } else {
            const canKeepAim = aim && (aim.unitId || weapon.area || weapon.clouds);
            state.pickWeapon(weapon, canKeepAim ? aim : null);
        }
        accept();
    }

    function fire() {
        const target = state.target();
        const events = target && doFire(state.battle, state.selectedUnit(), state.choice.weapon, target);
        if (!events) return refuse();
        state.forgetUndo();
        return turns.act(events);
    }

    function isSameAim(aim, other) {
        if (!aim) return false;
        if (aim.unitId || other.unitId) return aim.unitId === other.unitId;
        return isSameSpot(aim, other, Math.max(5, pose.distance / 28));
    }

    /** With a weapon in hand a tap aims, and a second tap on the same target fires. */
    function aimTap(unit, tapped, spot) {
        const { weapon, aim } = state.choice;
        const isEnemy = tapped && tapped.side !== PLAYER;
        let next = null;
        if (isEnemy && !weapon.clouds) next = { unitId: tapped.id };
        else if (spot && (weapon.area || weapon.clouds)) next = spot;
        if (!next) {
            if (tapped && !isEnemy && tapped.id !== unit.id) return selectUnit(tapped.id);
            return refuse();
        }
        if (isSameAim(aim, next) && !forecast(state.battle, unit, weapon, state.target()).why) return fire();
        state.aimAt(next);
        return accept();
    }

    /** A tap on an enemy with nothing in hand picks the best shot at it, or else shows what is known about it. */
    function enemyTap(unit, enemyId) {
        const { battle } = state;
        const enemy = state.unitBy(enemyId);
        const canAct = unit && isActive(battle, unit);
        const shot =
            canAct &&
            ((unit.main && bestShot(battle, unit, 'main', [enemy])) ||
                (unit.bonus && bestShot(battle, unit, 'bonus', [enemy])));
        if (shot) state.pickWeapon(shot.w, shot.p.k ? { unitId: enemyId } : { x: shot.p.x, z: shot.p.z });
        else state.inspect(enemyId);
        accept();
    }

    // ── Taps on the map ──

    function tapAt(screenX, screenY) {
        if (!state.takesOrders()) return undefined;
        const { mode, plan } = state.choice;
        const unit = state.selectedUnit();
        const tapped = views.pick(screenX, screenY, { preferEnemy: mode === Mode.AIM });
        const spot = camera.groundAt(screenX, screenY);

        if (mode === Mode.AIM) return aimTap(unit, tapped, spot);
        if (mode === Mode.FORM) return formingTap(unit, spot);
        if (mode === Mode.BOARD) return boardingTap(unit, tapped);
        if (mode === Mode.UNLOAD) return unloadingTap(unit, spot);
        if (state.isSettingUp()) return setupTap(unit, tapped, spot);
        if (tapped && tapped.side !== PLAYER) return enemyTap(unit, tapped.id);
        if (tapped && tapped.id !== unit?.id) return selectUnit(tapped.id);
        if (tapped || !unit || !spot) {
            state.pickNothing();
            return refresh();
        }
        // A second tap on the end of the path makes the move.
        if (plan && isSameSpot(plan, spot, Math.max(7, pose.distance / 24))) return makeMove();
        return planMove(unit, spot);
    }

    /** The yellow button. */
    function confirm() {
        if (!state.takesOrders()) return undefined;
        const { mode, spot } = state.choice;
        if (mode === Mode.MOVE) return makeMove();
        if (mode === Mode.FORM) return formUp();
        if (mode === Mode.BOARD) return board();
        if (mode === Mode.UNLOAD) return spot ? unload() : undefined;
        return mode === Mode.AIM ? fire() : undefined;
    }

    /** One step back: from a weapon or a path to the unit, from the unit to nothing. */
    function goBack() {
        if (!state.takesOrders()) return;
        if (state.choice.mode === Mode.UNIT || state.choice.mode === Mode.INSPECT) state.pickNothing();
        else state.dropPlans();
        refresh();
    }

    return { selectUnit, pickFromStrip, pickWeapon, pickTask, pickShape, undoMove, tapAt, confirm, goBack };
};
