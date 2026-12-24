// What the player can do in his turn: pick a unit, plan and make a move, pick a weapon, aim and fire.
// Taps on the map are worked out here, in the light of what is already picked.
/* global Client, KINDS, bestShot, doFire, doMove, forecast, isActive, route */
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

    function makeMove() {
        const { battle, choice } = state;
        const unit = state.selectedUnit();
        const before = Client.cloneState(battle);
        const events = doMove(battle, unit, choice.plan.x, choice.plan.z, state.reach());
        if (!events) return refuse();
        // What has been seen cannot be unseen: no taking back a move that found something out.
        const learnedSomething = events.revealed || events.some(event => event.t === 'say');
        if (learnedSomething) state.forgetUndo();
        else state.rememberForUndo(before);
        audio.play('confirm');
        return turns.act(events);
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
        if (state.choice.mode === Mode.MOVE) return makeMove();
        return state.choice.mode === Mode.AIM ? fire() : undefined;
    }

    /** One step back: from a weapon or a path to the unit, from the unit to nothing. */
    function goBack() {
        if (!state.takesOrders()) return;
        if (state.choice.mode === Mode.AIM) state.dropPlans();
        else state.pickNothing();
        refresh();
    }

    return { selectUnit, pickFromStrip, pickWeapon, undoMove, tapAt, confirm, goBack };
};
