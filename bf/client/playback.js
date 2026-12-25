// Turns the list of events that the rules return for one order into something to watch, one event after another.
// The rules have already moved on; `battle` is the state after the order.
/* global Client, HUNTER, KINDS, mid, surface, spotsFrom */
Client.createPlayback = ({ timeline, camera, views, effects, terrain, audio, labels, gunfire }) => {
    const WALK_MARGINS = { left: 50, right: 70, top: 100, bottom: 30 };
    const DUST_EVERY = 7 / 60; // seconds
    const LOOK_EVERY = 6 / 60;
    const CLIMB_MS = 900; // for a drone to reach its flying height, or to come down

    // ── Moving ──

    /** Can the player see an enemy that stands at (x, z)? `probe` is a copy of that enemy, moved there for the test. */
    function isWatched(battle, probe, x, z) {
        probe.x = x;
        probe.z = z;
        return battle.units.some(
            own => own.side === Client.PLAYER && spotsFrom(battle, own, own.x, own.z, probe)
        );
    }

    /** The first spot of an enemy's path that the player can see, or null. Legs are also tested halfway. */
    function firstWatchedSpot(battle, probe, path) {
        for (let i = 0; i < path.length; i++) {
            const [x, z] = path[i];
            if (i) {
                const [px, pz] = path[i - 1];
                if (isWatched(battle, probe, (x + px) / 2, (z + pz) / 2)) return path[i];
            }
            if (isWatched(battle, probe, x, z)) return path[i];
        }
        return null;
    }

    /** Distance from the start of the path to each of its points. */
    function measure(path) {
        const lengths = [0];
        for (let i = 1; i < path.length; i++) {
            const [x, z] = path[i];
            const [px, pz] = path[i - 1];
            lengths.push(lengths[i - 1] + Math.hypot(x - px, z - pz));
        }
        return lengths;
    }

    /** Everything the player sees and hears of a walk depends on how the unit gets around. */
    function gaitOf({ air, inf, drive }) {
        if (air) return { sound: 'drone', metresPerMs: 0.14 };
        if (inf) return { sound: 'steps', metresPerMs: 0.035 };
        const sound = drive === 'track' ? 'engine_track' : 'engine_wheel';
        return { sound, metresPerMs: 0.075, raisesDust: true };
    }

    async function playMove({ battle }, event) {
        const view = views.get(event.id);
        const path = event.pts;
        const lengths = measure(path);
        const total = lengths[lengths.length - 1];
        if (!view || total < 1) return;

        const unit = battle.units.find(other => other.id === event.id);
        const probe = { loud: 0, ...unit, k: view.kind, side: view.side };
        const isEnemy = view.side === Client.ENEMY;
        const firstSeen = isEnemy ? firstWatchedSpot(battle, probe, path) : path[0];
        if (!firstSeen) {
            [view.x, view.z] = path[path.length - 1];
            views.show(view, false);
            views.place(view);
            return;
        }

        await camera.bringIntoView(...firstSeen);
        const gait = gaitOf(KINDS[view.kind]);
        audio.loop(gait.sound, true);
        if (view.soldiers) views.poseSquad(view, 'run');
        const [endX, endZ] = path[path.length - 1];
        const reform = unit && view.soldiers ? formationTween(view, unit, endX, endZ) : null;
        await walk(view, path, lengths, gait, {
            reform,
            isSeenAt: isEnemy ? (x, z) => isWatched(battle, probe, x, z) : null,
        });
        view.speed = 0;
        audio.loop(gait.sound, false);
        if (unit) view.face = unit.face;
        if (view.soldiers) views.poseSquad(view, 'idle');
        views.place(view);
    }

    /**
     * Lets the men of a squad go from where they stand to their new places. The offsets are counted from (x, z), where
     * the view will be at the end.
     */
    function formationTween(view, unit, x = view.x, z = view.z) {
        const from = view.formation.map(offset => ({ ...offset }));
        const to = unit.men.map(man => ({ x: unit.x + man.x - x, z: unit.z + man.z - z }));
        return share => {
            view.formation.forEach((offset, i) => {
                offset.x = from[i].x + (to[i].x - from[i].x) * share;
                offset.z = from[i].z + (to[i].z - from[i].z) * share;
            });
        };
    }

    /** Runs the men of a standing squad to their new places. */
    async function regroup(view, unit, ms = 650) {
        const reform = formationTween(view, unit);
        views.poseSquad(view, 'run');
        if (view.shown) audio.play('steps', view.x, view.z);
        await timeline.tween(ms, share => {
            reform(share);
            views.place(view);
        });
        views.poseSquad(view, 'idle');
    }

    const unitOf = ({ battle }, id) => battle.units.find(unit => unit.id === id);

    async function playForming(scene, event) {
        const view = views.get(event.id);
        const unit = unitOf(scene, event.id);
        if (view && unit) await regroup(view, unit);
    }

    /** The squad runs to the vehicle and is gone from the field. */
    async function playBoarding(scene, event) {
        const view = views.get(event.id);
        const carrier = views.get(event.carrier);
        if (!view) return;
        if (view.shown && carrier) {
            const inside = { x: carrier.x, z: carrier.z, men: view.formation.map(() => ({ x: 0, z: 0 })) };
            await regroup(view, inside);
            labels.note('Aboard', carrier.x, carrier.z, 'good');
        }
        views.remove(view);
    }

    async function playUnloading(scene, event) {
        const unit = unitOf(scene, event.id);
        const carrier = views.get(event.carrier);
        if (!unit || !carrier) return;
        const view = views.enter(scene.battle, unit, carrier);
        if (view.shown) await regroup(view, unit);
    }

    /** The crew compartment of a burning vehicle empties, more or less. */
    async function playBailOut(scene, event) {
        const unit = unitOf(scene, event.id);
        const text = event.n ? `${event.n} got out` : 'Nobody got out';
        labels.note(text, event.x, event.z, event.side === Client.ENEMY ? 'good' : 'bad');
        if (!unit) return;
        const view = views.enter(scene.battle, unit, event);
        if (view.shown) await regroup(view, unit);
    }

    /**
     * Moves the view along the path. `isSeenAt` is given for enemies only, which come and go behind cover; `reform`
     * for squads, whose men are in their new places on arrival.
     */
    function walk(view, path, lengths, gait, { isSeenAt, reform }) {
        const total = lengths[lengths.length - 1];
        const ms = mid(total / gait.metresPerMs, 350, 3200);
        let leg = 1;
        let untilDust = DUST_EVERY;
        let untilLook = LOOK_EVERY;

        return timeline.tween(ms, (share, dt) => {
            // Speed up over the first half, slow down over the second.
            const travelled = total * (share < 0.5 ? 2 * share * share : 1 - 2 * (1 - share) ** 2);
            while (leg < path.length - 1 && lengths[leg] < travelled) leg++;
            const [ax, az] = path[leg - 1];
            const [bx, bz] = path[leg];
            const along = (travelled - lengths[leg - 1]) / Math.max(0.01, lengths[leg] - lengths[leg - 1]);
            view.x = ax + (bx - ax) * along;
            view.z = az + (bz - az) * along;
            view.face +=
                Client.turnBetween(view.face, Math.atan2(bx - ax, az - bz)) * Client.easeShare(0.16, dt);
            view.turretYaw *= 1 - Client.easeShare(0.1, dt);
            view.speed = (total / ms) * 1000 * 4 * share * (1 - share) + 0.5;
            view.aimAt = null;
            reform?.(share);
            views.place(view);

            if (gait.raisesDust && view.shown && (untilDust -= dt) <= 0) {
                untilDust = DUST_EVERY;
                effects.dust(view.x, surface(view.x, view.z), view.z, 1);
            }
            if (isSeenAt && (untilLook -= dt) <= 0) {
                untilLook = LOOK_EVERY;
                views.show(view, isSeenAt(view.x, view.z));
            }
            if (view.shown) keepInView(view, dt);
        });
    }

    /** Lets the camera drift after a unit that is about to leave the picture. */
    function keepInView(view, dt) {
        if (camera.isInView(view.x, surface(view.x, view.z), view.z, WALK_MARGINS)) return;
        const share = Client.easeShare(0.06, dt);
        camera.pose.x += (view.x - camera.pose.x) * share;
        camera.pose.z += (view.z - camera.pose.z) * share;
        camera.apply();
    }

    // ── Drones ──

    /** The drone rises from its pilot's hands. */
    async function playLaunch({ battle }, event) {
        const drone = battle.units.find(unit => unit.id === event.id);
        if (!drone) return;
        const view = views.enterLow(battle, drone);
        if (view.shown) {
            await camera.bringIntoView(view.x, view.z);
            await climb(view, 1, 0);
        }
        view.dive = 0;
    }

    /** The drone flies home and lands. */
    async function playRecall(scene, event) {
        const view = views.get(event.id);
        const team = views.get(event.team);
        if (!view) return;
        if (view.shown && team) {
            const [fromX, fromZ] = [view.x, view.z];
            view.face = Math.atan2(team.x - fromX, fromZ - team.z);
            const way = Math.hypot(team.x - fromX, team.z - fromZ);
            const { sound, metresPerMs } = gaitOf(KINDS[view.kind]);
            audio.loop(sound, true);
            await timeline.tween(mid(way / metresPerMs, 200, 1800), share => {
                view.x = fromX + (team.x - fromX) * share;
                view.z = fromZ + (team.z - fromZ) * share;
                views.place(view);
            });
            audio.loop(sound, false);
            await climb(view, 0, 1);
        }
        views.remove(view);
    }

    /** `from` and `to` are shares of the way down to the ground. */
    async function climb(view, from, to) {
        const { sound } = gaitOf(KINDS[view.kind]);
        audio.loop(sound, true);
        await timeline.tween(CLIMB_MS, share => {
            view.dive = from + (to - from) * share * share * (3 - 2 * share);
            views.place(view);
        });
        audio.loop(sound, false);
    }

    // ── Hits and losses ──

    async function playBlast({ events, index }, event) {
        const [lethal] = event.r;
        const isBig = lethal > 6;
        const sound = lethal > 9 ? 'blast_big' : lethal > 4.5 ? 'blast_small' : 'grenade';
        effects.blast(event.x, surface(event.x, event.z), event.z, event.r, { air: event.air });
        audio.play(event.air ? 'airburst' : sound, event.x, event.z, mid(lethal / 15, 0.2, 1));
        camera.shake(lethal * 0.28);
        if (lethal > 2) terrain.addScar(event.x, event.z, lethal * 0.55);
        if (isBig) audio.rumble();
        if (!events[index + 1]?.quick) await timeline.wait(isBig ? 420 : 160);
    }

    function playHurt({ battle }, event) {
        const view = views.get(event.id);
        if (!view?.shown) return;
        if (event.n >= 1)
            labels.note(`−${event.n}`, event.x, event.z, view.side === Client.ENEMY ? 'good' : 'bad');
        const unit = battle.units.find(other => other.id === event.id);
        views.showHealth(view, unit);
    }

    function playSoldierDown(scene, event) {
        const view = views.get(event.id);
        if (!view) return;
        const { x, z } = view.soldiers[event.man].position;
        if (event.n && view.side === Client.PLAYER) labels.note(event.n, x, z, 'bad');
        views.dropSoldier(view, event.man);
    }

    /** Who got out of a burning vehicle. The player is told about his own people, and about one man on the other side. */
    async function playEscape(scene, { x, z, side, out, lost }) {
        const isOwn = side === Client.PLAYER;
        const isHunter = [...out, ...lost].includes(HUNTER.n);
        if (!isOwn && !isHunter) return;
        const [first] = out;
        const more = out.length > 1 ? ` and ${out.length - 1} more` : '';
        if (!isOwn) labels.note(out.includes(HUNTER.n) ? `${HUNTER.n} got away` : `${HUNTER.n} is dead`, x, z, 'good');
        else labels.note(first ? `${first}${more} got out` : 'Nobody got out', x, z, 'bad');
        await timeline.wait(500);
    }

    async function playLoss({ battle }, event) {
        await timeline.wait(120);
        const view = views.get(event.id);
        if (!view) return;
        if (view.soldiers) {
            labels.note(KINDS[event.k].team ? 'Team lost' : 'Squad lost', event.x, event.z, 'good');
            views.leaveRemains(view);
        } else {
            views.remove(view);
            if (KINDS[event.k].air) {
                effects.blast(event.x, surface(event.x, event.z) + 32, event.z, [2, 4, 6], { air: 1 });
                audio.play('grenade', event.x, event.z, 0.3);
                labels.note(event.adrift ? 'Pilot lost' : 'Shot down', event.x, event.z, event.side === Client.ENEMY ? 'good' : 'bad');
            } else playVehicleLoss(battle, event);
        }
        await timeline.wait(350);
    }

    function playVehicleLoss(battle, { x, z }) {
        const wreck = battle.wrecks.find(other => other.x === x && other.z === z);
        if (wreck) views.addWreck(wreck, true);
        effects.blast(x, surface(x, z) + 2, z, [9, 18, 28], {});
        audio.play('blast_big', x, z, 0.9);
        camera.shake(3);
        labels.note('Destroyed', x, z, 'good');
    }

    // ── Smoke and words ──

    async function playSmoke(scene, event) {
        const view = views.get(event.id);
        const isLast = scene.events[scene.index + 1]?.t !== 'smoke';
        if (view) await gunfire.turnTo(view, event.x, event.z);
        audio.play('smoke_pop', event.x, event.z);
        const from = view
            ? views.muzzleOf(view, { id: 'smoke' }, 0, Client.point(0, 0, 0))
            : Client.point(event.from.x, 5, event.from.z);
        const to = Client.point(event.x, surface(event.x, event.z), event.z);
        const flight = timeline.follow(effects.shell(from, to, { arc: 14, time: 0.55 }));
        if (isLast) {
            await flight;
            effects.syncSmokes(scene.battle.smokes);
        } else {
            scene.inFlight.push(flight);
            await timeline.wait(90);
        }
    }

    /** Words over a spot, or over a unit if the event names one and the player can see it. */
    function playWords(scene, event) {
        const view = views.get(event.id);
        const { x, z } = view || event;
        if (!view || view.shown) labels.note(event.text, event.x ?? x, event.z ?? z, 'good');
        if (event.text === 'Bounced') audio.play('bounce', x, z);
    }

    // ── The whole list ──

    const PLAYERS = {
        move: playMove,
        form: playForming,
        board: playBoarding,
        unload: playUnloading,
        bail: playBailOut,
        crew: playEscape,
        launch: playLaunch,
        recall: playRecall,
        shot: gunfire.playShot,
        blast: playBlast,
        down: playSoldierDown,
        hurt: playHurt,
        dead: playLoss,
        smoke: playSmoke,
        say: playWords,
    };

    /** Resolves when everything has been shown. Never resolves if the battle is dropped meanwhile (see timeline.js). */
    async function perform(battle, events) {
        const scene = { battle, events, index: 0, previousShot: null, burst: 1, shotsFired: 0, inFlight: [] };
        for (const [index, event] of events.entries()) {
            scene.index = index;
            await PLAYERS[event.t]?.(scene, event);
            const next = events[index + 1];
            const endsVolley = event.t === 'shot' && !(next?.t === 'shot' && next.id === event.id);
            if (endsVolley) await Promise.all(scene.inFlight.splice(0)); // hits show only once the rounds arrive
        }
        await Promise.all(scene.inFlight);
    }

    return { perform };
};
