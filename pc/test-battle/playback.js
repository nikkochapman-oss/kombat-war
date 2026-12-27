// Plays what the rules say has happened: walks, shots, blasts, losses and words. Hidden things never get this far,
// because bridge.cpp leaves them out.
/* global Client, Infantry, mid, surface */
Client.createPlayback = ({ timeline, camera, effects, audio, labels, figures, terrain, book, requestFrame, pace }) => {
    const ON_FOOT = 17; // metres per second, faster than life so that nobody has to wait
    const BY_VEHICLE = 26;
    const BY_AIR = 60;
    const ROCKETS = ['nlaw', 'law', 'rpg', 'arkan', 'tow'];
    const AID_WORDS = {
        treated: ['Bleeding stopped', 'good'],
        failed: ['Still bleeding', 'bad'],
        lifted: ['Picked up', 'plain'],
        setdown: ['Put down', 'plain'],
        collected: ['At the collection point', 'good'],
        safe: ['Safe', 'good'],
        died: ['Died of his wounds', 'bad'],
    };

    const toneFor = (side, isGoodForThem) => ((side === 0) === isGoodForThem ? 'good' : 'bad');
    const tween = (ms, step) => timeline.tween(ms * pace(), step);
    const wait = ms => timeline.wait(ms * pace());

    /** The figure of a unit. One that has only now come into sight is taken from the state after the order. */
    function figureOf(scene, id) {
        const known = figures.get(id);
        if (known) return known;
        const unit = scene.state.units.find(other => other.id === id);
        return unit ? figures.syncUnit(unit) : null;
    }

    // ── Moving ──

    async function playMove(scene, { id, unit, path, seen }) {
        const start = seen.indexOf(true);
        let figure = figures.get(id);
        if (!figure) {
            figure = figures.syncUnit({ ...unit, x: path[start][0], z: path[start][1] });
        }
        const { air } = book.kinds[figure.unit.kind];
        const isCrawling = figure.unit.posture === 'prone';
        const speed = air ? BY_AIR : figure.soldier ? ON_FOOT * (isCrawling ? 0.5 : 1) : BY_VEHICLE;
        await camera.bringIntoView(figure.x, figure.z);
        if (figure.soldier && !isCrawling) figures.pose(figure, 'run');
        const loop = air ? 'drone' : figure.soldier ? 'steps' : 'engine_track';
        audio.loop(loop, true);
        figure.speed = speed;
        figure.turret = 0;
        for (let i = 1; i < path.length; i++) {
            const [ax, az] = path[i - 1];
            const [bx, bz] = path[i];
            const length = Math.hypot(bx - ax, bz - az);
            if (length < 0.01) continue;
            if (!seen[i] && !seen[i - 1]) continue;
            const from = figure.face;
            const turn = Client.turnBetween(from, Math.atan2(bx - ax, az - bz));
            await tween((length / speed) * 1000, share => {
                figure.x = ax + (bx - ax) * share;
                figure.z = az + (bz - az) * share;
                figure.face = from + turn * Math.min(1, (share * length) / 4);
                figures.place(figure);
            });
        }
        audio.loop(loop, false);
        figure.speed = 0;
        figures.rest(figure);
        if (figure.unit.side === 0 && !figure.unit.allied) await camera.bringIntoView(figure.x, figure.z);
    }

    // ── Shooting ──

    async function turnTo(figure, x, z) {
        const heading = Math.atan2(x - figure.x, figure.z - z);
        const field = figure.model.userData.turret ? 'turret' : 'face';
        const from = figure[field];
        const turn = Client.turnBetween(from, field === 'turret' ? Client.turnBetween(figure.face, heading) : heading);
        if (Math.abs(turn) < 0.03) return undefined;
        return tween(mid(Math.abs(turn) * 260, 60, 500), share => {
            figure[field] = from + turn * share;
            figures.place(figure);
        });
    }

    /** Shows both ends of a shot, or at least the target. */
    async function frameShot(figure, x, z) {
        const margin = { left: 30, right: 30, top: 110, bottom: 20 };
        const isInView = at => camera.isInView(at.x, surface(at.x, at.z), at.z, margin);
        if (isInView({ x, z }) && (!figure || isInView(figure))) return;
        const from = figure || { x, z };
        const distance = Math.max(camera.pose.distance, Math.hypot(from.x - x, from.z - z) * 1.5);
        await camera.lookAt((from.x + x) / 2, (from.z + z) / 2, { distance, ms: 300 * pace() });
    }

    async function dive(scene, figure, shot) {
        audio.play('drone_dive', figure.x, figure.z);
        await frameShot(figure, shot.x, shot.z);
        const { x, z } = figure;
        const length = Math.hypot(shot.x - x, shot.z - z);
        await turnTo(figure, shot.x, shot.z);
        figure.speed = 60;
        await tween(mid(length * 7, 450, 1400), share => {
            figure.x = x + (shot.x - x) * share;
            figure.z = z + (shot.z - z) * share;
            figure.low = share ** 3 * 0.95;
            figures.place(figure);
        });
        figures.remove(figure);
        if (shot.shotDown || shot.astray) labels.note(shot.astray ? 'Lost its way' : 'Shot down', shot.x, shot.z, toneFor(figure.unit.side, false));
    }

    async function playShot(scene, shot) {
        const weapon = book.weapon(shot.kind, shot.weapon);
        const figure = figureOf(scene, shot.id);
        const isOpening = !scene.last || scene.last.id !== shot.id || scene.last.weapon !== shot.weapon || scene.last.reaction !== shot.reaction;
        scene.last = shot;
        if (weapon.suicide && figure) return dive(scene, figure, shot);

        if (isOpening) {
            await frameShot(figure, shot.x, shot.z);
            if (figure) {
                const isHisTrade = book.kinds[shot.kind].weapons.includes(weapon);
                const words = !isHisTrade ? weapon.short : !shot.reaction ? '' : figure.unit.alert === 'covering' ? 'Sector of fire!' : 'Snap shot!';
                if (words) labels.note(words, figure.x, figure.z, toneFor(figure.unit.side, true));
                figures.pose(figure, ROCKETS.includes(weapon.id) ? 'launch' : 'aim');
                await turnTo(figure, shot.x, shot.z);
                await wait(120);
            }
        }
        const from = figure ? figures.muzzleOf(figure, weapon) : Client.point(shot.from.x, surface(shot.from.x, shot.from.z) + 3, shot.from.z);
        const wide = shot.hit ? 0.3 : 2.4;
        const to = Client.point(shot.x + (Math.random() - 0.5) * wide, surface(shot.x, shot.z) + (shot.air ? 15 : shot.hit ? 2 : Math.random() * 3), shot.z + (Math.random() - 0.5) * wide);
        return fly(scene, { shot, weapon, figure, from, to, isOpening });
    }

    async function fly(scene, { shot, weapon, figure, from, to, isOpening }) {
        const direction = to.clone().sub(from).normalize();
        const strike = () => {
            const target = scene.targets.find(at => Math.hypot(at.x - shot.x, at.z - shot.z) < 3);
            effects.impact(to, shot.hit && target && !target.isSoldier ? 'metal' : 'dirt');
        };
        if (weapon.icon === 'mg') {
            effects.muzzle(from, direction, 0.16);
            if (isOpening) audio.play(weapon.id === 'ak' ? 'rifles' : weapon.id === 'hmg' ? 'hmg' : 'mg', from.x, from.z, 0.5, weapon.shots);
            scene.inFlight.push(timeline.follow(effects.tracer(from, to, { color: figure?.unit.side ? 0x9dffa0 : 0xffd98a, size: 0.45 })).then(strike));
            return wait(80);
        }
        if (weapon.arc) {
            if (figure?.soldier) Infantry.pose(figure.soldier, 'throw');
            await wait(400);
            return timeline.follow(effects.shell(from, to, { arc: 9, time: 0.7 * pace() }));
        }
        const isRocket = ROCKETS.includes(weapon.id);
        effects.muzzle(from, direction, isRocket ? 0.5 : shot.quick ? 0.3 : 0.9);
        camera.shake(isRocket || shot.quick ? 0.4 : 0.9);
        if (isRocket) {
            audio.play(weapon.id === 'nlaw' ? 'missile' : 'rocket', from.x, from.z, 1);
            await timeline.follow(effects.shell(from, to, { arc: weapon.top ? 10 : 0, time: mid(from.distanceTo(to) / 170, 0.3, 1.2), smoke: true }));
        } else {
            if (isOpening || !shot.quick) audio.play(shot.quick ? 'autocannon' : 'tank_gun', from.x, from.z, 1, weapon.shots);
            const flight = timeline.follow(effects.tracer(from, to, { color: 0xffb45c, size: shot.quick ? 0.9 : 1.5 }));
            if (shot.quick) {
                scene.inFlight.push(flight.then(strike));
                return wait(130);
            }
            await flight;
        }
        strike();
        if (shot.hit) audio.play('hit_metal', shot.x, shot.z);
        return undefined;
    }

    async function playSuppression(scene, { id, weapon: name, x, z }) {
        const figure = figureOf(scene, id);
        if (!figure) return;
        const weapon = book.weapon(figure.unit.kind, name);
        await frameShot(figure, x, z);
        figures.pose(figure, 'aim');
        await turnTo(figure, x, z);
        labels.note('Keep their heads down!', figure.x, figure.z, 'plain');
        for (let burst = 0; burst < 3; burst++) {
            audio.play(weapon.id === 'ak' ? 'rifles' : 'mg', figure.x, figure.z, 0.5, 5);
            for (let i = 0; i < 5; i++) {
                const from = figures.muzzleOf(figure, weapon);
                const spotX = x + (Math.random() - 0.5) * 20;
                const spotZ = z + (Math.random() - 0.5) * 20;
                const to = Client.point(spotX, surface(spotX, spotZ) + 0.5, spotZ);
                effects.muzzle(from, to.clone().sub(from).normalize(), 0.16);
                scene.inFlight.push(timeline.follow(effects.tracer(from, to, { color: 0xffd98a, size: 0.45 })).then(() => effects.impact(to, 'dirt')));
                await wait(70);
            }
            await wait(130);
        }
    }

    async function playBlast(scene, { x, z, rings }) {
        await land(scene);
        const [lethal] = rings;
        effects.blast(x, surface(x, z), z, rings.map(ring => ring * 0.8), {});
        audio.play(lethal > 9 ? 'blast_big' : lethal > 4.5 ? 'blast_small' : 'grenade', x, z, mid(lethal / 15, 0.2, 1));
        camera.shake(lethal * 0.12);
        terrain.addScar(x, z, lethal * 0.4);
        await wait(300);
    }

    /** Waits until every round that is still in the air has landed. */
    const land = scene => Promise.all(scene.inFlight.splice(0));

    // ── What came of it ──

    async function playDown(scene, { id, name }) {
        await land(scene);
        const figure = figures.get(id);
        if (!figure) return;
        const { side, uid } = figure.unit;
        if (figure.soldier) {
            labels.note(uid ? `${name} is down!` : 'Down', figure.x, figure.z, toneFor(side, false));
            figures.fall(figure);
        } else labels.note('Crew hit', figure.x, figure.z, toneFor(side, false));
        await wait(uid ? 700 : 200);
    }

    async function playLoss(scene, { id, kind, side, x, z }) {
        await land(scene);
        const figure = figures.get(id);
        if (!figure) return;
        if (figure.soldier) return void figures.fall(figure);
        figures.remove(figure);
        if (book.kinds[kind].air) {
            effects.blast(x, surface(x, z) + 14, z, [1.5, 3, 4], { air: 1 });
            audio.play('grenade', x, z, 0.3);
        } else {
            figures.syncWrecks(scene.state.wrecks, true);
            effects.blast(x, surface(x, z) + 2, z, [8, 14, 20], {});
            audio.play('blast_big', x, z, 0.9);
            camera.shake(1.5);
            labels.note('Destroyed', x, z, toneFor(side, false));
            await wait(400);
        }
    }

    function say(id, text, isGoodForThem) {
        const figure = figures.get(id);
        if (figure) labels.note(text, figure.x, figure.z, toneFor(figure.unit.side, isGoodForThem));
        return Boolean(figure);
    }

    async function playAid(scene, { what, id, name, x, z }) {
        const words = AID_WORDS[what];
        if (!words) return;
        await camera.bringIntoView(x, z);
        const isOurs = scene.state.casualties.some(casualty => casualty.id === id);
        if (!isOurs) return;
        labels.note(`${book.firstName(name)}: ${words[0].toLowerCase()}`, x, z, words[1]);
        await wait(500);
    }

    async function playLaunch(scene, { id }) {
        const figure = figureOf(scene, id);
        if (!figure) return;
        audio.loop('drone', true);
        await tween(700, share => {
            figure.low = 1 - share;
            figures.place(figure);
        });
        audio.loop('drone', false);
    }

    const players = {
        move: playMove,
        shot: playShot,
        suppress: playSuppression,
        blast: playBlast,
        down: playDown,
        dead: playLoss,
        aid: playAid,
        launch: playLaunch,
        async established(scene, { id, x, z }) {
            figures.syncPoints(scene.state.points);
            if (!say(id, 'Collection point is up', true)) labels.note('Collection point is up', x, z, 'good');
            await wait(400);
        },
        async overrun(scene, { x, z }) {
            await camera.bringIntoView(x, z);
            labels.note('Collection point overrun!', x, z, 'bad');
            figures.syncPoints(scene.state.points);
            await wait(900);
        },
        async hurt(scene, { id, amount }) {
            await land(scene);
            if (amount >= 1) say(id, figures.get(id)?.soldier ? 'Hit' : `Hull −${Math.round(amount)}`, false);
        },
        async graze(scene, { id }) {
            await land(scene);
            if (say(id, 'Light wound', false)) await wait(250);
        },
        async stopped(scene, { id }) {
            await land(scene);
            if (say(id, 'The plate holds', true)) await wait(250);
        },
        async firecalled(scene, { id, x, z, carried, rounds }) {
            const figure = figureOf(scene, id);
            if (!figure) return;
            if (!carried) labels.note(rounds > 1 ? `Falls in ${rounds} rounds` : 'Falls next round', x, z, 'plain');
            else {
                await turnTo(figure, x, z);
                figures.pose(figure, 'launch');
                labels.note('60 mm mortar', figure.x, figure.z, 'plain');
                audio.play('grenade', figure.x, figure.z, 0.3);
            }
            await wait(600);
        },
        async incoming(scene, { x, z, name }) {
            await land(scene);
            await camera.bringIntoView(x, z);
            labels.note(name, x, z, 'plain');
            audio.play('incoming', x, z);
            await wait(700);
        },
        async jamming(scene, { id, on }) { say(id, on ? 'Jammer on' : 'Jammer off', true); },
        async wild(scene, { id }) { say(id, 'Off the leash', false); },
        async calledback(scene, { id }) { say(id, 'Called back', true); },
        async broken(scene, { id, text }) {
            await land(scene);
            if (say(id, text, false)) await wait(350);
        },
        async explode(scene, { id }) {
            await land(scene);
            if (say(id, 'Ammunition goes up!', false)) await wait(300);
        },
        async abandon(scene, { id }) {
            if (say(id, 'Crew bails out', false)) await wait(500);
        },
        async smoke(scene, { id, x, z, r }) {
            const figure = figureOf(scene, id);
            if (figure) {
                await turnTo(figure, x, z);
                if (figure.soldier) Infantry.pose(figure.soldier, 'throw');
                await wait(400);
                await timeline.follow(effects.shell(figures.muzzleOf(figure, { id: 'smoke' }), Client.point(x, surface(x, z), z), { arc: 9, time: 0.6 }));
            }
            audio.play('smoke_pop', x, z);
            effects.syncSmokes([...scene.state.smokes, { x, z, r, ttl: 2 }].map(cloud => ({ ...cloud, t: 4 })));
        },
        async say(scene, { id, text, x, z }) {
            await land(scene);
            if (!figures.get(id)) labels.note(text, x, z, 'plain');
            else labels.note(text, figures.get(id).x, figures.get(id).z, 'plain');
            if (text === 'Contact!') audio.play('hub');
            await wait(text === 'Contact!' ? 450 : 150);
        },
    };

    /** Plays all events of an order, then makes the picture match the new state. */
    async function play(events, state) {
        const scene = {
            state,
            inFlight: [],
            last: null,
            targets: state.units.map(({ x, z, kind }) => ({ x, z, isSoldier: book.kinds[kind].soldier })),
        };
        for (const event of events) {
            await players[event.t]?.(scene, event);
            requestFrame();
        }
        await land(scene);
    }

    return { play };
};
