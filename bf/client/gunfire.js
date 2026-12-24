// Plays one shot: laying the gun, the flash, the flight and the sound, by family of weapon.
// What the shot does to its target comes from the events that follow it (see playback.js).
/* global Client, KINDS, Infantry, mid, surface */
Client.createGunfire = ({ timeline, camera, viewport, views, effects, audio, labels }) => {
    const ROCKETS = ['atgm', 'nlaw', 'rpg', 'tow', 'arkan', 'stugna', 'stugnaHe', 'kornet', 'kornetTb', 'verba'];
    const MG_SOUND = { hmg: 'hmg', rifle: 'rifles' };
    const HOWITZER_ELEVATION = 0.75; // radians
    const DRONE_HEIGHT = 35; // metres above the ground, where the models fly

    const weaponOf = shot => KINDS[shot.k].weapons.find(weapon => weapon.id === shot.w);
    const isSameBurst = (a, b) => Boolean(a) && b.t === 'shot' && a.id === b.id && a.w === b.w;

    // ── Laying the gun ──

    /** Turns the turret, or the whole unit if it has none, or all soldiers of a squad, to a spot. */
    async function turnTo(view, x, z) {
        if (view.soldiers) {
            view.aimAt = { x, z };
            views.poseSquad(view, 'aim');
            views.place(view);
            return timeline.wait(220);
        }
        const heading = Math.atan2(x - view.x, view.z - z);
        const field = view.model.userData.turret ? 'turretYaw' : 'face';
        const wanted = field === 'turretYaw' ? Client.turnBetween(view.face, heading) : heading;
        const from = view[field];
        const turn = Client.turnBetween(from, wanted);
        if (Math.abs(turn) < 0.03) return undefined;
        return timeline.tween(mid(Math.abs(turn) * 380, 80, 700), share => {
            view[field] = from + turn * share;
            views.place(view);
        });
    }

    function raiseBarrel(view) {
        const { gun } = view.model.userData;
        if (gun) timeline.tween(350, share => (gun.rotation.x = HOWITZER_ELEVATION * share));
    }

    /** Before direct fire, zooms out far enough to show both ends of the shot. */
    async function frameShot(view, shot) {
        const at = camera.project(shot.x, 5, shot.z);
        const isOnScreen =
            at.x >= 0 && at.x <= viewport.width && at.y >= 60 && at.y <= viewport.height - viewport.dock;
        if (isOnScreen) return;
        const { x, z } = view || shot;
        const length = Math.hypot(shot.x - x, shot.z - z);
        const distance = Math.max(camera.pose.distance, length * 1.5);
        await camera.lookAt((shot.x + x) / 2, (shot.z + z) / 2, { distance, ms: 350 });
    }

    async function openFire(scene, shot, weapon, view) {
        scene.burst = scene.events.slice(scene.index).filter(event => isSameBurst(shot, event)).length;
        if (view && !shot.suicide) {
            if (view.shown) await camera.bringIntoView(view.x, view.z);
            await turnTo(view, shot.x, shot.z);
            if (weapon.arc) raiseBarrel(view);
        }
        if (!weapon.arc) await frameShot(view, shot);
    }

    // ── Families of weapons ── each gets { shot, weapon, view, from, to, direction, isOpening, isVisible }

    async function fireMachineGun(scene, { shot, weapon, view, from, to, direction, isOpening, isVisible }) {
        if (isVisible) effects.muzzle(from, direction, view?.soldiers ? 0.15 : 0.25);
        if (isOpening) {
            const rounds = scene.burst * (weapon.perMan ? 1 : 2);
            audio.play(MG_SOUND[weapon.id] || 'mg', from.x, from.z, 0.5, rounds);
        }
        const hitsArmour = shot.hit && !weapon.perMan && !scene.events.some(event => event.t === 'down');
        const flight = timeline.follow(effects.tracer(from, to, { color: 0xffd98a, size: 0.6 }));
        scene.inFlight.push(flight.then(() => effects.impact(to, hitsArmour ? 'metal' : 'dirt')));
        await timeline.wait(weapon.id === 'hmg' ? 130 : 70);
    }

    async function throwGrenade(scene, { view, from, to }) {
        const thrower = view?.soldiers && views.firstStanding(view);
        if (thrower) Infantry.pose(thrower, 'throw');
        await timeline.follow(effects.shell(from, to, { arc: 12, time: 0.7 }));
    }

    /** The shell leaves the picture at the gun and comes down again at the target. */
    async function fireHowitzer(scene, { shot, view, from, to, direction, isVisible }) {
        const isEnemy = view?.side === Client.ENEMY;
        audio.play('artillery', from.x, from.z, 1);
        if (isVisible) {
            effects.muzzle(from, direction.setY(1).normalize(), 1.4);
            camera.shake(1.2);
        }
        await timeline.wait(500);
        if (isEnemy) audio.play('incoming', shot.x, shot.z); // the player hears it before he sees where
        await camera.bringIntoView(shot.x, shot.z);
        if (!isEnemy) audio.play('incoming', shot.x, shot.z);
        const high = Client.point(shot.x + (from.x - shot.x) * 0.25, 190, shot.z + (from.z - shot.z) * 0.25);
        await timeline.follow(effects.shell(high, to, { arc: 0, time: 0.75 }));
    }

    async function fireRocket(scene, { shot, weapon, view, from, to, direction, isVisible }) {
        const gunner = view?.soldiers && views.firstStanding(view);
        if (gunner) {
            Infantry.pose(gunner, 'launch');
            await timeline.wait(250);
        }
        if (isVisible) {
            effects.muzzle(from, direction, 0.6);
            camera.shake(1.4);
        }
        audio.play(weapon.id === 'rpg' ? 'rocket' : 'missile', from.x, from.z, 1);
        const time = mid(from.distanceTo(to) / 260, 0.3, 1.5);
        await timeline.follow(effects.shell(from, to, { arc: weapon.top ? 14 : 0, time, smoke: true }));
        if (!weapon.blast) strikePlate(shot, to);
    }

    async function fireCannon(scene, { shot, weapon, from, to, direction, isOpening, isVisible }) {
        const sound = weapon.shots > 1 ? 'autocannon' : 'tank_gun';
        if (isVisible) effects.muzzle(from, direction, shot.quick ? 0.35 : 1);
        if (shot.quick) {
            if (isOpening) audio.play(sound, from.x, from.z, 1, scene.burst);
            scene.inFlight.push(timeline.follow(effects.tracer(from, to, { color: 0xffb45c, size: 1 })));
            return timeline.wait(140);
        }
        if (isVisible) camera.shake(1.4);
        audio.play(sound, from.x, from.z, 1);
        await timeline.follow(effects.tracer(from, to, { color: 0xffb45c, size: 1.8 }));
        if (!weapon.blast) strikePlate(shot, to);
        return undefined;
    }

    function strikePlate(shot, to) {
        effects.impact(to, shot.hit ? 'metal' : 'dirt');
        audio.play('hit_metal', shot.x, shot.z);
    }

    /** A one-way drone is its own shell: it flies into the target and is gone. */
    async function diveIntoTarget(view, shot) {
        audio.play('drone_dive', view.x, view.z);
        await camera.bringIntoView(shot.x, shot.z);
        views.show(view, true);
        const startX = view.x;
        const startZ = view.z;
        view.face = Math.atan2(shot.x - startX, startZ - shot.z);
        view.speed = 60;
        const length = Math.hypot(shot.x - startX, shot.z - startZ);
        await timeline.tween(mid(length * 3.2, 350, 1300), share => {
            view.x = startX + (shot.x - startX) * share;
            view.z = startZ + (shot.z - startZ) * share;
            view.dive = share ** 3 * 0.9;
            views.place(view);
        });
        views.remove(view);
        if (shot.shotDown) labels.note('Shot down', shot.x, shot.z, 'good');
    }

    // ── One shot ──

    function familyOf(weapon) {
        if (weapon.icon === 'mg') return fireMachineGun;
        if (weapon.id === 'frag') return throwGrenade;
        if (weapon.arc) return fireHowitzer;
        return ROCKETS.includes(weapon.id) ? fireRocket : fireCannon;
    }

    function muzzleOf(scene, shot, weapon, view) {
        if (view) return views.muzzleOf(view, weapon, scene.shotsFired++, Client.point(0, 0, 0), shot.by);
        return Client.point(shot.from.x, surface(shot.from.x, shot.from.z) + 4, shot.from.z);
    }

    /** Plays the shot at scene.index. */
    async function playShot(scene, shot) {
        const weapon = weaponOf(shot);
        const view = views.get(shot.id);
        const isOpening = !isSameBurst(scene.previousShot, shot);
        scene.previousShot = shot;

        // Firing gives a hidden enemy away, except artillery far behind the lines.
        if (view && !view.shown && view.side === Client.ENEMY && !weapon.arc) views.show(view, true);
        if (isOpening) await openFire(scene, shot, weapon, view);
        if (shot.suicide && view) return diveIntoTarget(view, shot);

        const from = muzzleOf(scene, shot, weapon, view);
        const to = Client.point(shot.x, surface(shot.x, shot.z) + (shot.hit ? 3 : 0.5), shot.z);
        if (shot.up) to.y = surface(shot.x, shot.z) + DRONE_HEIGHT;
        const direction = to.clone().sub(from).normalize();
        const isVisible = !view || view.shown;
        return familyOf(weapon)(scene, { shot, weapon, view, from, to, direction, isOpening, isVisible });
    }

    return { playShot, turnTo };
};
