# Kombat-War 3D — studio spec

> **Where things live now**
> - `bf/data.js` units and weapons. `bf/core/` the rules: no browser, drawing or timing code, runs in Node, replayable from a seed. This is what the PC version should match; `docs/RULES.md` describes every formula.
> - `bf/client/` camera, touch, panels and playback. `bf/terrain.js`, `vehicles.js`, `infantry.js`, `effects.js`, `sound.js` make everything you see and hear. A PC version replaces all of these.
> - Tests: `node --test tests/core/*.test.js`, `python3 tests/client/smoke.py`, balance `node tests/battle3d.js 150`.
> - Where this spec says `sim.js` or `main.js`, read `bf/core/` and `bf/client/`.

A top-down, turn-based tactics game in the browser: movement in metres (Baldur's Gate 3 style), no grid, 3D models, a 1000 x 1400 m scrolling map. **The main device is a phone (390 px wide).** Look wanted by the owner: *clean graphics*, real vehicle models seen from above, terrain that looks as it should in a top-down game. Clean and stylised, not photoreal. Think a well-made modern mobile strategy game: solid shapes, clear silhouettes, natural summer colours of Ukrainian farmland, soft sun and shadows.

## Ground rules for every team
- Read `bf/data.js` (units, weapons) and `bf/sim.js` (map and rules) first. Do not edit files you do not own. Do not commit, push or publish.
- Plain script, no modules, no build step, no network, no external assets: everything is made in code. `THREE` is a global (r160, `bf/three.min.js`). Load order: three, `../game.js`, `data.js`, `sim.js`, then team files, then `main.js`.
- Wrap your file in an IIFE and expose exactly one global. Readable code, short comments, no minifying.
- Units are metres. x and z are the sim's x and z, y is up. `ground(x,z)` is terrain height; `surface(x,z)` also handles bridges and water.
- Facing: face 0 looks towards -z, growing clockwise seen from above, so forward = (sin face, 0, -cos face). Build models looking towards **-z**. The assembler sets `group.rotation.y = -face`.
- Camera: perspective, fov 35, pitch about 55 degrees, 60 to 700 m from the ground. Units are shown at 2x real size, so detail must read at about 40 to 120 px long.
- Phone budget for the whole scene: about 250 draw calls and 500k triangles. Merge geometry (vertex colours on one MeshLambertMaterial with flatShading are ideal). No per-frame allocations in update loops.
- The frame loop sleeps when nothing moves, so update functions return true while they still need frames.
- Test your part alone in headless Chrome with Playwright for Python (`/usr/bin/google-chrome`, args `--use-gl=swiftshader --enable-webgl --ignore-gpu-blocklist`), using a scratch page in `/tmp/studio/<team>/`, never in the repo. Look at your own screenshots from the real camera angle and improve what looks weak. The machine has 2 cores shared by six teams: render single frames, not videos.
- No brand logos, no "Z" or similar war symbols, no gore. Fallen soldiers simply lie down and fade.

## Contracts
**Terrain** `bf/terrain.js` -> `Terrain.build(scene, {quality: 1 | 0.5})` returns
`{ ground: Mesh, update(t, camera) -> bool, setFog(grid /*Uint8Array 0 hidden..255 seen*/, w, h), setReach(F | null), addScar(x, z, r) }`.
`F` is the result of `flood()` in sim.js: tint every cell where `F.cost[c] <= F.limit` with a soft fill and a clear edge line, smooth not blocky. All must match the sim's own map data (RIVER, BRIDGES, ROADS, WOODS, LINES, TRENCHES, MUD, HOUSES, `highMap`), since that is what blocks movement and sight. Buildings are about 8 m tall, trees about 9 m.

**Vehicles** `bf/vehicles.js` -> `Vehicles.make(kind, faction)` for kinds t64 t90 btr mtlb bohdana fpv ghoul lancet, returns a Group at real size, origin on the ground at the centre, with `userData = { turret, gun, muzzle, mgMuzzle, spin: [] }` (turret yaws about y, gun pitches about x, muzzle is an Object3D at the barrel tip; null when absent). `Vehicles.wreck(kind)` returns a burnt-out version. `Vehicles.tick(group, dt, speed) -> bool` turns wheels, tracks, rotors.

**Infantry** `bf/infantry.js` -> `Infantry.makeSquad(faction)` returns a Group whose `userData.men` is an array of 6 Object3D (the assembler sets each one's x, y, z and rotation.y). `Infantry.pose(man, 'idle' | 'run' | 'aim' | 'launch' | 'throw' | 'prone' | 'dead')`, `Infantry.tick(group, t, dt) -> bool`, `Infantry.muzzle(man, outVector3)`.

**Effects** `bf/effects.js` -> `Effects.create(scene)` returns `{ update(dt, camera) -> bool, muzzle(pos, dir, size), tracer(from, to, {color, size}) -> Promise, shell(from, to, {arc, time, smoke}) -> Promise, blast(x, y, z, rings /*[lethal, severe, light] m*/, {air}) , impact(pos, kind /*'dirt'|'metal'*/), syncSmokes(list /*{x,z,r,t}*/), burn(x, y, z) , dust(x, y, z, size), clearAll() }`. Promises resolve when the projectile arrives. Vectors are THREE.Vector3.

**Maps** `bf/core/maps.js` describes them, `bf/core/map.js` turns them into tables, `bf/terrain.js` draws the one in play. After a change run `python3 tools/map-pictures.py` for the menu pictures.

**Campaign** `bf/core/campaign.js`: missions, army, recruitment, settling up. `bf/client/headquarters.js` is its screen.

**Squads and riding** `bf/core/squads.js`: shapes, each man's cover and line of sight, boarding. A squad inside a vehicle is in `carrier.riders`, not in `state.units`.

**Sound** `bf/sound.js` -> `Sound = { unlock(), muted, setMuted(b), play(name, {near: 0..1, pan: -1..1, size: 0..1}), loop(name, on), names }`, all synthesised with Web Audio.
Names: tank_gun, autocannon, hmg, mg, rifles, rocket, missile, artillery, incoming, blast_small, blast_big, airburst, grenade, smoke_pop, bounce, hit_metal, drone_dive, move_track, move_wheel, move_foot, move_drone, select, tap, confirm, denied, turn, hub, win, lose. Loops: ambient, engine_track, engine_wheel, drone, steps.

When done, reply with: what you built, the file's size, any contract change, and known weak spots. Keep it under 200 words.
