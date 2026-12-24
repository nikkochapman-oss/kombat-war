// ── EFFECTS ── combat effects and quiet ambient life, all drawn in one instanced call.
// Every sprite is a quad with a tile from a small atlas made at start-up. Moving things live in a fixed pool;
// lasting things (smoke screens, burning wrecks, birds, cloud shadows) are worked out from the clock each frame.
// Colours are plain screen (sRGB) values, so the shader writes them as they are.
(() => {
'use strict';
const POOL = 1100, DRAWN = 1500, SPRITE = 16, SHOTS = 80, TAU = Math.PI * 2;
const PUFF = 0, GLOW = 4, STREAK = 5, RING = 6, CHUNK = 7, STAR = 8, CLOUD = 9, BIRD = 10, CLODS = 11;     // atlas tiles; puffs use 0 to 3
const FACE = 0, ALONG = 1, FLAT = 2;                                                                     // facing camera, along an axis, lying down
const rnd = (a = 1, b = 0) => b + Math.random() * (a - b), clamp = (v, a, b) => v < a ? a : v > b ? b : v, ease = t => t * t * (3 - 2 * t);
const step = (a, b, v) => ease(clamp((v - a) / (b - a), 0, 1));
const hash = n => { const s = Math.sin(n * 127.1 + 11.7) * 43758.5453; return s - Math.floor(s); };
const groundAt = (x, z) => typeof surface === 'function' ? surface(x, z) : typeof ground === 'function' ? ground(x, z) : 0;

// ── ATLAS ── red and green = surface direction, blue = unused, alpha = thickness. 4 x 4 tiles of 128 px.
function makeAtlas() {
    const T = 128, N = T * 4, out = new Uint8Array(N * N * 4), h = new Float32Array(T * T);
    let seed = 7; const R = () => (seed = seed * 16807 % 2147483647) / 2147483647;
    const at = (i, j) => h[clamp(j, 0, T - 1) * T + clamp(i, 0, T - 1)];
    const tile = (n, height, bump) => {
        for (let j = 0; j < T; j++) for (let i = 0; i < T; i++) h[j * T + i] = height((i + .5) / T * 2.1 - 1.05, (j + .5) / T * 2.1 - 1.05);
        for (let j = 0; j < T; j++) for (let i = 0; i < T; i++) {
            const k = ((n >> 2) * T + j) * N * 4 + ((n & 3) * T + i) * 4, edge = i < 2 || j < 2 || i > T - 3 || j > T - 3;
            let nx = (at(i - 2, j) - at(i + 2, j)) * bump, ny = (at(i, j - 2) - at(i, j + 2)) * bump; const l = Math.hypot(nx, ny, 1);
            out[k] = 127.5 + nx / l * 127; out[k + 1] = 127.5 + ny / l * 127; out[k + 3] = edge ? 0 : clamp(h[j * T + i], 0, 1) * 255;
        }
    };
    for (let n = 0; n < 4; n++) {                                   // billowing puffs: a heap of soft balls
        const balls = []; for (let i = 0; i < 26; i++) { const a = R() * TAU, d = Math.sqrt(R()) * .62; balls.push([Math.cos(a) * d, Math.sin(a) * d, .2 + R() * .2 + (.62 - d) * .22, (.62 - d) * .55]); }
        tile(n, (x, y) => { let s = 0; for (const [a, b, r, z] of balls) { const d = r * r - (x - a) ** 2 - (y - b) ** 2; if (d > 0) { const v = Math.sqrt(d) * 1.5 + z; s = s ? Math.max(s, v) + .05 * Math.min(s, v) : v; } } return s * step(1.02, .6, Math.hypot(x, y)); }, 5);
    }
    tile(GLOW, (x, y) => { const d = Math.max(0, 1 - Math.hypot(x, y)); return d * d * (3 - 2 * d) * .9 + d ** 6 * .1; }, 0);
    tile(STREAK, (x, y) => Math.exp(-x * x * 9) * step(1, .55, Math.abs(x)) * step(1, .5, Math.abs(y)), 0);
    tile(CHUNK, (x, y) => { let d = 1; for (let i = 0; i < 6; i++) { const a = i * 1.047 + .3 * Math.sin(i * 5); d = Math.min(d, .62 + .14 * Math.sin(i * 9) - x * Math.cos(a) - y * Math.sin(a)); } return clamp(d * 6, 0, 1) * (.8 + d * .3); }, 3);
    tile(STAR, (x, y) => { const d = Math.hypot(x, y), a = Math.atan2(y, x), s = .3 + .3 * Math.pow(Math.abs(Math.cos(a * 3.5 + .4)), 5) + .34 * Math.pow(Math.abs(Math.cos(a * 2 + 1)), 9); return step(s, s * .15, d); }, 0);
    const blobs = []; for (let i = 0; i < 9; i++) blobs.push([R() * 1.1 - .55, R() * .8 - .4, .28 + R() * .22]);
    tile(CLOUD, (x, y) => { let s = 0; for (const [a, b, r] of blobs) s += Math.exp(-((x - a) ** 2 + (y - b) ** 2) / (r * r * .6)); return step(.05, 2.6, s) * step(1, .5, Math.hypot(x, y)); }, 0);
    tile(BIRD, (x, y) => { const w = Math.abs(x), wing = -.05 + w * .5 - w * w * .75, d = Math.abs(y - wing * .9) - (.13 * (1 - w) + .015), body = Math.hypot(x * 5.5, (y - .08) * 2.4) - .8; return w > .97 ? 0 : step(.05, -.03, Math.min(d, body * .2)); }, 0);
    const clods = []; for (let i = 0; i < 46; i++) { const a = R() * TAU, d = R() * .85; clods.push([Math.cos(a) * d, Math.sin(a) * d, .03 + R() * .08 * (1.1 - d)]); }
    tile(CLODS, (x, y) => { let s = 0; for (const [a, b, r] of clods) s = Math.max(s, step(r, r * .5, Math.hypot(x - a, y - b))); return s; }, 2);
    const tex = new THREE.DataTexture(out, N, N, THREE.RGBAFormat); tex.minFilter = THREE.LinearMipmapLinearFilter; tex.magFilter = THREE.LinearFilter; tex.generateMipmaps = true; tex.needsUpdate = true; return tex;
}

// Per sprite: place = xyz + half size; tint = rgb + opacity; turn = axis xyz + spin; look = tile + 16 * mode, stretch, heat (below 0: adds light), wear
const VERT = `
attribute vec4 place, tint, turn, look; uniform float pixel; varying vec2 vUv, vP; varying vec4 vTint; varying vec3 vLook; varying vec2 vSpin; varying float vTile;
void main() {
    float mode = floor(look.x / 16.0); vTile = look.x - mode * 16.0; vec2 q = position.xy; vP = q; vTint = tint; vLook = look.yzw; float c = cos(turn.w), s = sin(turn.w); vSpin = vec2(c, s);
    vec4 mid = viewMatrix * vec4(place.xyz, 1.0), v = mid; float size = place.w, lift = size * 0.9;
    if (mode < 0.5) v.xy += mat2(c, -s, s, c) * (q * vec2(look.y, 1.0)) * size;
    else if (mode < 1.5) { vec3 a = (viewMatrix * vec4(turn.xyz, 0.0)).xyz, side = normalize(cross(a, mid.xyz) + vec3(1e-5, 0.0, 0.0)); float w = max(size, -mid.z * pixel); v.xyz += a * q.y * look.y + side * q.x * w; lift = 0.6; vSpin = vec2(1.0, 0.0); vTint.a *= clamp(size / w * 1.6, 0.35, 1.0); }
    else { vec2 f = q * vec2(look.y, 1.0) * size; vec3 w = vec3(f.x * c + f.y * s, 0.0, f.x * s - f.y * c); v = viewMatrix * vec4(place.xyz + w, 1.0); lift = 1.0 + size * 0.06; }
    vUv = (vec2(mod(vTile, 4.0), floor(vTile / 4.0)) + q * 0.484 + 0.5) * 0.25;
    vTint.a *= smoothstep(8.0, 30.0, -mid.z);
    gl_Position = projectionMatrix * v;
    vec4 near = projectionMatrix * vec4(v.xyz - normalize(v.xyz) * min(lift, -v.z * 0.5), 1.0); gl_Position.z = near.z / near.w * gl_Position.w;   // judged a little nearer, so sprites never cut a hard line into the ground
}`;
const FRAG = `
uniform sampler2D atlas; uniform vec3 sun; varying vec2 vUv, vP; varying vec4 vTint; varying vec3 vLook; varying vec2 vSpin; varying float vTile;
void main() {
    float heat = vLook.y, wear = vLook.z, glow = 0.0, a; vec3 col = vTint.rgb;
    if (vTile > 5.5 && vTile < 6.5) { float d = length(vP); a = smoothstep(1.0 - wear, 1.0 - wear * 0.25, d) * smoothstep(1.0, 1.0 - wear * 0.2, d); }
    else {
        vec4 t = texture2D(atlas, vUv);
        if (vTile < 3.5 || vTile > 6.5 && vTile < 7.5) {
            a = smoothstep(wear, wear + 0.42, t.a); vec2 n = t.xy * 2.0 - 1.0; n = vec2(n.x * vSpin.x + n.y * vSpin.y, n.y * vSpin.x - n.x * vSpin.y);
            float light = dot(vec3(n, sqrt(max(0.0, 1.0 - dot(n, n)))), sun); col *= mix(vec3(0.60, 0.62, 0.70), vec3(1.16, 1.13, 1.07), smoothstep(-0.35, 0.95, light));
            if (heat > 0.0) { float h = heat * (0.45 + 0.75 * t.a); vec3 fire = mix(vec3(0.62, 0.13, 0.03), vec3(1.0, 0.47, 0.08), smoothstep(0.12, 0.45, h)); fire = mix(fire, vec3(1.0, 0.83, 0.36), smoothstep(0.42, 0.75, h)); fire = mix(fire, vec3(1.0, 0.98, 0.86), smoothstep(0.75, 1.1, h)); float k = smoothstep(0.06, 0.3, h); col = mix(col, fire, k); glow = 0.25 * k; }
        } else a = t.a;
    }
    if (heat < 0.0) glow = -heat;
    a *= vTint.a; if (a < 0.004) discard; gl_FragColor = vec4(col * a, a * (1.0 - glow));
}`;

// ── POOL ── one row of numbers per particle. `P` is the form to fill in; emit() copies it, so nothing is allocated.
const BLANK = { x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, drag: 0, pull: 0, s0: 1, s1: 1, life: 1, wait: 0, r: 1, g: 1, b: 1, a: 1, heat: 0, cool: 1, rot: 0, spin: 0, tile: 0, mode: 0, stretch: 1, wear0: 0, wear1: 0, floor: -1e9, fadeIn: .04, fadeOut: .5, wind: 0, trail: 0, age: 0 };
const KEYS = Object.keys(BLANK), ROW = KEYS.length, I = {}; KEYS.forEach((k, i) => I[k] = i);
const { x: X, y: Y, z: Z, vx: VX, vy: VY, vz: VZ, drag: DRAG, pull: PULL, s0: S0, s1: S1, life: LIFE, wait: WAIT, r: RED, g: GREEN, b: BLUE, a: ALPHA, heat: HEAT, cool: COOL, rot: ROT, spin: SPIN, tile: TILE, mode: MODE, stretch: STRETCH, wear0: WEAR0, wear1: WEAR1, floor: FLOOR, fadeIn: FADEIN, fadeOut: FADEOUT, wind: WIND, trail: TRAIL, age: AGE } = I;
const WX = 1.7, WZ = .7;                                             // wind, m/s
const SOIL = [.34, .27, .2], DUST = [.74, .64, .49], SOOT = [.25, .235, .225], EARTH = [.42, .36, .29], SOOT2 = [.31, .28, .25], GREY = [.47, .45, .43], GUNSMOKE = [.7, .69, .66], PALE = [.84, .84, .82];

function create(scene) {
    const data = new Float32Array(POOL * ROW), P = { ...BLANK }; let live = 0;
    const raw = new Float32Array(DRAWN * SPRITE), sorted = new Float32Array(DRAWN * SPRITE); let drawn = 0;
    const HEAPS = 256, heads = new Int16Array(HEAPS), next = new Int16Array(DRAWN), range = { start: 0, count: 0 };

    const quad = new THREE.InstancedBufferGeometry(); quad.setAttribute('position', new THREE.BufferAttribute(new Float32Array([-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0]), 3)); quad.setIndex([0, 1, 2, 0, 2, 3]); quad.instanceCount = 0;
    const buffer = new THREE.InstancedInterleavedBuffer(sorted, SPRITE); buffer.setUsage(THREE.DynamicDrawUsage);
    ['place', 'tint', 'turn', 'look'].forEach((n, i) => quad.setAttribute(n, new THREE.InterleavedBufferAttribute(buffer, 4, i * 4)));
    const sunView = new THREE.Vector3(-.5, .7, .5), sunWorld = new THREE.Vector3(-.5, .75, -.4), spot = new THREE.Vector3(), pixel = { value: .0008 };
    const mat = new THREE.ShaderMaterial({ vertexShader: VERT, fragmentShader: FRAG, uniforms: { atlas: { value: makeAtlas() }, sun: { value: sunView }, pixel }, transparent: true, depthWrite: false, side: THREE.DoubleSide, blending: THREE.CustomBlending, blendSrc: THREE.OneFactor, blendDst: THREE.OneMinusSrcAlphaFactor });
    const mesh = new THREE.Mesh(quad, mat); mesh.frustumCulled = false; mesh.renderOrder = 50; mesh.name = 'effects'; scene.add(mesh);

    // ── FILLING THE FORM ──
    const fresh = (x, y, z) => { Object.assign(P, BLANK); P.x = x; P.y = y; P.z = z; P.rot = rnd(TAU); return P; };
    const paint = (c, vary = .08) => { const v = 1 + rnd(vary, -vary); P.r = c[0] * v; P.g = c[1] * v; P.b = c[2] * v; };
    const go = (vx, vy, vz) => { P.vx = vx; P.vy = vy; P.vz = vz; };
    const size = (a, b = a) => { P.s0 = a; P.s1 = b; };
    const emit = () => { if (live >= POOL) return; const o = live++ * ROW; for (let i = 0; i < ROW; i++) data[o + i] = P[KEYS[i]]; data[o + AGE] = -P.wait; };
    const puff = (x, y, z, s0, s1, life, col, a) => { fresh(x, y, z); P.tile = PUFF + (Math.random() * 4 | 0); size(s0, s1); P.life = life; paint(col); P.a = a; P.spin = rnd(.5, -.5); P.wear1 = .55; P.wind = 1; };
    const light = (x, y, z, s, life, r, g, b, a, tile = GLOW) => { fresh(x, y, z); P.tile = tile; size(s * .75, s); P.life = life; P.r = r; P.g = g; P.b = b; P.a = a; P.heat = -1; P.fadeIn = .01; P.fadeOut = .85; };
    const spark = (x, y, z, vx, vy, vz, w, life, hot) => { fresh(x, y, z); go(vx, vy, vz); P.tile = STREAK; P.mode = ALONG; P.drag = 1.6; P.pull = -16; size(w, w * .5); P.life = life; P.trail = .05; P.fadeIn = .01; P.a = 1; if (hot) { P.r = 1; P.g = .72; P.b = .32; P.heat = -.9; } else paint(SOIL, .2); };

    // ── BLASTS ── everything scales from the lethal ring, a little steeper than the ring itself, so big shells feel heavy
    function blast(x, y, z, rings, opt) {
        const [L, S, F] = rings, air = !!(opt && opt.air), big = clamp(L / 15, .1, 1.4), R = Math.max(1.6, 12.5 * Math.pow(big, 1.5)), time = .75 + 1.1 * Math.sqrt(big), many = clamp(.18 + big * .85, .3, 1.25), cy = air ? y + 9 + R * .6 : y;
        light(x, y + .5, z, S * 1.05, .14 + .12 * big, 1, .62, .34, .55); P.mode = FLAT; emit();                    // light thrown on the ground
        light(x, cy + R * .4, z, R * 2.1, .1 + .1 * big, 1, .7, .42, .8); emit();
        light(x, cy + R * .4, z, R * 2, .09 + .07 * big, 1, .95, .8, 1, STAR); emit();
        fresh(x, y + .6, z); P.tile = RING; P.mode = FLAT; size(L * .3, F); P.life = .35 + .35 * big; P.r = 1; P.g = .97; P.b = .9; P.a = .55; P.heat = -.35; P.wear0 = .16; P.wear1 = .05; P.fadeOut = .8; emit();   // shock ring runs out to the edge of the light ring
        if (big > .3) { fresh(x + R * .5, y + .3, z + R * .35); P.tile = GLOW; P.mode = FLAT; size(R, R * (air ? 1.7 : 2.6)); P.life = time * 2.4; P.r = P.g = P.b = .05; P.a = .34; P.fadeIn = .15; P.wind = 1; emit(); }   // shadow of the smoke
        for (let i = 0, n = Math.round(20 * many); i < n; i++) {                                               // fireball, cooling into soot
            const a = rnd(TAU), up = air ? rnd(1, -.8) : rnd(1.15), d = Math.sqrt(Math.max(.05, 1 - up * up * .6)) * rnd(1, .35);
            puff(x, cy + R * .15, z, R * .16, R * rnd(.62, .4), time * rnd(1, .55), SOOT, 1); go(Math.cos(a) * d * R * 5.2, up * R * 5.2, Math.sin(a) * d * R * 5.2); P.drag = 7; P.pull = R * 2.2; P.heat = rnd(1.25, .9); P.cool = rnd(.5, .28); P.wear1 = .8; P.fadeIn = .01; emit();
        }
        if (air) {
            for (let i = 0, n = Math.round(14 * many); i < n; i++) { const a = rnd(TAU), d = rnd(1.1, .2) * R; puff(x + Math.cos(a) * d * .3, cy, z + Math.sin(a) * d * .3, R * .3, R * rnd(.9, .6), time * rnd(2.2, 1.4), i % 3 ? SOOT : GREY, .85); go(Math.cos(a) * d * 1.5, rnd(1.1, -.4) * R, Math.sin(a) * d * 1.5); P.drag = 2.6; P.wait = .06; emit(); }
            for (let i = 0, n = Math.round(75 * many); i < n; i++) {                                          // fragments drive down in a cone, each kicking up a spurt where it lands
                const a = rnd(TAU), d = Math.sqrt(Math.random()) * S * .95, tx = x + Math.cos(a) * d, tz = z + Math.sin(a) * d, ty = groundAt(tx, tz), t = .2 + d / 160;
                spark(x, cy, z, (tx - x) / t, (ty - cy) / t, (tz - z) / t, .16, t, true); P.drag = P.pull = 0; P.trail = .055; P.a = .85; P.fadeOut = .1; P.wait = .03; emit();
                if (i % 2) { puff(tx, ty + .4, tz, .3, rnd(1.9, 1), rnd(.9, .5), DUST, .8); P.vy = rnd(5, 2); P.drag = 2; P.wait = t + .03; emit(); }
            }
            return;
        }
        for (let i = 0, n = Math.round(24 * many); i < n; i++) {                                              // column: slow at the foot, broad at the head
            const f = (i + rnd()) / n, a = i * 2.4 + rnd(), out = R * (.22 + f * f * .5), k = 1.5 / time, head = f > .62;
            puff(x + Math.cos(a) * out * .4, y + R * .2, z + Math.sin(a) * out * .4, R * .2, R * (head ? rnd(.85, .6) : rnd(.62, .45)), time * rnd(2.5, 1.7), f < .3 ? EARTH : f < .55 ? SOOT2 : SOOT, .92);
            go(Math.cos(a) * out * k, R * 2.7 * f * k, Math.sin(a) * out * k); P.drag = k; P.pull = R * .12; P.heat = f > .4 ? .75 : 0; P.cool = .2; P.wait = .05 + f * .05; P.wear1 = .75; emit();
        }
        for (let i = 0, n = Math.round(34 * many); i < n * 1.7; i++) {                                        // dust skirt racing out along the ground
            const a = (i + rnd()) / n * TAU, reach = S * (i % 3 ? rnd(.95, .7) : rnd(.7, .3)), k = 3.4 / time, s = R * rnd(.5, .28) + .5;
            puff(x + Math.cos(a) * R * .3, y + s * .35, z + Math.sin(a) * R * .3, s * .4, s, time * rnd(1.35, .85), DUST, .5); go(Math.cos(a) * reach * k, s * .5, Math.sin(a) * reach * k); P.drag = k; P.wear1 = .85; P.fadeOut = .75; emit();
        }
        for (let i = 0, n = Math.round(16 * many); i < n; i++) {                                              // dirt fountain
            const a = rnd(TAU), lean = rnd(.42), v = Math.sqrt(R) * rnd(10, 5);
            puff(x, y + .3, z, R * .1, R * rnd(.42, .24), time * rnd(.95, .6), SOIL, 1); go(Math.cos(a) * lean * v, v, Math.sin(a) * lean * v); P.drag = 1.1; P.pull = -17; P.floor = y; P.wear1 = .8; if (i % 2) { P.tile = CLODS; P.s1 *= 1.5; } emit();
        }
        for (let i = 0, n = Math.round(46 * many * many) + 5; i < n; i++) {                                   // clods and splinters, trailing arcs
            const a = rnd(TAU), v = Math.sqrt(R) * rnd(8.5, 3), out = rnd(.95, .2);
            fresh(x, y + .5, z); go(Math.cos(a) * out * v, v, Math.sin(a) * out * v); P.tile = CHUNK; paint(SOIL, .3); size((.16 + .5 * big) * rnd(1, .4)); P.life = time * rnd(1.6, 1) + .3; P.pull = -17; P.drag = .25; P.spin = rnd(12, -12); P.floor = y + .1; P.fadeOut = .15; P.a = 1; emit();
        }
        for (let i = 0, n = Math.round(22 * many); i < n; i++) { const a = rnd(TAU), v = R * rnd(8, 3.5) + 8; spark(x, y + .6, z, Math.cos(a) * v, rnd(.9, .1) * v, Math.sin(a) * v, .1 + .14 * big, rnd(.55, .25) * time, true); P.drag = 3; emit(); }
    }

    // ── GUNS ── size: 1 = tank gun, about .15 rifle, .35 autocannon, 1.4 howitzer
    function muzzle(pos, dir, k = 1) {
        const l = Math.hypot(dir.x, dir.y, dir.z) || 1, dx = dir.x / l, dy = dir.y / l, dz = dir.z / l, { x, y, z } = pos, long = 1.2 + 6.5 * k, life = .06 + .07 * k;
        light(x + dx * long * .3, y + dy * long * .3, z + dz * long * .3, .9 + 4.6 * k, life, 1, .62, .26, .7); emit();
        light(x + dx * long * .12, y, z + dz * long * .12, .7 + 2.5 * k, life * .8, 1, .93, .72, 1, STAR); emit();
        fresh(x + dx * long * .5, y + dy * long * .5, z + dz * long * .5); go(dx * .01, dy * .01, dz * .01); P.tile = STREAK; P.mode = ALONG; P.stretch = long * .62; size(.35 + .95 * k); P.life = life; P.r = 1; P.g = .8; P.b = .42; P.heat = -.8; P.fadeIn = .01; emit();
        if (k < .3) { if (Math.random() < .5) { puff(x + dx, y, z + dz, .2, .5 + 2 * k, .5, PALE, .4); go(dx * 4, .6, dz * 4); P.drag = 4; emit(); } return; }
        for (const s of [-1, 1]) { fresh(x - dz * s * long * .2, y, z + dx * s * long * .2); go((-dz * s - dx * .35) * .01, 0, (dx * s - dz * .35) * .01); P.tile = STREAK; P.mode = ALONG; P.stretch = long * .27; size(.2 + .6 * k); P.life = life * .9; P.r = 1; P.g = .7; P.b = .3; P.heat = -.8; P.fadeIn = .01; emit(); }   // side jets of the muzzle brake
        for (let i = 0, n = Math.round(4 + 9 * k); i < n; i++) { const v = (4 + 26 * k) * rnd(1, .15), w = rnd(3, -3) * k; puff(x, y, z, .3 + .5 * k, .8 + 2.3 * k * rnd(1, .6), .6 + 1.1 * k * rnd(1, .6), GUNSMOKE, .36); go(dx * v - dz * w, dy * v + rnd(1.2, .2), dz * v + dx * w); P.drag = 3.6; P.heat = i < n * .4 ? .8 : 0; P.cool = .12; P.wear1 = .7; emit(); }
        if (k > .6) { const g = groundAt(x, z); if (y - g < 9) for (let i = 0; i < 12 * k; i++) { const a = rnd(TAU), r = rnd(7, 3) * k; puff(x + Math.cos(a) * r * .3, g + .4, z + Math.sin(a) * r * .3, .5, 1.8 * k, rnd(1.1, .6), DUST, .5); go(Math.cos(a) * r * 3, .4, Math.sin(a) * r * 3); P.drag = 3.5; P.wear1 = .85; emit(); } }
    }
    function impact(pos, kind) {
        const { x, y, z } = pos;
        if (kind === 'metal') {
            light(x, y, z, 2.6, .12, 1, .85, .55, 1, STAR); emit(); light(x, y, z, 3.4, .14, 1, .7, .35, .8); emit();
            for (let i = 0; i < 16; i++) { const a = rnd(TAU), v = rnd(26, 8); spark(x, y, z, Math.cos(a) * v, rnd(16, 1), Math.sin(a) * v, .1, rnd(.5, .2), true); P.pull = -24; emit(); }
            for (let i = 0; i < 3; i++) { puff(x, y, z, .3, rnd(1.5, .9), rnd(.8, .5), GREY, .6); go(rnd(2, -2), rnd(3, 1), rnd(2, -2)); P.drag = 2; emit(); }
            return;
        }
        for (let i = 0; i < 5; i++) { puff(x, y + .2, z, .2, rnd(1.3, .7), rnd(.8, .45), i % 2 ? DUST : SOIL, .85); go(rnd(1.6, -1.6), rnd(9, 2), rnd(1.6, -1.6)); P.drag = 3; P.pull = -4; P.wear1 = .8; emit(); }
        for (let i = 0; i < 4; i++) { fresh(x, y + .2, z); go(rnd(4, -4), rnd(9, 4), rnd(4, -4)); P.tile = CHUNK; paint(SOIL, .3); size(rnd(.22, .1)); P.life = .8; P.pull = -20; P.floor = y; P.fadeOut = .2; emit(); }
    }
    // Dust from wheels and tracks. Safe to call every frame: a new puff only comes once the last one nearby is behind.
    const lastDust = new Float32Array(16 * 3).fill(-1e9); let dustSlot = 0;
    function dust(x, y, z, k = 1) {
        if (live > POOL * .6) return; for (let i = 0; i < 48; i += 3) if (Math.abs(lastDust[i] - x) + Math.abs(lastDust[i + 1] - z) < .9 + .6 * k && clock - lastDust[i + 2] < .15) return;
        const o = dustSlot++ % 16 * 3; lastDust[o] = x; lastDust[o + 1] = z; lastDust[o + 2] = clock;
        puff(x + rnd(.7, -.7) * k, y + .5 * k, z + rnd(.7, -.7) * k, 1.1 * k, rnd(3, 2) * k, rnd(1.9, 1.3), DUST, .5); go(rnd(.8, -.8), rnd(1.4, .5), rnd(.8, -.8)); P.drag = 1; P.wear1 = .8; P.fadeIn = .12; P.fadeOut = .8; emit();
    }

    // ── SHOTS IN FLIGHT ── fixed list; each promise resolves inside update() on arrival
    const shots = Array.from({ length: SHOTS }, () => ({ on: false, kind: 0, ax: 0, ay: 0, az: 0, bx: 0, by: 0, bz: 0, t: 0, time: 1, up: 0, len: 0, size: 1, r: 1, g: 1, b: 1, laid: 0, dist: 0, done: null })), tint = new THREE.Color(), here = new THREE.Vector3(), prev = new THREE.Vector3(); let flying = 0;
    const TRACER = 0, DIRECT = 1, LOB = 2, MISSILE = 3;
    function launch(kind, from, to, time, up, w) {
        const s = shots.find(s => !s.on); if (!s) return null; flying++;
        s.on = true; s.kind = kind; s.ax = from.x; s.ay = from.y; s.az = from.z; s.bx = to.x; s.by = to.y; s.bz = to.z; s.t = 0; s.time = Math.max(.02, time); s.up = up; s.size = w; s.laid = 0; s.dist = Math.max(.1, from.distanceTo(to)); return s;
    }
    const arrival = s => new Promise(r => { if (s) s.done = r; else r(); });
    function tracer(from, to, opt) {
        const o = opt || {}, d = from.distanceTo(to), s = launch(TRACER, from, to, clamp(d / 850, .07, .7), 0, .11 * (o.size || 1)); if (s) { tint.set(o.color === undefined ? 0xffb648 : o.color); tint.getRGB(tint, THREE.SRGBColorSpace); s.r = tint.r; s.g = tint.g; s.b = tint.b; s.len = 7 + 6 * (o.size || 1); }
        return arrival(s);
    }
    // arc: false = straight, true or 1 = a lob chosen from the distance, above 1 = height in metres. smoke: a missile or rocket with a trail.
    function shell(from, to, opt) {
        const o = opt || {}, d = from.distanceTo(to), up = !o.arc ? 0 : o.arc > 1 ? o.arc : Math.min(150, d * .32), kind = o.smoke ? MISSILE : up ? LOB : DIRECT, near = d < 70;
        return arrival(launch(kind, from, to, o.time || (kind === MISSILE ? .35 + d / 330 : kind === LOB ? (near ? .55 + d / 60 : 1.1 + d / 900) : clamp(d / 900, .08, .8)), up, kind === LOB && near ? .28 : .55));
    }
    const along = (s, f, v) => { f = clamp(f, 0, 1); return v.set(s.ax + (s.bx - s.ax) * f, s.ay + (s.by - s.ay) * f + s.up * 4 * f * (1 - f), s.az + (s.bz - s.az) * f); };
    const progress = s => { const t = clamp(s.t / s.time, 0, 1); return s.kind === MISSILE ? t * (.55 + .45 * t) : t; };
    function streak(a, b, w, r, g, bl, al, heat) { const x = (a.x - b.x) / 2, y = (a.y - b.y) / 2, z = (a.z - b.z) / 2; put(a.x - x, a.y - y, a.z - z, w, r, g, bl, al, x, y, z, 0, STREAK + 16 * ALONG, 1, heat, 0); }
    // One length of smoke trail, lying along the path and overlapping its neighbours. `here` is the shot, `at` the piece.
    function stroke(at, gap, s0, s1, life, a) { fresh(at.x, at.y, at.z); const x = here.x - at.x, y = here.y - at.y, z = here.z - at.z, l = Math.hypot(x, y, z) || 1; go(x / l * .02, y / l * .02, z / l * .02); P.tile = STREAK; P.mode = ALONG; P.stretch = gap * 1.6; size(s0 * 1.6, s1 * 1.6); P.life = life; paint(PALE, .03); P.a = a; P.fadeOut = .85; P.wind = .5; }
    function fly(s, dt) {
        s.t += dt; const f = progress(s); along(s, f, here);
        if (s.kind === MISSILE) {                                   // lay the trail by distance, so it is even at any frame rate
            const gap = Math.max(1.5, s.dist / 130); while (s.laid < f * s.dist && s.laid < s.dist) { along(s, s.laid / s.dist, prev); stroke(prev, gap, .55, 1.7, 1.5, .42); if (live < POOL * .85) emit(); s.laid += gap; }
        } else if (s.kind === DIRECT || s.kind === LOB && s.dist > 70) { const gap = Math.max(5, s.dist / 45); while (s.laid < f * s.dist) { along(s, s.laid / s.dist, prev); stroke(prev, gap, .3, .9, .6, .3); if (live < POOL * .85) emit(); s.laid += gap; } }
        if (s.t < s.time) return;
        s.on = false; flying--; const d = s.done; s.done = null; if (d) d();
    }
    function drawShot(s) {
        const f = progress(s), tail = s.kind === TRACER ? s.len : s.kind === DIRECT ? 24 : s.kind === LOB ? (s.dist > 70 ? 13 : 1.1) : 3.2; along(s, f, here); along(s, f - tail / s.dist, prev); if (here.distanceToSquared(prev) < .01) return;
        if (s.kind === TRACER) { streak(here, prev, s.size * 3.2, s.r, s.g, s.b, .4, -1); streak(here, prev, s.size, 1, .93, .78, 1, -.5); return; }
        if (s.kind === DIRECT) { streak(here, prev, 1.5, 1, .55, .2, .7, -1); streak(here, prev, .4, 1, .95, .8, 1, -.6); put(here.x, here.y, here.z, 2.4, 1, .75, .4, .8, 0, 0, 0, 0, GLOW, 1, -1, 0); return; }
        if (s.kind === LOB) { if (s.dist > 70) { streak(here, prev, .7, 1, .8, .55, .55, -.7); along(s, f - 4 / s.dist, prev); } streak(here, prev, s.size, .14, .15, .13, 1, 0); return; }
        put(prev.x, prev.y, prev.z, 3.4, 1, .62, .25, .9, 0, 0, 0, 0, GLOW, 1, -1, 0); put(prev.x, prev.y, prev.z, 1, 1, .95, .8, 1, 0, 0, 0, s.t * 40, STAR, 1, -1, 0); streak(here, prev, .42, .2, .22, .18, 1, 0);
    }

    // ── SMOKE SCREENS ── kept in step with the rules by position; each puff has a fixed place and a slow roll
    const screens = [], FADE = 2.2;
    function syncSmokes(list) {
        for (const c of screens) c.kept = false;
        for (const s of list) {
            let c = null; for (const k of screens) if (!k.kept && !k.gone && Math.abs(k.x - s.x) < .5 && Math.abs(k.z - s.z) < .5) { c = k; break; }
            if (!c) screens.push(c = { x: s.x, z: s.z, y: groundAt(s.x, s.z), r: s.r, age: 0, thick: 1, want: 1, gone: 0, kept: true, seed: s.x * 3.1 + s.z * 7.7 });
            c.kept = true; c.want = s.t >= 4 ? 1 : s.t >= 3 ? .88 : s.t >= 2 ? .68 : .44;
        }
        for (const c of screens) if (!c.kept && !c.gone) c.gone = .001;
    }
    function drawScreen(c) {
        const s = clamp(c.r * .4, 4.5, 10.5), n = clamp(Math.round(c.r * c.r / (s * s) * 3.4 + 4), 12, 38), leave = c.gone ? 1 - clamp(c.gone / FADE, 0, 1) : 1, thick = c.thick * leave, grow = 1 - Math.pow(1 - clamp(c.age / 2.6, 0, 1), 3);
        put(c.x + 4, c.y + .3, c.z + 3, c.r * 1.25 * grow, .06, .07, .1, .3 * thick * grow, 0, 0, 0, 0, GLOW + 16 * FLAT, 1, 0, 0);
        for (let i = 0; i < n; i++) {
            const h = hash(c.seed + i), h2 = hash(c.seed + i * 3.3 + 50), late = i / n * .9, g = clamp((c.age - late * .8) / 2.2, 0, 1), o = 1 - (1 - g) ** 3; if (o <= 0) continue;
            const d = Math.sqrt((i + .5) / n), a = i * 2.39996 + h * .5, sway = clock * .22 + h * TAU, rr = Math.max(0, c.r - s * .72) * d * o, top = (1 - d * d * .75) * (9.5 - s * .55);
            put(c.x + Math.cos(a) * rr + Math.sin(sway) * 1.4, c.y + s * .42 + Math.max(0, top) * (.35 + h2 * .65) * o + Math.sin(sway * 1.4) * .4 + (1 - leave) * 3, c.z + Math.sin(a) * rr + Math.cos(sway * .8) * 1.2,
                s * (.3 + .7 * o) * (.85 + h2 * .3) * (1 + (1 - leave) * .35), .86 + h * .07, .87 + h * .07, .88 + h * .07, (.1 + .46 * thick) * leave * Math.min(1, g * 6), 0, 0, 0, h * TAU + clock * (h2 - .5) * .16, PUFF + (i & 3), 1, 0, .02 + (1 - thick) * .55);
        }
    }

    // ── BURNING WRECKS ── asking twice for the same place does nothing
    const fires = [];
    function burn(x, y, z) { for (const f of fires) if (Math.abs(f.x - x) + Math.abs(f.z - z) < 1) return; if (fires.length >= 24) fires.shift(); fires.push({ x, y, z, born: clock, seed: x * 1.7 + z * 5.3 }); }
    function drawFire(f, full) {
        const age = clock - f.born, up = Math.min(1, age / 1.5), low = 1 - .45 * step(25, 70, age), { x, y, z, seed } = f, n = full ? 13 : 8, flames = full ? 9 : 5;      // burns down to a smoulder
        put(x, y + .4, z, (8 + Math.sin(clock * 11 + seed) * .7) * low, 1, .5, .16, .3 * up, 0, 0, 0, 0, GLOW + 16 * FLAT, 1, -1, 0);
        for (let i = 0; i < n; i++) {
            const h = hash(seed + i * 2.1), life = 6.5, t = (clock / life + i / n) % 1; if (age < t * life) continue; const c = .13 + t * .24;
            put(x + WX * t * life * .85 + Math.sin(i * 4 + t * 5) * (.3 + t), y + 2.2 + (1 - (1 - t) ** 1.6) * 23, z + WZ * t * life * .85 + Math.cos(i * 7 + t * 4) * (.3 + t), (1.6 + t * 5.4) * (.7 + .3 * low), c, c * .97, c * .95, Math.min(1, t * 9) * (1 - t) * .95, 0, 0, 0, h * TAU + t * 1.4, PUFF + (i & 3), 1, t < .1 ? .55 * (1 - t * 10) : 0, .05 + t * .5);
        }
        for (let i = 0; i < flames; i++) {
            const h = hash(seed + i * 5.7), life = .7 + h * .5, t = (clock / life + h * 9) % 1, a = i * 2.4;
            put(x + Math.cos(a) * 1.7 * (1 - t * .5), y + 1.3 + t * 4.2 * low, z + Math.sin(a) * 1.7 * (1 - t * .5), (1.5 - t * 1.05) * (.7 + h * .5) * low * up, .15, .13, .12, Math.min(1, t * 6) * Math.min(1, (1 - t) * 3), 0, 0, 0, h * TAU + t * 2, PUFF + (i & 3), 1, 1.1 - t * .75, .12 + t * .4);
        }
    }

    // ── AMBIENT LIFE ── moves only while update() is being called for some other reason
    const MW = 1000, MH = 1400, COLUMNS = [[180, -45], [790, -70], [-55, 520], [1060, 940]];
    function drawAmbient() {
        for (let i = 0; i < 5; i++) { const x = (hash(i + 3) * 1500 + clock * 5) % 1500 - 250, z = hash(i + 9) * MH + Math.sin(clock * .01 + i) * 60, s = 95 + hash(i + 20) * 70; put(x, 30, z, s, .05, .08, .16, .11, 0, 0, 0, i * 1.3, CLOUD + 16 * FLAT, 1.5, 0, 0); }
        for (let i = 0; i < 9; i++) {                               // two loose flocks on wide circles
            const flock = i < 5 ? 0 : 1, a = clock * (flock ? -.075 : .09) + flock * 2 - i * .055, R = 150 + (i % 3) * 5, x = MW * (flock ? .68 : .34) + Math.cos(a) * R, z = MH * (flock ? .3 : .64) + Math.sin(a) * R * 1.3, way = flock ? -1 : 1, flap = Math.sin(clock * 9 + i * 2) * step(-.2, .5, Math.sin(clock * .7 + i));
            put(x, 32 + i % 4, z, 1.25, .13, .14, .16, .9, 0, 0, 0, Math.atan2(-Math.sin(a) * way, -Math.cos(a) * 1.3 * way), BIRD + 16 * FLAT, .85 + flap * .3, 0, 0);
        }
        for (let k = 0; k < COLUMNS.length; k++) for (let i = 0; i < 9; i++) {        // far fires beyond the edge of the map
            const t = (clock / 26 + i / 9 + k * .3) % 1, [x, z] = COLUMNS[k], c = .32 + t * .2; put(x + t * 30 + Math.sin(i * 5) * 2, 3 + t * 52, z + t * 11, 3.5 + t * 11, c, c, c * 1.03, .42 * Math.min(1, t * 6) * (1 - t), 0, 0, 0, i + t, PUFF + (i & 3), 1, 0, .1 + t * .4);
        }
    }

    // ── EACH FRAME ──
    function put(x, y, z, s, r, g, b, a, ax, ay, az, rot, look, stretch, heat, wear) {
        if (drawn >= DRAWN || a <= .004) return; const o = drawn++ * SPRITE;
        raw[o] = x; raw[o + 1] = y; raw[o + 2] = z; raw[o + 3] = s; raw[o + 4] = r; raw[o + 5] = g; raw[o + 6] = b; raw[o + 7] = a; raw[o + 8] = ax; raw[o + 9] = ay; raw[o + 10] = az; raw[o + 11] = rot; raw[o + 12] = look; raw[o + 13] = stretch; raw[o + 14] = heat; raw[o + 15] = wear;
    }
    function movePool(dt) {
        for (let n = live - 1; n >= 0; n--) {
            const o = n * ROW, d = data, was = d[o + AGE], age = d[o + AGE] = was + dt; if (age <= 0) continue;
            if (age >= d[o + LIFE]) { live--; if (n !== live) d.copyWithin(o, live * ROW, (live + 1) * ROW); continue; }
            const h = was < 0 ? age : dt, k = d[o + DRAG], e = k ? Math.exp(-k * h) : 1, far = k ? (1 - e) / k : h, w = d[o + WIND] * Math.min(1, age);
            d[o + X] += d[o + VX] * far + WX * w * h; d[o + Y] += d[o + VY] * far + d[o + PULL] * h * h / 2; d[o + Z] += d[o + VZ] * far + WZ * w * h; d[o + VX] *= e; d[o + VY] = d[o + VY] * e + d[o + PULL] * h; d[o + VZ] *= e; d[o + ROT] += d[o + SPIN] * h * (1 - age / d[o + LIFE]);
            if (d[o + Y] < d[o + FLOOR]) { d[o + Y] = d[o + FLOOR]; d[o + VY] *= -.25; d[o + VX] *= .4; d[o + VZ] *= .4; d[o + SPIN] *= .3; }
        }
    }
    function drawPool() {
        for (let n = 0; n < live; n++) {
            const o = n * ROW, d = data, age = d[o + AGE]; if (age <= 0) continue; const t = age / d[o + LIFE], g = 1 - (1 - t) ** 3, heat = d[o + HEAT], s = d[o + S0] + (d[o + S1] - d[o + S0]) * g, a = d[o + ALPHA] * Math.min(1, t / d[o + FADEIN]) * Math.min(1, (1 - t) / d[o + FADEOUT]);
            let ax = d[o + VX], ay = d[o + VY], az = d[o + VZ], long = d[o + STRETCH]; const tr = d[o + TRAIL];
            if (d[o + MODE] === ALONG) { const l = Math.hypot(ax, ay, az) || 1; ax /= l; ay /= l; az /= l; if (tr) long = Math.max(.25, l * tr * .5); }
            put(d[o + X], d[o + Y], d[o + Z], s, d[o + RED], d[o + GREEN], d[o + BLUE], a, ax, ay, az, d[o + ROT], d[o + TILE] + 16 * d[o + MODE], long, heat > 0 ? heat * Math.max(0, 1 - t / d[o + COOL]) : heat, d[o + WEAR0] + (d[o + WEAR1] - d[o + WEAR0]) * t);
        }
    }
    // Far to near in 256 steps; things lying on the ground always come first.
    function sortSprites(camera) {
        const e = camera.matrixWorldInverse.elements; heads.fill(-1); let lo = 1e9, hi = -1e9;
        for (let i = 0; i < drawn; i++) { const o = i * SPRITE, d = -(e[2] * raw[o] + e[6] * raw[o + 1] + e[10] * raw[o + 2]); if (d < lo) lo = d; if (d > hi) hi = d; }
        const k = (HEAPS - 2) / Math.max(1, hi - lo);
        for (let i = 0; i < drawn; i++) { const o = i * SPRITE, b = raw[o + 12] >= 32 && raw[o + 12] !== BIRD + 32 ? HEAPS - 1 : (-(e[2] * raw[o] + e[6] * raw[o + 1] + e[10] * raw[o + 2]) - lo) * k | 0; next[i] = heads[b]; heads[b] = i; }
        let to = 0; for (let b = HEAPS - 1; b >= 0; b--) for (let i = heads[b]; i >= 0; i = next[i]) { const o = i * SPRITE; for (let j = 0; j < SPRITE; j++) sorted[to++] = raw[o + j]; }
    }
    let clock = 0, awake = false, sunFound = false;
    const screensMoving = () => { for (const c of screens) if (c.age < 3.2 || c.gone || Math.abs(c.thick - c.want) > .02) return true; return false; };
    const busy = () => live > 0 || flying > 0 || screensMoving();
    function update(dt, camera) {
        dt = clamp(dt || 0, 0, !awake && busy() ? .034 : .25); clock += dt;     // the first frame of new combat is short, so a flash is never skipped
        movePool(dt); for (const s of shots) if (s.on) fly(s, dt);
        for (let i = screens.length - 1; i >= 0; i--) { const c = screens[i]; c.age += dt; c.thick += (c.want - c.thick) * Math.min(1, dt * 1.5); if (c.gone && (c.gone += dt) > FADE) screens.splice(i, 1); }
        drawn = 0; drawAmbient(); drawPool(); for (const s of shots) if (s.on) drawShot(s); for (const c of screens) drawScreen(c); for (let i = fires.length - 1; i >= 0; i--) drawFire(fires[i], fires.length - i <= 8);
        if (camera) {
            camera.updateMatrixWorld(); if (!sunFound) { sunFound = true; scene.traverse(o => { if (o.isDirectionalLight && o.intensity > .5) sunWorld.copy(o.position).sub(o.target.position).normalize(); }); }
            sunView.copy(sunWorld).normalize().transformDirection(camera.matrixWorldInverse); pixel.value = Math.tan((camera.fov || 35) * Math.PI / 360) / Math.max(300, window.innerHeight || 760) * 1.5;
            sortSprites(camera);
        } else sorted.set(raw);
        quad.instanceCount = drawn; mesh.visible = drawn > 0; range.count = drawn * SPRITE; if (!buffer.updateRanges.length) buffer.updateRanges.push(range); buffer.needsUpdate = true;
        return awake = busy();
    }
    function clearAll() { live = 0; screens.length = fires.length = 0; for (const s of shots) if (s.on) { s.on = false; const d = s.done; s.done = null; if (d) d(); } flying = 0; lastDust.fill(-1e9); }
    // Frames per second wanted: 60 in combat, 10 while only standing smoke or fires move, 0 when the loop may sleep.
    const idleRate = () => busy() ? 60 : screens.length || fires.length ? 10 : 0;

    return { update, muzzle, tracer, shell, blast, impact, syncSmokes, burn, dust, clearAll, idleRate, stats: () => ({ live, drawn, flying }) };
}
window.Effects = { create };
})();
