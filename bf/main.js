// Kombat-War 3D — puts the pieces together: camera, touch and mouse, weapon bar, targeting, turns and playback.
(() => {
const $ = id => document.getElementById(id), SAVE = 'kombat-3d-1', PREF = 'kombat-3d-prefs', NAMES = { UA: 'Ukraine', RU: 'Russia' };
const store = { get(k) { try { return JSON.parse(localStorage.getItem(k)); } catch { return null; } }, set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch { } } };
const esc = s => String(s).replace(/[&<>"']/g, c => `&#${c.charCodeAt(0)};`), copy = o => JSON.parse(JSON.stringify(o)), nap = ms => new Promise(r => setTimeout(r, ms));
const V3 = THREE.Vector3, COLOR = { UA: 0x4d9bff, RU: 0xff5a3c }, CSS = { UA: '#6fb0ff', RU: '#ff806a' }, SCALE = 2;
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
let prefs = { side: 'UA', mute: false, ...store.get(PREF) };
let S = null, run = 0, busy = false, sel = null, gun = null, aim = null, plan = null, F = null, undo = [], dirty = true, inspect = null;
const cam = { x: 500, z: 1180, d: 260, yaw: 0 }, looks = new Map(), extras = [];

// ── SCENE ──
const canvas = $('view'), renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
renderer.shadowMap.enabled = true; renderer.shadowMap.type = THREE.PCFSoftShadowMap; renderer.setPixelRatio(Math.min(devicePixelRatio || 1, 2));
const scene = new THREE.Scene(), eye = new THREE.PerspectiveCamera(35, 1, 5, 2600); scene.background = new THREE.Color(0xb9c9c4); scene.fog = new THREE.Fog(0xb9c9c4, 900, 2300);
scene.add(new THREE.HemisphereLight(0xdfeaf5, 0x8a8458, 1.5)); const sun = new THREE.DirectionalLight(0xfff0d0, 2.5); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); sun.shadow.bias = -.0006; sun.shadow.normalBias = .6; scene.add(sun, sun.target);
const small = Math.min(innerWidth, innerHeight) < 600 && (navigator.deviceMemory || 4) < 4;
const land = Terrain.build(scene, { quality: small ? .5 : 1 }), fx = Effects.create(scene);
const play = (n, x, z, size = .5, shots) => { if (prefs.mute) return; try { const dx = (x ?? cam.x) - cam.x, dz = (z ?? cam.z) - cam.z, r = dx * Math.cos(cam.yaw) + dz * Math.sin(cam.yaw); Sound.play(n, { near: mid(1.15 - Math.hypot(dx, dz) / 700 - cam.d / 1400, .15, 1), pan: mid(r / 250, -.8, .8), size, shots }); } catch { } };
const loop = (n, on) => { try { Sound.loop(n, on && !prefs.mute); } catch { } };

function aimCamera() {
    cam.d = mid(cam.d, 60, 680); cam.x = mid(cam.x, 20, MW - 20); cam.z = mid(cam.z, 20, MH - 20);
    const pitch = .87 + mid((cam.d - 60) / 620, 0, 1) * .33, y = ground(cam.x, cam.z), h = Math.cos(pitch) * cam.d;
    eye.position.set(cam.x - Math.sin(cam.yaw) * h, y + Math.sin(pitch) * cam.d, cam.z + Math.cos(cam.yaw) * h); eye.lookAt(cam.x, y, cam.z);
    // shift the picture up so the dock does not cover the middle
    const w = innerWidth, H = innerHeight, D = $('dock').offsetHeight; eye.setViewOffset(w, H, 0, (D - 60) / 2, w, H); eye.updateMatrixWorld();
    const s = mid(cam.d * .75, 70, 420), c = sun.shadow.camera; c.left = c.bottom = -s; c.right = c.top = s; c.near = 10; c.far = 1400; c.updateProjectionMatrix(); sun.position.set(cam.x - 260, 520, cam.z - 190); sun.target.position.set(cam.x, y, cam.z); dirty = true;
}
function resize() { renderer.setSize(innerWidth, innerHeight, false); eye.aspect = innerWidth / innerHeight; eye.updateProjectionMatrix(); aimCamera(); }
const ray = new THREE.Raycaster(), P2 = new THREE.Vector2();
function pointAt(cx, cy) { // where a finger touches the ground
    P2.set(cx / innerWidth * 2 - 1, 1 - cy / innerHeight * 2); ray.setFromCamera(P2, eye); const o = ray.ray.origin, d = ray.ray.direction; if (d.y > -.05) return null;
    let t = Math.max(0, (60 - o.y) / d.y), last = t; for (let i = 0; i < 400; i++) { if (o.y + d.y * t < ground(o.x + d.x * t, o.z + d.z * t)) break; last = t; t += 5; } for (let i = 0; i < 8; i++) { const m = (t + last) / 2; o.y + d.y * m < ground(o.x + d.x * m, o.z + d.z * m) ? t = m : last = m; }
    return { x: o.x + d.x * t, z: o.z + d.z * t };
}
const tmp = new V3(); const onScreen = (x, y, z) => { tmp.set(x, y, z).project(eye); return { x: (tmp.x + 1) / 2 * innerWidth, y: (1 - tmp.y) / 2 * innerHeight, ok: tmp.z < 1 }; };
let glide = null;
function lookTo(x, z, d, ms = 450) { const a = { ...cam }, t0 = performance.now(); glide = t => { let k = calm ? 1 : Math.min(1, (t - t0) / ms); k = k * k * (3 - 2 * k); cam.x = a.x + (x - a.x) * k; cam.z = a.z + (z - a.z) * k; if (d) cam.d = a.d + (d - a.d) * k; aimCamera(); if (k >= 1) glide = null; }; return nap(calm ? 0 : ms); }
async function showSpot(x, z) { const p = onScreen(x, surface(x, z), z), D = $('dock').offsetHeight; if (p.x < 40 || p.x > innerWidth - 60 || p.y < 90 || p.y > innerHeight - D - 40) await lookTo(x, z); }

// ── LINES AND RINGS ON THE GROUND ──
const flat = (col, op) => new THREE.MeshBasicMaterial({ color: col, transparent: true, opacity: op, depthWrite: false, depthTest: false, side: THREE.DoubleSide, vertexColors: false });
function sheet(points, mat, order = 5) { const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(points.p, 3)); g.setIndex(points.i); const m = new THREE.Mesh(g, mat); m.renderOrder = order; m.frustumCulled = false; return m; }
function band(x, z, a, b, n = 72) { const p = [], i = []; for (let k = 0; k <= n; k++) { const t = k / n * Math.PI * 2, s = Math.sin(t), c = Math.cos(t); for (const r of [a, b]) p.push(x + s * r, surface(x + s * r, z + c * r) + .7, z + c * r); if (k < n) { const q = k * 2; i.push(q, q + 1, q + 2, q + 1, q + 3, q + 2); } } return { p, i }; }
function ribbon(pts, w, lift = .7) { const p = [], i = []; let n = 0; for (let k = 1; k < pts.length; k++) { const [ax, az] = pts[k - 1], [bx, bz] = pts[k], L = Math.hypot(bx - ax, bz - az), m = Math.max(1, Math.ceil(L / 6)), nx = -(bz - az) / L * w, nz = (bx - ax) / L * w; for (let q = k > 1 ? 0 : 0; q <= m; q++) { const x = ax + (bx - ax) * q / m, z = az + (bz - az) * q / m, y = surface(x, z) + lift; p.push(x + nx, y, z + nz, x - nx, y, z - nz); if (q) i.push(n - 2, n - 1, n, n - 1, n + 1, n); n += 2; } } return { p, i }; }
const M = { path: flat(0xffffff, .9), range: flat(0xff6a4a, .7), aim: flat(0xffd45c, .85), bad: flat(0x8a8a80, .8), r1: flat(0xff3a22, .42), r2: flat(0xff8a2a, .3), r3: flat(0xffd45c, .2), smoke: flat(0xffffff, .35), sel: flat(0xffffff, .95), UA: flat(COLOR.UA, .75), RU: flat(COLOR.RU, .75) };
let marks = []; const unmark = () => { marks.forEach(m => { scene.remove(m); m.geometry.dispose(); }); marks = []; dirty = true; }, mark = (g, mat, o) => { const m = sheet(g, mat, o); scene.add(m); marks.push(m); };
function redraw() { // everything that explains the current choice
    unmark(); tag('path', null); const u = unitBy(sel); land.setReach(null); if (!u || busy) return; const K = KINDS[u.k];
    if (gun) {
        const R = Math.min(reachOf(u, gun), 1600); if (gun.throwTo) mark(band(u.x, u.z, 43, 45), M.range); else if (R < 1300) mark(band(u.x, u.z, R - Math.max(1.4, cam.d / 180), R), M.range); if (gun.min) mark(band(u.x, u.z, gun.min - 1, gun.min), M.range);
        const t = target(); if (t) { const f = forecast(S, u, gun, t), ok = !f.why; if (Math.hypot(t.x - u.x, t.z - u.z) > 8) mark(ribbon([[u.x, u.z], [t.x, t.z]], .8, 1.4), ok ? M.aim : M.bad, 6);
            if (gun.clouds) { if (gun.throwTo) { const a = Math.atan2(t.x - u.x, u.z - t.z); for (let i = 0; i < gun.clouds; i++) { const b = a + (i - (gun.clouds - 1) / 2) * .55; mark(band(u.x + Math.sin(b) * gun.throwTo, u.z - Math.cos(b) * gun.throwTo, 0, gun.cloudR), M.smoke); } } else mark(band(t.x, t.z, 0, gun.cloudR), M.smoke); }
            else if (gun.blast) { const [a, b, c] = gun.blast; mark(band(t.x, t.z, 0, a), M.r1); mark(band(t.x, t.z, a, b), M.r2); mark(band(t.x, t.z, b, c), M.r3); } else mark(band(t.x, t.z, 6, 7.2), ok ? M.aim : M.bad, 6); }
    } else {
        if (u.left >= 3 && !u.side && isActive(S, u)) { F = F && F.id === u.id && F.left === u.left ? F : Object.assign(flood(u, u.left, S), { id: u.id, left: u.left }); land.setReach(F); }
        if (plan) { mark(ribbon(plan.pts, Math.max(.9, cam.d / 260)), M.path, 6); mark(band(plan.x, plan.z, K.size * .9, K.size * 1.15 + 1), M.path, 6); }
    }
}

// ── MODELS ON THE FIELD ──
const unitBy = id => S?.units.find(u => u.id === id), up = new V3(0, 1, 0), nrm = new V3(), q1 = new THREE.Quaternion(), q2 = new THREE.Quaternion();
function makeLook(u) {
    const K = KINDS[u.k], f = S.sides[u.side], L = { id: u.id, k: u.k, side: u.side, x: u.x, z: u.z, face: u.face, want: u.face, turn: 0, speed: 0, hp: health(u), shown: true, men: null };
    if (K.inf) { L.g = Infantry.makeSquad(f); L.men = L.g.userData.men; L.g.position.set(0, 0, 0); L.men.forEach(m => { m.scale.setScalar(1.9); }); } else { L.g = Vehicles.make(u.k, f); L.g.scale.setScalar(K.air ? 3.4 : SCALE); L.g.traverse(o => { if (o.isMesh && !K.air) { o.castShadow = true; } }); }
    L.ring = sheet({ p: [0, 0, 0], i: [] }, M[f], 3); scene.add(L.g, L.ring); L.bar = document.createElement('div'); L.bar.className = 'hp'; $('tags').append(L.bar); looks.set(u.id, L); place(L); drawBar(L, u); return L;
}
function place(L) {
    const K = KINDS[L.k], y = surface(L.x, L.z);
    if (L.men) { const u = unitBy(L.id), c = Math.cos(L.face), s = Math.sin(L.face); (u?.men || L.last || []).forEach((m, i) => { const o = L.men[i]; if (o.userData.fallen) return; const x = L.x + m.x, z = L.z + m.z; o.position.set(x, surface(x, z), z); o.rotation.y = -(L.aimAt ? Math.atan2(L.aimAt.x - x, z - L.aimAt.z) : L.face); }); if (u) L.last = copy(u.men); }
    else { L.g.position.set(L.x, y - (kindAt(L.x, L.z) === G.WATER ? .8 : 0), L.z); q1.setFromAxisAngle(up, -L.face); if (!K.air && kindAt(L.x, L.z) !== G.BRIDGE) { nrm.set(ground(L.x - 5, L.z) - ground(L.x + 5, L.z), 10, ground(L.x, L.z - 5) - ground(L.x, L.z + 5)).normalize(); q2.setFromUnitVectors(up, nrm); L.g.quaternion.copy(q2).multiply(q1); } else L.g.quaternion.copy(q1); const T = L.g.userData.turret; if (T) T.rotation.y = -L.turn; }
    if (!L.rx || Math.hypot(L.rx - L.x, L.rz - L.z) > .4) { L.rx = L.x; L.rz = L.z; const g = band(L.x, L.z, K.inf ? 11 : K.size * 1.5, K.inf ? 11.8 : K.size * 1.5 + .7, 48); L.ring.geometry.dispose(); L.ring.geometry = sheet(g, M.UA).geometry; } dirty = true;
}
function drawBar(L, u) { const K = KINDS[L.k], c = CSS[S.sides[L.side]], n = K.inf ? 6 : 8, on = u ? K.inf ? alive(u) : Math.ceil(u.hp / K.hp * 8 - .01) : 0; L.bar.innerHTML = Array.from({ length: n }, (_, i) => `<i${i < on ? ` style="background:${c}"` : ''}></i>`).join(''); }
function show(L, on) { L.shown = on; L.g.visible = L.ring.visible = on; L.bar.style.display = on ? '' : 'none'; dirty = true; }
function drop(id) { const L = looks.get(id); if (!L) return; scene.remove(L.g, L.ring); L.ring.geometry.dispose(); L.bar.remove(); looks.delete(id); dirty = true; }
function sync() { // make the picture match the rules exactly
    for (const id of [...looks.keys()]) if (!unitBy(id)) drop(id);
    for (const u of S.units) { const L = looks.get(u.id) || makeLook(u); L.x = u.x; L.z = u.z; L.face = u.face; L.aimAt = null; if (L.men) L.men.forEach((m, i) => { if (u.men[i].hp <= 0) { if (!m.userData.fallen) { m.userData.fallen = 1; Infantry.pose(m, 'dead'); } m.visible = false; } else Infantry.pose(m, kindAt(u.x, u.z) === G.TRENCH ? 'prone' : 'idle'); }); place(L); drawBar(L, u); show(L, seen(S, 0, u)); }
    fx.syncSmokes(S.smokes); fog(); dirty = true;
}
const FW = 40, FH = 56, fogMap = new Uint8Array(FW * FH);
function fog() { const mine = S.units.filter(u => !u.side); for (let j = 0; j < FH; j++) for (let i = 0; i < FW; i++) { const p = { x: (i + .5) * MW / FW, z: (j + .5) * MH / FH }; fogMap[j * FW + i] = mine.some(o => { const K = KINDS[o.k], d = Math.hypot(o.x - p.x, o.z - p.z); return d < 40 || d < K.sight && clear(S, o, K.eye, p, 1.5); }) ? 255 : 0; } land.setFog(fogMap, FW, FH); }
function wrecks() { for (const w of S.wrecks) addWreck(w, false); } function addWreck(w, fresh) { const g = Vehicles.wreck(w.k); g.scale.setScalar(SCALE); g.position.set(w.x, surface(w.x, w.z), w.z); g.rotation.y = -w.face; scene.add(g); extras.push(g); if (fresh || S.wrecks.indexOf(w) >= S.wrecks.length - 4) fx.burn(w.x, surface(w.x, w.z) + 2, w.z); }

// ── SMALL TAGS OVER THE FIELD ──
const tags = new Map(); function tag(key, text, x, z, cls = 'spot') { let t = tags.get(key); if (text === null) { t?.el.remove(); tags.delete(key); return; } if (!t) { t = { el: document.createElement('div') }; t.el.className = cls; $('tags').append(t.el); tags.set(key, t); } t.el.textContent = text; t.x = x; t.z = z; dirty = true; return t; }
let noteN = 0; function note(text, x, z, col = '#fff', lift = 0) { const k = 'n' + noteN++, t = tag(k, text, x, z, 'note'); t.el.style.color = col; t.born = performance.now(); t.lift = lift; setTimeout(() => tag(k, null), 1300); }
function putTags() { const now = performance.now(); for (const L of looks.values()) if (L.shown) { const K = KINDS[L.k], p = onScreen(L.x, surface(L.x, L.z) + (K.air ? 26 : K.inf ? 9 : 10), L.z); L.bar.style.transform = `translate(${p.x}px,${p.y - 12}px)`; L.bar.style.visibility = p.ok ? '' : 'hidden'; } for (const t of tags.values()) { const p = onScreen(t.x, surface(t.x, t.z) + 4, t.z), a = t.born ? (now - t.born) / 1300 : 0; t.el.style.transform = `translate(${p.x}px,${p.y - a * 46 - (t.lift || 0)}px) translate(-50%,${t.born ? '-140%' : '-160%'})`; if (t.born) { t.el.style.opacity = 1 - a * a; dirty = true; } } }

// ── FRAME LOOP ── sleeps when nothing changes
let slow = 0, tested = 0, level = 0; function pace(ms) { // drop detail on phones that cannot keep up
    if (level > 2 || ms > 400) return; slow += ms; if (++tested < 45) return; const avg = slow / tested; slow = tested = 0; if (avg < 34) return; level++; renderer.setPixelRatio(Math.min(devicePixelRatio || 1, [2, 1.5, 1.1, .85][level])); if (level > 1) { sun.shadow.mapSize.set(1024, 1024); sun.shadow.map?.dispose(); sun.shadow.map = null; } resize(); }
let prev = 0, shake = 0, lastIdle = 0, moving = false;
function frame(t) {
    requestAnimationFrame(frame); if (document.hidden) return; const dt = Math.min(.05, (t - prev) / 1000 || .016); if (glide) glide(t);
    const rate = fx.idleRate ? fx.idleRate() : 0, idle = t - lastIdle > 1000 / Math.max(rate, 12); if (!dirty && !moving && !idle && shake < .01 && !fxOn) return; if (t - prev < 400 && (moving || fxOn || glide)) pace(t - prev); prev = t; lastIdle = t;
    fxOn = fx.update(dt, eye); land.update(t / 1000, eye); let act = false; for (const L of looks.values()) if (L.shown) act = (L.men ? Infantry.tick(L.g, t / 1000, dt) : Vehicles.tick(L.g, dt, L.speed)) || act; for (const c of corpses) act = Infantry.tick(c, t / 1000, dt) || act;
    if (shake > .01) { eye.position.x += (Math.random() - .5) * shake; eye.position.y += (Math.random() - .5) * shake; shake *= .86; if (shake <= .01) aimCamera(); act = true; }
    renderer.render(scene, eye); dirty = act; putTags();
}
let fxOn = false; const corpses = [];

// ── PLAYBACK ──
const angleGap = (a, b) => ((b - a + Math.PI * 3) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI;
function tween(ms, f) { return new Promise(ok => { const t0 = performance.now(), go = () => { const k = Math.min(1, (performance.now() - t0) / (calm ? Math.min(ms, 80) : ms)); f(k); dirty = true; k < 1 ? requestAnimationFrame(go) : ok(); }; go(); }); }
const couldSee = (t, x, z) => S.units.some(o => !o.side && spotsFrom(S, o, o.x, o.z, { ...t, x, z }));
async function walk(e, u) {
    const L = looks.get(e.id); if (!L) return; const K = KINDS[L.k], P = e.pts, len = [0]; for (let i = 1; i < P.length; i++) len.push(len[i - 1] + Math.hypot(P[i][0] - P[i - 1][0], P[i][1] - P[i - 1][1])); const total = len.at(-1); if (total < 1) return;
    const probe = u || { k: L.k, side: L.side, loud: 0 }, hidden = L.side && !P.some((p, i) => couldSee(probe, ...p) || i && couldSee(probe, (p[0] + P[i - 1][0]) / 2, (p[1] + P[i - 1][1]) / 2)); if (hidden) { [L.x, L.z] = P.at(-1); show(L, false); place(L); return; }
    const first = P.find(p => !L.side || couldSee(probe, ...p)) || P[0]; await showSpot(...first); const ms = mid(total / (K.inf ? .035 : K.air ? .14 : .075), 350, 3200), snd = K.air ? 'drone' : K.inf ? 'steps' : K.drive === 'track' ? 'engine_track' : 'engine_wheel';
    loop(snd, true); moving = true; if (L.men) L.men.forEach(m => m.userData.fallen || Infantry.pose(m, 'run')); let seg = 1, puff = 0, chk = 0;
    await tween(ms, k => { const d = total * (k < .5 ? 2 * k * k : 1 - 2 * (1 - k) ** 2); while (seg < P.length - 1 && len[seg] < d) seg++; const a = P[seg - 1], b = P[seg], f = (d - len[seg - 1]) / Math.max(.01, len[seg] - len[seg - 1]); L.x = a[0] + (b[0] - a[0]) * f; L.z = a[1] + (b[1] - a[1]) * f; L.face += angleGap(L.face, Math.atan2(b[0] - a[0], a[1] - b[1])) * .16; L.speed = total / ms * 1000 * 4 * k * (1 - k) + .5; L.turn *= .9; L.aimAt = null; place(L);
        if (++puff % 7 === 0 && !K.air && !K.inf && L.shown) fx.dust(L.x, surface(L.x, L.z), L.z, 1); if (L.side && ++chk % 6 === 0) show(L, couldSee(probe, L.x, L.z)); const s = onScreen(L.x, surface(L.x, L.z), L.z); if (L.shown && (s.x < 50 || s.x > innerWidth - 70 || s.y < 100 || s.y > innerHeight - $('dock').offsetHeight - 30)) { cam.x += (L.x - cam.x) * .06; cam.z += (L.z - cam.z) * .06; aimCamera(); } });
    moving = false; L.speed = 0; loop(snd, false); if (u) L.face = u.face; if (L.men) L.men.forEach(m => m.userData.fallen || Infantry.pose(m, 'idle')); place(L);
}
async function swing(L, x, z) { // turn the gun, or the soldiers, to the target
    const a = Math.atan2(x - L.x, L.z - z), T = L.g.userData?.turret; if (L.men) { L.aimAt = { x, z }; L.men.forEach(m => m.userData.fallen || Infantry.pose(m, 'aim')); place(L); return nap(220); }
    const t0 = T ? L.turn : L.face, want = T ? angleGap(L.face, a) : a, g = angleGap(t0, want); if (Math.abs(g) < .03) return; await tween(mid(Math.abs(g) * 380, 80, 700), k => { const v = t0 + g * k; T ? L.turn = v : L.face = v; place(L); });
}
const BANG = { t64: 'tank_gun', t90: 'tank_gun', btr: 'autocannon', bohdana: 'artillery' };
function muzzleOf(L, mg, i = 0, id) { const v = new V3(), d = L.g.userData; if (L.men) { const live = L.men.filter(m => !m.userData.fallen); if (live.length) { Infantry.muzzle(live[i % live.length], v); return v; } } const m = id === 'coax' && d?.coaxMuzzle || mg && d?.mgMuzzle || d?.muzzle; if (m) { L.g.updateMatrixWorld(true); return m.getWorldPosition(v); } return v.set(L.x, surface(L.x, L.z) + 5, L.z); }
async function perform(evs) {
    const token = run; let shotN = 0, pending = [], lastShot = null, burst = 1;
    for (let i = 0; i < evs.length; i++) { const e = evs[i]; if (token !== run) return; const L = looks.get(e.id);
        if (e.t === 'move') await walk(e, unitBy(e.id));
        else if (e.t === 'say') { const p = L || e; if (!L || L.shown) note(e.text, e.x ?? p.x, e.z ?? p.z, '#ffe08a'); if (e.text === 'Bounced') play('bounce', p.x, p.z); }
        else if (e.t === 'shot') {
            const w = KINDS[e.k].weapons.find(w => w.id === e.w), mg = w.icon === 'mg', to = new V3(e.x, surface(e.x, e.z) + (e.hit ? 3 : .5), e.z);
            if (L && !L.shown && L.side && !w.arc) show(L, true);
            const opening = !(lastShot && lastShot.id === e.id && lastShot.w === e.w); if (opening) { burst = evs.slice(i).filter(q => q.t === 'shot' && q.id === e.id && q.w === e.w).length; if (L && !e.suicide) { if (L.shown) await showSpot(L.x, L.z); await swing(L, e.x, e.z); if (w.arc && L.g.userData?.gun) tween(350, k => L.g.userData.gun.rotation.x = .75 * k); } if (!w.arc) { const p = onScreen(e.x, 5, e.z); if (p.x < 0 || p.x > innerWidth || p.y < 60 || p.y > innerHeight - $('dock').offsetHeight) await lookTo((e.x + (L?.x ?? e.x)) / 2, (e.z + (L?.z ?? e.z)) / 2, Math.max(cam.d, Math.hypot(e.x - (L?.x ?? e.x), e.z - (L?.z ?? e.z)) * 1.5), 350); } } lastShot = e;
            if (e.suicide && L) { play('drone_dive', L.x, L.z); await showSpot(e.x, e.z); show(L, true); const x0 = L.x, z0 = L.z, dd = Math.hypot(e.x - x0, e.z - z0), body = L.g.userData.body || L.g, y0 = body.position.y; L.face = Math.atan2(e.x - x0, z0 - e.z); await tween(mid(dd * 3.2, 350, 1300), k => { L.x = x0 + (e.x - x0) * k; L.z = z0 + (e.z - z0) * k; L.speed = 60; place(L); body.position.y = (body === L.g ? body.position.y : y0) * (1 - k * k * k * .9); }); drop(e.id); if (e.shotDown) note('Shot down', e.x, e.z, '#ffe08a'); continue; }
            const from = L ? muzzleOf(L, mg && w.id !== 'pkt', shotN++, w.id) : new V3(e.from.x, surface(e.from.x, e.from.z) + 4, e.from.z), dir = to.clone().sub(from).normalize(), shown = !L || L.shown;
            if (mg) { if (shown) fx.muzzle(from, dir, L?.men ? .15 : .25); if (opening) play(w.id === 'hmg' ? 'hmg' : w.id === 'rifle' ? 'rifles' : 'mg', from.x, from.z, .5, burst * (w.perMan ? 1 : 2)); pending.push(fx.tracer(from, to, { color: 0xffd98a, size: .6 }).then(() => fx.impact(to, e.hit && !w.perMan && KINDS[e.k] && !evs.some(q => q.t === 'down') ? 'metal' : 'dirt'))); await nap(w.id === 'hmg' ? 130 : 70); }
            else if (w.id === 'frag') { if (L?.men) L.men.find(m => !m.userData.fallen) && Infantry.pose(L.men.find(m => !m.userData.fallen), 'throw'); await fx.shell(from, to, { arc: 12, time: .7 }); }
            else if (w.arc) { play('artillery', from.x, from.z, 1); if (shown) { fx.muzzle(from, dir.setY(1).normalize(), 1.4); shake = 1.2; } await nap(500); if (L?.side) play('incoming', e.x, e.z); await showSpot(e.x, e.z); if (!L?.side) play('incoming', e.x, e.z); await fx.shell(new V3(e.x + (from.x - e.x) * .25, 190, e.z + (from.z - e.z) * .25), to, { arc: 0, time: .75 }); }
            else { const rocket = ['atgm', 'nlaw', 'rpg'].includes(w.id); if (L?.men && rocket) { Infantry.pose(L.men.find(m => !m.userData.fallen), 'launch'); await nap(250); } if (shown) { fx.muzzle(from, dir, rocket ? .6 : e.quick ? .35 : 1); if (!e.quick) shake = Math.max(shake, 1.4); } if (opening || !e.quick) play(rocket ? (w.id === 'rpg' ? 'rocket' : 'missile') : BANG[e.k] || 'tank_gun', from.x, from.z, 1, e.quick ? burst : undefined); const D = from.distanceTo(to); const fly = rocket ? fx.shell(from, to, { arc: w.top ? 14 : 0, time: mid(D / 260, .3, 1.5), smoke: true }) : fx.tracer(from, to, { color: 0xffb45c, size: e.quick ? 1 : 1.8 }); if (e.quick) { pending.push(fly); await nap(140); } else { await fly; if (!w.blast) { fx.impact(to, e.hit ? 'metal' : 'dirt'); play('hit_metal', e.x, e.z); } } }
        }
        else if (e.t === 'blast') { const r = e.r[0]; fx.blast(e.x, surface(e.x, e.z), e.z, e.r, { air: e.air }); play(e.air ? 'airburst' : r > 9 ? 'blast_big' : r > 4.5 ? 'blast_small' : 'grenade', e.x, e.z, mid(r / 15, .2, 1)); shake = Math.max(shake, r * .28); if (r > 2) land.addScar(e.x, e.z, r * .55); try { if (r > 6) navigator.vibrate?.(prefs.mute ? 0 : 35); } catch { } if (evs[i + 1]?.t !== 'shot' || !evs[i + 1].quick) await nap(r > 6 ? 420 : 160); }
        else if (e.t === 'down') { if (L) { const m = L.men[e.man]; m.userData.fallen = 1; Infantry.pose(m, 'dead'); const c = L.bar.querySelectorAll('i[style]'); c[c.length - 1]?.removeAttribute('style'); dirty = true; } }
        else if (e.t === 'hurt') { if (L?.shown) { if (e.n >= 1) note('−' + e.n, e.x, e.z, L.side ? '#ffe08a' : '#ff9c86'); const u = unitBy(e.id); drawBar(L, u); } }
        else if (e.t === 'dead') { await nap(120); if (L) { if (L.men) { note('Squad lost', e.x, e.z, '#ffe08a'); corpses.push(L.g); L.ring.visible = false; L.bar.remove(); looks.delete(e.id); extras.push(L.g); } else { drop(e.id); if (!KINDS[e.k].air) { const w = S.wrecks.find(w => w.x === e.x && w.z === e.z); if (w) addWreck(w, true); fx.blast(e.x, surface(e.x, e.z) + 2, e.z, [9, 18, 28], {}); play('blast_big', e.x, e.z, .9); shake = 3; note('Destroyed', e.x, e.z, '#ffe08a'); } } await nap(350); } }
        else if (e.t === 'smoke') { if (L) { await swing(L, e.x, e.z); } play('smoke_pop', e.x, e.z); const a = L ? muzzleOf(L) : new V3(e.from.x, 5, e.from.z); const s = fx.shell(a, new V3(e.x, surface(e.x, e.z), e.z), { arc: 14, time: .55 }); pending.push(s); if (evs[i + 1]?.t !== 'smoke') await s; else await nap(90); if (evs[i + 1]?.t !== 'smoke') fx.syncSmokes(S.smokes); }
        const nx = evs[i + 1]; if (lastShot && e.t === 'shot' && (!nx || nx.t !== 'shot' || nx.id !== e.id)) { await Promise.all(pending); pending = []; }
    }
    await Promise.all(pending); if (token === run) { for (const L of looks.values()) if (L.g.userData?.gun) L.g.userData.gun.rotation.x = 0; sync(); }
}

// ── PANELS ──
const ICON = { ap: '<path d="M3 12h13M16 8l5 4-5 4zM5 9l-2 3 2 3"/>', heat: '<path d="M4 8h9l7 4-7 4H4zM8 8v8"/>', he: '<path d="M12 3v4M12 17v4M3 12h4M17 12h4M6 6l3 3M15 15l3 3M18 6l-3 3M9 15l-3 3"/>', missile: '<path d="M4 20l4-4M8 16L18 6l2-2-2 6L11 17zM6 12l-2 1M12 18l-1 2"/>', mg: '<path d="M3 9h7M13 9h2M18 9h3M3 15h2M8 15h7M18 15h3"/>', smoke: '<path d="M7 18a4 4 0 0 1-.5-8A5 5 0 0 1 16 8.5 4.5 4.5 0 0 1 17 18z"/>' };
const thumbs = {}; function thumb(k) { // a small picture of the real model
    const f = KINDS[k].side; if (thumbs[k]) return thumbs[k]; const s = new THREE.Scene(), c = new THREE.PerspectiveCamera(28, 1.6, .1, 200), W2 = 192, H2 = 120; s.add(new THREE.HemisphereLight(0xffffff, 0xb8b090, 3.2)); const l = new THREE.DirectionalLight(0xffffff, 2.6); l.position.set(-4, 8, 3); s.add(l); let g, d; if (KINDS[k].inf) { g = Infantry.makeSquad(f); g.userData.men.forEach((m, i) => m.position.set((i % 3 - 1) * 1.5, 0, (i / 3 | 0) * 1.4)); d = 7; } else { g = Vehicles.make(k, f); d = k === 'bohdana' ? 19 : KINDS[k].air ? 5.5 : 14; } g.rotation.y = -.9; s.add(g); const b = new THREE.Box3().setFromObject(g), m = b.getCenter(new V3()); if (KINDS[k].air) m.y = b.max.y - .6; c.position.set(m.x, m.y + d * .62, m.z + d * .8); c.lookAt(m);
    const rt = new THREE.WebGLRenderTarget(W2, H2, { samples: 4 }), buf = new Uint8Array(W2 * H2 * 4), a = renderer.getClearAlpha(); rt.texture.colorSpace = THREE.SRGBColorSpace; renderer.setRenderTarget(rt); renderer.setClearColor(0, 0); renderer.clear(); renderer.render(s, c); renderer.readRenderTargetPixels(rt, 0, 0, W2, H2, buf); renderer.setRenderTarget(null); renderer.setClearAlpha(a); rt.dispose(); const o = document.createElement('canvas'); o.width = W2; o.height = H2; const x = o.getContext('2d'), I = x.createImageData(W2, H2); for (let y = 0; y < H2; y++) I.data.set(buf.subarray((H2 - 1 - y) * W2 * 4, (H2 - y) * W2 * 4), y * W2 * 4); x.putImageData(I, 0, 0); return thumbs[k] = o.toDataURL(); }
const slug = n => n.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, ''), STAT = { fp: 'Firepower', def: 'Defense', spd: 'Speed', rng: 'Range', tec: 'Tech level' }, FLAG = { UA: '🇺🇦 Ukraine', RU: '🇷🇺 Russia', BOTH: '🇺🇦 Ukraine and 🇷🇺 Russia' };
function card(k, u) { const K = KINDS[k], c = K.info; return `<article class="card"><img ${K.inf ? `class="draw" src="${thumb(k)}"` : `src="photos/${slug(c.name)}.jpg" onerror="this.onerror=null;this.className='draw';this.src='${thumb(k)}'"`} alt=""><div><h2>${esc(c.name)}</h2><p class="sub">${esc(c.type)}${c.nato && c.nato !== 'N/A' ? ` · NATO: ${esc(c.nato)}` : ''}</p><p class="${c.country}">${FLAG[c.country]}</p></div>${u ? `<p><b>${K.inf ? `${alive(u)} of 6 soldiers standing` : `Strength ${Math.ceil(u.hp)} of ${K.hp}`}</b><br>${K.air ? 'Flying' : `On ${GROUND_NAME[kindAt(u.x, u.z)]}`}${coverOf(S, u) ? `, ${Math.round(coverOf(S, u) * 100)}% harder to hit` : ''}</p>` : ''}
    <div><h3>Weapons</h3><ul class="guns">${K.weapons.map(w => `<li><b>${esc(w.n)}</b>${w.suicide ? 'Uses its remaining flight distance' : `Up to ${w.range >= 1500 ? 'the whole map' : w.range + ' m'}`}${w.blast ? ` · blast ${w.blast.join(' / ')} m` : ''}${w.ammo ? ` · ${u && !u.side ? u.ammo[w.id] + ' left' : w.ammo + ' carried'}` : ''}<br><span class="sub">${esc(w.tip)}</span></li>`).join('')}</ul></div>
    <p>Moves ${K.move} m a turn · sees ${K.sight} m${K.swims ? ' · can swim' : ''}</p>${K.senseNote ? `<p><b>Sensors +${K.sense}.</b> ${esc(K.senseNote)}</p>` : ''}${c.stats ? `<div class="bars">${Object.entries(c.stats).map(([a, v]) => `<div><span>${STAT[a] || a}</span><i><u style="width:${v}%"></u></i><b>${v}</b></div>`).join('')}</div>` : ''}${c.specs ? `<div><h3>Specifications</h3><dl>${Object.entries(c.specs).map(([a, v]) => `<dt>${esc(a)}</dt><dd>${esc(v)}</dd>`).join('')}</dl></div>` : ''}<div><h3>About this unit</h3><p>${esc(c.description)}</p></div>${c.citation ? `<p class="cite">Source: ${esc(c.citation)}</p>` : ''}</article>`; }
function openCard(u) { hideHover(); $('sheet-body').innerHTML = card(u.k, u); $('sheet').showModal(); $('sheet').scrollTop = 0; }
let stripAt = ''; const orderOf = u => S.order.find(o => o.id === u.id), whyLine = u => { const o = orderOf(u); return o ? `Initiative ${o.score}${o.why?.length ? `: ${o.why.map(esc).join(', ')}` : ''}` : ''; };
const target = () => aim ? aim.id ? unitBy(aim.id) : aim : null, ready = u => !u.side && isActive(S, u) && (u.main || u.bonus && KINDS[u.k].weapons.some(w => w.slot === 'bonus') || u.left > 20);
function panels() {
    for (const i of [0, 1]) { const f = S.sides[i]; $('s' + i).innerHTML = `<b class="${f}">${NAMES[f]}</b><div class="pips">${Array.from({ length: GOAL_WIN }, (_, k) => `<i${k < S.hold[i] ? ` style="background:${CSS[f]}"` : ''}></i>`).join('')}</div>`; } $('turn').textContent = `Turn ${S.turn}`; $('goal').textContent = 'Hold the bridge';
    const mine = active(S).filter(u => !u.side); let now = null;
    $('team').innerHTML = S.order.map((o, i) => { const u = unitBy(o.id); if (!u) return ''; const on = isActive(S, u), vis = !u.side || seen(S, 0, u), gone = i < S.at && !on; if (on && now === null) now = u.id; return `<button data-id="${vis ? u.id : 0}" class="${S.sides[u.side]}${on ? ' on' : ''}${gone ? ' gone' : ''}" aria-pressed="${u.id === sel || u.id === inspect}" aria-label="${vis ? esc(KINDS[u.k].info.name) : 'Unseen enemy'}">${vis ? `<img src="${thumb(u.k)}" alt=""><div class="hp">${Array.from({ length: 6 }, (_, i) => `<i${i < Math.ceil(health(u) * 6 - .01) ? ` style="background:${CSS[S.sides[u.side]]}"` : ''}></i>`).join('')}</div>` : '<b>?</b>'}</button>`; }).join('');
    { const c = $('team').querySelector('.on'); const key = S.turn + ':' + S.at; if (c && key !== stripAt) { stripAt = key; $('team').scrollLeft = Math.max(0, c.offsetLeft - 70); } }
    const u = unitBy(sel), v = unitBy(inspect), box = $('info'); $('bar').innerHTML = '';
    if (S.side || busy && !u) box.innerHTML = `<div><h2>${S.side ? 'Enemy is moving' : ''}</h2></div>`;
    else if (v) { box.innerHTML = `<div><h2>${esc(KINDS[v.k].info.name)}</h2><p>${KINDS[v.k].inf ? `${alive(v)} soldiers` : `Strength ${Math.ceil(v.hp)} of ${KINDS[v.k].hp}`} · ${KINDS[v.k].air ? 'flying' : `on ${GROUND_NAME[kindAt(v.x, v.z)]}`}<br>${whyLine(v)}</p></div><button id="b-card">Full card</button>`; $('b-card').onclick = () => openCard(v); }
    else if (!u) box.innerHTML = `<div><h2>${mine.length > 1 ? `${mine.length} of your units can act` : 'Your unit can act'}</h2><p>The strip above is the turn order. Tap a bright unit to give it orders.</p></div>`;
    else {
        const K = KINDS[u.k], t = target(), on = isActive(S, u); let html = '', go = null;
        if (gun && t) { const f = forecast(S, u, gun, t), who = t.k ? KINDS[t.k].info.name : 'this spot', L = []; if (f.why) L.push(`<span class="bad">${f.why}</span>`); else { if (f.p) L.push(`<b>${Math.round(f.p * 100)}% to hit</b>`); if (f.dmg) L.push(f.dmg <= 3 ? `<span class="bad">likely to bounce off the ${f.plate}</span>` : `<b>${f.shots > 1 ? f.shots + ' × ' : ''}${f.dmg}</b> damage to the ${f.plate}`); if (f.men) L.push(`about <b>${f.men.toFixed(1)}</b> of ${alive(t)} soldiers`); if (gun.scatter > 10 && !t.k) L.push(`lands within ${gun.scatter} m`); const b = f.foes.filter(o => !(o.t === t && f.dmg)); if (b.length) L.push('blast: ' + b.map(o => `${esc(KINDS[o.t.k].info.name.replace(/ (motor )?rifle squad/, ' squad'))} ${o.t.men ? `~${o.n.toFixed(1)} soldiers` : '−' + o.n}`).join(', ')); if (f.own.length) L.push(`<span class="bad">also hits your own ${f.own.map(o => esc(KINDS[o.t.k].info.name)).join(', ')}</span>`); }
            html = `<div><h2>${esc(gun.short || gun.n)} → ${esc(who)}</h2><p>${L.join(' · ') || esc(gun.tip)}</p></div>`; if (!f.why) go = ['Fire', fire]; }
        else if (gun) html = `<div><h2>${esc(gun.n)}</h2><p>${esc(gun.tip)} <b>${gun.throwTo ? 'Tap the direction.' : gun.area || gun.clouds ? 'Tap an enemy or the ground.' : 'Tap an enemy.'}</b></p></div>`;
        else if (plan) { html = `<div><h2>Move ${Math.round(plan.cost)} m</h2><p>Leaves <b>${Math.round(u.left - plan.cost)} m</b> · ends ${K.air ? 'in the air' : `on ${GROUND_NAME[kindAt(plan.x, plan.z)]}`}</p></div>`; go = ['Move', moveNow]; }
        else if (!on) html = `<div><h2>${esc(K.info.name)}</h2><p><b>${S.order.findIndex(o => o.id === u.id) < S.at ? 'Has acted this round.' : 'Acts later this round.'}</b><br>${whyLine(u)}</p></div>`;
        else html = `<div><h2>${esc(K.info.name)}</h2><p><b>${Math.round(u.left)} m</b> of ${K.move} m left · ${K.inf ? `${alive(u)} soldiers` : `strength ${Math.ceil(u.hp)}/${K.hp}`}${coverOf(S, u) ? ' · in cover' : ''}<br>${whyLine(u)}</p></div>`;
        box.innerHTML = html + (go ? `<button class="go" id="b-do">${go[0]}</button>` : !gun ? '<button id="b-card">Full<br>card</button>' : '<button id="b-cancel">Cancel</button>'); if (go) $('b-do').onclick = go[1]; if ($('b-card')) $('b-card').onclick = () => openCard(u); if ($('b-cancel')) $('b-cancel').onclick = () => { gun = aim = null; refresh(); };
        $('bar').innerHTML = K.weapons.map(w => { const no = !on ? 'Not its turn' : whyNoWeapon(S, u, w); return `<button data-w="${w.id}" class="${w.slot}" aria-pressed="${gun === w}" ${no || busy ? 'disabled' : ''} title="${esc(w.n + (no ? ': ' + no : ''))}"><svg viewBox="0 0 24 24">${ICON[w.icon]}</svg>${esc((w.short || w.n).replace(/ (coaxial|remote gun|roof gun|turret gun)$/, ''))}${w.ammo ? `<em>${u.ammo[w.id]}</em>` : ''}</button>`; }).join('');
    }
    $('b-undo').disabled = !undo.length || busy; $('b-end').disabled = busy || !!S.over;
}
function refresh() { if (!unitBy(sel)) sel = null; if (aim?.id && !unitBy(aim.id)) aim = null; if (!unitBy(inspect)) inspect = null; if (plan && busy) plan = null; for (const L of looks.values()) { L.bar.classList.toggle('big', L.id === sel); L.ring.material = L.id === sel ? M.sel : M[S.sides[L.side]]; } const h = $('dock').offsetHeight; panels(); redraw(); if (plan) tag('path', `${Math.round(plan.cost)} m`, plan.x, plan.z); if ($('dock').offsetHeight !== h) aimCamera(); }

// ── ORDERS ──
const save = () => store.set(SAVE, S);
async function act(ev) { if (!ev) return play('denied'); const token = run; busy = true; plan = aim = null; gun = null; refresh(); save(); await perform(ev); if (token !== run) return; busy = false; F = null; if (S.over) { refresh(); return finish(); } if (!S.side && !active(S).length) return next(); refresh(); }
function select(id, look) { sel = id; gun = aim = plan = inspect = null; F = null; play('select'); refresh(); const u = unitBy(id); if (look && u) lookTo(u.x, u.z, cam.d > 420 ? 280 : 0, 350); }
function moveNow() { const u = unitBy(sel); if (!u || !plan || busy) return; const before = copy(S), p = plan, ev = doMove(S, u, p.x, p.z, F); play('confirm'); if (ev) undo = ev.revealed ? [] : [...undo.slice(-9), before]; act(ev); }
function fire() { const u = unitBy(sel), t = target(); if (!u || !t || !gun || busy) return; const ev = doFire(S, u, gun, t); if (ev) undo = []; act(ev); }
function pick(cx, cy) { let b = null, bd = 34; for (const u of S.units) { const L = looks.get(u.id); if (!L?.shown) continue; const p = onScreen(u.x, surface(u.x, u.z) + (KINDS[u.k].air ? 18 : 3), u.z), d = Math.hypot(p.x - cx, p.y - cy) * (gun && !u.side ? 1.6 : 1); if (d < bd) { bd = d; b = u; } } return b; }
function tap(cx, cy) {
    if (!S || busy || S.side || S.over) return; const hit = pick(cx, cy), u = unitBy(sel), p = pointAt(cx, cy);
    if (gun && u) { const area = gun.area || gun.clouds; let a = hit && hit.side && !gun.clouds ? { id: hit.id } : p && area ? p : null; if (!a) { if (hit && !hit.side && hit !== u) return select(hit.id); return play('denied'); } const now = target(), was = aim, same = was && (a.id ? was.id === a.id : !was.id && Math.hypot(was.x - a.x, was.z - a.z) < Math.max(5, cam.d / 28)); if (same && now && !forecast(S, u, gun, now).why) return fire(); aim = a; play('tap'); return refresh(); }
    if (hit && !hit.side) return hit.id === sel ? (sel = plan = null, refresh()) : select(hit.id);
    if (hit) { if (u && isActive(S, u)) { const b = u.main && bestShot(S, u, 'main', [hit]) || u.bonus && bestShot(S, u, 'bonus', [hit]); if (b) { gun = b.w; aim = b.p.k ? { id: hit.id } : { x: b.p.x, z: b.p.z }; plan = null; play('tap'); return refresh(); } } inspect = hit.id; sel = plan = null; play('tap'); return refresh(); }
    inspect = null; if (!u || !p) { sel = null; return refresh(); } if (!isActive(S, u)) { play('denied'); return refresh(); }
    if (plan && Math.hypot(plan.x - p.x, plan.z - p.z) < Math.max(7, cam.d / 24)) return moveNow();
    if (u.left < 3) { play('denied'); return note('No movement left', u.x, u.z); } plan = route(S, u, F, p.x, p.z); play(plan ? 'tap' : 'denied'); refresh();
}
$('team').onclick = e => { const b = e.target.closest('button'); if (!b || busy) return; const u = unitBy(+b.dataset.id); if (!u) return play('denied'); if (u.side) { sel = gun = aim = plan = null; inspect = u.id; play('select'); refresh(); lookTo(u.x, u.z, 0, 350); } else select(u.id, true); };
$('bar').onclick = e => { const b = e.target.closest('button'), u = unitBy(sel); if (!b || !u || busy) return; const w = KINDS[u.k].weapons.find(w => w.id === b.dataset.w); plan = null; if (gun === w) gun = aim = null; else { gun = w; if (aim && !aim.id && !w.area && !w.clouds) aim = null; } play('tap'); refresh(); };
$('b-undo').onclick = () => { if (!undo.length || busy) return; S = undo.pop(); F = plan = gun = aim = null; sync(); save(); play('tap'); refresh(); };
$('b-end').onclick = () => { if (busy || S.over || S.side) return; undo = []; sel = gun = aim = plan = inspect = null; next(); };
$('b-left').onclick = () => { const a = cam.yaw, t0 = performance.now(); glide = t => { const k = Math.min(1, (t - t0) / 300); cam.yaw = a + Math.PI / 4 * k; aimCamera(); if (k >= 1) glide = null; }; };
$('b-goal').onclick = () => lookTo(GOAL.x, GOAL.z, 300);
async function banner(t, ms = 800) { $('banner').textContent = t; $('banner').classList.add('on'); await nap(ms); $('banner').classList.remove('on'); }
function yours() { sel = active(S)[0]?.id ?? null; const u = unitBy(sel); refresh(); if (u) lookTo(u.x, u.z, cam.d > 420 ? 300 : 0, 400); }
async function next() { // finish this group, then play every enemy group until one of yours comes up
    const token = run; busy = true; refresh(); let first = true;
    while (token === run && !S.over) {
        if (!first || !S.side) { const h = [...S.hold], ev = endSide(S); save(); sync(); refresh(); if (S.over) break; if (ev.some(e => e.t === 'round')) { const k = S.hold[0] !== h[0] ? 0 : S.hold[1] !== h[1] ? 1 : -1; if (k >= 0) { play('hub'); await banner(`${NAMES[S.sides[k]]} holds the bridge`, 950); } else { play('turn'); await banner(`Round ${S.turn}`, 650); } if (token !== run) return; } }
        first = false; if (!S.side) break; let ev, n = 0; const g = active(S).find(u => seen(S, 0, u)); if (g) await showSpot(g.x, g.z);
        while (token === run && !S.over && n++ < 40) { await nap(16); ev = aiStep(S); if (!ev) break; await perform(ev); if (token !== run) return; panels(); }
    }
    if (token !== run) return; busy = false; if (S.over) { refresh(); return finish(); } play('select'); yours();
}

// ── TOUCH AND MOUSE ──
const pts = new Map(); let start = null, held = 0, didHold = false, pinch = null;
const hideHover = () => { $('hover').hidden = true; hoverId = null; }; let hoverId = null;
canvas.addEventListener('pointerdown', e => { try { Sound.unlock(); if (!prefs.mute) loop('ambient', true); } catch { } canvas.setPointerCapture(e.pointerId); pts.set(e.pointerId, [e.clientX, e.clientY]); glide = null; clearTimeout(held); if (pts.size === 1) { start = { x: e.clientX, y: e.clientY, far: false, turn: e.button === 2 }; didHold = false; if (e.pointerType !== 'mouse') held = setTimeout(() => { const u = S && pick(e.clientX, e.clientY); if (u && start && !start.far) { didHold = true; openCard(u); } }, 430); } else { start = null; const [a, b] = [...pts.values()]; pinch = { d: Math.hypot(a[0] - b[0], a[1] - b[1]), r: Math.atan2(b[1] - a[1], b[0] - a[0]) }; } });
canvas.addEventListener('pointermove', e => {
    const p = pts.get(e.pointerId); if (!p) { if (e.pointerType === 'mouse') hover(e); return; } const ox = p[0], oy = p[1];
    if (pts.size === 1 && start) { if (!start.far && Math.hypot(e.clientX - start.x, e.clientY - start.y) > 9) { start.far = true; clearTimeout(held); } if (!start.far) return; hideHover(); if (start.turn) { cam.yaw += (e.clientX - ox) * .006; aimCamera(); } else { const a = pointAt(ox, oy), b = pointAt(e.clientX, e.clientY); if (a && b) { cam.x += mid(a.x - b.x, -60, 60); cam.z += mid(a.z - b.z, -60, 60); aimCamera(); } } p[0] = e.clientX; p[1] = e.clientY; }
    else if (pts.size === 2) { const q = [...pts.values()], m0 = [(q[0][0] + q[1][0]) / 2, (q[0][1] + q[1][1]) / 2]; p[0] = e.clientX; p[1] = e.clientY; const [a, b] = [...pts.values()], d = Math.hypot(a[0] - b[0], a[1] - b[1]), r = Math.atan2(b[1] - a[1], b[0] - a[0]), m1 = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], A = pointAt(...m0), B = pointAt(...m1); if (pinch) { cam.d *= mid(pinch.d / Math.max(20, d), .8, 1.25); let t = r - pinch.r; if (t > Math.PI) t -= 2 * Math.PI; if (t < -Math.PI) t += 2 * Math.PI; cam.yaw -= t; } if (A && B) { cam.x += mid(A.x - B.x, -60, 60); cam.z += mid(A.z - B.z, -60, 60); } pinch = { d, r }; aimCamera(); }
});
const lift = e => { const was = pts.size; pts.delete(e.pointerId); clearTimeout(held); if (was === 1 && start && !start.far && !didHold && e.type === 'pointerup' && !start.turn) tap(e.clientX, e.clientY); if (was === 1) { if (start?.far) redraw(); start = null; } else if (pts.size === 1) start = null; };
canvas.addEventListener('pointerup', lift); canvas.addEventListener('pointercancel', lift); canvas.addEventListener('contextmenu', e => e.preventDefault());
canvas.addEventListener('wheel', e => { e.preventDefault(); const a = pointAt(e.clientX, e.clientY); cam.d *= Math.exp(mid(e.deltaY, -120, 120) * .0016); aimCamera(); const b = pointAt(e.clientX, e.clientY); if (a && b) { cam.x += mid(a.x - b.x, -80, 80); cam.z += mid(a.z - b.z, -80, 80); aimCamera(); } }, { passive: false });
let hoverT = 0; function hover(e) { if (!S || busy || performance.now() - hoverT < 60) return; hoverT = performance.now(); const h = pick(e.clientX, e.clientY); if (h) { if (hoverId !== h.id) { hoverId = h.id; const b = $('hover'); b.innerHTML = card(h.k, h); b.hidden = innerWidth < 700; } } else hideHover(); }
canvas.addEventListener('pointerleave', hideHover);
addEventListener('keydown', e => { if (document.querySelector('dialog[open]') || !S) return; const s = Math.max(12, cam.d * .06), k = e.key.toLowerCase(), go = (x, y) => { cam.x += (x * Math.cos(cam.yaw) - y * Math.sin(cam.yaw)) * s; cam.z += (x * Math.sin(cam.yaw) + y * Math.cos(cam.yaw)) * s; aimCamera(); }; if (k === 'arrowleft' || k === 'a') go(-1, 0); if (k === 'arrowright' || k === 'd') go(1, 0); if (k === 'arrowup' || k === 'w') go(0, -1); if (k === 'arrowdown' || k === 's') go(0, 1); if (k === 'q' || k === 'e') { cam.yaw += k === 'q' ? .12 : -.12; aimCamera(); } if (k === 'escape' && !busy) { if (gun) gun = aim = null; else sel = plan = null; refresh(); } if (/^[1-9]$/.test(k)) $('bar').children[k - 1]?.click(); if (k === 'enter') $('b-do')?.click(); });
$('b-close').onclick = () => $('sheet').close(); for (const id of ['sheet', 'menu']) $(id).addEventListener('click', e => { if (e.target === $(id) && (id === 'sheet' || S?.started)) $(id).close(); }); $('menu').addEventListener('cancel', e => { if (!S?.started) e.preventDefault(); });

