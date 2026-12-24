// Draws the player's current choice on the ground: how far a unit can go, its planned path, or where a weapon
// reaches and what it would hit.
/* global Client, KINDS, forecast, reachOf */
Client.createOverlays = ({ state, camera, marks, labels, terrain }) => {
    const { Mode } = Client;
    const { PAINT } = marks;
    const { pose } = camera;
    const SMOKE_FAN = 0.55; // radians between smoke grenades, as in the rules
    const AIM_LIFT = 1.4; // above the rings, which it crosses
    const LONGEST_RANGE_RING = 1300; // beyond this the ring lies outside the map
    let shownReach = null;

    /** Handing the field over is costly, so it only happens when it changed. */
    function showReach(field) {
        if (field === shownReach) return;
        shownReach = field;
        terrain.setReach(field);
    }

    function drawPath(unit, plan) {
        const { size } = KINDS[unit.k];
        marks.ribbon(plan.pts, Math.max(0.9, pose.distance / 260), PAINT.path);
        marks.ring(plan.x, plan.z, size * 0.9, size * 1.15 + 1, PAINT.path, 6);
        labels.showPathTag(`${Math.round(plan.cost)} m`, plan.x, plan.z);
    }

    function drawRange(unit, weapon) {
        const { x, z } = unit;
        const range = reachOf(unit, weapon);
        const lineWidth = Math.max(1.4, pose.distance / 180); // stays visible from high up
        if (weapon.throwTo) marks.ring(x, z, weapon.throwTo - 2, weapon.throwTo, PAINT.range);
        else if (range < LONGEST_RANGE_RING) marks.ring(x, z, range - lineWidth, range, PAINT.range);
        if (weapon.min) marks.ring(x, z, weapon.min - 1, weapon.min, PAINT.range);
    }

    function drawSmoke(unit, weapon, target) {
        if (!weapon.throwTo) {
            marks.ring(target.x, target.z, 0, weapon.cloudR, PAINT.smoke);
            return;
        }
        const heading = Math.atan2(target.x - unit.x, unit.z - target.z);
        for (let i = 0; i < weapon.clouds; i++) {
            const angle = heading + (i - (weapon.clouds - 1) / 2) * SMOKE_FAN;
            const x = unit.x + Math.sin(angle) * weapon.throwTo;
            const z = unit.z - Math.cos(angle) * weapon.throwTo;
            marks.ring(x, z, 0, weapon.cloudR, PAINT.smoke);
        }
    }

    function drawBlast([lethal, severe, light], { x, z }) {
        marks.ring(x, z, 0, lethal, PAINT.lethal);
        marks.ring(x, z, lethal, severe, PAINT.severe);
        marks.ring(x, z, severe, light, PAINT.light);
    }

    /** Shows whose eyes the shooter is borrowing. */
    function drawSighting(spotter, target) {
        if (!spotter) return;
        const paint = PAINT[state.battle.sides[Client.PLAYER]];
        marks.dashes(spotter, target, Math.max(0.4, pose.distance / 700), paint, AIM_LIFT);
    }

    function drawAim(unit, weapon, target) {
        const cast = forecast(state.battle, unit, weapon, target);
        const linePaint = cast.why ? PAINT.blocked : PAINT.aim;
        if (Math.hypot(target.x - unit.x, target.z - unit.z) > 8) {
            const line = [
                [unit.x, unit.z],
                [target.x, target.z],
            ];
            marks.ribbon(line, 0.8, linePaint, AIM_LIFT);
        }
        if (cast.spotter) drawSighting(state.unitBy(cast.spotter), target);
        if (weapon.clouds) drawSmoke(unit, weapon, target);
        else if (weapon.blast) drawBlast(weapon.blast, target);
        else marks.ring(target.x, target.z, 6, 7.2, linePaint, 6);
    }

    function draw() {
        marks.clear();
        labels.showPathTag(null);
        const unit = state.isBusy() ? null : state.selectedUnit();
        const { mode, plan, weapon } = state.choice;
        showReach(unit && mode !== Mode.AIM ? state.reach() : null);
        if (!unit) return;
        if (mode === Mode.MOVE) drawPath(unit, plan);
        if (mode === Mode.AIM) {
            drawRange(unit, weapon);
            const target = state.target();
            if (target) drawAim(unit, weapon, target);
        }
    }

    return { draw };
};
