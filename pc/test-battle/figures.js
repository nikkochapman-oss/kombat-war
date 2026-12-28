// The soldiers, vehicles and drones on the field: their models, the ring at their feet and the tag over their heads.
// The rules' state is a list of what the player can see. sync() makes the picture match it.
/* global Client, THREE, G, Vehicles, Infantry, kindAt, ground, surface */
Client.createFigures = ({ scene, camera, labels, marks, effects, book, requestFrame }) => {
    const VEHICLE_SCALE = 1.7;
    const DRONE_SCALE = 2.2;
    const SOLDIER_SCALE = 2;
    const DRONE_HEIGHT = 15; // metres above the ground
    const TAP_RADIUS = 36; // pixels
    const UP = new THREE.Vector3(0, 1, 0);
    const LOOKS = { uaRadioFpv: 'ghoul', quad: 'fpv' }; // drones that the phone game does not have borrow the shape of one like them
    const ROLES = { Leader: 'leader', Rifle: 'rifle', Gunner: 'mg', Rocket: 'at', Medic: 'rifle', Pilot: 'pilot' };
    const ALERTS = { covering: 'Covering', reloading: 'Reloading', holding: 'Holding fire', spent: 'Has fired' };

    const byUnit = new Map(); // unit id -> figure
    const bodies = new Map(); // id that the unit had -> { model, tag }
    const wrecks = new Map(); // place -> model
    const collectionPoints = new Map(); // place -> { mesh, tag }
    const slope = new THREE.Vector3();
    const heading = new THREE.Quaternion();
    const tilt = new THREE.Quaternion();

    const isSoldier = kind => book.kinds[kind].soldier;
    const { firstName } = book;

    // ── Making and removing ──

    /** One man from the squad that the phone game draws. */
    function makeSoldier(kind) {
        const { faction } = book.kinds[kind];
        const role = ROLES[kind.slice(2)];
        const squad = Infantry.makeSquad(faction, role === 'pilot' ? 'pilot' : 'squad');
        const place = role === 'pilot' ? 0 : ['leader', 'at', 'mg', 'rifle'].indexOf(role);
        const man = squad.userData.men[place];
        for (const other of [...squad.children]) if (other !== man) dispose(other);
        const model = new THREE.Group();
        man.position.set(0, 0, 0);
        man.scale.setScalar(SOLDIER_SCALE);
        model.add(man);
        model.userData.men = [man];
        return model;
    }

    function makeModel({ kind, side }) {
        if (isSoldier(kind)) return makeSoldier(kind);
        const { air, faction } = book.kinds[kind];
        const model = Vehicles.make(LOOKS[kind] || kind, air ? (side ? 'RU' : 'UA') : faction); // both sides fly the same drones
        model.scale.setScalar(book.kinds[kind].air ? DRONE_SCALE : VEHICLE_SCALE);
        return model;
    }

    /** Frees what one model has to itself. The rest is shared by all of its kind. */
    function dispose(model) {
        const { track } = model.userData;
        model.traverse(part => {
            if (part.isSkinnedMesh) part.skeleton.dispose();
            if (track && part.material?.map === track) part.material.dispose();
        });
        track?.dispose();
    }

    function create(unit) {
        const soldier = isSoldier(unit.kind);
        const { air, size } = book.kinds[unit.kind];
        const element = Client.element('div', { class: `tag ${unit.side ? 'enemy' : unit.allied ? 'ally' : ''}` });
        const inner = soldier ? 1.3 : size * 1.25;
        const paint = unit.side ? marks.PAINT.RU : unit.allied ? marks.PAINT.blocked : marks.PAINT.UA;
        const figure = {
            id: unit.id,
            unit,
            model: makeModel(unit),
            soldier: null,
            x: unit.x,
            z: unit.z,
            face: unit.face,
            turret: 0, // against the hull
            speed: 0,
            low: 0, // how far a drone has come down from its flying height, 0..1
            element,
            odds: '',
            label: labels.add(element, { anchor: 'translate(-50%, -100%)' }),
            height: air ? DRONE_HEIGHT + 3 : soldier ? 5 : 8,
            paint,
            inner,
            outer: inner + (soldier ? 0.4 : 0.7),
            ring: marks.makeUnitRings(paint, 1),
        };
        figure.soldier = figure.model.userData.men?.[0] ?? null;
        scene.add(figure.model);
        byUnit.set(unit.id, figure);
        return figure;
    }

    function detach(figure) {
        marks.removeUnitRings(figure.ring);
        labels.remove(figure.label);
        byUnit.delete(figure.id);
        requestFrame();
    }

    function remove(figure) {
        detach(figure);
        scene.remove(figure.model);
        dispose(figure.model);
    }

    // ── Placing ──

    function place(figure) {
        const { model, x, z } = figure;
        const { air } = book.kinds[figure.unit.kind];
        const under = kindAt(x, z);
        model.position.set(x, surface(x, z), z);
        heading.setFromAxisAngle(UP, -figure.face);
        if (figure.soldier || air || under === G.BRIDGE) {
            model.quaternion.copy(heading);
        } else {
            slope.set(ground(x - 5, z) - ground(x + 5, z), 10, ground(x, z - 5) - ground(x, z + 5)).normalize();
            model.quaternion.copy(tilt.setFromUnitVectors(UP, slope)).multiply(heading);
        }
        if (model.userData.turret) model.userData.turret.rotation.y = -figure.turret;
        marks.moveUnitRing(figure.ring.children[0], x, z, figure.inner, figure.outer);
        Object.assign(figure.label, { x, y: surface(x, z) + figure.height * (1 - figure.low * 0.8), z });
        requestFrame();
    }

    // Poses of the phone game's soldiers. Variant 1 of 'aim' kneels.
    function rest(figure, posture = figure.unit.posture) {
        if (!figure.soldier) return;
        const { soldier } = figure.soldier.userData;
        const wasKneeling = soldier.variant === 1;
        soldier.variant = posture === 'crouch' ? 1 : 0;
        if (wasKneeling !== (soldier.variant === 1) && soldier.pose === 'aim') Infantry.pose(figure.soldier, 'idle');
        Infantry.pose(figure.soldier, posture === 'prone' ? 'prone' : posture === 'crouch' ? 'aim' : 'idle');
    }

    function pose(figure, name) {
        if (figure.soldier && !(name === 'aim' && figure.unit.posture === 'prone')) Infantry.pose(figure.soldier, name);
        requestFrame();
    }

    // ── Tags ──

    function writeTag(figure) {
        const { unit, element, odds } = figure;
        const { short, soldier } = { short: book.nameOf(unit.kind), soldier: isSoldier(unit.kind) };
        const words = [];
        if (soldier && unit.pinned) words.push('Pinned');
        else if (unit.side && unit.flying) words.push('Flies a drone'); // whoever sees him sees that
        else if (ALERTS[unit.alert] && !unit.allied && !book.kinds[unit.kind].air && (unit.side || unit.alert === 'covering' || unit.alert === 'holding')) words.push(ALERTS[unit.alert]);
        if (unit.hurt) words.push('wounded');
        if (unit.jamming) words.push('Jammer on');
        if (unit.waiting && !soldier) words.push('Waits for your call');
        // The allied soldiers have no names, and need no tag unless something is wrong with them.
        const isQuiet = unit.allied && soldier && !words.length;
        element.style.display = isQuiet ? 'none' : '';
        element.replaceChildren(unit.uid ? firstName(unit.name) : short);
        if (!soldier && unit.hp !== undefined) {
            const bar = Client.element('span', { class: 'hull' }, Client.element('i'));
            bar.firstChild.style.width = `${Math.round(unit.hp * 100)}%`;
            element.append(bar);
        }
        if (words.length) element.append(Client.element('small', {}, words.join(', ')));
        if (odds) element.append(Client.element('span', { class: 'odds' }, odds));
        figure.label.lastX = NaN; // its width has changed
    }

    /** Shows words such as a chance to hit over some units, and nothing over all others. */
    function showOdds(oddsById = new Map()) {
        for (const figure of byUnit.values()) {
            const odds = oddsById.get(figure.id) || '';
            if (odds === figure.odds) continue;
            figure.odds = odds;
            writeTag(figure);
        }
        requestFrame();
    }

    function highlight(id) {
        for (const figure of byUnit.values()) {
            figure.element.classList.toggle('big', figure.id === id);
            marks.paintUnitRings(figure.ring, figure.id === id ? marks.PAINT.selected : figure.paint);
        }
        requestFrame();
    }

    // ── The fallen ──

    /** The unit is down. Its model stays where it is, and is a body from now on. */
    function fall(figure) {
        const { id, model } = figure;
        if (!figure.soldier) return remove(figure);
        Infantry.pose(figure.soldier, 'dead');
        detach(figure);
        bodies.set(id, { model, tag: null });
        return undefined;
    }

    function syncBodies(casualties) {
        for (const casualty of casualties) {
            let body = bodies.get(casualty.id);
            if (!body) {
                body = { model: makeSoldier(casualty.kind), tag: null };
                Infantry.pose(body.model.userData.men[0], 'dead');
                scene.add(body.model);
                bodies.set(casualty.id, body);
            }
            const isLyingThere = !casualty.carrier && !casualty.safe;
            body.model.visible = isLyingThere;
            body.model.position.set(casualty.x, surface(casualty.x, casualty.z), casualty.z);
            if (body.tag) labels.remove(body.tag);
            body.tag = null;
            if (!isLyingThere || (!casualty.uid && casualty.dead)) continue;
            const state = casualty.sought ? 'Last seen here' : casualty.dead ? 'Dead' : casualty.collected ? 'At the collection point' : casualty.stable ? 'Bleeding stopped' : 'Down, bleeding';
            const name = casualty.uid ? firstName(casualty.name) : book.nameOf(casualty.kind);
            const element = Client.element('div', { class: `tag body ${casualty.dead ? 'dead' : ''}` }, name, Client.element('small', {}, state));
            body.tag = labels.add(element, { x: casualty.x, y: surface(casualty.x, casualty.z) + 3, z: casualty.z, anchor: 'translate(-50%, -100%)' });
        }
    }

    function syncWrecks(list, isFresh) {
        for (const { x, z, kind, face } of list) {
            const key = `${x} ${z}`;
            if (wrecks.has(key)) continue;
            const model = Vehicles.wreck(kind);
            model.scale.setScalar(VEHICLE_SCALE);
            model.position.set(x, surface(x, z), z);
            model.rotation.y = -face;
            scene.add(model);
            wrecks.set(key, model);
            if (isFresh) effects.burn(x, surface(x, z) + 2, z);
        }
    }

    /** A white disc with a red cross on the ground, and a tag that says whose point it is. */
    function syncPoints(points) {
        const present = new Set(points.map(({ x, z }) => `${x} ${z}`));
        for (const [key, { mesh, tag }] of collectionPoints) {
            if (present.has(key)) continue;
            scene.remove(mesh);
            labels.remove(tag);
            collectionPoints.delete(key);
        }
        for (const { x, z, rear } of points) {
            const key = `${x} ${z}`;
            if (collectionPoints.has(key)) continue;
            const mesh = new THREE.Group();
            const flat = (width, depth, color, lift) => {
                const part = new THREE.Mesh(new THREE.BoxGeometry(width, 0.15, depth), new THREE.MeshLambertMaterial({ color }));
                part.position.y = lift;
                mesh.add(part);
            };
            flat(9, 9, 0xf4f1e6, 0.2);
            flat(6, 1.8, 0xb3261e, 0.35);
            flat(1.8, 6, 0xb3261e, 0.35);
            mesh.position.set(x, surface(x, z), z);
            scene.add(mesh);
            const element = Client.element('div', { class: 'tag point' }, rear ? 'Rear collection point' : 'Collection point');
            collectionPoints.set(key, { mesh, tag: labels.add(element, { x, y: surface(x, z) + 1, z, anchor: 'translate(-50%, 60%)' }) });
        }
    }

    // ── Following the rules ──

    function syncUnit(unit) {
        const figure = byUnit.get(unit.id) || create(unit);
        Object.assign(figure, { unit, x: unit.x, z: unit.z, face: figure.soldier ? unit.aim : unit.face, speed: 0, low: 0 });
        if (figure.model.userData.turret) figure.turret = Client.turnBetween(unit.face, unit.aim);
        rest(figure);
        place(figure);
        writeTag(figure);
        return figure;
    }

    function sync(state) {
        const present = new Set(state.units.map(unit => unit.id));
        for (const figure of [...byUnit.values()]) if (!present.has(figure.id)) remove(figure);
        for (const unit of state.units) syncUnit(unit);
        syncBodies(state.casualties);
        syncWrecks(state.wrecks, false);
        syncPoints(state.points);
        effects.syncSmokes(state.smokes.map(({ x, z, r, ttl }) => ({ x, z, r, t: ttl + 2 })));
    }

    function clear() {
        for (const figure of [...byUnit.values()]) remove(figure);
        for (const { model, tag } of bodies.values()) {
            if (tag) labels.remove(tag);
            scene.remove(model);
            dispose(model);
        }
        for (const model of wrecks.values()) scene.remove(model);
        syncPoints([]);
        bodies.clear();
        wrecks.clear();
    }

    /** The figure nearest to a tap, or null. */
    function pick(screenX, screenY, accept = () => true) {
        let nearest = null;
        let best = TAP_RADIUS;
        for (const figure of byUnit.values()) {
            if (!accept(figure)) continue;
            const { air } = book.kinds[figure.unit.kind];
            for (const lift of air ? [0, DRONE_HEIGHT] : figure.soldier ? [1.5, figure.height + 1.5] : [2.5, figure.height + 1.5]) {
                const at = camera.project(figure.x, surface(figure.x, figure.z) + lift, figure.z);
                const distance = Math.hypot(at.x - screenX, at.y - screenY);
                if (distance >= best) continue;
                best = distance;
                nearest = figure;
            }
        }
        return nearest;
    }

    /** Where a shot leaves the figure. */
    function muzzleOf(figure, weapon) {
        const out = Client.point(figure.x, surface(figure.x, figure.z) + 3, figure.z);
        if (figure.soldier) return Infantry.muzzle(figure.soldier, out);
        const { muzzle, mgMuzzle, coaxMuzzle } = figure.model.userData;
        const tip = (weapon.id === 'coax' && coaxMuzzle) || (weapon.icon === 'mg' && mgMuzzle) || muzzle;
        if (!tip) return out;
        figure.model.updateMatrixWorld(true);
        return tip.getWorldPosition(out);
    }

    /** Moves all models on. Returns true while one of them needs more frames. */
    function step(seconds, dt) {
        let isMoving = false;
        for (const figure of byUnit.values()) {
            if (figure.soldier) isMoving = Infantry.tick(figure.model, seconds, dt) || isMoving;
            else isMoving = Vehicles.tick(figure.model, dt, figure.speed) || isMoving;
            const { body } = figure.model.userData;
            if (body) body.position.y = (DRONE_HEIGHT / DRONE_SCALE) * (1 - figure.low);
        }
        for (const { model } of bodies.values()) isMoving = Infantry.tick(model, seconds, dt) || isMoving;
        return isMoving;
    }

    return {
        get: id => byUnit.get(id),
        syncUnit,
        sync,
        syncWrecks,
        syncPoints,
        place,
        rest,
        pose,
        fall,
        remove,
        clear,
        showOdds,
        highlight,
        pick,
        muzzleOf,
        step,
    };
};