// ── MENU ──
function menu(top) {
    $('menu-body').innerHTML = `${top || '<h1>Kombat-War 3D battle</h1>'}<div class="pick">${[['UA', 'Ukraine', 'T-64BV, MT-LB, Bohdana howitzer, rifle squads, FPV drones'], ['RU', 'Russia', 'T-90M, BTR-82A, motor rifle squads, FPV drone, Lancet']].map(([v, n, t]) => `<button data-side="${v}" aria-pressed="${prefs.side === v}">${n}<small>${t}</small></button>`).join('')}</div><button class="go" id="b-start" style="min-height:54px;font-size:21px">Start new battle</button>${S?.started && !S.over ? '<button id="b-back">Back to battle</button>' : ''}
    <ul><li><b>Goal:</b> hold the central bridge alone at the end of a round to score. First to ${GOAL_WIN} wins, or destroy every enemy ground unit.</li><li><b>Turn order:</b> better sensors act sooner, spotting an enemy yourself helps most, and being caught by surprise costs you. It is worked out again every round.</li><li><b>Each turn</b> a unit has metres to move, one action (green) and one bonus action (orange), in any order. Split the movement however you like.</li><li><b>Armour:</b> tanks are toughest at the front. Go for the side, rear or roof.</li><li><b>Blast rings:</b> red is lethal, orange is severe, yellow still hurts. Your own soldiers are not immune.</li><li><b>Sight:</b> hills, woods, houses and smoke block it. Firing gives you away.</li><li><b>Ground:</b> roads are fast, mud and woods are slow. Trenches and woods protect soldiers.</li><li><b>Cards:</b> hover over a unit, or press and hold it on a phone.</li></ul><button id="b-mute">Sound: ${prefs.mute ? 'off' : 'on'}</button>`; if (!$('menu').open) $('menu').showModal(); $('menu').scrollTop = 0; }
