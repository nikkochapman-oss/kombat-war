// What the player sees of each unit: its model, the ring at its feet and its health bar.
// A view may run behind the rules while an order is played out; sync() brings all of them level again.
/* global Client, THREE, KINDS, G, Vehicles, Infantry, alive, seen, kindAt, ground, surface */
Client.createUnitViews = ({ scene, camera, labels, marks, effects, requestFrame }) => {
    const TAP_RADIUS = 34; // pixels
    const BURNING_WRECKS = 4; // on a resumed battle only the latest wrecks still burn
    const VEHICLE_PIPS = 8;
    const WADING_DEPTH = 0.8;
    const DRONE_HEIGHT = 35; // metres above the ground, where the models fly
    const UP = new THREE.Vector3(0, 1, 0);

    const views = [];
    const viewById = new Map();
    const remains = []; // wrecks and fallen squads: scenery from now on

    const slope = new THREE.Vector3();
    const heading = new THREE.Quaternion();
    const tilt = new THREE.Quaternion();

    const get = id => viewById.get(id);

    // ── Making and removing ──

    function makeHealthBar(kind, faction) {
        const pips = KINDS[kind].inf ? KINDS[kind].men : VEHICLE_PIPS;
        return Client.element(
            'div',
            { class: `hp ${faction}` },
            Array.from({ length: pips }, () => Client.element('i'))
        );
    }

    function create(battle, unit) {
        const kind = KINDS[unit.k];
        const faction = battle.sides[unit.side];
        const model = Client.models.make(unit.k, faction);
        const bar = makeHealthBar(unit.k, faction);
        const view = {
            id: unit.id,
            kind: unit.k,
            side: unit.side,
            faction,
            model,
            soldiers: model.userData.men || null,
            formation: [], // where each soldier stands, seen from the middle of the squad
            x: unit.x,
            z: unit.z,
            face: unit.face,
            turretYaw: 0, // against the hull
            speed: 0,
            dive: 0, // how far a drone has come down from its flying height, 0..1
            shown: true,
            aimAt: null, // the point that a squad's soldiers turn to
            rings: marks.makeUnitRings(marks.PAINT[faction], kind.inf ? kind.men : 1),
            ringInner: kind.inf ? 1.5 : kind.size * 1.5,
            ringOuter: kind.inf ? 2 : kind.size * 1.5 + 0.7,
            ringX: NaN,
            ringZ: NaN,
            bar,
            label: labels.add(bar, { lift: 12 }),
            labelHeight: kind.air ? 26 : kind.inf ? 9 : 10,
        };
        scene.add(model);
        views.push(view);
        viewById.set(view.id, view);
        return view;
    }

    function detach(view) {
        marks.removeUnitRings(view.rings);
        labels.remove(view.label);
        views.splice(views.indexOf(view), 1);
        viewById.delete(view.id);
        requestFrame();
    }

    function remove(view) {
        detach(view);
        scene.remove(view.model);
        Client.models.dispose(view.model);
    }

    /** A lost squad stays on the field, but is no longer a unit. */
    function leaveRemains(view) {
        detach(view);
        remains.push(view.model);
    }

    function addWreck(wreck, isFresh) {
        const model = Client.models.makeWreck(wreck.k);
        const height = surface(wreck.x, wreck.z);
        model.position.set(wreck.x, height, wreck.z);
        model.rotation.y = -wreck.face;
        scene.add(model);
        remains.push(model);
        if (isFresh) effects.burn(wreck.x, height + 2, wreck.z);
    }

    function addWrecks(wrecks) {
        wrecks.forEach((wreck, i) => addWreck(wreck, i >= wrecks.length - BURNING_WRECKS));
    }

    /** Empties the field and frees everything on it. */
    function clear() {
        while (views.length) remove(views[views.length - 1]);
        for (const model of remains) {
            scene.remove(model);
            Client.models.dispose(model);
        }
        remains.length = 0;
    }

    // ── Placing ──

    function placeSquad(view) {
        for (let i = 0; i < view.formation.length; i++) {
            const soldier = view.soldiers[i];
            const ring = view.rings.children[i];
            ring.visible = !soldier.userData.fallen;
            if (soldier.userData.fallen) continue; // stays where he fell
            const x = view.x + view.formation[i].x;
            const z = view.z + view.formation[i].z;
            soldier.position.set(x, surface(x, z), z);
            marks.moveUnitRing(ring, x, z, view.ringInner, view.ringOuter);
            soldier.rotation.y = -(view.aimAt ? Math.atan2(view.aimAt.x - x, z - view.aimAt.z) : view.face);
        }
    }

    /** A crew's launcher stands in front of its first standing man. Nobody carries it in sight, so it is gone while they run. */
    function placeLauncher(view) {
        const { launcher } = view.model.userData;
        const gunner = launcher && firstStanding(view);
        if (!gunner) return;
        const { x, z } = gunner.position;
        const heading = -gunner.rotation.y;
        const ahead = 2.4;
        const aside = 1.1;
        launcher.position.x = x + Math.sin(heading) * ahead - Math.cos(heading) * aside;
        launcher.position.z = z - Math.cos(heading) * ahead - Math.sin(heading) * aside;
        launcher.position.y = surface(launcher.position.x, launcher.position.z);
        launcher.rotation.y = gunner.rotation.y;
    }

    function placeVehicle(view) {
        const { model, x, z } = view;
        const under = kindAt(x, z);
        model.position.set(x, surface(x, z) - (under === G.WATER ? WADING_DEPTH : 0), z);
        heading.setFromAxisAngle(UP, -view.face);
        if (KINDS[view.kind].air || under === G.BRIDGE) {
            model.quaternion.copy(heading);
        } else {
            slope
                .set(ground(x - 5, z) - ground(x + 5, z), 10, ground(x, z - 5) - ground(x, z + 5))
                .normalize();
            model.quaternion.copy(tilt.setFromUnitVectors(UP, slope)).multiply(heading);
        }
        if (model.userData.turret) model.userData.turret.rotation.y = -view.turretYaw;
    }

    /** Puts model, ring and bar where the view says. Called every frame while a unit moves. */
    function place(view) {
        if (view.soldiers) {
            placeSquad(view);
            placeLauncher(view);
        } else placeVehicle(view);
        if (!view.soldiers && !(Math.hypot(view.ringX - view.x, view.ringZ - view.z) <= 0.4)) {
            view.ringX = view.x;
            view.ringZ = view.z;
            marks.moveUnitRing(view.rings.children[0], view.x, view.z, view.ringInner, view.ringOuter);
        }
        view.label.x = view.x;
        view.label.y = surface(view.x, view.z) + view.labelHeight;
        view.label.z = view.z;
        requestFrame();
    }

    function show(view, isShown) {
        view.shown = view.label.shown = isShown;
        view.model.visible = view.rings.visible = isShown;
        view.bar.style.display = isShown ? '' : 'none';
        requestFrame();
    }

    // ── Health ──

    function lightPips(view, count) {
        const pips = view.bar.children;
        for (let i = 0; i < pips.length; i++) pips[i].classList.toggle('on', i < count);
    }

    /** `unit` is missing once the unit is destroyed. */
    function showHealth(view, unit) {
        if (!unit) lightPips(view, 0);
        else if (view.soldiers) lightPips(view, alive(unit));
        else lightPips(view, Math.ceil((unit.hp / KINDS[view.kind].hp) * VEHICLE_PIPS - 0.01));
    }

    function dropSoldier(view, index) {
        const soldier = view.soldiers[index];
        soldier.userData.fallen = true;
        Infantry.pose(soldier, 'dead');
        const lit = view.bar.querySelectorAll('.on');
        lit[lit.length - 1]?.classList.remove('on');
        requestFrame();
    }

    function poseSquad(view, pose) {
        for (const soldier of view.soldiers) if (!soldier.userData.fallen) Infantry.pose(soldier, pose);
        const { launcher } = view.model.userData;
        if (launcher) launcher.visible = pose !== 'run';
    }

    const firstStanding = view => view.soldiers.find(soldier => !soldier.userData.fallen);
    /** The man with the launch tube for as long as he stands, then somebody else. */
    const gunnerOf = view =>
        view.soldiers.find(({ userData }) => !userData.fallen && userData.soldier.kit.tube) || firstStanding(view);

    // ── Following the rules ──

    function syncSoldiers(view, unit) {
        view.formation = unit.men.map(({ x, z }) => ({ x, z }));
        if (view.model.userData.launcher) view.model.userData.launcher.visible = true;
        view.soldiers.forEach((soldier, i) => {
            const isStanding = unit.men[i].hp > 0;
            if (!isStanding) soldier.userData.fallen = true;
            soldier.visible = isStanding;
            const isDugIn = kindAt(unit.x + unit.men[i].x, unit.z + unit.men[i].z) === G.TRENCH;
            if (isStanding) Infantry.pose(soldier, isDugIn ? 'prone' : 'idle');
        });
    }

    /** Enemies only show once the battle has begun: set-up is no time for scouting. */
    const isVisible = (battle, unit) =>
        unit.side === Client.PLAYER || (!battle.setup && seen(battle, Client.PLAYER, unit));

    /** A squad that steps out of a vehicle: all its men start at the vehicle's door. */
    function enter(battle, unit, { x, z }) {
        const view = get(unit.id) || create(battle, unit);
        syncSoldiers(view, unit);
        view.x = x;
        view.z = z;
        view.formation = unit.men.map(() => ({ x: 0, z: 0 }));
        place(view);
        showHealth(view, unit);
        show(view, isVisible(battle, unit));
        return view;
    }

    /** A drone that has just been launched, still down at its pilot's hands. */
    function enterLow(battle, drone) {
        const view = get(drone.id) || create(battle, drone);
        view.face = drone.face;
        view.dive = 1;
        place(view);
        showHealth(view, drone);
        show(view, isVisible(battle, drone));
        return view;
    }

    /** Makes the picture match the rules exactly. */
    function sync(battle) {
        for (let i = views.length - 1; i >= 0; i--) {
            if (!battle.units.some(unit => unit.id === views[i].id)) remove(views[i]);
        }
        for (const unit of battle.units) {
            const view = get(unit.id) || create(battle, unit);
            view.x = unit.x;
            view.z = unit.z;
            view.face = unit.face;
            view.speed = 0;
            view.dive = 0;
            view.aimAt = null;
            if (view.model.userData.gun) view.model.userData.gun.rotation.x = 0;
            if (view.soldiers) syncSoldiers(view, unit);
            place(view);
            showHealth(view, unit);
            show(view, isVisible(battle, unit));
        }
    }

    function highlight(selectedId) {
        for (const view of views) {
            const isSelected = view.id === selectedId;
            view.bar.classList.toggle('big', isSelected);
            marks.paintUnitRings(view.rings, isSelected ? marks.PAINT.selected : marks.PAINT[view.faction]);
        }
        requestFrame();
    }

    /** From a tap to a vehicle, or to the nearest standing soldier of a squad. */
    function distanceOnScreen(view, screenX, screenY) {
        const reach = (x, z, lift) => {
            const at = camera.project(x, surface(x, z) + lift, z);
            return Math.hypot(at.x - screenX, at.y - screenY);
        };
        // A drone answers to a tap on itself and on its shadow.
        if (KINDS[view.kind].air) return Math.min(reach(view.x, view.z, DRONE_HEIGHT), reach(view.x, view.z, 0));
        if (!view.soldiers) return reach(view.x, view.z, 3);
        const standing = view.soldiers.filter(soldier => !soldier.userData.fallen);
        return Math.min(...standing.map(({ position }) => reach(position.x, position.z, 1.5)));
    }

    /** The unit nearest to a tap. While aiming, a tap between two units is more likely meant for the enemy. */
    function pick(screenX, screenY, { preferEnemy = false } = {}) {
        let nearest = null;
        let best = TAP_RADIUS;
        for (const view of views) {
            if (!view.shown) continue;
            const handicap = preferEnemy && view.side === Client.PLAYER ? 1.6 : 1;
            const distance = distanceOnScreen(view, screenX, screenY) * handicap;
            if (distance >= best) continue;
            best = distance;
            nearest = view;
        }
        return nearest;
    }

    /** Where a shot leaves the unit. `turn` spreads a squad's shots over its soldiers, unless `by` names the one. */
    function muzzleOf(view, weapon, turn, out, by) {
        const { launcher } = view.model.userData;
        if (launcher && weapon.setup) {
            launcher.updateWorldMatrix(true, false);
            return launcher.userData.muzzle.getWorldPosition(out.set(0, 0, 0));
        }
        if (view.soldiers) {
            const shooter = view.soldiers[by];
            if (shooter && !shooter.userData.fallen) return Infantry.muzzle(shooter, out);
            const standing = view.soldiers.filter(soldier => !soldier.userData.fallen);
            if (standing.length) return Infantry.muzzle(standing[turn % standing.length], out);
        }
        const { muzzle, mgMuzzle, coaxMuzzle, missileMuzzle } = view.model.userData;
        const isRoofGun = weapon.icon === 'mg' && weapon.id !== 'pkt'; // the MT-LB's only gun is its main one
        const tip =
            (weapon.id === 'tow' && missileMuzzle) ||
            // twin guns fire in turn
            (weapon.antiAir && turn % 2 && mgMuzzle) ||
            (weapon.id === 'coax' && coaxMuzzle) || (isRoofGun && mgMuzzle) || muzzle;
        if (!tip) return out.set(view.x, surface(view.x, view.z) + 5, view.z);
        view.model.updateMatrixWorld(true);
        return tip.getWorldPosition(out);
    }

    /** Animates all models. Returns true while one of them needs more frames. */
    function step(seconds, dt) {
        let isMoving = false;
        for (let i = 0; i < views.length; i++) {
            const view = views[i];
            if (!view.shown) continue;
            if (view.soldiers) isMoving = Infantry.tick(view.model, seconds, dt) || isMoving;
            else isMoving = Vehicles.tick(view.model, dt, view.speed) || isMoving;
            // vehicles.js has just put the drone back at its flying height, so the dive goes on top of that
            if (view.dive) view.model.userData.body.position.y *= 1 - view.dive;
        }
        for (let i = 0; i < remains.length; i++) {
            if (remains[i].userData.men) isMoving = Infantry.tick(remains[i], seconds, dt) || isMoving;
        }
        return isMoving;
    }

    return {
        all: views,
        get,
        sync,
        enter,
        enterLow,
        place,
        show,
        showHealth,
        dropSoldier,
        poseSquad,
        firstStanding,
        gunnerOf,
        remove,
        leaveRemains,
        addWreck,
        addWrecks,
        clear,
        highlight,
        pick,
        muzzleOf,
        step,
    };
};
