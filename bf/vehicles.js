// Kombat-War 3D — vehicles and drones, modelled in code at real size (metres).
// Vehicles.make(kind, faction), Vehicles.wreck(kind), Vehicles.tick(group, dt, speed).
// Models look towards -z, +x is their right side, y = 0 is the ground.
//
// How it works: each kind has a "plan" made of Parts (hull, tracks, turret, gun, wheels...).
// A Part is a list of triangles. Baking a Part gives one mesh with vertex colours; painted
// faces also pick up a small camouflage texture. A wreck bakes every Part into a single mesh.
const Vehicles = (() => {
    'use strict';

    // ---------------------------------------------------------------- modelling kit
    // A material is a number: below 4 it is camouflage paint at that brightness, otherwise a plain hex colour.
    const RUBBER = 0x24251f, STEEL = 0x4b4d48, DARK = 0x1d1f1b, GRILLE = 0x2a2d25, GLASS = 0x2b4653,
        LAMP = 0xf3ecc6, CANVAS = 0x7d7350, WOOD = 0x7a5a38, RUST = 0x6b4a33, CARBON = 0x2b2e33;
    const V = (x, y, z) => new THREE.Vector3(x, y, z);

    class Part {
        constructor(ao) { this.pos = []; this.nor = []; this.mat = []; this.uv = []; this.ao = ao; this.m = null; }

        // Run fn with everything it adds moved and turned.
        at(x, y, z, rx, ry, rz, fn) {
            const old = this.m, m = new THREE.Matrix4().makeRotationFromEuler(new THREE.Euler(rx, ry, rz, 'YXZ')).setPosition(x, y, z);
            this.m = old ? old.clone().multiply(m) : m; fn(this); this.m = old; return this;
        }
        // Run fn twice, for the left (-1) and right (+1) side.
        both(fn) { fn(-1); fn(1); return this; }

        // One triangle. `out` points away from the solid, so the winding always comes out right.
        tri(a, b, c, mat, out, smooth, uv) {
            const n = V().crossVectors(b.clone().sub(a), c.clone().sub(a));
            if (n.lengthSq() < 1e-12) return;
            n.normalize();
            const flip = n.dot(out) < 0; if (flip) n.negate();
            const ids = flip ? [0, 2, 1] : [0, 1, 2], p = [a, b, c];
            for (const i of ids) {
                const q = p[i].clone(), k = smooth ? smooth[i].clone() : n.clone();
                if (this.m) { q.applyMatrix4(this.m); k.transformDirection(this.m); }
                this.pos.push(q.x, q.y, q.z); this.nor.push(k.x, k.y, k.z);
                this.uv.push(uv ? uv[i] : 0);
            }
            this.mat.push(mat);
        }
        quad(a, b, c, d, mat, out) { this.tri(a, b, c, mat, out); this.tri(a, c, d, mat, out); }

        // Skin a list of rings (each a list of [x, y, z] with the same count). For solids that are roughly convex.
        // mat may be a function (ring, side) => material; the end caps ask for side -1.
        loft(rings, mat, open) {
            const R = rings.map(r => r.map(p => V(...p))), all = R.flat(), mid = V();
            all.forEach(p => mid.add(p)); mid.divideScalar(all.length);
            const pick = typeof mat === 'function' ? mat : () => mat, n = R[0].length;
            const away = (...p) => { const o = V(); p.forEach(q => o.add(q)); return o.divideScalar(p.length).sub(mid); };
            for (let i = 0; i + 1 < R.length; i++) for (let j = 0; j < n; j++) {
                const a = R[i][j], b = R[i][(j + 1) % n], c = R[i + 1][(j + 1) % n], d = R[i + 1][j];
                this.quad(a, b, c, d, pick(i, j), away(a, b, c, d));
            }
            if (!open) for (const [r, i] of [[R[0], 0], [R[R.length - 1], R.length - 1]])
                for (let j = 1; j + 1 < n; j++) this.tri(r[0], r[j], r[j + 1], pick(i, -1), away(...r));
            return this;
        }
        // Upright slab from a plan outline [[x, z]...]; the top outline may differ, which gives sloped sides.
        slab(base, y0, y1, mat, top = base) {
            return this.loft([base.map(([x, z]) => [x, y0, z]), top.map(([x, z]) => [x, y1, z])], mat);
        }
        // Box standing on height y, centred on x and z. b bevels the top edges so they catch the sun.
        box(x, y, z, w, h, d, mat, b = 0) {
            const ring = (yy, k) => [[x - w / 2 + k, yy, z - d / 2 + k], [x + w / 2 - k, yy, z - d / 2 + k], [x + w / 2 - k, yy, z + d / 2 - k], [x - w / 2 + k, yy, z + d / 2 - k]];
            return this.loft(b ? [ring(y, 0), ring(y + h - b, 0), ring(y + h, b)] : [ring(y, 0), ring(y + h, 0)], mat);
        }
        // Round bar or cone from p to q.
        rod(p, q, r0, r1 = r0, mat = 1, seg = 10, capMat = mat) {
            const a = V(...p), b = V(...q), d = b.clone().sub(a).normalize();
            const u = V(Math.abs(d.y) > .9 ? 1 : 0, Math.abs(d.y) > .9 ? 0 : 1, 0).cross(d).normalize(), v = d.clone().cross(u);
            const dirs = [...Array(seg)].map((_, i) => { const t = i / seg * Math.PI * 2; return u.clone().multiplyScalar(Math.cos(t)).addScaledVector(v, Math.sin(t)); });
            const on = (c, r, i) => c.clone().addScaledVector(dirs[i % seg], r);
            for (let i = 0; i < seg; i++) {
                const j = (i + 1) % seg, A = on(a, r0, i), B = on(a, r0, j), C = on(b, r1, j), D = on(b, r1, i), out = dirs[i].clone().add(dirs[j]);
                this.tri(A, B, C, mat, out, [dirs[i], dirs[j], dirs[j]]); this.tri(A, C, D, mat, out, [dirs[i], dirs[j], dirs[i]]);
                if (r0 > .001) this.tri(a, A, B, capMat, d.clone().negate());
                if (r1 > .001) this.tri(b, D, C, capMat, d);
            }
            return this;
        }
        // Flat round lid (hatch, cupola).
        lid(x, y, z, r, h, mat, seg = 12) { return this.rod([x, y, z], [x, y + h, z], r, r * .9, mat, seg); }

        // Add another Part, moved by a matrix (used to melt a wreck into one mesh).
        absorb(part, matrix) {
            const p = V(), n = V();
            for (let i = 0; i < part.pos.length; i += 3) {
                p.fromArray(part.pos, i).applyMatrix4(matrix); n.fromArray(part.nor, i).transformDirection(matrix);
                this.pos.push(p.x, p.y, p.z); this.nor.push(n.x, n.y, n.z);
            }
            this.mat.push(...part.mat); this.uv.push(...part.uv); return this;
        }
    }

    // ---------------------------------------------------------------- paint
    const rnd = seed => () => { seed = (seed * 16807) % 2147483647; return seed / 2147483647; };
    const TEX = 256, TILE = 8; // the camouflage texture covers 8 x 8 m
    const PAINT = {
        UA: { base: 0x64834a, draw: pixels },
        RU: { base: 0x62643f, draw: bands },
        WRECK: { base: 0x352e29, draw: soot },
    };
    const rgb = hex => [hex >> 16, hex >> 8 & 255, hex & 255];

    // Ukrainian: clusters of small square blocks in a darker and a sandier green.
    function pixels(put) {
        const r = rnd(77), cell = 8, n = TEX / cell;
        const block = (cx, cy, hex) => { for (let y = 0; y < cell; y++) for (let x = 0; x < cell; x++) put(((cx + n) % n) * cell + x, ((cy + n) % n) * cell + y, hex); };
        for (let k = 0; k < 46; k++) {
            const cx = r() * n | 0, cy = r() * n | 0, hex = [0x486637, 0x486637, 0x82965a, 0xa9a878][k % 4], many = k % 4 === 3 ? 3 : 7;
            for (let i = 0; i < many; i++) block(cx + (r() * 3 | 0), cy + (r() * 3 | 0), hex);
        }
    }
    // Russian: broad wavy bands of dark green-black and earth brown.
    function bands(put) {
        const w = Math.PI * 2 / TEX;
        for (let y = 0; y < TEX; y++) for (let x = 0; x < TEX; x++) {
            const s = Math.sin((x + 2 * y) * w + 1.5 * Math.sin(y * w * 2) + .8 * Math.sin(x * w * 3 + 1)), q = Math.sin((x * 2 - y) * w + 1.3 * Math.sin(x * w * 2 + 2) + 4);
            if (q > .62) put(x, y, 0x7f6f4c, Math.min(1, (q - .62) * 14)); if (s > .45) put(x, y, 0x444936, Math.min(1, (s - .45) * 14)); // soft edges
        }
    }
    // Burnt: soot with ash-grey and rust patches.
    function soot(put) {
        const r = rnd(5);
        for (let k = 0; k < 70; k++) {
            const cx = r() * TEX, cy = r() * TEX, rad = 6 + r() * 16, hex = [0x231f1c, 0x4c382b, 0x4a4541, 0x55402f, 0x282320][k % 5];
            for (let y = -rad | 0; y <= rad; y++) for (let x = -rad | 0; x <= rad; x++)
                if (Math.hypot(x, y) < rad * (.75 + .25 * Math.sin(Math.atan2(y, x) * 5 + k))) put((cx + x + TEX | 0) % TEX, (cy + y + TEX | 0) % TEX, hex);
        }
    }

    const styles = {};
    function style(name) {
        if (styles[name]) return styles[name];
        const P = PAINT[name], data = new Uint8Array(TEX * TEX * 4), hit = new Uint8Array(TEX * TEX), base = rgb(P.base);
        for (let i = 0; i < TEX * TEX; i++) data.set([...base, 255], i * 4);
        P.draw((x, y, hex, a = 1) => { const i = y * TEX + x; rgb(hex).forEach((v, k) => { data[i * 4 + k] += (v - data[i * 4 + k]) * a; }); hit[i] = 1; });
        // Plain-coloured faces all sample one unpatterned texel; their vertex colour cancels the base paint out.
        let plain = TEX + 1;
        const clear = i => { for (let y = -1; y <= 1; y++) for (let x = -1; x <= 1; x++) if (hit[i + y * TEX + x]) return false; return true; };
        while (!clear(plain)) plain++;
        const map = new THREE.DataTexture(data, TEX, TEX);
        map.colorSpace = THREE.SRGBColorSpace; map.wrapS = map.wrapT = THREE.RepeatWrapping;
        map.magFilter = THREE.LinearFilter; map.minFilter = THREE.LinearMipmapLinearFilter; map.generateMipmaps = true; map.anisotropy = 4; map.needsUpdate = true;
        return styles[name] = {
            name, base: new THREE.Color(P.base), pu: (plain % TEX + .5) / TEX, pv: ((plain / TEX | 0) + .5) / TEX,
            mat: new THREE.MeshLambertMaterial({ vertexColors: true, map }),
        };
    }

    // Turn a Part into a geometry in the given style.
    function bake(part, S) {
        const n = part.mat.length, col = new Float32Array(n * 9), uv = new Float32Array(n * 6), c = new THREE.Color();
        const [lo, hi] = part.ao || [0, 0], burnt = S.name === 'WRECK';
        for (let t = 0; t < n; t++) {
            const m = part.mat[t], paint = m < 4, i = t * 9;
            const ax = Math.abs(part.nor[i] + part.nor[i + 3]), ay = Math.abs(part.nor[i + 1] + part.nor[i + 4]), az = Math.abs(part.nor[i + 2] + part.nor[i + 5]);
            if (!paint) { c.set(m); if (burnt) c.multiplyScalar(.25).lerp(S.base, .6); c.r /= S.base.r; c.g /= S.base.g; c.b /= S.base.b; }
            for (let k = 0; k < 3; k++) {
                const x = part.pos[i + k * 3], y = part.pos[i + k * 3 + 1], z = part.pos[i + k * 3 + 2], o = i + k * 3, u = t * 6 + k * 2;
                // Low side faces are darker: a cheap stand-in for ambient shade and mud.
                const low = hi > lo && ay < 1.2 ? .66 + .34 * Math.min(1, Math.max(0, (y - lo) / (hi - lo))) : 1;
                if (paint) {
                    const s = m * low; col[o] = col[o + 1] = col[o + 2] = s;
                    if (ay >= ax && ay >= az) { uv[u] = x / TILE; uv[u + 1] = z / TILE; } else if (ax > az) { uv[u] = y / TILE + .3; uv[u + 1] = z / TILE; } else { uv[u] = x / TILE; uv[u + 1] = y / TILE + .3; }
                } else { col[o] = c.r * low; col[o + 1] = c.g * low; col[o + 2] = c.b * low; uv[u] = S.pu; uv[u + 1] = S.pv; }
            }
        }
        return geometry(part, col, uv);
    }
    function geometry(part, col, uv) {
        const g = new THREE.BufferGeometry();
        g.setAttribute('position', new THREE.Float32BufferAttribute(part.pos, 3));
        g.setAttribute('normal', new THREE.Float32BufferAttribute(part.nor, 3));
        g.setAttribute('color', new THREE.BufferAttribute(col, 3));
        g.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
        g.computeBoundingSphere(); return g;
    }

    // ---------------------------------------------------------------- running gear
    const PITCH = .3; // one track link in the scrolling texture, metres
    let linkTex = null;
    function trackMaterial() { // one per vehicle, because the texture scrolls
        if (!linkTex) {
            const rows = [0x23241f, 0x2e2f29, 0x77756a, 0x8a877a, 0x77756a, 0x55554c, 0x3c3d36, 0x2e2f29], d = new Uint8Array(rows.length * 4);
            rows.forEach((h, i) => d.set([...rgb(h), 255], i * 4));
            linkTex = new THREE.DataTexture(d, 1, rows.length);
            linkTex.colorSpace = THREE.SRGBColorSpace; linkTex.wrapS = linkTex.wrapT = THREE.RepeatWrapping;
            linkTex.magFilter = THREE.LinearFilter; linkTex.minFilter = THREE.LinearMipmapLinearFilter; linkTex.generateMipmaps = true;
        }
        const map = linkTex.clone(); map.needsUpdate = true;
        return new THREE.MeshLambertMaterial({ vertexColors: true, map });
    }
    function bakeTracks(part) {
        const n = part.mat.length, col = new Float32Array(n * 9), uv = new Float32Array(n * 6);
        for (let t = 0; t < n; t++) for (let k = 0; k < 3; k++) { col.fill(part.mat[t], (t * 3 + k) * 3, (t * 3 + k) * 3 + 3); uv[t * 6 + k * 2] = .5; uv[t * 6 + k * 2 + 1] = part.uv[t * 3 + k]; }
        return geometry(part, col, uv);
    }
    // Both track belts, stretched round circles given as [z, y, radius].
    function belts(circles, x, width) {
        const P = new Part(), pts = [];
        for (const [z, y, r] of circles) for (let i = 0; i < 20; i++) { const a = i / 20 * Math.PI * 2; pts.push([z + r * Math.cos(a), y + r * Math.sin(a)]); }
        // Convex hull, running along the ground to the rear and back over the top.
        pts.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
        const turn = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
        const half = list => { const h = []; for (const p of list) { while (h.length > 1 && turn(h[h.length - 2], h[h.length - 1], p) <= 1e-6) h.pop(); h.push(p); } h.pop(); return h; };
        const loop = [...half(pts), ...half(pts.slice().reverse())], n = loop.length;
        const len = [0]; for (let i = 0; i < n; i++) len.push(len[i] + Math.hypot(loop[(i + 1) % n][0] - loop[i][0], loop[(i + 1) % n][1] - loop[i][1]));
        const k = Math.round(len[n] / PITCH) / len[n];
        const inner = loop.map((p, i) => { const a = loop[(i + n - 1) % n], b = loop[(i + 1) % n], dz = b[0] - a[0], dy = b[1] - a[1], l = Math.hypot(dz, dy) || 1; return [p[0] - dy / l * .08, p[1] + dz / l * .08]; });
        P.both(s => {
            for (let i = 0; i < n; i++) {
                const j = (i + 1) % n, x0 = s * x - width / 2, x1 = s * x + width / 2, v0 = len[i] * k, v1 = len[i + 1] * k;
                const at = (list, q, xx) => V(xx, list[q][1], list[q][0]), out = V(0, inner[i][1] - loop[i][1], inner[i][0] - loop[i][0]).negate();
                const strip = (a, b, c, d, o, m) => { P.tri(a, b, c, m, o, null, [v0, v0, v1]); P.tri(a, c, d, m, o, null, [v0, v1, v1]); };
                strip(at(loop, i, x0), at(loop, i, x1), at(loop, j, x1), at(loop, j, x0), out, 1);
                strip(at(inner, i, x0), at(inner, i, x1), at(inner, j, x1), at(inner, j, x0), out.clone().negate(), .55);
                strip(at(loop, i, x1), at(inner, i, x1), at(inner, j, x1), at(loop, j, x1), V(1, 0, 0), .8);
                strip(at(loop, i, x0), at(inner, i, x0), at(inner, j, x0), at(loop, j, x0), V(-1, 0, 0), .8);
            }
        });
        return P;
    }
    // Road wheels seen under the skirts (they do not turn; the belt does the work).
    function roadWheels(P, zs, y, r, x, w, tyre) {
        P.both(s => zs.forEach(z => { P.rod([s * (x - w / 2), y, z], [s * (x + w / 2), y, z], r, r, tyre, 12, tyre); P.rod([s * (x + w / 2), y, z], [s * (x + w / 2 + .03), y, z], r * .72, r * .6, .85, 10); }));
    }
    // A pair of big tyres on one axle, centred on the axle so it can turn.
    function axle(r, x, w) {
        const P = new Part();
        P.both(s => {
            const a = s * (x - w / 2), b = s * (x + w / 2);
            P.rod([a, 0, 0], [b, 0, 0], r * .93, r * .93, RUBBER, 16);
            for (let i = 0; i < 16; i++) P.at(s * x, 0, 0, i / 16 * Math.PI * 2, 0, 0, q => q.box(0, r * .9, 0, w * .92, r * .1, r * .2, 0x34352e)); // tread blocks
            P.rod([b, 0, 0], [b + s * .02, 0, 0], r * .58, r * .52, .95, 12); P.rod([b, 0, 0], [b + s * .06, 0, 0], r * .2, r * .17, STEEL, 8);
            for (let i = 0; i < 6; i++) P.at(b + s * .02, 0, 0, i / 6 * Math.PI * 2, 0, 0, q => q.box(0, r * .34, 0, .03, r * .1, r * .1, DARK));
        });
        return P;
    }

    // ---------------------------------------------------------------- shared fittings
    const hatch = (P, x, y, z, r) => { P.lid(x, y, z, r * 1.18, .05, .7, 14); P.lid(x, y + .05, z, r, .06, 1.12, 14); P.box(x, y + .1, z + r * .5, r * .5, .04, .06, DARK); };
    const grille = (P, x, y, z, w, d, n) => { P.box(x, y, z, w, .03, d, GRILLE); for (let i = 0; i < n; i++) P.box(x, y + .02, z - d / 2 + d * (i + .5) / n, w * .94, .04, d / n * .42, .8); };
    const lamp = (P, x, y, z, r = .1) => { P.rod([x, y, z + .16], [x, y, z], r, r * 1.1, .8, 8, LAMP); };
    const aerial = (P, x, y, z, h) => P.rod([x, y, z], [x + .1, y + h, z + .35], .022, .012, DARK, 4);
    // A fan of smoke grenade tubes with dark mouths.
    const smokeTubes = (P, x, y, z, yaw, cols, rows) => P.at(x, y, z, .35, yaw, 0, q => {
        for (let i = 0; i < cols; i++) for (let j = 0; j < rows; j++) { const X = (i - (cols - 1) / 2) * .17, Y = j * .17; q.rod([X, Y, .16], [X, Y, -.22], .072, .072, .78, 7, DARK); }
    });
    // Heavy machine gun on a mount, muzzle towards -z.
    const heavyGun = (q, len) => {
        q.box(0, -.07, .12, .15, .16, .62, 0x33352f); q.rod([0, 0, -.15], [0, 0, -len], .035, .03, DARK, 6); q.rod([0, 0, -len + .16], [0, 0, -len], .055, .055, STEEL, 6);
        q.box(-.22, -.12, .1, .24, .26, .36, .85);
    };
    // Cage bars between two points at a set height range.
    const cage = (P, ax, az, bx, bz, y0, y1, bars, posts) => {
        const L = Math.hypot(bx - ax, bz - az), yaw = Math.atan2(bx - ax, bz - az);
        P.at((ax + bx) / 2, 0, (az + bz) / 2, 0, yaw, 0, q => {
            for (let i = 0; i < bars; i++) q.box(0, y0 + (y1 - y0) * i / (bars - 1), 0, .05, .035, L, 0x6d6f5c);
            for (let i = 0; i < posts; i++) q.box(0, y0, L * (i / (posts - 1) - .5), .06, y1 - y0 + .04, .05, STEEL);
        });
    };
    // 125 mm gun: sleeve sections with clamp bands, bore evacuator, muzzle ring. z0 to z1 along -z.
    const tankGun = (P, len, r) => {
        const cut = [0, .2, .4, .52, .68, .84, 1], z = f => -len * f;
        for (let i = 0; i < 6; i++) { const fat = i === 3 ? 1.5 : 1.06 - i * .035; P.rod([0, 0, z(cut[i])], [0, 0, z(cut[i + 1])], r * fat, r * fat, i === 3 ? 1.06 : i % 2 ? .94 : 1.04, 10); }
        for (const f of [.2, .4, .52, .68, .84]) P.rod([0, 0, z(f) + .05], [0, 0, z(f) - .05], r * (f === .52 || f === .68 ? 1.35 : 1.2), undefined, .62, 10);
        P.rod([0, 0, z(1) + .14], [0, 0, z(1) - .02], r * 1.15, r * 1.15, .8, 10, DARK); P.box(0, r, z(1) + .14, .06, .07, .12, .7);
    };

    // ---------------------------------------------------------------- the vehicles
    const PLANS = {
        t64() {
            const H = new Part([.3, 1.25]), T = new Part(), G = new Part(), r = rnd(11), tint = b => b + r() * .16 - .08;
            const tracks = belts([[-2.78, .74, .3], [2.8, .74, .32], [-2.05, .3, .32], [2.1, .3, .32]], 1.4, .5);
            roadWheels(H, [-2.05, -1.2, -.36, .48, 1.3, 2.1], .33, .27, 1.4, .3, STEEL); // small, thin, steel-rimmed
            H.both(s => { H.rod([s * 1.25, .74, -2.78], [s * 1.6, .74, -2.78], .22, .22, .8, 10); H.rod([s * 1.2, .74, 2.8], [s * 1.62, .74, 2.8], .25, .25, STEEL, 10); });
            // Hull: lower tub, sloped nose, engine deck.
            H.loft([[[-1.1, .75, -3.1], [1.1, .75, -3.1], [.95, .45, -2.8], [-.95, .45, -2.8]], [[-1.12, 1.24, -1.75], [1.12, 1.24, -1.75], [1.05, .4, -2.2], [-1.05, .4, -2.2]], [[-1.12, 1.26, 2.7], [1.12, 1.26, 2.7], [1.05, .4, 2.6], [-1.05, .4, 2.6]], [[-1.1, 1.12, 3.2], [1.1, 1.12, 3.2], [1, .6, 3.05], [-1, .6, 3.05]]], 1);
            // Fenders with stowage boxes, curved mudguards, rubber skirts carrying Kontakt-1 bricks.
            H.both(s => {
                H.box(s * 1.4, 1.1, .1, .6, .07, 5.6, .92);
                H.loft([[[s * 1.1, 1.17, -2.65], [s * 1.7, 1.17, -2.65], [s * 1.7, 1.1, -2.65], [s * 1.1, 1.1, -2.65]], [[s * 1.1, 1.08, -3.08], [s * 1.7, 1.08, -3.08], [s * 1.7, 1, -3.04], [s * 1.1, 1, -3.04]], [[s * 1.1, .72, -3.25], [s * 1.7, .72, -3.25], [s * 1.7, .72, -3.18], [s * 1.1, .72, -3.18]]], 1.05);
                for (let i = 0; i < 4; i++) H.box(s * 1.42, 1.17, -1.35 + i * 1.12, .5, .2, 1.04, tint(1), .04);
                H.box(s * 1.69, .5, .3, .04, .62, 5.4, 0x3a3c32);
                for (let i = 0; i < 9; i++) H.box(s * 1.73, .62, -2.2 + i * .4, .1, .5, .35, tint(1.02));
            });
            H.box(0, 1.24, -1.5, 2.1, .06, .5, .72);
            // Bricks on the sloped nose.
            H.at(0, 1.02, -2.42, -.35, 0, 0, q => { for (let j = 0; j < 3; j++) for (let i = 0; i < 6; i++) q.box(-.9 + i * .36, 0, .42 - j * .36, .32, .1, .3, tint(1.1)); });
            lamp(H, -.82, .98, -3.05); lamp(H, .82, .98, -3.05);
            // Rear: grilles, unditching log, two long-range fuel drums.
            H.box(0, 1.26, 1.5, 2.1, .05, .1, .6); grille(H, 0, 1.25, 2.15, 1.9, .95, 6);
            H.rod([-1.2, 1.02, 3.28], [1.2, 1.02, 3.28], .11, .11, WOOD, 8);
            H.both(s => { H.rod([s * .1, 1.38, 3.05], [s * 1.2, 1.38, 3.05], .24, .24, .88, 12); H.box(s * .65, 1.13, 3.05, .07, .5, .52, STEEL); });
            // Turret: low, rounded casting.
            const ring = (rx, zf, zb, y, n = 18) => [...Array(n)].map((_, i) => { const a = i / n * Math.PI * 2, c = -Math.cos(a); return [Math.sin(a) * rx, y, c < 0 ? c * zf : c * zb]; });
            T.loft([ring(1.05, 1.1, 1.05, 0), ring(1.28, 1.32, 1.24, .24), ring(1.12, 1.12, 1.12, .55), ring(.78, .7, .84, .74)], 1.12); T.rod([0, -.02, 0], [0, .03, 0], 1.3, 1.3, DARK, 18);
            // Kontakt-1: two rows of bricks round the front and sides, more on the roof.
            for (let row = 0; row < 2; row++) for (let i = -7; i <= 7; i++) {
                if (Math.abs(i) < 1 + (row ? 0 : .5)) continue;
                const a = i * .235, R = row ? 1.17 : 1.36;
                T.at(Math.sin(a) * R, row ? .47 : .16, -Math.cos(a) * R * 1.03, 0, -a, 0, q => q.at(0, 0, 0, row ? .85 : .32, 0, 0, k => k.box(0, 0, 0, .29, .3, .13, tint(row ? 1.24 : 1.0))));
            }
            for (const [x, z] of [[-.75, -.62], [-.42, -.78], [.42, -.78], [.75, -.62]]) T.at(x, .66, z, -.24, 0, 0, q => q.box(0, 0, 0, .3, .09, .3, tint(1.14)));
            T.both(s => { for (let i = 0; i < 2; i++) T.box(s * 1.2, .2, .55 + i * .34, .2, .28, .3, tint(1)); });
            smokeTubes(T, -1.08, .55, -.72, .75, 4, 1); smokeTubes(T, 1.08, .55, -.72, -.75, 4, 1);
            // Commander's cupola with the NSVT, gunner's hatch, sight, searchlight, snorkel, bins.
            T.lid(.48, .7, .12, .42, .16, .92, 14); hatch(T, .48, .86, .16, .29); hatch(T, -.48, .73, .1, .29);
            T.box(-.42, .7, -.52, .3, .24, .3, .9, .04); T.box(-.42, .76, -.68, .2, .13, .03, GLASS);
            T.at(.5, 1.14, .02, .06, 0, 0, q => heavyGun(q, 1.45)); T.rod([.5, .86, .12], [.5, 1.12, .12], .06, .06, STEEL, 6);
            lamp(T, .52, .42, -1.42, .15);
            T.rod([-1.15, .5, 1.3], [1.15, .5, 1.3], .14, .14, 0x4e5240, 10, DARK); T.both(s => T.box(s * .6, .32, 1.28, .07, .36, .34, STEEL));
            T.box(-.75, .22, 1.08, .75, .36, .34, .9, .04); T.box(.72, .22, 1.08, .8, .36, .34, .9, .04);
            aerial(T, -.85, .6, .8, 1.7);
            G.box(0, -.2, .02, .62, .4, .36, .8, .08); tankGun(G, 4.75, .115);
            return { hull: H, tracks, turret: [T, 0, 1.26, -.2], gun: [G, 0, .38, -1.12], muzzle: [0, 0, -4.8], mg: ['turret', .5, 1.22, -1.45], coax: [.28, 0, -.3] };
        },

        t90() {
            const H = new Part([.3, 1.3]), T = new Part(), G = new Part(), r = rnd(23), tint = b => b + r() * .12 - .06;
            const tracks = belts([[-2.85, .78, .33], [2.9, .78, .36], [-2.15, .36, .38], [2.15, .36, .38]], 1.46, .58);
            roadWheels(H, [-2.15, -1.29, -.43, .43, 1.29, 2.15], .4, .37, 1.46, .4, RUBBER);
            H.both(s => { H.rod([s * 1.25, .78, -2.85], [s * 1.7, .78, -2.85], .25, .25, .8, 10); H.rod([s * 1.25, .78, 2.9], [s * 1.72, .78, 2.9], .28, .28, STEEL, 10); });
            H.loft([[[-1.15, .82, -3.3], [1.15, .82, -3.3], [1, .5, -2.95], [-1, .5, -2.95]], [[-1.17, 1.3, -1.85], [1.17, 1.3, -1.85], [1.1, .45, -2.3], [-1.1, .45, -2.3]], [[-1.17, 1.32, 2.95], [1.17, 1.32, 2.95], [1.1, .45, 2.7], [-1.1, .45, 2.7]], [[-1.15, 1.2, 3.4], [1.15, 1.2, 3.4], [1, .6, 3.2], [-1, .6, 3.2]]], 1);
            // Relikt nose plates, wide and flat.
            H.at(0, 1.08, -2.58, -.32, 0, 0, q => { for (let j = 0; j < 2; j++) for (let i = 0; i < 3; i++) q.box(-.76 + i * .76, 0, .32 - j * .62, .71, .09, .56, tint(1.12), .03); });
            H.box(0, 1.3, -1.6, .8, .07, .42, .7);
            H.both(s => {
                H.box(s * 1.48, 1.14, .1, .68, .08, 6, .95);
                // Angular mudguards.
                H.loft([[[s * 1.14, 1.22, -2.75], [s * 1.86, 1.22, -2.75], [s * 1.86, 1.12, -2.75], [s * 1.14, 1.12, -2.75]], [[s * 1.14, 1.12, -3.2], [s * 1.82, 1.12, -3.2], [s * 1.82, 1.02, -3.15], [s * 1.14, 1.02, -3.15]], [[s * 1.14, .78, -3.45], [s * 1.8, .78, -3.45], [s * 1.8, .78, -3.36], [s * 1.14, .78, -3.36]]], 1.06);
                H.box(s * 1.47, 1.22, -.95, .56, .16, 2.3, .98, .05); H.box(s * 1.47, 1.22, 1.45, .56, .16, 2.3, .98, .05);
                // Thick side skirts in big panels, then cage armour over the engine.
                for (let i = 0; i < 5; i++) { const z = -2.35 + i * .82; H.box(s * 1.85, .52, z, .11, .72, .78, tint(1.08), .03); H.loft([[[s * 1.8, .52, z - .38], [s * 1.9, .52, z - .38], [s * 1.9, .52, z + .38], [s * 1.8, .52, z + .38]], [[s * 1.8, .36, z - .16], [s * 1.9, .36, z - .16], [s * 1.9, .36, z + .16], [s * 1.8, .36, z + .16]]], .9); }
                cage(H, s * 1.88, 1.35, s * 1.88, 3.45, .5, 1.3, 6, 5);
                lamp(H, s * .92, 1.1, -3.12);
            });
            cage(H, -1.85, 3.72, 1.85, 3.72, .55, 1.25, 6, 7);
            grille(H, 0, 1.31, 2.3, 2, 1.1, 7); H.box(0, 1.32, 1.6, 2.1, .05, .1, .6);
            H.rod([-1.1, 1.0, 3.5], [1.1, 1.0, 3.5], .11, .11, WOOD, 8);
            // Turret: flat-topped arrowhead of Relikt wedges.
            const half = [[.34, -1.45], [1.62, -.5], [1.66, .35], [1.2, 1.2]], out = (h, k, d) => [...h.map(([x, z]) => [x * k, z * k + d]), ...h.slice().reverse().map(([x, z]) => [-x * k, z * k + d])];
            T.slab(out([[.34, -1.2], [1.4, -.4], [1.45, .3], [1.1, 1.15]], 1, 0), 0, .3, DARK);
            T.loft([out(half, .94, 0).map(([x, z]) => [x, .16, z]), out(half, 1.02, 0).map(([x, z]) => [x, .34, z]), out(half, .74, .06).map(([x, z]) => [x, .8, z])], (i, j) => j < 0 ? 1.12 : i ? tint(j === 0 || j === 6 ? 1.38 : 1.22) : .8);
            T.both(s => { // joints between the wedge blocks
                for (const f of [.02, .33, .66, .98]) { const x = .34 + 1.28 * f, z = -1.45 + .95 * f; T.rod([s * x * 1.02, .34, z * 1.02], [s * x * .74, .8, z * .74 + .06], .022, .022, DARK, 4); }
                T.box(s * 1.42, .3, .55, .34, .34, .9, .95, .05);
                smokeTubes(T, s * 1.28, .62, .42, s * -.95, 3, 2);
            });
            // Rear bustle box with its own cage.
            T.box(0, .2, 1.72, 2.3, .56, 1.05, 1.04, .06); T.box(0, .76, 1.72, .06, .02, .95, DARK); T.both(s => { T.box(s * .57, .76, 1.72, .8, .03, .7, .82); T.box(s * .57, .78, 1.72, .3, .03, .08, STEEL); });
            T.both(s => cage(T, s * 1.34, 1.15, s * 1.34, 2.44, .12, .82, 6, 4)); cage(T, -1.34, 2.44, 1.34, 2.44, .12, .82, 6, 6);
            // Commander's panoramic sight and remote 12.7 mm station, gunner's sight and hatches.
            hatch(T, -.52, .8, .2, .31); T.lid(.5, .8, .35, .42, .12, .85, 14); hatch(T, .5, .92, .38, .28);
            T.box(-.5, .78, -.42, .4, .3, .42, .92, .05); T.box(-.5, .85, -.64, .28, .16, .03, GLASS);
            T.lid(.12, .8, -.12, .17, .2, .8, 10); T.box(.12, 1, -.12, .3, .32, .3, .95, .04); T.box(.12, 1.08, -.28, .2, .16, .03, GLASS);
            T.rod([.72, .9, .1], [.72, 1.22, .1], .13, .1, STEEL, 8); T.box(1.0, 1.1, .16, .28, .32, .44, .88, .04); T.box(.5, 1.2, -.02, .16, .2, .3, .8);
            T.at(.74, 1.32, .02, .05, 0, 0, q => heavyGun(q, 1.5));
            aerial(T, -1.0, .75, 1.35, 1.8); aerial(T, 1.0, .75, 1.35, 1.8);
            G.box(0, -.22, .1, .66, .46, .55, .8, .08); tankGun(G, 4.9, .12);
            return { hull: H, tracks, turret: [T, 0, 1.32, -.2], gun: [G, 0, .4, -1.15], muzzle: [0, 0, -4.95], mg: ['turret', .74, 1.4, -1.5], coax: [.3, 0, -.3] };
        },

        btr() {
            const H = new Part([.45, 1.5]), T = new Part(), G = new Part();
            // Boat hull: cross sections from nose to stern as [z, bottom y, bottom x, belt y, belt x, roof y, roof x].
            const secs = [[-3.82, 1.02, .82, 1.12, .95, 1.2, .92], [-3.0, .62, .92, 1.22, 1.3, 1.5, 1.1], [-1.95, .5, .95, 1.28, 1.34, 1.98, .98], [-1.7, .5, .95, 1.28, 1.34, 2.06, .96], [2.6, .5, .95, 1.28, 1.34, 2.06, .96], [3.3, .55, .95, 1.28, 1.28, 1.9, .9], [3.82, .8, .85, 1.28, 1.1, 1.45, .85]];
            H.loft(secs.map(([z, y0, x0, y1, x1, y2, x2]) => [[-x2, y2, z], [x2, y2, z], [x1, y1, z], [x0, y0, z], [-x0, y0, z], [-x1, y1, z]]), (i, j) => j === 0 ? 1.06 : j === 1 || j === 5 ? .96 : .8);
            // Splash board across the nose, headlights, windscreen covers, driver and commander hatches.
            H.at(0, 1.42, -3.28, -.3, 0, 0, q => { q.box(0, 0, 0, 2.0, .06, .7, 1.18, .02); q.box(0, .06, 0, 1.8, .015, .05, .6); });
            H.both(s => {
                H.at(s * .47, 1.8, -2.32, -.44, 0, 0, q => { q.box(0, 0, 0, .74, .05, .52, .7); q.box(0, .05, 0, .6, .03, .36, GLASS); });
                hatch(H, s * .48, 2.06, -1.55, .29);
                H.box(s * 1.08, 1.42, -3.02, .24, .24, .26, .8, .04); lamp(H, s * 1.08, 1.54, -3.2, .1);
                // Belt rail, side doors between the 2nd and 3rd axle, firing ports, mudguards.
                H.box(s * 1.34, 1.24, -.1, .1, .07, 6, .75);
                H.at(s * 1.17, 1.68, -.15, 0, 0, s * .45, q => { q.box(0, -.34, 0, .05, .7, .82, DARK); q.box(s * .03, -.31, 0, .05, .64, .74, 1.16); q.box(s * .07, 0, .22, .04, .05, .18, DARK); });
                for (const z of [-1.2, .85, 1.6]) H.at(s * 1.17, 1.68, z, 0, 0, s * .45, q => q.rod([0, 0, 0], [s * .06, 0, 0], .1, .08, .65, 8, DARK));
                for (const z of [-2.35, -1, .7, 2.05]) H.box(s * 1.38, 1.18, z, .22, .06, 1.12, 1.02);
                // Exhausts high on the stern.
                H.box(s * .98, 1.92, 2.75, .36, .28, 1.0, .82, .06); H.rod([s * .98, 2.06, 3.2], [s * .98, 2.06, 3.42], .1, .1, RUST, 8, DARK);
                hatch(H, s * .42, 2.06, .75, .27);
            });
            // Engine deck and the water-jet outlet.
            H.box(0, 2.06, 1.32, 1.8, .04, .07, .6); H.both(s => grille(H, s * .4, 2.05, 2.05, .7, .9, 5));
            H.rod([0, 1.0, 3.7], [0, 1.0, 3.95], .36, .36, .75, 14, DARK); H.box(0, 1.3, 3.72, .9, .1, .2, 1.1);
            H.box(0, 2.05, 2.75, 1.3, .06, .3, .9); aerial(H, -.85, 2.06, 1.3, 1.8);
            // Small high turret: cone, gun cradle on the roof, six smoke tubes at the back.
            T.rod([0, 0, 0], [0, .16, 0], .85, .85, DARK, 16); T.rod([0, .16, 0], [0, .56, 0], .82, .5, 1.3, 16);
            T.box(-.33, .5, .02, .26, .26, .5, .95, .04); T.box(-.33, .56, -.24, .18, .15, .03, GLASS); T.both(s => T.box(s * .17, .5, -.1, .08, .34, .7, .85));
            hatch(T, .3, .52, .28, .2); T.box(.56, .3, .1, .26, .26, .5, .9, .04);
            smokeTubes(T, 0, .42, .72, 0, 6, 1);
            // Long thin 30 mm gun with a ribbed muzzle.
            G.box(0, -.12, .05, .24, .25, .95, .72, .03); G.rod([0, 0, -.4], [0, 0, -1.2], .075, .06, .85, 8); G.rod([0, 0, -1.2], [0, 0, -3.05], .05, .045, DARK, 8);
            for (let i = 0; i < 4; i++) G.rod([0, 0, -2.6 - i * .13], [0, 0, -2.67 - i * .13], .08, .08, STEEL, 8);
            G.rod([.16, -.04, -.3], [.16, -.04, -1], .03, .03, DARK, 6);
            return { hull: H, wheels: [-2.35, -1, .7, 2.05].map(z => [axle(.59, 1.23, .44), 0, .59, z, .59]), turret: [T, 0, 2.06, -.55], gun: [G, 0, .66, -.15], muzzle: [0, 0, -3.1], mg: ['gun', .16, -.04, -1.05] };
        },

        mtlb() {
            const H = new Part([.35, 1.2]), T = new Part(), G = new Part();
            const tracks = belts([[-2.75, .68, .32], [2.72, .62, .3], [-2.1, .33, .35], [2.0, .33, .35]], 1.24, .42);
            roadWheels(H, [-2.1, -1.28, -.46, .36, 1.18, 2.0], .38, .35, 1.22, .26, RUBBER);
            H.both(s => { H.rod([s * 1.05, .68, -2.75], [s * 1.42, .68, -2.75], .25, .25, .85, 10); });
            // Low hull: tub between the tracks, upper body leaning in over them, wide shovel nose.
            H.loft([[[-.95, .95, -3.2], [.95, .95, -3.2], [.95, .55, -2.95], [-.95, .55, -2.95]], [[-.98, 1.12, -2.4], [.98, 1.12, -2.4], [.98, .4, -2.4], [-.98, .4, -2.4]], [[-.98, 1.12, 3.1], [.98, 1.12, 3.1], [.98, .4, 2.9], [-.98, .4, 2.9]]], .92);
            H.loft([[[-.98, 1.02, -3.02], [.98, 1.02, -3.02], [1.0, .98, -3.02], [-1.0, .98, -3.02]], [[-1.04, 1.36, -2.3], [1.04, 1.36, -2.3], [1.1, 1.08, -2.3], [-1.1, 1.08, -2.3]], [[-.94, 1.78, -1.7], [.94, 1.78, -1.7], [1.12, 1.1, -1.7], [-1.12, 1.1, -1.7]], [[-.9, 1.8, 2.7], [.9, 1.8, 2.7], [1.12, 1.1, 2.7], [-1.12, 1.1, 2.7]], [[-.88, 1.72, 3.1], [.88, 1.72, 3.1], [1.08, 1.1, 3.22], [-1.08, 1.1, 3.22]]], (i, j) => j === 0 ? 1.06 : .98);
            H.both(s => {
                H.box(s * 1.12, 1.04, .1, .2, .05, 5.6, .7);
                H.loft([[[s * 1.0, 1.1, -2.7], [s * 1.43, 1.1, -2.7], [s * 1.43, 1.03, -2.7], [s * 1.0, 1.03, -2.7]], [[s * 1.0, .98, -3.08], [s * 1.43, .98, -3.08], [s * 1.43, .92, -3.04], [s * 1.0, .92, -3.04]]], 1.1);
                H.at(s * .52, 1.58, -2.0, -.61, 0, 0, q => { q.box(0, 0, 0, .78, .04, .5, .65); q.box(0, .04, 0, .64, .03, .34, GLASS); }); // windscreens
                lamp(H, s * .84, 1.42, -2.5, .12); H.rod([s * 1.2, 1.3, -2.1], [s * 1.45, 1.62, -2.15], .02, .02, DARK, 4); H.box(s * 1.47, 1.55, -2.15, .2, .2, .03, STEEL);
                // Rear roof hatches for the squad, tool boxes, tail doors.
                H.box(s * .42, 1.8, 1.75, .76, .05, 1.4, 1.2, .02); H.box(s * .42, 1.85, 1.35, .08, .04, .2, DARK); H.box(s * .42, 1.85, 2.15, .08, .04, .2, DARK);
                H.box(s * .45, 1.0, 3.2, .8, .66, .07, 1.08); H.box(s * .12, 1.3, 3.27, .05, .2, .04, DARK);
            });
            H.box(0, 1.13, -2.78, 1.4, .05, .4, 1.15); H.box(0, 1.8, 1.75, .06, .03, 1.5, DARK);
            // Engine cover and exhaust behind the cab, driver's hatch front left.
            hatch(H, -.52, 1.8, -1.2, .28); grille(H, -.45, 1.8, .2, .85, 1.1, 6); H.box(.5, 1.8, .15, .8, .05, .8, .9, .02); H.rod([-.93, 1.86, -.4], [-.93, 1.86, .8], .09, .09, RUST, 8, DARK);
            H.rod([1.06, 1.45, .1], [1.06, 1.45, 2.3], .05, .05, CANVAS, 6); H.box(-1.08, 1.3, 1.6, .16, .22, 1.3, .8); aerial(H, .8, 1.8, .7, 1.7);
            // Tiny one-man turret, front right.
            T.rod([0, 0, 0], [0, .08, 0], .53, .53, DARK, 14); T.rod([0, .08, 0], [0, .5, 0], .5, .3, 1.3, 14); T.lid(.0, .5, .05, .2, .05, .8, 10); T.box(-.2, .3, -.28, .14, .16, .14, .85); T.box(-.2, .34, -.36, .1, .09, .02, GLASS);
            G.box(0, -.08, -.02, .17, .17, .3, .7); G.rod([0, 0, -.12], [0, 0, -1.3], .055, .045, DARK, 8); G.rod([0, 0, -1.1], [0, 0, -1.3], .07, .07, STEEL, 8);
            return { hull: H, tracks, turret: [T, .44, 1.79, -1.12], gun: [G, 0, .3, -.3], muzzle: [0, 0, -1.35], mg: ['gun', 0, 0, -1.35] };
        },

        bohdana() {
            const H = new Part([.6, 1.6]), T = new Part(), G = new Part();
            // Chassis, bumper, fuel tanks.
            H.box(0, .85, .3, 1.0, .3, 8.3, 0x35372f); H.box(0, .72, -4.6, 2.5, .36, .34, .7, .05); H.both(s => { lamp(H, s * .98, .92, -4.8, .12); H.box(s * .95, .62, -.15, .6, .55, 1.3, .7, .05); });
            H.both(s => { for (const z of [-3.1, 1.95, 3.35]) H.rod([s * .4, .67, z], [s * .8, .67, z], .16, .16, STEEL, 8); });
            // Long bonnet, wide wings over the front wheels, grille.
            H.loft([[[-.62, 1.62, -4.45], [.62, 1.62, -4.45], [.68, .95, -4.45], [-.68, .95, -4.45]], [[-.78, 1.86, -2.75], [.78, 1.86, -2.75], [.8, .95, -2.75], [-.8, .95, -2.75]]], 1.06);
            H.box(0, 1.08, -4.47, 1.1, .46, .05, DARK); for (let i = 0; i < 4; i++) H.box(0, 1.12 + i * .11, -4.5, 1.1, .04, .04, .9);
            H.at(0, 1.75, -3.6, .14, 0, 0, q => { q.box(0, 0, 0, .06, .03, 1.5, .65); q.both(s => q.box(s * .38, -.02, .1, .22, .04, .8, GRILLE)); });
            H.both(s => {
                H.loft([[[s * .7, 1.2, -4.2], [s * 1.36, 1.2, -4.2], [s * 1.36, 1.1, -4.2], [s * .7, 1.1, -4.2]], [[s * .7, 1.52, -3.65], [s * 1.36, 1.52, -3.65], [s * 1.36, 1.42, -3.65], [s * .7, 1.42, -3.65]], [[s * .7, 1.52, -2.75], [s * 1.36, 1.52, -2.75], [s * 1.36, 1.42, -2.75], [s * .7, 1.42, -2.75]], [[s * .7, 1.1, -2.2], [s * 1.36, 1.1, -2.2], [s * 1.36, 1, -2.2], [s * .7, 1, -2.2]]], .95);
            });
            // Armoured double cab.
            H.loft([[[-1.22, 1.0, -2.78], [1.22, 1.0, -2.78], [1.22, 1.0, -.55], [-1.22, 1.0, -.55]], [[-1.24, 1.85, -2.75], [1.24, 1.85, -2.75], [1.24, 1.85, -.5], [-1.24, 1.85, -.5]], [[-1.08, 2.66, -2.38], [1.08, 2.66, -2.38], [1.08, 2.66, -.55], [-1.08, 2.66, -.55]], [[-.98, 2.72, -2.25], [.98, 2.72, -2.25], [.98, 2.72, -.65], [-.98, 2.72, -.65]]], 1);
            H.both(s => {
                H.at(s * .54, 2.24, -2.6, .427, 0, 0, q => { q.box(0, -.3, .03, .98, .64, .08, .68); q.box(0, -.23, 0, .82, .5, .08, 0x6d96a5); }); // windscreen panes
                for (const z of [-1.95, -1.05]) H.at(s * 1.175, 2.24, z, 0, 0, s * .195, q => { q.box(0, -.24, 0, .06, .46, .54, .66); q.box(s * .02, -.18, 0, .06, .34, .42, GLASS); });
                H.box(s * 1.25, 1.1, -1.5, .03, 1.3, .04, DARK); H.box(s * .5, 2.72, -1.2, .56, .06, .56, 1.2, .02); H.box(s * 1.42, 2.0, -2.55, .24, .36, .06, DARK);
            });
            // Lockers behind the cab, spare ammunition boxes, then the open deck with low sides.
            H.box(0, 1.15, .02, 2.4, .95, .7, .95, .05); H.both(s => { H.box(s * .85, 2.1, .02, .5, .16, .5, .8, .03); H.rod([s * 1.0, 1.2, .5], [s * 1.0, 2.45, .5], .07, .07, RUST, 8, DARK); });
            H.box(0, 1.38, 2.35, 2.5, .1, 4.1, 0x4a4d3c); for (let i = 0; i < 7; i++) H.box(0, 1.48, .75 + i * .5, 2.3, .015, .05, 0x34362b);
            H.both(s => {
                H.box(s * 1.24, 1.48, 1.55, .07, .32, 2.3, 1.12); for (let i = 0; i < 4; i++) H.box(s * 1.28, 1.42, .6 + i * .65, .05, .4, .06, .7);
                for (const z of [1.95, 3.35]) H.box(s * 1.13, 1.33, z, .5, .06, 1.25, .85);
                H.box(s * .85, 1.48, 1.0, .55, .34, .75, .86, .04); H.box(s * .85, 1.48, 1.85, .55, .24, .7, CANVAS, .04);
                // Rear spades, folded up behind the last axle.
                H.rod([s * .75, .95, 4.2], [s * .8, 1.3, 4.7], .09, .09, STEEL, 8);
                H.at(s * .72, 1.15, 4.72, -.35, 0, 0, q => { q.box(0, -.55, 0, 1.12, 1.15, .1, 1.02, .02); q.box(0, -.7, -.02, 1.2, .2, .16, STEEL); q.both(k => q.box(k * .32, -.5, .08, .07, 1.0, .12, .7)); });
            });
            // Gun mount: turntable, two cheeks, crew platforms.
            T.lid(0, 0, 0, .85, .12, .7, 16); T.both(s => { T.loft([[[s * .34, .1, -.6], [s * .52, .1, -.6], [s * .52, .1, .75], [s * .34, .1, .75]], [[s * .34, 1.2, -.28], [s * .5, 1.2, -.28], [s * .5, 1.2, .3], [s * .34, 1.2, .3]]], 1.04); T.box(s * .78, .1, .15, .42, .5, .7, .9, .04); T.rod([s * .55, 1.0, 0], [s * .42, 1.0, 0], .17, .17, STEEL, 10); });
            T.box(-.76, .6, -.05, .2, .42, .26, .8); T.box(-.76, .8, -.2, .12, .14, .04, GLASS);
            // 155 mm gun: breech, cradle with recoil cylinders, long tapering barrel, twin-baffle muzzle brake.
            G.box(0, -.28, .7, .56, .58, .7, .72, .06); G.box(0, -.2, 1.1, .34, .36, .3, STEEL, .04); G.box(0, -.3, -.5, .46, .3, 2.6, .9, .04);
            G.both(s => G.rod([s * .19, .22, .4], [s * .19, .22, -1.5], .09, .09, 1.1, 8, STEEL)); G.box(0, .16, -.6, .52, .06, .1, .6); G.box(0, .3, .1, .6, .07, 1.0, 1.14, .02);
            G.rod([0, 0, .4], [0, 0, -2.4], .185, .175, 1.0, 12); G.rod([0, 0, -2.4], [0, 0, -7.1], .155, .115, 1.08, 12); G.rod([0, 0, -2.32], [0, 0, -2.48], .2, .2, .62, 12); G.rod([0, 0, -4.7], [0, 0, -4.82], .16, .16, .62, 12);
            G.rod([0, 0, -7.1], [0, 0, -7.22], .19, .19, .8, 12); G.rod([0, 0, -7.22], [0, 0, -7.42], .12, .12, DARK, 10); G.rod([0, 0, -7.42], [0, 0, -7.54], .2, .2, .8, 12); G.rod([0, 0, -7.54], [0, 0, -7.74], .12, .12, DARK, 10); G.rod([0, 0, -7.74], [0, 0, -7.86], .2, .2, .8, 12, DARK);
            return { hull: H, wheels: [-3.1, 1.95, 3.35].map(z => [axle(.67, 1.06, .5), 0, .67, z, .67]), turret: [T, 0, 1.48, 3.05], gun: [G, 0, 1.5, 0], muzzle: [0, 0, -7.95] };
        },

        bradley() {
            const H = new Part([.35, 1.7]), T = new Part(), G = new Part(), r = rnd(17), tint = b => b + r() * .12 - .06;
            const tracks = belts([[-2.75, .8, .3], [2.75, .78, .28], [-2.15, .34, .34], [2.2, .34, .34]], 1.33, .5);
            roadWheels(H, [-2.15, -1.28, -.41, .46, 1.33, 2.2], .36, .33, 1.33, .34, RUBBER);
            H.both(s => { H.rod([s * 1.12, .8, -2.75], [s * 1.55, .8, -2.75], .24, .24, .8, 10); H.rod([s * 1.12, .78, 2.75], [s * 1.55, .78, 2.75], .22, .22, STEEL, 10); });
            // Tub, long sloped nose and a tall flat-sided body.
            H.loft([[[-1.0, 1.12, -3.2], [1.0, 1.12, -3.2], [.95, .6, -2.9], [-.95, .6, -2.9]], [[-1.05, 1.2, -2.2], [1.05, 1.2, -2.2], [1.05, .45, -2.3], [-1.05, .45, -2.3]], [[-1.05, 1.2, 3.05], [1.05, 1.2, 3.05], [1.05, .45, 2.8], [-1.05, .45, 2.8]]], .85);
            H.loft([[[-1.45, 1.2, -3.1], [1.45, 1.2, -3.1], [1.45, 1.08, -3.1], [-1.45, 1.08, -3.1]], [[-1.42, 1.92, -1.35], [1.42, 1.92, -1.35], [1.5, 1.08, -1.35], [-1.5, 1.08, -1.35]], [[-1.42, 1.98, 3.0], [1.42, 1.98, 3.0], [1.5, 1.08, 3.05], [-1.5, 1.08, 3.05]]], (i, j) => j === 0 ? 1.08 : 1);
            H.both(s => {
                // Reactive armour blocks in two rows along the side, skirts below.
                for (let i = 0; i < 7; i++) for (let j = 0; j < 2; j++) H.box(s * 1.58, 1.1 + j * .4, -1.65 + i * .72, .17, .36, .66, tint(1.1), .03);
                for (let i = 0; i < 5; i++) H.box(s * 1.6, .62, -2.0 + i * .98, .06, .48, .92, tint(.95));
                H.box(s * 1.16, 1.2, -2.98, .3, .2, .2, .8); lamp(H, s * 1.16, 1.32, -3.14, .1);
                H.box(s * .95, 1.05, 3.12, .55, .8, .2, .95, .04); H.box(s * 1.25, 1.98, 2.1, .3, .16, 1.4, CANVAS, .04);
            });
            for (let i = 0; i < 5; i++) H.at(-1.0 + i * .5, 1.5, -2.36, -.4, 0, 0, q => q.box(0, 0, 0, .45, .1, .8, tint(1.1), .03)); // blocks on the nose
            H.box(0, .72, 3.08, 1.35, 1.1, .1, 1.08); H.box(.35, 1.1, 3.14, .4, .55, .04, .85); // ramp with its door
            hatch(H, -.92, 1.93, -1.2, .27); grille(H, .75, 1.94, -1.15, .95, .9, 5); H.box(0, 1.98, 2.0, 1.1, .05, 1.15, 1.12, .02); aerial(H, -1.2, 1.98, 1.4, 1.6);
            // Two-man turret, set a little to the right, with the TOW box folded out on the left.
            const plan = [[-.72, -.95], [.72, -.95], [1.05, -.35], [1.02, .85], [.6, 1.15], [-.6, 1.15], [-1.02, .85], [-1.05, -.35]];
            T.rod([0, -.04, 0], [0, .06, 0], 1.02, 1.02, DARK, 18); T.slab(plan, .04, .66, 1.12, plan.map(([x, z]) => [x * .86, z * .88]));
            hatch(T, .4, .67, .25, .27); hatch(T, -.42, .67, .3, .27); T.box(-.36, .66, -.42, .42, .32, .42, .92, .05); T.box(-.36, .74, -.64, .3, .18, .03, GLASS); T.box(.3, .66, -.38, .28, .22, .3, .9, .04); T.box(.3, .7, -.54, .2, .13, .03, GLASS);
            T.box(-1.32, .2, -.05, .42, .5, 1.55, 1.06, .05); T.box(-1.32, .29, -.84, .36, .34, .03, DARK); T.both(s => T.rod([-1.32 + s * .1, .45, -.86], [-1.32 + s * .1, .45, -.8], .085, .085, 0x5e6048, 10));
            T.box(0, .1, 1.35, 1.5, .42, .42, .9, .04); T.box(0, .5, 1.35, 1.3, .1, .36, CANVAS, .03); T.both(s => smokeTubes(T, s * .86, .34, -.82, s * -.6, 2, 2)); aerial(T, .85, .64, .9, 1.7);
            G.box(0, -.16, .05, .42, .36, .5, .8, .05); G.rod([0, 0, -.2], [0, 0, -.9], .09, .07, .9, 10); G.rod([0, 0, -.9], [0, 0, -2.25], .045, .04, DARK, 8); G.rod([0, 0, -2.05], [0, 0, -2.3], .075, .075, STEEL, 8, DARK); G.rod([.2, -.02, -.2], [.2, -.02, -.75], .03, .03, DARK, 6);
            return { hull: H, tracks, turret: [T, .18, 1.96, .1], gun: [G, 0, .36, -.95], muzzle: [0, 0, -2.35], mg: ['gun', .2, -.02, -.8], missile: [-1.32, .45, -.95] };
        },

        bmd4() {
            const H = new Part([.3, 1.3]), T = new Part(), G = new Part();
            const tracks = belts([[-2.45, .66, .27], [2.45, .68, .28], [-1.95, .3, .3], [1.95, .3, .3]], 1.24, .4);
            roadWheels(H, [-1.95, -.98, 0, .98, 1.95], .32, .29, 1.24, .28, RUBBER);
            H.both(s => { H.rod([s * 1.05, .66, -2.45], [s * 1.42, .66, -2.45], .2, .2, .8, 10); H.rod([s * 1.05, .68, 2.45], [s * 1.42, .68, 2.45], .23, .23, STEEL, 10); });
            // Low, light hull with a long flat nose.
            H.loft([[[-.95, .82, -3.0], [.95, .82, -3.0], [.85, .55, -2.75], [-.85, .55, -2.75]], [[-1.0, 1.0, -2.0], [1.0, 1.0, -2.0], [.95, .35, -2.2], [-.95, .35, -2.2]], [[-1.0, 1.0, 2.9], [1.0, 1.0, 2.9], [.95, .35, 2.6], [-.95, .35, 2.6]]], .88);
            H.loft([[[-1.38, .94, -2.95], [1.38, .94, -2.95], [1.38, .84, -2.95], [-1.38, .84, -2.95]], [[-1.2, 1.36, -1.4], [1.2, 1.36, -1.4], [1.42, .92, -1.4], [-1.42, .92, -1.4]], [[-1.2, 1.42, 2.65], [1.2, 1.42, 2.65], [1.42, .92, 2.75], [-1.42, .92, 2.75]], [[-1.15, 1.2, 3.02], [1.15, 1.2, 3.02], [1.3, .92, 3.02], [-1.3, .92, 3.02]]], (i, j) => j === 0 ? 1.08 : .98);
            H.at(0, 1.17, -2.35, -.27, 0, 0, q => { q.box(0, 0, 0, 1.9, .06, .1, .65); q.box(0, 0, -.3, 1.5, .05, .3, 1.16, .02); });
            H.both(s => {
                H.box(s * 1.41, .72, .1, .05, .32, 4.7, 0x3a3c32); lamp(H, s * 1.05, 1.02, -2.86, .09); H.box(s * 1.24, 1.12, 1.0, .22, .2, 1.5, .84, .04);
                hatch(H, s * .55, 1.38, -1.2, .25); H.rod([s * .62, .72, 3.0], [s * .62, .72, 3.2], .24, .24, .75, 12, DARK); // water jets
            });
            hatch(H, 0, 1.38, -1.3, .26); H.box(0, 1.42, 1.62, 1.3, .06, .85, 1.15, .02); grille(H, 0, 1.4, 2.35, 1.9, .5, 6); aerial(H, 1.0, 1.42, 2.2, 1.5);
            // Bakhcha turret: wide, low and angular, both guns side by side.
            const plan = [[-.55, -1.05], [.55, -1.05], [1.08, -.45], [1.12, .55], [.75, 1.1], [-.75, 1.1], [-1.12, .55], [-1.08, -.45]];
            T.rod([0, -.05, 0], [0, .06, 0], 1.02, 1.02, DARK, 18); T.slab(plan, .03, .3, .98, plan.map(([x, z]) => [x * 1.03, z * 1.02])); T.slab(plan.map(([x, z]) => [x * 1.03, z * 1.02]), .3, .64, 1.16, plan.map(([x, z]) => [x * .78, z * .84]));
            hatch(T, -.42, .65, .28, .26); hatch(T, .44, .65, .28, .26); T.box(-.5, .62, -.42, .36, .28, .4, .9, .05); T.box(-.5, .69, -.63, .26, .16, .03, GLASS); T.lid(.44, .64, -.28, .16, .14, .8, 10); T.box(.44, .78, -.28, .28, .28, .28, .95, .04); T.box(.44, .84, -.43, .2, .15, .03, GLASS);
            T.both(s => smokeTubes(T, s * .98, .4, .1, s * -.85, 3, 1)); aerial(T, -.8, .6, .85, 1.6);
            G.box(0, -.2, .05, .6, .42, .5, .82, .06); G.rod([0, 0, -.2], [0, 0, -2.75], .1, .085, 1.04, 12); G.rod([0, 0, -1.2], [0, 0, -1.34], .13, .13, .65, 12); G.rod([0, 0, -2.62], [0, 0, -2.78], .11, .11, .7, 12, DARK);
            G.rod([.2, .02, -.2], [.2, .02, -2.45], .045, .04, DARK, 8); for (let i = 0; i < 3; i++) G.rod([.2, .02, -2.2 - i * .1], [.2, .02, -2.25 - i * .1], .065, .065, STEEL, 8); G.rod([-.2, 0, -.2], [-.2, 0, -.8], .03, .03, DARK, 6);
            for (const z of [-.9, -1.7]) G.box(.1, -.05, z, .3, .12, .06, .7);
            return { hull: H, tracks, turret: [T, 0, 1.42, .1], gun: [G, 0, .32, -1.0], muzzle: [0, 0, -2.85], mg: ['gun', -.2, 0, -.85] };
        },

        gepard() {
            const H = new Part([.3, 1.35]), T = new Part(), G = new Part(), r = rnd(5), tint = b => b + r() * .12 - .06;
            const tracks = belts([[-3.05, .78, .31], [3.05, .76, .34], [-2.5, .37, .37], [2.4, .37, .37]], 1.45, .55);
            roadWheels(H, [-2.5, -1.68, -.86, -.04, .78, 1.6, 2.4], .39, .36, 1.45, .4, RUBBER);
            H.both(s => { H.rod([s * 1.2, .78, -3.05], [s * 1.7, .78, -3.05], .24, .24, .8, 10); H.rod([s * 1.2, .76, 3.05], [s * 1.7, .76, 3.05], .28, .28, STEEL, 10); });
            // Leopard 1 hull with a raised engine deck and exhaust grilles in the sides.
            H.loft([[[-1.1, .95, -3.5], [1.1, .95, -3.5], [1.0, .55, -3.1], [-1.0, .55, -3.1]], [[-1.12, 1.35, -2.0], [1.12, 1.35, -2.0], [1.1, .45, -2.5], [-1.1, .45, -2.5]], [[-1.12, 1.35, 3.2], [1.12, 1.35, 3.2], [1.1, .45, 3.0], [-1.1, .45, 3.0]], [[-1.1, 1.15, 3.5], [1.1, 1.15, 3.5], [1.05, .65, 3.35], [-1.05, .65, 3.35]]], .95);
            H.loft([[[-1.6, 1.3, -2.3], [1.6, 1.3, -2.3], [1.62, 1.12, -2.3], [-1.62, 1.12, -2.3]], [[-1.52, 1.42, -1.6], [1.52, 1.42, -1.6], [1.65, 1.12, -1.6], [-1.65, 1.12, -1.6]], [[-1.52, 1.45, 3.25], [1.52, 1.45, 3.25], [1.65, 1.12, 3.25], [-1.65, 1.12, 3.25]]], (i, j) => j === 0 ? 1.06 : 1);
            H.both(s => {
                H.box(s * 1.45, 1.1, -2.75, .55, .06, .9, 1.02); for (let i = 0; i < 6; i++) H.box(s * 1.73, .6, -2.5 + i * .98, .05, .52, .94, tint(1));
                lamp(H, s * 1.0, 1.05, -3.42, .1); for (let i = 0; i < 6; i++) H.box(s * 1.6, 1.18, 2.1 + i * .17, .08, .2, .07, DARK);
            });
            hatch(H, .6, 1.38, -1.85, .28); H.box(-.55, 1.42, -1.75, .7, .2, .5, .9, .04); grille(H, 0, 1.44, 2.6, 2.0, 1.0, 7); H.box(0, .9, 3.55, 1.3, .22, .1, .8);
            // Tall boxy turret; search radar turned up at the back, round tracking radar in front.
            const plan = [[-.72, -1.25], [.72, -1.25], [1.0, -.7], [1.0, 1.25], [.75, 1.5], [-.75, 1.5], [-1.0, 1.25], [-1.0, -.7]];
            T.rod([0, -.05, 0], [0, .06, 0], 1.12, 1.12, DARK, 18); T.slab(plan, .04, 1.0, 1.08, plan.map(([x, z]) => [x * .84, z * .9]));
            hatch(T, -.38, 1.0, .15, .27); hatch(T, .38, 1.0, .15, .27); T.box(0, .98, -.42, .5, .16, .3, .85, .03); T.both(s => { T.rod([s * .3, 1.0, -.6], [s * .3, 1.22, -.6], .09, .08, .8, 8); T.box(s * .3, 1.22, -.62, .18, .16, .2, .9); T.box(s * .3, 1.25, -.73, .13, .1, .02, GLASS); });
            T.rod([0, .5, -1.2], [0, .52, -1.42], .16, .2, STEEL, 12); T.rod([0, .52, -1.42], [0, .52, -1.55], .46, .43, 1.3, 20, 1.42); T.rod([0, .52, -1.55], [0, .52, -1.6], .1, .06, DARK, 8);
            T.box(0, .9, 1.42, .3, .75, .22, .85, .04); T.at(0, 1.95, 1.35, -.18, 0, 0, q => { q.box(0, -.34, 0, 2.3, .68, .14, 1.2, .04); q.box(0, -.3, -.09, 2.15, .6, .04, 0x55584c); for (let i = 0; i < 6; i++) q.box(-.9 + i * .36, -.28, -.12, .04, .56, .03, .9); });
            T.both(s => smokeTubes(T, s * .92, .3, .95, s * -1.2, 2, 2)); aerial(T, .7, 1.0, 1.0, 1.4);
            // The two guns sit outside the turret and tilt together.
            G.rod([-1.1, 0, 0], [1.1, 0, 0], .15, .15, STEEL, 10);
            G.both(s => { G.box(s * 1.27, -.24, .1, .36, .5, 1.5, .95, .06); G.box(s * 1.27, -.18, -.85, .24, .32, .5, .8, .04); G.rod([s * 1.27, -.02, -1.0], [s * 1.27, -.02, -3.0], .065, .05, DARK, 8); G.rod([s * 1.27, -.02, -1.05], [s * 1.27, -.02, -1.5], .1, .08, .9, 8); G.rod([s * 1.27, -.02, -2.95], [s * 1.27, -.02, -3.25], .1, .1, STEEL, 8, DARK); });
            return { hull: H, tracks, turret: [T, 0, 1.42, -.1], gun: [G, 0, .55, -.15], muzzle: [1.27, -.02, -3.3], mg: ['gun', -1.27, -.02, -3.3] };
        },

        msta() {
            const H = new Part([.3, 1.3]), T = new Part(), G = new Part();
            const tracks = belts([[-3.1, .8, .32], [3.05, .74, .3], [-2.45, .36, .36], [2.45, .36, .36]], 1.42, .55);
            roadWheels(H, [-2.45, -1.47, -.49, .49, 1.47, 2.45], .38, .35, 1.42, .4, RUBBER);
            H.both(s => { H.rod([s * 1.2, .8, -3.1], [s * 1.68, .8, -3.1], .26, .26, .8, 10); H.rod([s * 1.2, .74, 3.05], [s * 1.68, .74, 3.05], .25, .25, STEEL, 10); });
            // Tank-like hull, longer and flatter, with thin skirts.
            H.loft([[[-1.12, .9, -3.45], [1.12, .9, -3.45], [1.0, .55, -3.1], [-1.0, .55, -3.1]], [[-1.15, 1.3, -2.0], [1.15, 1.3, -2.0], [1.1, .45, -2.5], [-1.1, .45, -2.5]], [[-1.15, 1.32, 3.1], [1.15, 1.32, 3.1], [1.1, .45, 2.9], [-1.1, .45, 2.9]], [[-1.1, 1.15, 3.55], [1.1, 1.15, 3.55], [1.05, .6, 3.4], [-1.05, .6, 3.4]]], 1);
            H.both(s => {
                H.box(s * 1.45, 1.12, .1, .62, .07, 6.3, .95); H.box(s * 1.74, .68, .2, .05, .46, 5.6, .9); lamp(H, s * .95, 1.05, -3.3, .11);
                for (const z of [-1.9, 1.9, 2.75]) H.box(s * 1.46, 1.19, z, .5, .18, .75, 1.0, .04);
            });
            H.at(0, 1.16, -2.75, -.27, 0, 0, q => { q.box(0, 0, 0, 1.9, .06, 1.1, 1.08, .02); q.box(0, .06, -.2, 1.9, .06, .07, .6); }); hatch(H, -.4, 1.33, -1.75, .27);
            H.box(0, .5, -3.4, 2.3, .4, .1, .8, .03); grille(H, 0, 1.33, 2.85, 1.9, .5, 6); H.rod([-1.1, .95, 3.65], [1.1, .95, 3.65], .1, .1, WOOD, 8);
            // Very large slab-sided turret with a sloped front.
            const plan = [[-.75, -1.55], [.75, -1.55], [1.42, -.7], [1.42, 1.9], [1.15, 2.2], [-1.15, 2.2], [-1.42, 1.9], [-1.42, -.7]], top = [[-.62, -.95], [.62, -.95], [1.12, -.45], [1.18, 1.85], [1.0, 2.1], [-1.0, 2.1], [-1.18, 1.85], [-1.12, -.45]];
            T.rod([0, -.05, 0], [0, .08, 0], 1.2, 1.2, DARK, 18); T.slab(plan, .06, .55, 1, plan); T.slab(plan, .55, 1.32, 1.1, top);
            hatch(T, .52, 1.32, .3, .3); T.lid(-.55, 1.32, .2, .4, .16, .9, 14); hatch(T, -.55, 1.48, .2, .27); T.box(-.75, 1.28, -.55, .3, .28, .35, .92, .04); T.box(-.75, 1.35, -.74, .22, .16, .03, GLASS);
            T.at(-.55, 1.8, -.05, .05, 0, 0, q => heavyGun(q, 1.3)); T.rod([-.55, 1.5, .1], [-.55, 1.75, .1], .06, .06, STEEL, 6);
            T.both(s => { T.box(s * 1.45, .2, .7, .12, .75, 1.0, .9, .03); T.box(s * 1.46, .55, .7, .04, .1, .5, DARK); smokeTubes(T, s * 1.2, .72, -.95, s * -.6, 3, 1); });
            T.box(0, .25, 2.32, 1.7, .75, .25, .95, .05); T.box(0, 1.32, 1.35, 1.3, .08, .9, 1.16, .02); T.box(.75, 1.32, .95, .35, .2, .5, .85, .04); aerial(T, 1.0, 1.3, 1.8, 1.8); aerial(T, -1.0, 1.3, 1.8, 1.8);
            G.box(0, -.32, .1, .75, .62, .7, .82, .08); G.rod([0, 0, -.2], [0, 0, -1.3], .24, .2, .95, 12); G.rod([0, 0, -1.3], [0, 0, -4.9], .14, .115, 1.06, 12); G.rod([0, 0, -2.75], [0, 0, -3.25], .19, .19, 1.0, 12); G.rod([0, 0, -2.7], [0, 0, -2.76], .21, .21, .6, 12);
            G.rod([0, 0, -4.9], [0, 0, -5.02], .19, .19, .8, 12); G.rod([0, 0, -5.02], [0, 0, -5.2], .12, .12, DARK, 10); G.rod([0, 0, -5.2], [0, 0, -5.32], .2, .2, .8, 12); G.rod([0, 0, -5.32], [0, 0, -5.48], .12, .12, DARK, 10); G.rod([0, 0, -5.48], [0, 0, -5.6], .2, .2, .8, 12, DARK);
            return { hull: H, tracks, turret: [T, 0, 1.32, -.15], gun: [G, 0, .62, -1.35], muzzle: [0, 0, -5.7], mg: ['turret', -.55, 1.85, -1.4] };
        },

        // Drones are drawn about four times life size so a player can see them.
        // Spotter planes, smaller than that against their real 3 m wings, or they would hide what is below them.
        leleka() {
            const B = new Part(), W = 0xdfe5e8, W2 = 0xc4ccd0, oct = (z, r, y = 0) => [...Array(8)].map((_, i) => { const a = (i + .5) / 8 * Math.PI * 2; return [Math.sin(a) * r, y + Math.cos(a) * r, z]; });
            const sec = (x, y, z, c, t) => [[x, y + t, z - c / 2], [x, y + t, z + c / 2], [x, y - t, z + c / 2], [x, y - t, z - c / 2]];
            // Pod with a camera ball, a long straight wing with bent tips, slim boom and an inverted V tail.
            B.loft([oct(-.85, .05), oct(-.75, .12), oct(-.3, .15), oct(.35, .12), oct(.6, .06)], (i, j) => j % 2 ? W : W2); B.rod([0, -.12, -.5], [0, -.24, -.5], .09, .08, DARK, 10); B.rod([0, -.2, -.56], [0, -.2, -.6], .05, .05, GLASS, 8); B.rod([0, .02, .55], [0, .02, 1.35], .035, .03, CARBON, 6);
            B.both(s => {
                B.loft([sec(s * .06, .13, -.1, .38, .03), sec(s * 1.15, .16, -.08, .34, .022)], W); B.loft([sec(s * 1.15, .16, -.08, .34, .023), sec(s * 1.42, .18, -.07, .32, .021)], 0x3b86e0); B.loft([sec(s * 1.42, .18, -.07, .32, .02), sec(s * 1.68, .28, -.02, .2, .01)], W);
                B.at(0, .3, 1.22, 0, 0, s * -.75, q => q.loft([sec(0, 0, 0, .26, .015), sec(s * .52, 0, .06, .18, .01)], W2));
            });
            const prop = new Part(); blades(prop, .3, .07, 2, 0x2a2d31, true); prop.rod([0, 0, -.05], [0, 0, .06], .05, .02, DARK, 8);
            return { hover: 11, body: B, rotors: [[prop, 0, .02, -.9, 'z', .3]], shadow: 1.1 };
        },
        zala() {
            const B = new Part(), W = 0x8d9698, W2 = 0x767f82;
            const sec = (x, y, z, c, t) => [[x, y + t, z - c / 2], [x, y + t, z + c / 2], [x, y - t, z + c / 2], [x, y - t, z - c / 2]];
            // Flying wing: a flat body melting into swept wings with upright tips, pusher propeller, camera under the nose.
            B.loft([sec(-.2, 0, -.05, 1.15, .1), sec(0, .02, -.08, 1.35, .14), sec(.2, 0, -.05, 1.15, .1)], W2); B.rod([0, -.1, -.45], [0, -.22, -.45], .1, .085, DARK, 10); B.rod([0, -.17, -.53], [0, -.17, -.57], .055, .055, GLASS, 8);
            B.both(s => {
                B.loft([sec(s * .2, 0, -.05, 1.1, .09), sec(s * .5, .01, .1, .6, .04), sec(s * 1.1, .03, .42, .4, .022)], W); B.loft([sec(s * 1.1, .03, .42, .4, .023), sec(s * 1.32, .04, .53, .34, .02)], 0xd8483c); B.loft([sec(s * 1.32, .04, .53, .34, .02), sec(s * 1.45, .05, .6, .3, .015)], W);
                B.loft([[[s * 1.44, .05, .47], [s * 1.47, .05, .47], [s * 1.47, .05, .8], [s * 1.44, .05, .8]], [[s * 1.52, .36, .66], [s * 1.54, .36, .66], [s * 1.54, .36, .86], [s * 1.52, .36, .86]]], W2);
            });
            const prop = new Part(); blades(prop, .32, .08, 2, 0x2a2d31, true); prop.rod([0, 0, -.05], [0, 0, .08], .06, .02, DARK, 8);
            return { hover: 11, body: B, rotors: [[prop, 0, .02, .68, 'z', .32]], shadow: 1.1 };
        },
        fpv() {
            const B = new Part(), rotors = [];
            quadFrame(B, rotors, .74, .74, .09);
            // Big battery with straps and orange plugs, camera, fat fibre spool behind and below, slung shaped charge.
            B.box(0, .1, .06, .34, .26, .74, 0x3b4048, .04); for (const z of [-.14, .24]) B.box(0, .1, z, .37, .275, .07, 0x9aa3a8); B.box(0, .16, -.4, .16, .12, .16, 0xf08a1c); B.rod([0, .22, -.34], [0, .3, -.2], .035, .035, 0xd8402e, 5);
            B.box(0, 0, -.42, .2, .16, .16, DARK); B.rod([0, .08, -.5], [0, .08, -.56], .06, .06, GLASS, 8);
            B.rod([-.26, -.2, .52], [.26, -.2, .52], .27, .27, 0xe9e4cf, 16, 0x33383f); B.both(s => B.rod([s * .26, -.2, .52], [s * .31, -.2, .52], .33, .33, 0x33383f, 16)); B.rod([0, -.2, .8], [0, -.1, 2.1], .012, .008, 0xf4f2e6, 4);
            B.rod([0, -.26, .3], [0, -.26, -.35], .15, .15, .95, 12); B.rod([0, -.26, -.35], [0, -.26, -.85], .15, .04, 1.1, 12); B.rod([0, -.26, -.85], [0, -.26, -.98], .04, .03, 0xc9a24a, 8);
            return { hover: 10, body: B, rotors, shadow: 1.25 };
        },
        ghoul() {
            const B = new Part(), rotors = [];
            quadFrame(B, rotors, .8, .56, .08);
            // Slim body on top of a full-length rocket grenade: bulbous head in front, booster and fins behind.
            B.box(0, .06, .05, .26, .2, .6, 0x2f3236, .04); B.box(0, .06, .1, .3, .22, .16, 0xc8452f); B.box(0, .02, -.34, .16, .14, .12, DARK); B.rod([0, .26, .22], [0, .52, .34], .02, .02, DARK, 5); B.rod([0, .52, .34], [0, .58, .37], .06, .06, 0xb03a2a, 6);
            B.rod([0, -.18, -1.42], [0, -.18, -1.3], .03, .045, 0xc9a24a, 8); B.rod([0, -.18, -1.3], [0, -.18, -.72], .05, .21, 0x9a9a5c, 14); B.rod([0, -.18, -.72], [0, -.18, -.5], .21, .19, 0x858a50, 14); B.rod([0, -.18, -.5], [0, -.18, -.28], .19, .09, 0x858a50, 14);
            B.rod([0, -.18, -.28], [0, -.18, .95], .085, .075, 0xa08a58, 10); B.rod([0, -.18, .95], [0, -.18, 1.1], .1, .1, STEEL, 10);
            for (let i = 0; i < 4; i++) B.at(0, -.18, 1.0, 0, 0, i * Math.PI / 2 + Math.PI / 4, q => q.box(0, .06, 0, .02, .24, .26, 0x8d8f86));
            return { hover: 10, body: B, rotors, shadow: 1.25 };
        },
        lancet() {
            const B = new Part(), W = 0xe3e6e4, W2 = 0xcfd4d3, oct = (z, r, y = 0) => [...Array(8)].map((_, i) => { const a = (i + .5) / 8 * Math.PI * 2; return [Math.sin(a) * r, y + Math.cos(a) * r, z]; });
            // Slim faceted body with a dark camera nose.
            B.loft([oct(-1.42, .06), oct(-1.36, .13), oct(-1.18, .16)], 0x22282d); B.loft([oct(-1.18, .17), oct(-1.05, .18), oct(-.3, .19), oct(.7, .15), oct(1.2, .09)], (i, j) => j % 2 ? W : W2); B.rod([0, 0, -1.06], [0, 0, -1.0], .195, .195, 0xe0b92e, 12); B.rod([0, .12, .1], [0, .24, .1], .06, .05, DARK, 8);
            // Two sets of wings, each an X seen from the front; the forward set is larger.
            const wing = (roll, z, span, chord, sweep) => B.at(0, 0, z, 0, 0, roll, q => {
                const sec = (x, c, d, t) => [[x, t, d - c / 2], [x, t, d + c / 2], [x, -t, d + c / 2], [x, -t, d - c / 2]];
                q.loft([sec(.1, chord, 0, .03), sec(span * .84, chord * .92, sweep * .84, .02)], W); q.loft([sec(span * .84, chord * .92, sweep * .84, .021), sec(span, chord * .8, sweep, .015)], 0x8f9a9e);
            });
            // The upper wings lean forward and the lower ones back, so the X still shows when seen from the side.
            for (const a of [.55, -.55, Math.PI - .55, Math.PI + .55]) { const lean = Math.sin(a) > 0 ? -.12 : .34; wing(a, -.36, 1.25, .36, lean); wing(a, .72, .95, .27, lean * .7); }
            const prop = new Part(); blades(prop, .42, .1, 2, 0x2a2d31, true); prop.rod([0, 0, -.05], [0, 0, .1], .06, .02, DARK, 8);
            return { hover: 10, body: B, rotors: [[prop, 0, 0, 1.26, 'z', .42]], shadow: 1.2 };
        },
    };
    // Propeller blades round the y axis (or the z axis when upright).
    function blades(P, r, w, n, mat, upright) {
        for (let i = 0; i < n; i++) P.at(0, 0, 0, 0, upright ? 0 : i / n * Math.PI * 2, upright ? i / n * Math.PI * 2 : 0, q => {
            if (upright) q.loft([[[.03, -w / 2, -.01], [.03, w / 2, .03]], [[r, -w / 3, .02], [r, w / 3, -.01]]].map(([a, b]) => [a, b, [b[0], b[1], b[2] + .02], [a[0], a[1], a[2] + .02]]), mat);
            else q.loft([[[.03, .02, -w * .3], [.03, .02, w * .3], [.03, 0, w * .3], [.03, 0, -w * .3]], [[r * .45, .035, -w * .6], [r * .45, .015, w * .4], [r * .45, 0, w * .4], [r * .45, .02, -w * .6]], [[r, .02, -w * .1], [r, .015, w * .2], [r, .005, w * .2], [r, .01, -w * .1]]], mat);
        });
    }
    // Carbon X frame: arms, motors, four rotors.
    function quadFrame(B, rotors, ax, az, arm) {
        B.box(0, 0, 0, .34, .1, .66, CARBON);
        for (const sx of [-1, 1]) for (const sz of [-1, 1]) {
            const L = Math.hypot(ax, az); B.at(sx * ax / 2, .02, sz * az / 2, 0, Math.atan2(sx * ax, sz * az), 0, q => q.box(0, 0, 0, arm * 1.5, .07, L, CARBON));
            B.rod([sx * ax, 0, sz * az], [sx * ax, .17, sz * az], .1, .1, 0x50555b, 10); B.rod([sx * ax, .13, sz * az], [sx * ax, .16, sz * az], .108, .108, 0xc2a05a, 10);
            const P = new Part(); blades(P, .42, .13, 3, 0xc3cbd0); P.rod([0, -.01, 0], [0, .07, 0], .05, .03, DARK, 8); rotors.push([P, sx * ax, .19, sz * az, 'y', .42]);
        }
    }

    // ---------------------------------------------------------------- assembly
    const HOME = { bradley: 'UA', gepard: 'UA', leleka: 'UA', bmd4: 'RU', msta: 'RU', zala: 'RU', t64: 'UA', mtlb: 'UA', bohdana: 'UA', fpv: 'UA', t90: 'RU', btr: 'RU', ghoul: 'RU', lancet: 'RU' };
    const plans = {}, baked = {};
    const plan = kind => plans[kind] || (plans[kind] = PLANS[kind]());
    // Geometry is built once per kind and side, then shared by every copy.
    const geo = (key, part, S) => baked[key + S.name] || (baked[key + S.name] = bake(part, S));
    const mark = (parent, x, y, z) => { const o = new THREE.Object3D(); o.position.set(x, y, z); parent.add(o); return o; };

    let discGeo, shadowMat, blurMat;
    function softThings() { // soft round shadow under drones and the blur of spinning rotors
        if (discGeo) return;
        discGeo = new THREE.CircleGeometry(1, 24).rotateX(-Math.PI / 2);
        const n = 64, d = new Uint8Array(n * n * 4);
        for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) { const r = Math.hypot(x + .5 - n / 2, y + .5 - n / 2) / (n / 2), a = Math.max(0, 1 - r); d[(y * n + x) * 4 + 3] = 255 * a * a * (3 - 2 * a); }
        const tex = new THREE.DataTexture(d, n, n); tex.magFilter = tex.minFilter = THREE.LinearFilter; tex.needsUpdate = true;
        shadowMat = new THREE.MeshBasicMaterial({ map: tex, transparent: true, opacity: .55, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4 });
        blurMat = new THREE.MeshBasicMaterial({ color: 0xdfe6ea, transparent: true, opacity: .3, depthWrite: false, side: THREE.DoubleSide });
    }
    function blurDiscs(kind, rotors) {
        const key = kind + 'blur'; if (baked[key]) return baked[key];
        const pos = [];
        for (const [, x, y, z, axis, r] of rotors) for (let i = 0; i < 20; i++) for (const t of [null, i, i + 1]) {
            const a = t === null ? 0 : t / 20 * Math.PI * 2, R = t === null ? 0 : r, u = Math.cos(a) * R, v = Math.sin(a) * R;
            pos.push(x + u, axis === 'y' ? y + .02 : y + v, axis === 'y' ? z - v : z + .02);
        }
        const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.computeBoundingSphere();
        return baked[key] = g;
    }

    function make(kind, faction) {
        const p = plan(kind), S = style(PAINT[faction] && faction !== 'WRECK' ? faction : HOME[kind]), group = new THREE.Group();
        const u = group.userData = { kind, turret: null, gun: null, muzzle: null, missileMuzzle: null, mgMuzzle: null, coaxMuzzle: null, spin: [], track: null, body: null, lean: 0, time: Math.random() * 6 };
        const mesh = (key, part, parent, x = 0, y = 0, z = 0, shade = true) => { const m = new THREE.Mesh(geo(kind + key, part, S), S.mat); m.position.set(x, y, z); m.castShadow = shade; m.receiveShadow = shade; parent.add(m); return m; };
        const pivot = (parent, [, x, y, z]) => { const g = new THREE.Group(); g.position.set(x, y, z); parent.add(g); return g; };
        if (p.hover) {
            softThings();
            const fly = u.body = new THREE.Group(); fly.position.y = p.hover; group.add(fly); mesh('body', p.body, fly, 0, 0, 0, false);
            p.rotors.forEach(([part, x, y, z, axis], i) => { const m = mesh(axis === 'y' ? 'rotor' : 'prop', part, fly, x, y, z, false); m.rotation[axis] = i * .7; u.spin.push({ mesh: m, axis, rate: i % 3 ? 38 : -38 }); });
            fly.add(new THREE.Mesh(blurDiscs(kind, p.rotors), blurMat));
            const disc = u.shadow = new THREE.Mesh(discGeo, shadowMat); disc.position.y = .12; disc.scale.setScalar(p.shadow); disc.renderOrder = 1; group.add(disc);
            return group;
        }
        mesh('hull', p.hull, group);
        if (p.tracks) {
            const m = new THREE.Mesh(baked[kind + 'tracks'] || (baked[kind + 'tracks'] = bakeTracks(p.tracks)), trackMaterial());
            m.castShadow = m.receiveShadow = true; group.add(m); u.track = m.material.map;
        }
        for (const [part, x, y, z, r] of p.wheels || []) u.spin.push({ mesh: mesh('axle', part, group, x, y, z), axis: 'x', r });
        u.turret = pivot(group, p.turret); mesh('turret', p.turret[0], u.turret);
        u.gun = pivot(u.turret, p.gun); mesh('gun', p.gun[0], u.gun);
        u.muzzle = mark(u.gun, ...p.muzzle);
        if (p.mg) u.mgMuzzle = mark(p.mg[0] === 'gun' ? u.gun : u.turret, ...p.mg.slice(1));
        if (p.missile) u.missileMuzzle = mark(u.turret, ...p.missile);
        u.coaxMuzzle = p.coax ? mark(u.gun, ...p.coax) : u.mgMuzzle;
        return group;
    }

    // How each wreck sits: [turret yaw, turret tilt, turret shift x, y, z, gun droop, hull roll]
    const RUIN = { t64: [.62, .1, .32, .02, .25, -.16, .025], t90: [-.75, -.11, -.38, .03, .3, -.17, -.025], btr: [.8, .12, .15, -.04, 0, -.13, .05], mtlb: [-.9, .16, .06, -.04, 0, -.25, -.04], bohdana: [.2, .05, 0, -.1, 0, -.075, .045],
        bradley: [.75, .1, .2, -.04, .1, -.2, -.035], bmd4: [-.7, .12, -.15, -.04, .1, -.16, .04], gepard: [.55, -.08, .1, -.03, .1, -.22, .03], msta: [-.4, .07, -.15, -.03, .1, -.14, -.03] };
    function wreck(kind) {
        const group = new THREE.Group(), S = style('WRECK'), key = kind + 'wreck';
        group.userData = { kind, turret: null, gun: null, muzzle: null, mgMuzzle: null, coaxMuzzle: null, spin: [], wreck: true };
        if (!baked[key]) {
            const p = plan(kind), all = new Part(), M = (x, y, z, rx = 0, ry = 0, rz = 0) => new THREE.Matrix4().makeRotationFromEuler(new THREE.Euler(rx, ry, rz, 'YXZ')).setPosition(x, y, z);
            if (p.hover) { // crashed on the ground, two rotors torn off
                const low = p.rotors.length === 1 ? M(0, .34, 0, .12, .3, .35) : M(0, .4, 0, -.2, .4, .22);
                all.absorb(p.body, low);
                p.rotors.forEach(([part, x, y, z], i) => all.absorb(part, i % 2 ? M(x * 1.7, .06, z * 1.5 + .3, .1, i, 0) : low.clone().multiply(M(x, y, z))));
            } else {
                const [yaw, tilt, x, y, z, droop, roll] = RUIN[kind], base = M(0, p.wheels ? -.14 : -.04, 0, 0, 0, roll), on = m => base.clone().multiply(m);
                all.absorb(p.hull, base);
                if (p.tracks) { const t = new Part(); t.absorb(p.tracks, M(0, 0, 0)); t.mat = t.mat.map(() => 0x4a443c); all.absorb(t, base); }
                (p.wheels || []).forEach(([part, wx, wy, wz], i) => all.absorb(part, on(M(wx, wy, wz, i))));
                const T = on(M(p.turret[1] + x, p.turret[2] + y, p.turret[3] + z, 0, yaw, tilt));
                all.absorb(p.turret[0], T); all.absorb(p.gun[0], T.clone().multiply(M(p.gun[1], p.gun[2], p.gun[3], droop)));
            }
            baked[key] = bake(all, S);
        }
        const m = new THREE.Mesh(baked[key], S.mat); m.castShadow = m.receiveShadow = true; group.add(m);
        return group;
    }

    // speed is in map metres per second, whatever scale the group is shown at. Returns true while it needs more frames.
    // A parked drone returns false, so the frame loop may sleep; its rotor blur keeps it looking alive.
    function tick(group, dt, speed = 0) {
        const u = group.userData; if (u.wreck) return false;
        const d = speed * dt / (group.scale.x || 1);
        if (u.track) u.track.offset.y = (u.track.offset.y - d / PITCH) % 1;
        for (const s of u.spin) s.mesh.rotation[s.axis] = (s.mesh.rotation[s.axis] + (s.r ? -d / s.r : s.rate * dt)) % (Math.PI * 2);
        if (!u.body) return speed > 0;
        // Drones lean into their flight and drift a little up and down.
        const want = speed > 0 ? (plan(u.kind).rotors.length === 1 ? -.06 : -.3) : 0; u.time += dt; u.lean += (want - u.lean) * Math.min(1, dt * 6);
        u.body.rotation.x = u.lean; u.body.position.y = plan(u.kind).hover + Math.sin(u.time * 1.7) * .12;
        return speed > 0 || Math.abs(want - u.lean) > .01;
    }

    return { make, wreck, tick, kinds: Object.keys(PLANS) };
})();