$('menu-body').onclick = e => { const b = e.target.closest('button'); if (!b) return; try { Sound.unlock(); } catch { } if (b.dataset.side) { prefs.side = b.dataset.side; b.parentElement.querySelectorAll('button').forEach(o => o.setAttribute('aria-pressed', o === b)); } if (b.id === 'b-mute') { prefs.mute = !prefs.mute; b.textContent = `Sound: ${prefs.mute ? 'off' : 'on'}`; try { Sound.setMuted(prefs.mute); } catch { } loop('ambient', !prefs.mute); } if (b.id === 'b-back') $('menu').close(); if (b.id === 'b-start') { $('menu').close(); loop('ambient', true); begin(newBattle(prefs.side)); } store.set(PREF, prefs); };
$('b-menu').onclick = () => menu();
function finish() { const w = S.over.winner === 0; play(w ? 'win' : 'lose'); menu(`<h1>${w ? 'Victory' : 'Defeat'} on turn ${S.turn}</h1><p>${{ wiped: w ? 'Every enemy ground unit is gone.' : 'You have no ground units left.', goal: w ? 'You held the bridge.' : 'The enemy held the bridge.', time: 'Time ran out, so the bridge count decided it.' }[S.over.why]}</p>`); }
function begin(s, quiet) { run++; for (const id of [...looks.keys()]) drop(id); extras.splice(0).forEach(g => scene.remove(g)); corpses.length = 0; fx.clearAll(); [...tags.keys()].forEach(k => tag(k, null)); S = s; S.started = !quiet; busy = false; undo = []; sel = gun = aim = plan = inspect = null; F = null; moving = false; land.clearScars?.(); S.scars.forEach(c => land.addScar(...c)); wrecks(); sync(); refresh(); const u = S.units.find(u => !u.side && !KINDS[u.k].air) || GOAL; cam.yaw = 0; { const g = S.units.filter(u => !u.side && !KINDS[u.k].air); cam.x = g.reduce((a, u) => a + u.x, 0) / g.length; cam.z = g.reduce((a, u) => a + u.z, 0) / g.length; cam.d = 430; } aimCamera(); if (quiet) return; save(); if (S.over) finish(); else if (S.side) next(); else yours(); }
addEventListener('resize', resize); resize(); try { Sound.setMuted(prefs.mute); } catch { }
const old = store.get(SAVE); if (old?.v === 1 && old.started && !old.over && old.units.every(u => KINDS[u.k])) begin(old); else { begin(newBattle(prefs.side), true); menu(); }
$('load').remove(); requestAnimationFrame(frame);
window.KW = { cam, aimCamera, get S() { return S; }, looks, tap, select, info: () => renderer.info.render, onScreen, begin, act, get busy() { return busy; }, next };
})();
