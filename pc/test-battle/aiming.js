// What an order would do, drawn on the ground before it is given: the way, the danger, the blast, the sector.
/* global Client, THREE, surface */
Client.createAiming = ({ rules, book, scene, marks, standing, labels, figures, requestFrame }) => {
    const { PAINT } = marks;
    const { firstName } = book;
    const LIFT = 0.8;
    const STEPS_ACROSS = 24;
    const STEPS_OUT = 14;
    const roundUp = points => Math.max(1, Math.ceil(points - 0.05));
    const percent = share => `${Math.round(share * 100)}%`;

    const sectorPaint = (color, opacity) => ({
        fill: new THREE.MeshBasicMaterial({ color, opacity, transparent: true, depthWrite: false, depthTest: false, side: THREE.DoubleSide }),
        edge: new THREE.LineBasicMaterial({ color, opacity: 0.7, transparent: true, depthTest: false }),
    });
    const PLANNED = sectorPaint(0x4d9bff, 0.28);
    const OURS = sectorPaint(0x4d9bff, 0.06);
    const THEIRS = sectorPaint(0xff5a3c, 0.1);
    const LAUNCH = sectorPaint(0xb48cff, 0.2);
    const sectors = [];
    const launches = []; // directions in which somebody heard a drone take off

    const ahead = ({ x, z, face }, metres) => ({ x: x + Math.sin(face) * metres, z: z - Math.cos(face) * metres });

    // ── Sectors of fire ──

    function drawSector({ x, z }, { face, half, reach }, { fill, edge }, list) {
        const positions = [];
        const triangles = [];
        const row = STEPS_ACROSS + 1;
        for (let out = 0; out <= STEPS_OUT; out++) {
            for (let i = 0; i <= STEPS_ACROSS; i++) {
                const angle = face - half + (2 * half * i) / STEPS_ACROSS;
                const distance = (reach * out) / STEPS_OUT;
                const px = x + Math.sin(angle) * distance;
                const pz = z - Math.cos(angle) * distance;
                positions.push(px, surface(px, pz) + LIFT, pz);
                const at = out * row + i;
                if (out && i) triangles.push(at, at - 1, at - row, at - 1, at - row - 1, at - row);
            }
        }
        const geometry = new THREE.BufferGeometry();
        geometry.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
        geometry.setIndex(triangles);
        const along = Array.from({ length: STEPS_OUT + 1 }, (_, out) => out * row);
        const rim = Array.from({ length: row }, (_, i) => STEPS_OUT * row + i);
        const outline = new THREE.BufferGeometry();
        outline.setAttribute('position', geometry.attributes.position);
        outline.setIndex([along, along.map(at => at + STEPS_ACROSS), rim].flatMap(line => line.slice(1).flatMap((at, i) => [line[i], at])));
        for (const shape of [new THREE.Mesh(geometry, fill), new THREE.LineSegments(outline, edge)]) {
            shape.renderOrder = 4;
            shape.frustumCulled = false;
            scene.add(shape);
            list.push(shape);
        }
    }

    function clearList(list) {
        for (const mesh of list.splice(0)) {
            scene.remove(mesh);
            mesh.geometry.dispose();
        }
    }

    /** All sectors that somebody covers and the player knows of. */
    function showSectors(state) {
        clearList(sectors);
        for (const unit of state.units) if (unit.sector) drawSector(unit, unit.sector, unit.side ? THEIRS : OURS, sectors);
        requestFrame();
    }

    /** What stays on the ground whatever is being planned: places that people have dug, where somebody off the leash will run, how far a jammer reaches, where fire is about to fall, and what gives the enemy's drones away. */
    function showStanding(state) {
        standing.clear();
        for (const { x, z, r } of state.works) standing.ring(x, z, r - 0.3, r, PAINT.uncovered);
        for (const { charge } of state.units) if (charge?.length) standing.ribbon(charge, 0.45, PAINT.dangerEdge);
        for (const { x, z, jamming } of state.units) if (jamming) standing.ring(x, z, book.jammer - 0.4, book.jammer, PAINT.areaEdge);
        for (const label of standingTags.splice(0)) labels.remove(label);
        const addTag = (at, look, text, note) => standingTags.push(labels.add(Client.element('div', { class: `tag ${look}` }, text, Client.element('small', {}, note)), { x: at.x, y: surface(at.x, at.z) + 2, z: at.z, anchor: 'translate(-50%, -100%)' }));
        clearList(launches);
        for (const bearing of state.bearings) {
            drawSector(bearing, bearing, LAUNCH, launches);
            addTag(ahead(bearing, bearing.reach * 0.4), 'clue', 'A drone took off', `this way, round ${bearing.round}`);
        }
        for (const piece of state.threads) standing.ribbon(piece, 0.18, PAINT.uncovered);
        for (const sound of state.heard.filter(({ seen }) => !seen)) {
            const at = ahead(sound, sound.close ? 25 : 45);
            standing.dashes(sound, at, 0.3, PAINT.dangerEdge);
            addTag(at, sound.attack ? 'sound attack' : 'sound', sound.attack ? 'Attack drone' : 'Something hums', sound.close ? 'close, this way' : 'this way');
        }
        for (const { x, z, name, rounds } of state.fires) {
            standing.ring(x, z, 13.5, 14, PAINT.dangerEdge);
            addTag({ x, z }, 'fire', name, rounds > 1 ? `in ${rounds} rounds` : 'next round');
        }
    }

    const planned = [];
    const standingTags = [];

    function clear() {
        clearList(planned);
        marks.clear();
        labels.showPathTag();
    }

    function tag(text, x, z, isBad = false) {
        labels.showPathTag(text, x, z);
        document.querySelector('.spot')?.classList.toggle('bad', isBad);
    }

    // ── One preview for each kind of order. Each returns { order, why, words } ──

    function move(unit, at, isWatchedFromAbove) {
        clear();
        const { path, cost, danger, cover, points, hidden } = rules.ask(`route ${unit.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`);
        if (!path.length) return { why: cost > unit.left ? 'Too far for this turn' : 'No way there this turn' };
        const [x, z] = path[path.length - 1];
        const isRisky = danger.length > 0;
        marks.ribbon(path, 0.35, isRisky ? PAINT.range : PAINT.path);
        for (const id of danger) {
            const foe = figures.get(id);
            if (foe) marks.dashes(foe, { x, z }, 0.18, PAINT.range);
        }
        const words = [`${Math.round(cost)} m`];
        if (points) words.push(`${roundUp(points)} AP`);
        if (cover >= 0.1) words.push(cover >= 0.5 ? 'good cover' : 'some cover');
        else if (cover !== undefined) words.push('no cover');
        if (isWatchedFromAbove && hidden !== undefined) words.push(hidden ? 'hard to see from above' : 'open to the sky');
        if (isRisky) words.push(`${danger.length} can fire at you`);
        tag(words.join(' · '), x, z, isRisky);
        return { order: `move ${unit.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`, words: isRisky ? 'Somebody with a loaded gun can see part of this way. Smoke, or fire at him first, would help.' : '' };
    }

    /** The chance that at least one round of the burst hits. */
    const chanceOf = ({ p, shots }) => 1 - (1 - p) ** shots;

    const describeOdds = (forecast, target) => {
        const isSoldier = target.posture !== undefined;
        const parts = [`${percent(chanceOf(forecast))} to hit`];
        if (forecast.shots > 1) parts[0] += ` (${forecast.shots} rounds, ${percent(forecast.p)} each)`;
        if (forecast.cover >= 0.1) parts.push('he has cover');
        if (forecast.plate) parts.push(forecast.plate === 'roof' ? 'strikes the roof' : `strikes the ${forecast.plate}`);
        if (forecast.dmg < 1 && !isSoldier) parts.push('cannot get through');
        if (forecast.kill >= 0.05) parts.push(`${percent(forecast.kill)} that its ammunition blows`);
        return `${parts.join(', ')}.`;
    };

    function fireAtUnit(unit, weapon, mode, target) {
        clear();
        const forecast = rules.ask(`aim ${unit.id} ${weapon.id} ${target.id} ${mode}`);
        marks.dashes(unit, target, 0.25, forecast.why ? PAINT.blocked : PAINT.aim);
        if (forecast.why) return { why: forecast.why };
        const warning = warnOf(forecast);
        return { order: `fire ${unit.id} ${weapon.id} ${target.id} ${mode}`, words: [describeOdds(forecast, target), warning].filter(Boolean).join(' '), isRisky: Boolean(warning) };
    }

    function warnOf({ own }) {
        const names = own.map(id => figures.get(id)?.unit).filter(Boolean).map(unit => firstName(unit.name));
        return names.length ? `Careful: ${names.join(' and ')} would be in the blast.` : '';
    }

    function fireAtGround(unit, weapon, at) {
        clear();
        const forecast = rules.ask(`aimat ${unit.id} ${weapon.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`);
        if (weapon.smoke || weapon.rings.length) drawBurst(at, weapon.rings, weapon.smoke ? 11 : 0);
        marks.ring(unit.x, unit.z, weapon.range - 0.3, weapon.range + 0.3, PAINT.range);
        if (forecast.why) return { why: forecast.why };
        const warning = warnOf(forecast);
        if (!weapon.smoke) tag(warning ? 'Friends inside' : `${forecast.foes} in the blast`, at.x, at.z, Boolean(warning));
        return { order: `fireat ${unit.id} ${weapon.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`, words: warning, isRisky: Boolean(warning) };
    }

    /** The rings of a blast, or the cloud of a smoke round. */
    function drawBurst(at, [lethal, severe, light], cloud) {
        if (cloud) {
            marks.ring(at.x, at.z, 0, cloud, PAINT.smoke);
            return;
        }
        marks.ring(at.x, at.z, 0, lethal, PAINT.lethal);
        marks.ring(at.x, at.z, lethal, severe, PAINT.severe);
        marks.ring(at.x, at.z, severe, light, PAINT.light);
    }

    /** Fire from above. The outer ring is how far off the first rounds may be: somebody watches them and corrects. */
    function callFire(unit, { battery, isSmoke }, at) {
        clear();
        const place = `${battery} ${Number(isSmoke)} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`;
        const { why, min, range, rings, cloud, observer, byAlly, error, corrects, own } = rules.ask(`aimfire ${unit.id} ${place}`);
        const widest = corrects ? 0 : error * 1.5;
        drawBurst(at, rings, cloud);
        if (range) for (const reach of [min, range]) marks.ring(unit.x, unit.z, reach - 0.3, reach + 0.3, PAINT.range);
        if (widest) marks.ring(at.x, at.z, widest - 0.3, widest, PAINT.areaEdge);
        const caller = unit.name ? firstName(unit.name) : 'The drone';
        if (!observer) return { why: range ? 'None of your people sees this place, so nobody can correct the fire.' : `${caller} does not see this place. Let somebody call who does.` };
        if (why) return { why };
        const watcher = byAlly ? 'One of your allies' : firstName(observer);
        const metres = `${Math.round(widest / 5) * 5} m off`;
        tag(own ? 'Friends close by' : corrects ? 'corrected' : `up to ${metres}`, at.x, at.z, own > 0);
        const words = corrects ? `${watcher} has seen the last ones fall. These come nearer.` : `${watcher} watches where it falls. The first rounds may be ${metres}, the next ones less.`;
        return { order: `callfire ${unit.id} ${place}`, words: own ? `${words} Friends are close, so you will be asked first.` : words, isRisky: own > 0 };
    }

    function suppress(unit, weapon, at) {
        clear();
        marks.ring(at.x, at.z, 0, 14, PAINT.area);
        marks.ring(at.x, at.z, 13.6, 14, PAINT.areaEdge);
        marks.dashes(unit, at, 0.25, PAINT.aim);
        if (Math.hypot(at.x - unit.x, at.z - unit.z) > weapon.range) return { why: 'Out of range' };
        return { order: `suppress ${unit.id} ${weapon.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`, words: 'Few hits, but everyone in the circle aims and moves worse.' };
    }

    function sector(unit, weapon, at, isFinal) {
        clear();
        const line = `${isFinal ? 'final' : 'sector'} ${unit.id} ${weapon.id} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`;
        const sectorAhead = rules.ask(line);
        drawSector(unit, sectorAhead, PLANNED, planned);
        requestFrame();
        const times = sectorAhead.shots === 1 ? 'once' : sectorAhead.shots === 2 ? 'twice' : `up to ${sectorAhead.shots} times`;
        return {
            order: line,
            words: `${isFinal ? 'Fires on whoever crosses this line' : 'Fires on whoever moves in here on the enemy’s turn'}, ${times}. Takes all the points he has left: the more there are, the more often he fires.`,
        };
    }

    function call(kind, at) {
        clear();
        marks.ring(at.x, at.z, 0, 12, PAINT.area);
        marks.ring(at.x, at.z, 11.5, 12, PAINT.areaEdge);
        return { order: `call ${kind} ${at.x.toFixed(1)} ${at.z.toFixed(1)}`, words: 'The tank and the squad set off when you end your turn.' };
    }

    /** The chance to hit every enemy in sight with this weapon, by unit id. */
    function oddsFor(unit, weapon, mode, state) {
        const odds = new Map();
        if (weapon.smoke || weapon.id === 'frag') return odds;
        for (const target of state.units) {
            if (target.side === 0) continue;
            const forecast = rules.ask(`aim ${unit.id} ${weapon.id} ${target.id} ${mode}`);
            odds.set(target.id, forecast.why || forecast.p < 0 ? '–' : percent(chanceOf(forecast)));
        }
        return odds;
    }

    return { clear, showSectors, showStanding, move, fireAtUnit, fireAtGround, callFire, suppress, sector, call, oddsFor };
};
