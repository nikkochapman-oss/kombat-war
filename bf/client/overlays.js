// Draws the player's current choice on the ground: how far a unit can go, its planned path, or where a weapon
// reaches and what it would hit.
/* global Client, KINDS, BOARD_RANGE, HOME_DEPTH, MAP_MARGIN, MH, MW, UNLOAD_RANGE, exposedMen, flankOf, forecast, manCover, previewSquad, reachOf, spotOf */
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
        labels.showPathTag(`${Math.round(plan.cost)} m`, plan.x, plan.z);
        if (unit.men) drawMen(unit, plan, state.choice.shape);
        else marks.ring(plan.x, plan.z, size * 0.9, size * 1.15 + 1, PAINT.path, 6);
    }

    /** Where each man would stand, green where he has cover. */
    function drawMen(squad, { x, z }, shape, face) {
        const spots = previewSquad(state.battle, squad, x, z, shape, face);
        marks.men(spots, spot => manCover(spot.x, spot.z) > 0);
    }

    function drawBoarding(unit, carrier) {
        if (!carrier) return;
        const { size } = KINDS[carrier.k];
        marks.ring(carrier.x, carrier.z, size * 1.8, size * 1.8 + 1.2, PAINT.covered, 6);
        if (Math.hypot(unit.x - carrier.x, unit.z - carrier.z) > BOARD_RANGE / 2)
            marks.dashes(unit, carrier, Math.max(0.4, pose.distance / 700), PAINT.path);
    }

    function drawUnloading(carrier, spot) {
        marks.ring(carrier.x, carrier.z, UNLOAD_RANGE - 0.8, UNLOAD_RANGE, PAINT.path);
        if (spot) drawMen(carrier.riders[0], spot);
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
        else if (target.men) drawMenInView(unit, target, linePaint);
        else marks.ring(target.x, target.z, 6, 7.2, linePaint, 6);
    }

    /** Marks the soldiers of a squad that can be hit; the others are behind cover. */
    function drawMenInView(unit, target, paint) {
        for (const i of exposedMen(state.battle, unit, target)) {
            const { x, z } = spotOf(target, target.men[i]);
            marks.ring(x, z, 2.2, 3, paint, 6);
        }
    }

    /** Where units may start: the player's end of the map and his flank, and in red where the enemy may turn up. */
    function drawStartingAreas() {
        const width = Math.max(1.2, pose.distance / 220);
        const [left, right, top, bottom] = [MAP_MARGIN, MW - MAP_MARGIN, MH - HOME_DEPTH, MH - MAP_MARGIN];
        const middle = (top + bottom) / 2;
        const corners = [
            [left, top],
            [right, top],
            [right, bottom],
            [left, bottom],
            [left, top],
        ];
        marks.ribbon(
            [
                [left, middle],
                [right, middle],
            ],
            (bottom - top) / 2,
            PAINT.area
        );
        marks.ribbon(corners, width / 2, PAINT.areaEdge);
        for (const [side, fill, edge] of [
            [Client.PLAYER, PAINT.area, PAINT.areaEdge],
            [Client.ENEMY, PAINT.danger, PAINT.dangerEdge],
        ]) {
            const flank = flankOf(side);
            if (!flank) continue;
            marks.ring(flank.x, flank.z, 0, flank.r, fill);
            marks.ring(flank.x, flank.z, flank.r - width, flank.r, edge);
        }
    }

    function draw() {
        marks.clear();
        labels.showPathTag(null);
        if (state.battle?.setup && !state.isBusy()) drawStartingAreas();
        const unit = state.isBusy() ? null : state.selectedUnit();
        const { mode, plan, weapon, shape, face, carrierId, spot } = state.choice;
        const isMoving = mode === Mode.UNIT || mode === Mode.MOVE;
        showReach(unit && isMoving ? state.reach() : null);
        if (!unit) return;
        if (mode === Mode.MOVE) drawPath(unit, plan);
        if (mode === Mode.FORM) drawMen(unit, unit, shape, face);
        if (mode === Mode.BOARD) drawBoarding(unit, state.unitBy(carrierId));
        if (mode === Mode.UNLOAD) drawUnloading(unit, spot);
        if (mode === Mode.AIM) {
            drawRange(unit, weapon);
            const target = state.target();
            if (target) drawAim(unit, weapon, target);
        }
    }

    return { draw };
};
