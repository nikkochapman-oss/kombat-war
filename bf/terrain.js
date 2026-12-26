// Kombat-War 3D test — the battlefield as you see it. Everything is drawn from the map in play (maps.js), so what you see is what blocks you.
// How the ground works: one height mesh, one painted colour picture, and two small data pictures (crop rows, distances to roads and mud).
// The shader turns those into sharp crop rows, road edges, puddles, scorch marks, fog and the reach area at any zoom.
const Terrain = (() => {
    const T = THREE, TAU = Math.PI * 2, OUT = { x: -800, z: -800, w: 2600, h: 3000 }; // land drawn beyond the map edge
    const WATER_Y = 1.2, DECK_Y = 3.6, SHORE = 18.6, SPILL = 100;
    const smooth = (a, b, v) => { v = mid((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); };
    const mix = (a, b, t) => a + (b - a) * t;
    const maker = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
    const hash = (x, z) => { const s = Math.sin(x * 127.1 + z * 311.7) * 43758.5453; return s - Math.floor(s); };
    const glsl = hex => { const c = new T.Color(hex); return `vec3(${c.r.toFixed(4)},${c.g.toFixed(4)},${c.b.toFixed(4)})`; };

    // What the map in play is made of, for the functions below. prepare() fills it in before anything is drawn.
    let DIRT, STREETS, LOOK;
    const SUMMER = { ground: '#93a75c', crops: { wheat: 5, sun: 3.4, green: 4, plough: 2.4, stubble: 2, grass: 1.6 }, leaves: [1, 1, 1] };
    function prepare() {
        const { streets, YARDS, RAILS } = MAP.shapes, first = MAP.road ? 1 : 0; // the main road is drawn from its formula
        STREETS = ROADS.slice(first, first + streets); DIRT = ROADS.slice(first + streets);
        LOOK = { ...SUMMER, ...MAP.mood, yards: YARDS, rails: RAILS };
    }

    // The main road as drawn: the map's curve, eased across to meet each end of the middle bridge.
    const mainX = z => !MAP.road ? FAR : BRIDGES.length ? mix(BRIDGES[0].x, roadX(z), smooth(47, 120, Math.abs(z - BRIDGES[0].z))) : roadX(z);
    // The two lines that split the farmland into four parts, each with its own pattern of fields.
    const splitX = z => MAP.road ? mainX(z) : MAP.eastOf(z), splitZ = x => MAP.southOf(x);
    const nearDirt = (x, z) => { let d = 1e9; for (const L of DIRT) d = Math.min(d, lineD(x, z, L)); for (const L of STREETS) d = Math.min(d, lineD(x, z, L)); return d; };
    const nearRoad = (x, z) => Math.min(...(MAP.road ? [Math.abs(x - mainX(z)) * .9, Math.abs(x - roadX(z)) * .9] : []), nearDirt(x, z));
    const nearProp = (x, z) => { let d = 1e9; for (const p of PROPS) d = Math.min(d, Math.hypot(p.x - x, p.z - z) - PROP_KINDS[p.k].l * PROP_SCALE); return d; };
    const nearRails = (x, z) => { let d = 1e9; for (const L of LOOK.rails) d = Math.min(d, lineD(x, z, L)); return d; };
    const nearHouse = (x, z) => { let d = 1e9; for (const [a, b, w, l, t] of HOUSES) { const dx = x - a, dz = z - b, c = Math.cos(t), s = Math.sin(t); d = Math.min(d, Math.hypot(Math.max(0, Math.abs(dx * c + dz * s) - w), Math.max(0, Math.abs(-dx * s + dz * c) - l))); } return d; };
    const nearTrench = (x, z) => { let d = 1e9; for (const L of TRENCHES) d = Math.min(d, lineD(x, z, L)); return d; };

    // Height of the drawn ground. The banks are trimmed under the bridge decks so no earth pokes through.
    function meshHeight(x, z) {
        let h = x >= 0 && z >= 0 && x <= MW && z <= MH ? ground(x, z) : rawHeight(x, z);
        for (const b of BRIDGES) if (Math.abs(x - b.x) < 13 && Math.abs(z - b.z) < 41) h = Math.min(h, 3.25);
        return h;
    }

    // ── PICTURES ──
    function noiseTexture() { // tiling noise: r fine grain, g clumps, b broad patches, a streaky grain
        const N = 256, data = new Uint8Array(N * N * 4), rnd = maker(11);
        const layer = cells => { const g = Float32Array.from({ length: cells * cells }, rnd); return (x, y) => { x = x / N * cells; y = y / N * cells; const i = x | 0, j = y | 0, u = smooth(0, 1, x - i), v = smooth(0, 1, y - j), a = i % cells, b = (i + 1) % cells, c = j % cells * cells, d = (j + 1) % cells * cells; return mix(mix(g[c + a], g[c + b], u), mix(g[d + a], g[d + b], u), v); }; };
        const sets = [[[64, .5], [128, .5]], [[16, .5], [32, .3], [64, .2]], [[4, .55], [8, .3], [16, .15]], [[32, .4], [64, .6]]].map(L => L.map(([c, w]) => [layer(c), w]));
        for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) sets.forEach((L, k) => { let v = 0; for (const [f, w] of L) v += f(x, y) * w; data[(y * N + x) * 4 + k] = mid((v - .5) * 1.7 + .5, 0, 1) * 255; });
        const t = new T.DataTexture(data, N, N); t.wrapS = t.wrapT = T.RepeatWrapping; t.magFilter = T.LinearFilter; t.minFilter = T.LinearMipmapLinearFilter; t.generateMipmaps = true; t.anisotropy = 4; t.needsUpdate = true; return t;
    }
    function dataTexture(data, w, h, format) { const t = new T.DataTexture(data, w, h, format); t.magFilter = t.minFilter = T.LinearFilter; t.needsUpdate = true; return t; }
    function distanceTexture() { // r main road (signed), g dirt roads, b mud, a trenches
        const w = 500, h = 700, s = MW / w, D = new Uint8Array(w * h * 4);
        const boxes = L => L.map(p => { const X = p.map(q => q[0]), Z = p.map(q => q[1]); return [p, Math.min(...X) - 20, Math.max(...X) + 20, Math.min(...Z) - 20, Math.max(...Z) + 20]; });
        const dirt = boxes(DIRT), paved = boxes(STREETS), trench = boxes(TRENCHES), to = (B, x, z) => { let d = 99; for (const [L, a, b, c, e] of B) if (x > a && x < b && z > c && z < e) d = Math.min(d, lineD(x, z, L)); return d; };
        for (let j = 0, k = 0; j < h; j++) {
            const z = (j + .5) * s, mx = mainX(z), lean = Math.hypot(1, (mainX(z + 1) - mainX(z - 1)) / 2), sx = MAP.road ? roadX(z) : FAR, nearBridge = BRIDGES.length > 0 && Math.abs(z - BRIDGES[0].z) < 124;
            for (let i = 0; i < w; i++, k += 4) {
                const x = (i + .5) * s; let d = to(dirt, x, z), mud = 0; if (nearBridge) d = Math.min(d, Math.abs(x - sx) * .9);
                for (const m of MUD) if (Math.abs(x - m[0]) < m[2] * 1.7 && Math.abs(z - m[1]) < m[3] * 1.7) mud = Math.max(mud, 1.4 - Math.sqrt(inOval(x, z, m)));
                D[k] = mid(128 + Math.min(Math.abs(x - mx) / lean, to(paved, x, z)) * 8, 0, 255); D[k + 1] = Math.min(255, d * 8); D[k + 2] = mid(mud, 0, 1) * 255; D[k + 3] = Math.min(255, to(trench, x, z) * 12);
            }
        }
        return dataTexture(D, w, h);
    }

    // ── FIELDS ── the land is cut again and again by slightly crooked lines, like real farm plots
    const CROPS = { // colours to pick from, code for the shader, strength of the rows; the map's mood says how often
        wheat: { c: ['#d8b55c', '#cfa94f', '#dcbd6c'], code: 1, rows: 1 }, sun: { c: ['#b9a637', '#c2aa34'], code: 2, rows: 1 },
        green: { c: ['#7a9c46', '#6b9142', '#87a650'], code: 3, rows: 1 }, plough: { c: ['#8f6e4e', '#83644a'], code: 4, rows: 1 },
        stubble: { c: ['#cbb67c', '#c3b07a'], code: 1, rows: .55 }, grass: { c: ['#8fa85a', '#99ac60'], code: 0, rows: 0 },
    };
    const areaOf = p => { let a = 0; for (let i = 0; i < p.length; i++) { const q = p[(i + 1) % p.length]; a += p[i][0] * q[1] - q[0] * p[i][1]; } return Math.abs(a / 2); };
    const middle = p => [p.reduce((s, q) => s + q[0], 0) / p.length, p.reduce((s, q) => s + q[1], 0) / p.length];
    const cutBy = (p, cx, cz, nx, nz) => { const out = []; for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length], da = (a[0] - cx) * nx + (a[1] - cz) * nz, db = (b[0] - cx) * nx + (b[1] - cz) * nz; if (da >= 0) out.push(a); if (da * db < 0) { const t = da / (da - db); out.push([a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t]); } } return out; };
    const shrink = (p, m) => { const [cx, cz] = middle(p); let q = p; for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length]; let nx = a[1] - b[1], nz = b[0] - a[0]; const L = Math.hypot(nx, nz); if (L < .01) continue; nx /= L; nz /= L; if ((cx - a[0]) * nx + (cz - a[1]) * nz < 0) { nx = -nx; nz = -nz; } q = cutBy(q, a[0] + nx * m, a[1] + nz * m, nx, nz); } return q; };
    const longest = p => { let best = 0, A = 0; for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length], L = Math.hypot(b[0] - a[0], b[1] - a[1]); if (L > best) { best = L; A = Math.atan2(b[1] - a[1], b[0] - a[0]); } } return A; };
    function makeFields() { // four families of plots, split by the main road and the river
        const rnd = maker(4207), all = [], bag = Object.entries(LOOK.crops).flatMap(([k, n]) => Array(Math.round(n * 5)).fill(k));
        [[.5, 0, 0], [.22, 1, 0], [.3, 0, 1], [.62, 1, 1]].forEach(([turn, east, south]) => {
            const c = Math.cos(turn), s = Math.sin(turn), R = 2600, start = [[-R, -R], [R, -R], [R, R], [-R, R]].map(([x, z]) => [500 + x * c - z * s, 700 + x * s + z * c]);
            const mine = p => { const X = p.map(q => q[0]), Z = p.map(q => q[1]); return Math.max(...X) > OUT.x && Math.min(...X) < OUT.x + OUT.w && Math.max(...Z) > OUT.z && Math.min(...Z) < OUT.z + OUT.h && (east ? Math.max(...X) > 340 : Math.min(...X) < 660); };
            const split = p => {
                if (p.length < 3 || !mine(p)) return; const area = areaOf(p), A = longest(p);
                if (area < 9000 + rnd() * 17000) { const kind = bag[rnd() * bag.length | 0], C = CROPS[kind]; all.push({ p, kind, C, A, colour: C.c[rnd() * C.c.length | 0], east, south, mid: middle(p) }); return; }
                const ex = (dx, dz) => { let a = 1e9, b = -1e9; for (const q of p) { const v = q[0] * dx + q[1] * dz; a = Math.min(a, v); b = Math.max(b, v); } return [a, b]; };
                const along = ex(Math.cos(A), Math.sin(A)), over = ex(-Math.sin(A), Math.cos(A)), t = .36 + rnd() * .28, bent = (rnd() - .5) * .24;
                const cutLong = along[1] - along[0] > (over[1] - over[0]) * (area < 60000 ? 1.7 : 1), a = cutLong ? A : A + Math.PI / 2, E = cutLong ? along : over, v = mix(E[0], E[1], t), M = middle(p), now = M[0] * Math.cos(a) + M[1] * Math.sin(a);
                const cx = M[0] + Math.cos(a) * (v - now), cz = M[1] + Math.sin(a) * (v - now), nx = Math.cos(a + bent), nz = Math.sin(a + bent); split(cutBy(p, cx, cz, nx, nz)); split(cutBy(p, cx, cz, -nx, -nz));
            };
            split(start);
        });
        return all;
    }

    // ── PAINTING ── the same painter fills the sharp map, the row data, and the plain land outside
    function paint(fields, box, scale, what) { // what: 'colour' | 'rows' | 'far'
        const cv = document.createElement('canvas'); cv.width = Math.round(box.w * scale); cv.height = Math.round(box.h * scale);
        const g = cv.getContext('2d', { alpha: false }), rows = what === 'rows', fine = what === 'colour', rnd = maker(77);
        g.setTransform(cv.width / box.w, 0, 0, cv.height / box.h, -box.x * cv.width / box.w, -box.z * cv.height / box.h); g.lineJoin = g.lineCap = 'round';
        const path = (L, close) => { g.beginPath(); L.forEach((p, i) => i ? g.lineTo(p[0], p[1]) : g.moveTo(p[0], p[1])); if (close) g.closePath(); };
        const oval = (m, k) => { g.beginPath(); for (let i = 0; i <= 60; i++) { const a = i / 60 * TAU; let r = 1; for (let q = 0; q < 6; q++) r /= Math.sqrt(inOval(m[0] + Math.cos(a) * m[2] * r, m[1] + Math.sin(a) * m[3] * r, m)); g.lineTo(m[0] + Math.cos(a) * m[2] * r * k, m[1] + Math.sin(a) * m[3] * r * k); } g.closePath(); };
        const soft = (L, width, spread, colour, alpha) => { g.strokeStyle = colour; g.globalAlpha = alpha / 4; for (let i = 0; i < 4; i++) { path(L); g.lineWidth = width + spread * (i / 3); g.stroke(); } g.globalAlpha = 1; };
        const wide = (L, r) => { if (rows) { path(L); g.lineWidth = r; g.stroke(); } };
        const river = []; for (let x = OUT.x - 40; x <= OUT.x + OUT.w + 40; x += 10) river.push([x, splitZ(x)]); // on dry maps only a border between fields
        const main = []; for (let z = OUT.z - 40; z <= OUT.z + OUT.h + 40; z += 10) main.push([splitX(z), z]);
        const onward = L => { const go = (a, b) => [a[0] + (a[0] - b[0]) * 12, a[1] + (a[1] - b[1]) * 12], edge = p => p[0] <= 0 || p[0] >= MW || p[1] <= 0 || p[1] >= MH; return [...(edge(L[0]) ? [go(L[0], L[1])] : []), ...L, ...(edge(L.at(-1)) ? [go(L.at(-1), L.at(-2))] : [])]; };

        g.fillStyle = rows ? '#000' : LOOK.ground; g.fillRect(box.x, box.z, box.w, box.h);
        for (const [east, south] of [[0, 0], [1, 0], [0, 1], [1, 1]]) {
            g.save(); path([...main, [east ? 9e3 : -9e3, 9e3], [east ? 9e3 : -9e3, -9e3]], 1); g.clip(); path([...river, [9e3, south ? 9e3 : -9e3], [-9e3, south ? 9e3 : -9e3]], 1); g.clip();
            for (const f of fields) {
                if (f.east !== east || f.south !== south) continue; const inner = shrink(f.p, 2.6); if (inner.length < 3) continue;
                if (rows) { const a = Math.round((f.A % Math.PI + Math.PI) % Math.PI / Math.PI * 255), b = f.C.code * 60; g.fillStyle = `rgb(${a},0,${b})`; path(f.p, 1); g.fill(); g.fillStyle = `rgb(${a},${f.C.rows * 255 | 0},${b})`; path(inner, 1); g.fill(); continue; }
                g.fillStyle = f.colour; path(inner, 1); g.fill(); if (f.kind === 'grass') continue;
                g.save(); g.clip(); const [cx, cz] = f.mid, c = Math.cos(f.A), s = Math.sin(f.A), R = 330;
                // broad bands, then tractor tracks, then a turning strip round the edge
                for (let v = -R; v < R; v += 9 + rnd() * 14) { g.globalAlpha = .07; g.strokeStyle = rnd() < .5 ? '#fff3c4' : '#4a3a1c'; g.lineWidth = 5 + rnd() * 9; path([[cx - c * R - s * v, cz - s * R + c * v], [cx + c * R - s * v, cz + s * R + c * v]]); g.stroke(); }
                if (fine && f.kind !== 'plough') for (let v = -R; v < R; v += 24) for (const o of [-1.1, 1.1]) { g.globalAlpha = .3; g.strokeStyle = '#6d5a34'; g.lineWidth = .7; path([[cx - c * R - s * (v + o), cz - s * R + c * (v + o)], [cx + c * R - s * (v + o), cz + s * R + c * (v + o)]]); g.stroke(); }
                g.globalAlpha = .16; g.strokeStyle = '#4d4a22'; g.lineWidth = 9; path(inner, 1); g.stroke(); g.restore(); g.globalAlpha = 1;
            }
            g.restore();
        }
        if (rows) { g.globalCompositeOperation = 'multiply'; g.strokeStyle = g.fillStyle = '#f0f'; } // from here on, wipe rows but keep directions
        // river meadows and banks
        if (RIVERS) wide(river, 104); if (RIVERS && !rows) { soft(river, 84, 40, '#8ea65a', 1.8); soft(river, 56, 12, '#7c9850', 1.1); soft(river, 47, 6, '#a89a68', 1.6); soft(river, 36, 6, '#6d6a4c', 2.4); }
        // slag heaps, then yards of concrete, gravel or coal dust
        for (const [x, z, radius] of HEAPS) for (const [k, colour] of [[1.14, '#7d7358'], [1.06, '#5e574d'], [.96, '#4c4742'], [.5, '#57504a']]) { g.beginPath(); for (let i = 0; i <= 48; i++) { const a = i / 48 * TAU, q = radius * k * (1 + .035 * Math.sin(a * 9 + k * 8) + .03 * Math.sin(a * 5)); g.lineTo(x + Math.cos(a) * q, z + Math.sin(a) * q); } g.closePath(); if (!rows) g.fillStyle = colour; g.fill(); if (rows) break; }
        if (!rows) for (const [x, z, radius] of HEAPS) { // rain has cut gullies into the slopes, and the side away from the sun lies dark
            for (let i = 0; i < 90; i++) { const a = rnd() * TAU, lit = Math.cos(a + 2.2), q0 = radius * (.12 + rnd() * .25), q1 = radius * (.6 + rnd() * .42), bend = (rnd() - .5) * .16; g.globalAlpha = .2 + rnd() * .22; g.strokeStyle = lit > 0 ? (i % 2 ? '#8a8070' : '#6f675c') : (i % 2 ? '#26221f' : '#3a3531'); g.lineWidth = 1.5 + rnd() * 5; path([[x + Math.cos(a) * q0, z + Math.sin(a) * q0], [x + Math.cos(a + bend) * (q0 + q1) / 2, z + Math.sin(a + bend) * (q0 + q1) / 2], [x + Math.cos(a) * q1, z + Math.sin(a) * q1]]); g.stroke(); }
            const shade = g.createLinearGradient(x - radius * .7, z - radius * .7, x + radius * .7, z + radius * .7); shade.addColorStop(0, 'rgba(190,170,140,.34)'); shade.addColorStop(.5, 'rgba(90,80,70,0)'); shade.addColorStop(1, 'rgba(15,12,10,.42)'); g.globalAlpha = 1; g.fillStyle = shade; g.beginPath(); g.arc(x, z, radius * .97, 0, TAU); g.fill();
        }
        for (const [x, z, w, l, t, kind] of LOOK.yards) {
            g.save(); g.translate(x, z); g.rotate(t); if (rows) { g.fillRect(-w - 5, -l - 5, w * 2 + 10, l * 2 + 10); g.restore(); continue; }
            const [base, line] = { concrete: ['#9b9a92', '#85847c'], gravel: ['#a39a86', '#8d846f'], slag: ['#6a6156', '#574f46'] }[kind];
            g.globalAlpha = .9; g.fillStyle = base; g.beginPath(); g.rect(-w, -l, w * 2, l * 2); g.fill(); g.save(); g.clip();
            for (let i = 0; i < w * l / 26; i++) { const q = 1 + rnd() * 6; g.globalAlpha = .08 + rnd() * .12; g.fillStyle = rnd() < .5 ? '#5b584e' : rnd() < .5 ? '#7f8a58' : '#c6c1b0'; g.beginPath(); g.ellipse((rnd() * 2 - 1) * w, (rnd() * 2 - 1) * l, q, q * .6, rnd() * 3, 0, TAU); g.fill(); }
            if (kind === 'concrete' && fine) { g.globalAlpha = .5; g.strokeStyle = line; g.lineWidth = .35; for (let u = -w; u < w; u += 6) { g.beginPath(); g.moveTo(u, -l); g.lineTo(u, l); g.stroke(); } for (let v = -l; v < l; v += 6) { g.beginPath(); g.moveTo(-w, v); g.lineTo(w, v); g.stroke(); } }
            g.restore(); g.restore(); g.globalAlpha = 1;
        }
        for (const L of LOOK.rails) { wide(L, 15); if (!rows) soft(L, 9, 4, '#8a8172', 2.6); }
        // villages stand on grass and trodden earth
        for (const [x, z, w, l, t, , style = 'house'] of HOUSES) { if (!isGreen(style)) continue; g.save(); g.translate(x, z); g.rotate(t); if (rows) g.fillRect(-w - 14, -l - 14, w * 2 + 28, l * 2 + 28); else { g.lineWidth = 16; g.globalAlpha = .75; g.fillStyle = g.strokeStyle = '#8ba458'; g.beginPath(); g.rect(-w - 7, -l - 7, w * 2 + 14, l * 2 + 14); g.fill(); g.stroke(); } g.restore(); }
        if (!rows) for (const [x, z, w, l, t, , style = 'house'] of HOUSES) {
            if (!isHome(style)) continue;
            g.save(); g.translate(x, z); g.rotate(t); g.lineWidth = 3; g.globalAlpha = .5; g.fillStyle = g.strokeStyle = '#b09c70'; g.beginPath(); g.rect(-w - 2, -l - 2, w * 2 + 4, l * 2 + 4); g.fill(); g.stroke(); g.globalAlpha = 1;
            if (fine && riverD(x, z) > 45) { const side = hash(x, z) < .5 ? -1 : 1, gx = side > 0 ? w + 3 : -w - 13; if (nearRoad(x + Math.cos(t) * side * (w + 8), z + Math.sin(t) * side * (w + 8)) > 11) for (let i = 0; i < 5; i++) { g.fillStyle = ['#6f5238', '#7d5d40'][i & 1]; g.fillRect(gx + i * 2, -l * .8, 2, l * 1.4); g.fillStyle = ['#5d8a3a', '#7ba348', '#4f7d38'][(i + (x | 0)) % 3]; for (let q = 0; q < l * 1.4 - 1; q += 1.7) g.fillRect(gx + i * 2 + .4, -l * .8 + q, 1.2, 1); } } g.restore();
        }
        // woods: dark floor that shows the exact shape
        for (const m of WOODS) { oval(m, rows ? 1.07 : 1.05); if (rows) { g.fill(); continue; } g.fillStyle = '#768f4a'; g.fill(); oval(m, 1); g.fillStyle = '#667f42'; g.fill(); oval(m, .9); g.fillStyle = '#5f783e'; g.fill(); g.save(); g.clip(); for (let i = 0; i < 420; i++) { const a = rnd() * TAU, r = Math.sqrt(rnd()) * 1.1, q = 1.5 + rnd() * 5; g.globalAlpha = .16 + rnd() * .16; g.fillStyle = ['#8a7a4c', '#86a054', '#48622f', '#7a6a42'][i & 3]; g.beginPath(); g.ellipse(m[0] + Math.cos(a) * m[2] * r, m[1] + Math.sin(a) * m[3] * r, q, q * (.5 + rnd() * .5), a, 0, TAU); g.fill(); } g.restore(); g.globalAlpha = 1; }
        for (const L of LINES) { wide(L, 20); if (!rows) { soft(L, 15, 4, '#6c8644', 1.6); soft(L, 11, 3, '#566f39', 2); } }
        if (!rows) for (const m of MUD) { oval(m, 1.08); g.globalAlpha = .5; g.fillStyle = '#8b7a50'; g.fill(); oval(m, .98); g.globalAlpha = .9; g.fillStyle = '#6f573e'; g.fill(); g.globalAlpha = 1; } else for (const m of MUD) { oval(m, 1.06); g.fill(); }
        for (const L of TRENCHES) { wide(L, 24); if (!rows) soft(L, 13, 8, '#8c7350', 1.8); }
        // roads with grass verges
        for (const L of STREETS.map(onward)) { wide(L, 25); if (!rows) { soft(L, 19, 7, '#8fa45a', 1.4); path(L); g.lineWidth = 13.5; g.strokeStyle = '#a2947a'; g.stroke(); g.lineWidth = 11; g.strokeStyle = '#77746e'; g.stroke(); } }
        for (const L of DIRT.map(onward)) { wide(L, 19); if (!rows) { soft(L, 15, 5, '#8fa45a', 1.6); path(L); g.lineWidth = 11; g.strokeStyle = '#a98d62'; g.stroke(); } }
        if (MAP.road) wide(main, 25); if (MAP.road && !rows) { soft(main, 19, 7, '#8fa45a', 1.8); path(main); g.lineWidth = 13.5; g.strokeStyle = '#a2947a'; g.stroke(); g.lineWidth = 11; g.strokeStyle = '#77746e'; g.stroke(); } if (RIVERS && !rows) { path(river); g.lineWidth = 37; g.strokeStyle = '#6d6a4c'; g.stroke(); }
        const t = new T.CanvasTexture(cv); t.flipY = false; if (rows) { t.minFilter = T.LinearFilter; t.generateMipmaps = false; } else { t.colorSpace = T.SRGBColorSpace; t.anisotropy = 4; } return t;
    }

    // ── SHADERS ──
    const HEAD = `
        varying vec3 vWP; uniform sampler2D uNoise, uFogA, uFogB, uReach, uScar; uniform vec2 uMap; uniform vec3 uGoal; uniform float uFogMix, uFogOn, uReachOn;
        vec4 softTap(sampler2D t, vec2 uv, vec2 size) { // smooth curve through a coarse picture, no blocky corners
            vec2 p = uv * size - .5, f = fract(p); p -= f; vec2 f2 = f * f, f3 = f2 * f;
            vec2 w0 = (1. - f) * (1. - f) * (1. - f) / 6., w1 = (4. - 6. * f2 + 3. * f3) / 6., w3 = f3 / 6., w2 = 1. - w0 - w1 - w3, a = w0 + w1, b = w2 + w3;
            vec2 A = (p - .5 + w1 / a) / size, B = (p + 1.5 + w3 / b) / size;
            return (texture2D(t, A) * a.x + texture2D(t, vec2(B.x, A.y)) * b.x) * a.y + (texture2D(t, vec2(A.x, B.y)) * a.x + texture2D(t, B) * b.x) * b.y;
        }`;
    // Laid over the lit colour: soft fill and crisp line for the reach, then fog.
    const OVER = reach => `{
        vec2 U = vWP.xz / uMap; vec3 c = gl_FragColor.rgb; float seen = 1.;
        if (uFogOn > .5) { vec2 V = clamp(U, 0., 1.); seen = smoothstep(.12, .88, mix(texture2D(uFogA, V).r, texture2D(uFogB, V).r, uFogMix)); }
        #ifdef OUTSIDE
        { vec2 o = max(max(-vWP.xz, vWP.xz - uMap), 0.); float far = length(o); seen = min(seen, 1. - .75 * smoothstep(0., 22., far)); }
        #endif
        float grey = dot(c, vec3(.3, .59, .11)); c = mix(mix(c, vec3(grey), .62) * vec3(.50, .54, .62), c, seen);
        ${reach ? `if (uReachOn > .001 && U.x > 0. && U.y > 0. && U.x < 1. && U.y < 1.) {
            float v = softTap(uReach, U, vec2(${GX}., ${GZ}.)).r, e = max(fwidth(v), .0015), d = (v - .42) / e; float k = uReachOn * ${reach.toFixed(2)};
            float inside = clamp(d + .5, 0., 1.), line = 1. - smoothstep(1.1, 2.3, abs(d)), glow = inside * (1. - smoothstep(.42, .95, v));
            c = mix(c, vec3(.42, .80, 1.), (inside * .10 + glow * .22) * k); c = mix(c, vec3(.90, .98, 1.), line * .92 * k);
        }` : ''}
        gl_FragColor.rgb = c; }`;
    const PLACE = `vec4 wp0 = vec4(transformed, 1.);
        #ifdef USE_INSTANCING
        wp0 = instanceMatrix * wp0;
        #endif
        vWP = (modelMatrix * wp0).xyz;`;
    function dress(material, shared, { reach = 0, colour = '', extra = {}, defs = '', key }) {
        material.onBeforeCompile = s => {
            Object.assign(s.uniforms, shared, extra);
            s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vWP;').replace('#include <begin_vertex>', '#include <begin_vertex>\n' + PLACE);
            s.fragmentShader = defs + s.fragmentShader.replace('#include <common>', '#include <common>\n' + HEAD + (extra.uPaint ? 'uniform sampler2D uPaint, uRows, uDist; uniform vec4 uBox;' : '') + (extra.uTime ? 'uniform float uTime;' : ''))
                .replace('#include <color_fragment>', '#include <color_fragment>\n' + colour).replace('#include <opaque_fragment>', '#include <opaque_fragment>\n' + OVER(reach));
        };
        material.customProgramCacheKey = () => 'terrain-' + key; return material;
    }
    const GROUND = `{
        vec2 P = vWP.xz; float mpp = max(length(dFdx(P)), length(dFdy(P)));
        vec4 n1 = texture2D(uNoise, P / 13.), n2 = texture2D(uNoise, P.yx / 97. + .37), n3 = texture2D(uNoise, P / 41. + .7);
        float ragged = (n1.g - .5) * 1.4 + (n3.g - .5);
        vec3 c = texture2D(uPaint, (P + (n1.rg - .5) * .9 - uBox.xy) / uBox.zw).rgb;
        c *= .80 + .24 * n1.r + .16 * n3.g; c = mix(c, c * vec3(1.12, 1.02, .74), smoothstep(.45, .9, n2.b) * .55);
        #ifndef OUTSIDE
        vec2 U = P / uMap; vec4 D = texture2D(uDist, U);
        #endif
        vec2 V = (P + ${SPILL}.) / (uMap + ${SPILL * 2}.); vec4 R = texture2D(uRows, V); ivec2 rs = textureSize(uRows, 0); R.rb = texelFetch(uRows, clamp(ivec2(V * vec2(rs)), ivec2(0), rs - 1), 0).rb;
        // crops: fine rows, each kind its own way, fading out before they get too small to draw
        float on = smoothstep(.45, .6, R.g + ragged * .12) * smoothstep(.0, .5, R.g) + smoothstep(.25, .5, R.g) * step(R.g, .58) * .5, kind = R.b * 255. / 60.;
        #ifdef OUTSIDE
        on *= 1. - smoothstep(10., ${SPILL - 10}., length(max(max(-P, P - uMap), 0.)));
        #endif
        if (on > .01) {
            float a = R.r * PI, ca = cos(a), sa = sin(a); vec2 q = vec2(P.x * ca + P.y * sa, -P.x * sa + P.y * ca); q.y += (n3.g - .5) * .22;
            vec3 k = c;
            if (kind < 1.5) { float f = fract(q.y / 1.5), streak = texture2D(uNoise, vec2(q.x / 34., q.y / 5.)).a, w = 1. - smoothstep(.35, .8, mpp); k *= mix(1., (.74 + .36 * smoothstep(.0, .35, f) * smoothstep(1., .65, f)) * (.82 + .4 * streak), w); }
            else if (kind < 2.5) { // sunflowers, head by head
                float w = 1. - smoothstep(.22, .5, mpp); vec2 g = q / vec2(1.9, 2.3); vec2 id = floor(g), f = fract(g) - .5; vec2 j = texture2D(uNoise, (id + .5) * .137).rg - .5; f += j * .42; float d = length(f * vec2(1.9, 2.3)) + (n1.r - .5) * .22;
                vec3 near = mix(${glsl('#5b5a2c')}, ${glsl('#5f8234')}, smoothstep(1.15, .85, d)); near = mix(near, ${glsl('#efc22c')}, smoothstep(.86, .72, d)); near = mix(near, ${glsl('#5a3a1c')}, smoothstep(.30, .20, d)); k = mix(k, near * (.8 + .35 * n1.r), w); }
            else if (kind < 3.5) { float w = 1. - smoothstep(.4, .95, mpp), f = abs(fract(q.y / 2.1) - .5) * 2.; f += (texture2D(uNoise, q / 9.).r - .5) * .7; k = mix(k, mix(k * 1.18, ${glsl('#6d5b38')}, smoothstep(.62, .82, f)), w); }
            else { float w = 1. - smoothstep(.4, 1., mpp), f = sin(q.y / 2. * 6.2832); k *= mix(1., (.96 + .22 * f) * (.8 + .4 * n1.r), w); }
            c = mix(c, k, on);
        }
        #ifndef OUTSIDE
        // mud and puddles
        float mud = smoothstep(.36, .46, D.b + ragged * .10); if (mud > 0.) {
            float wet = D.b * .5 + n3.g * .75 + n2.g * .3; vec3 m = ${glsl('#76593d')} * (.72 + .5 * n1.g); m = mix(m, ${glsl('#4c3928')}, smoothstep(.92, 1.1, wet)); 
            float pool = smoothstep(1.12, 1.135, wet); m = mix(m, mix(${glsl('#6f8790')}, ${glsl('#8fa7ae')}, n2.r), pool); c = mix(c, m, mud); }
        // beaten earth round the trenches
        float tr = D.a * 21.25; c = mix(c, ${glsl('#8d7048')} * (.7 + .55 * n1.g), smoothstep(8.5, 6., tr + ragged * 2.6));
        // dirt roads: two pale wheel tracks, grass down the middle
        float dd = D.g * 31.9, de = dd + ragged * 1.3; if (de < 7.) {
            vec3 e = ${glsl('#b0946a')} * (.76 + .42 * n1.g); float rut = 1. - smoothstep(.5, 1.3, abs(dd - 2.2)); e = mix(e, ${glsl('#c8ae82')} * (.85 + .25 * n1.r), rut * .7); 
            e = mix(e, ${glsl('#8a9552')}, (1. - smoothstep(.5, 1.1, dd + ragged * .8)) * .75); c = mix(c, e, 1. - smoothstep(4.7, 5.6, de)); }
        // paved road: gravel shoulder, worn edge, cracks and patches, centre dashes
        float ps = (D.r * 255. - 128.) / 8., pd = abs(ps), pe = pd + ragged * .9; if (pe < 9.) {
            c = mix(c, ${glsl('#ab9c80')} * (.75 + .45 * n1.r), 1. - smoothstep(6.4, 7.6, pe)); vec3 t = ${glsl('#7d7b77')} * (.88 + .2 * n1.r); t *= 1. - .12 * smoothstep(1.5, .6, abs(pd - 2.7)); t = mix(t, t * .72, smoothstep(.66, .72, n3.b)); 
            t = mix(t, ${glsl('#d9d6cc')}, (1. - smoothstep(.14, .3, pd)) * step(.45, fract((P.x + P.y) / 13.)) * step(.3, n3.r) * .8); t = mix(t, ${glsl('#d9d6cc')}, (1. - smoothstep(.12, .26, abs(pd - 4.7))) * step(.42, n3.g) * .6);
            c = mix(c, t, 1. - smoothstep(5.2, 5.55, pe)); }
        // scorch marks
        float s = texture2D(uScar, U).r; if (s > .01) { float v = s + ragged * .16 + (n1.r - .5) * .12; c = mix(c, ${glsl('#6b5138')} * (.7 + .6 * n1.g), smoothstep(.16, .34, v) * .85); c = mix(c, ${glsl('#2a2420')} * (.7 + .6 * n1.r), smoothstep(.36, .62, v) * .92); c = mix(c, ${glsl('#4a3c30')}, smoothstep(.84, .95, v) * .7); }
        // the objective: a chalk ring on the ground
        float gd = abs(length(P - uGoal.xy) - uGoal.z); float ga = atan(P.y - uGoal.y, P.x - uGoal.x); float gw = max(mpp * 1.1, .8);
        c = mix(c, ${glsl('#fff6dd')}, (1. - smoothstep(gw * .7, gw * 1.2, gd)) * smoothstep(.1, .16, abs(fract(ga * 36. / 6.2832) - .5)) * (.5 + .35 * n1.r)); c = mix(c, ${glsl('#fff6dd')}, step(length(P - uGoal.xy), uGoal.z) * .05);
        #endif
        // wet dark earth at the waterline
        c = mix(c, c * vec3(.55, .52, .45), smoothstep(2.0, 1.0, vWP.y)); diffuseColor.rgb = c; }`;
    const WATER = `{
        float d = abs(vWaterD) + (texture2D(uNoise, vWP.xz / 23.).g - .5) * 1.6; vec2 f = normalize(vec2(1., .42)); vec2 P = vWP.xz;
        float a = texture2D(uNoise, P / 37. - f * uTime * .030).g, b = texture2D(uNoise, P.yx / 23. + f.yx * uTime * -.021 + .4).g, w = a + b - 1.;
        vec3 c = mix(${glsl('#6f9a94')}, ${glsl('#33697c')}, smoothstep(17., 6., d)); c = mix(c, ${glsl('#285a70')}, smoothstep(8., 0., d) * .6);
        c *= 1. + w * .35; c = mix(c, ${glsl('#b9d8dc')}, smoothstep(.22, .6, w) * .26);
        float foam = smoothstep(.35, .7, sin((d - 17.1) * 2.4 + w * 5. - uTime * .5)) * smoothstep(14.8, 16.4, d); c = mix(c, ${glsl('#d5e2da')}, foam * .4);
        diffuseColor.rgb = c; diffuseColor.a = 1. - smoothstep(16.8, ${SHORE.toFixed(1)}, d) * .95; }`;

    // ── SOLID SHAPES ── a small builder that gathers coloured faces into one mesh
    class Shapes {
        constructor() { this.p = []; this.c = []; this.m = new T.Matrix4(); this.v = new T.Vector3(); this.k = new T.Color(); }
        at(x, y, z, turn = 0, size = 1) { this.m.makeRotationY(-turn); if (size !== 1) this.m.scale(new T.Vector3(size, size, size)); this.m.setPosition(x, y, z); return this; } // turn is clockwise from above, as in HOUSES
        point(q, shade) { this.v.set(q[0], q[1], q[2]).applyMatrix4(this.m); this.p.push(this.v.x, this.v.y, this.v.z); this.c.push(this.k.r * shade, this.k.g * shade, this.k.b * shade); }
        tri(a, b, c, col, shade = 1) { this.k.set(col); this.point(a, shade); this.point(b, shade); this.point(c, shade); }
        quad(a, b, c, d, col, shade = 1) { this.tri(a, b, c, col, shade); this.tri(a, c, d, col, shade); }
        box(x0, y0, z0, x1, y1, z1, col, top = col) { // no underside
            const q = (a, b, c, d, k) => this.quad(a, b, c, d, k); q([x0, y1, z0], [x0, y1, z1], [x1, y1, z1], [x1, y1, z0], top);
            q([x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1], col); q([x1, y0, z0], [x0, y0, z0], [x0, y1, z0], [x1, y1, z0], col); q([x1, y0, z1], [x1, y0, z0], [x1, y1, z0], [x1, y1, z1], col); q([x0, y0, z0], [x0, y0, z1], [x0, y1, z1], [x0, y1, z0], col);
        }
        loft4(x, w0, w1, d1, h, col) { // a concrete block that narrows towards the top, standing at x
            const lo = [[x - w0, -.4, .6], [x + w0, -.4, .6], [x + w0, -.4, -.6], [x - w0, -.4, -.6]], hi = [[x - w1, h, d1], [x + w1, h, d1], [x + w1, h, -d1], [x - w1, h, -d1]];
            for (let i = 0; i < 4; i++) { const j = (i + 1) % 4; this.quad(lo[i], lo[j], hi[j], hi[i], col, i % 2 ? .92 : 1); } this.quad(hi[0], hi[1], hi[2], hi[3], col, 1.05);
        }
        beam(a, b, r, col) { // a square bar between two points
            const dx = b[0] - a[0], dz = b[2] - a[2], L = Math.hypot(dx, dz) || 1, nx = -dz / L * r, nz = dx / L * r, P = (q, s, h) => [q[0] + nx * s, q[1] + h * r, q[2] + nz * s];
            this.quad(P(a, -1, 1), P(b, -1, 1), P(b, 1, 1), P(a, 1, 1), col); this.quad(P(a, 1, 1), P(b, 1, 1), P(b, 1, -1), P(a, 1, -1), col); this.quad(P(b, -1, 1), P(a, -1, 1), P(a, -1, -1), P(b, -1, -1), col);
        }
        geometry() { const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(this.p, 3)); g.setAttribute('color', new T.Float32BufferAttribute(this.c, 3)); g.computeVertexNormals(); return g; }
    }

    const isGreen = style => isHome(style) || style === 'church' || style === 'school' || style === 'block'; // stands on grass with trees round it
    const isHome = style => style === 'house' || style === 'barn';
    const ROOFS = [['#b4583f', '#a94f39'], ['#8d5a44', '#7f503d'], ['#7c8790', '#717c86'], ['#b9674a', '#a85a40'], ['#a39c8f', '#968f83'], ['#5f8577', '#567a6d']], WALLS = ['#efe9da', '#e6d6b0', '#d9e2e2', '#c98f6c', '#e9e2d2'];
    function house(S, H, n) {
        const [x, z, w, l, t, floors] = H, rnd = maker(n * 91 + 5), hit = n % 13 % 4 === 2, barn = H[6] ? H[6] === 'barn' : w * l > 190, corners = [[-1, -1], [1, -1], [1, 1], [-1, 1], [0, 0]].map(([a, b]) => { const u = a * w, v = b * l, X = x + u * Math.cos(t) - v * Math.sin(t), Z = z + u * Math.sin(t) + v * Math.cos(t); return [riverD(X, Z), ground(X, Z)]; });
        const wet = corners.some(c => c[0] < 23), base = Math.max(wet ? DECK_Y - .4 : 0, corners.reduce((s, c) => s + c[1], 0) / 5 + .3), long = w >= l, A = long ? w : l, B = long ? l : w;
        S.at(x, base, z, long ? t : t + Math.PI / 2); // local x runs along the ridge, local z across it
        const [r1, r2] = barn ? ROOFS[2 + n % 2 * 3] : ROOFS[(n * 5 + (n > 12 ? 1 : 0)) % ROOFS.length], wall = WALLS[n * 3 % WALLS.length], wh = floors > 1 ? 6 : barn ? 4.6 : 3.4, rise = Math.min(B * .52, 5.2), i = .8, a = A - i, b = B - i, foot = wet ? -5.5 : -4;
        if (wet) S.box(-A, foot, -B, A, .05, B, '#8f8b80', '#a7a295'); else S.box(-a - .25, foot, -b - .25, a + .25, .5, b + .25, '#8c877c');
        // walls, gables, floor seen through holes
        S.box(-a, 0, -b, a, wh, b, wall, hit ? '#4a4037' : '#6a5a48'); const hip = !hit && !barn && n % 3 === 1 ? A * .42 : 0;
        if (!hip) for (const s of [-1, 1]) { const g = [[s * a, wh, -b * s], [s * a, wh, b * s], [s * a, wh + rise * (b / B), 0]]; S.tri(g[1], g[0], g[2], wall, .97); }
        // windows and doors
        const glass = hit ? '#2b2724' : '#4d6470', pane = (u, side, y, W, h, col, out = .06) => { const e = side * (b + out); S.quad([u - W * side, y, e], [u + W * side, y, e], [u + W * side, y + h, e], [u - W * side, y + h, e], col); }, count = Math.max(2, Math.round(a / 3.4));
        for (let f = 0; f < floors; f++) for (const side of [-1, 1]) for (let q = 0; q < count; q++) { const u = -a + (q + .5) * 2 * a / count, door = !f && q === (count >> 1) && side > 0; pane(u, side, door ? 0 : 1.1 + f * 3, barn && door ? 2.6 : door ? .85 : 1, door ? 2.7 : 1.7, '#f4f0e6'); pane(u, side, door ? 0 : 1.25 + f * 3, barn && door ? 2.3 : door ? .65 : .78, door ? 2.5 : 1.4, door ? '#6b4c33' : glass, .14); }
        // roof laid as courses of tiles, each a slightly different tone; shell damage leaves gaps over bare rafters
        const top = wh + rise + .25, eave = wh - .1, N = Math.max(6, Math.round(A * .75)), M = 5, hx = (rnd() * 1.2 - .6) * A, hs = rnd() < .5 ? -1 : 1, hr = 3.4 + rnd() * 2.4;
        for (const side of [-1, 1]) for (let m = 0; m < M; m++) for (let q = 0; q < N; q++) {
            const v0 = m / M, v1 = (m + 1) / M, lim = v => A - hip * (1 - v) , e0 = lim(v0), e1 = lim(v1); // v runs ridge to eave
            const X = (k, e) => (-1 + 2 * k / N) * e, y = v => mix(top, eave, v) + (v === v0 && m ? .09 : 0), cx = X(q + .5, (e0 + e1) / 2), cz = side * B * (v0 + v1) / 2;
            if (hit && Math.hypot(cx - hx, (cz - hs * B * .45) * 1.1) < hr * (.8 + rnd() * .5)) continue;
            const L0 = [X(q, e0), y(v0), side * B * v0], R0 = [X(q + 1, e0), y(v0), side * B * v0], L1 = [X(q, e1), y(v1), side * B * v1], R1 = [X(q + 1, e1), y(v1), side * B * v1], near = hit ? mix(.45, 1, smooth(hr, hr * 2, Math.hypot(cx - hx, cz - hs * B * .45))) : 1, shade = (.92 + rnd() * .16) * near;
            side > 0 ? S.quad(L0, L1, R1, R0, q % 5 && m % 2 ? r1 : r2, shade) : S.quad(R0, R1, L1, L0, q % 5 && m % 2 ? r1 : r2, shade);
        }
        if (hip) for (const s of [-1, 1]) for (let m = 0; m < M; m++) { const v0 = m / M, v1 = (m + 1) / M, e = v => A - hip * (1 - v), y = v => mix(top, eave, v), P = (v, k) => [s * e(v), y(v), k * s * B * v]; S.quad(P(v0, 1), P(v1, 1), P(v1, -1), P(v0, -1), m % 2 ? r1 : r2, .97); }
        const ridge = A - hip; S.beam([-ridge, top + .02, 0], [ridge, top + .02, 0], .28, r2); S.quad([-A, eave - .25, B], [A, eave - .25, B], [A, eave, B], [-A, eave, B], '#e4dccb'); S.quad([A, eave - .25, -B], [-A, eave - .25, -B], [-A, eave, -B], [A, eave, -B], '#e4dccb');
        if (hit) { for (let q = -2; q <= 2; q++) { const u = hx + q * 1.5; S.beam([u, eave, hs * B * .98], [u, top - .1, 0], .14, '#5a4534'); } for (let q = 0; q < 16; q++) { const u = hx + (rnd() - .5) * 9, v = hs * (B + rnd() * 3.2 - .4), s = .3 + rnd() * .7; S.box(u - s, -1.6, v - s, u + s, -.3 + s * .9, v + s * .8, ['#a6998a', '#b4583f', '#8b8075'][q % 3]); } }
        else if (!barn && n % 3 === 0) { // cross gable over the front door
            const g = B * .42, gy = wh + rise * .72; for (const s of [-1, 1]) for (let m = 0; m < 3; m++) { const u0 = s * g * m / 3, u1 = s * g * (m + 1) / 3, y0 = mix(gy, eave + .1, m / 3), y1 = mix(gy, eave + .1, (m + 1) / 3), q = [[u0, y0, 0], [u0, y0, B], [u1, y1, B], [u1, y1, 0]]; s > 0 ? S.quad(q[0], q[1], q[2], q[3], m % 2 ? r1 : r2) : S.quad(q[3], q[2], q[1], q[0], m % 2 ? r1 : r2); }
            S.tri([-g + .7, eave, b + .1], [g - .7, eave, b + .1], [0, gy - .4, b + .1], wall); S.box(-.6, wh + .5, b, .6, wh + 1.7, b + .16, '#f4f0e6', '#f4f0e6');
        }
        if (barn) for (let q = -2; q <= 2; q++) S.box(q * A * .36 - .8, top - 1.1, -.9, q * A * .36 + .8, top + .75, .9, '#8c948f', '#a9b0ab');
        else { const u = A * (n % 2 ? .42 : -.42), v = B * .26; S.box(u - .75, wh, v - .65, u + .75, top + 1.3, v + .65, '#a5644c', '#8a5341'); S.box(u - .95, top + 1.3, v - .85, u + .95, top + 1.6, v + .85, '#cfc7b8'); S.box(u - .4, top + 1.6, v - .35, u + .4, top + 1.63, v + .35, '#2c2826'); }
    }
    // ── OTHER BUILDINGS ── each stands with its middle at 0, 0 and local x along its half width
    const seat = (x, z, w, l, t) => Math.max(...[[-1, -1], [1, -1], [1, 1], [-1, 1], [0, 0]].map(([a, b]) => ground(x + a * w * Math.cos(t) - b * l * Math.sin(t), z + a * w * Math.sin(t) + b * l * Math.cos(t)))) + .1;
    /** A tube or cone: rings [radius, height] from the bottom up. */
    function tube(S, rings, colours, n = 10, x = 0, z = 0) {
        for (let i = 1; i < rings.length; i++) for (let k = 0; k < n; k++) {
            const [r0, y0] = rings[i - 1], [r1, y1] = rings[i], p = (q, R, y) => [x + Math.cos(q / n * TAU) * R, y, z + Math.sin(q / n * TAU) * R];
            S.quad(p(k + 1, r0, y0), p(k, r0, y0), p(k, r1, y1), p(k + 1, r1, y1), colours[(i - 1) % colours.length], k % 2 ? 1 : .95);
        }
    }
    const inkOn = (S, side, u, y, W, H, at, col) => S.quad([u - W * side, y, at * side], [u + W * side, y, at * side], [u + W * side, y + H, at * side], [u - W * side, y + H, at * side], col); // a flat patch on a long wall
    /** Rows of windows on both long walls; some are burnt out. */
    function windows(S, a, b, floors, step, n, frame, glass) {
        const count = Math.max(2, Math.round(2 * a / step));
        for (const side of [-1, 1]) for (let f = 0; f < floors; f++) for (let q = 0; q < count; q++) {
            const u = -a + (q + .5) * 2 * a / count, h = hash(n * 13 + q * side, f + n), burnt = h < .09, y = 1.1 + f * 3;
            if (burnt) inkOn(S, side, u, y - .3, 1.35, 3, b + .05, '#4d463f');
            inkOn(S, side, u, y, .95, 1.5, b + .07, burnt ? '#211e1b' : frame); if (!burnt) inkOn(S, side, u, y + .12, .8, 1.26, b + .1, h > .7 ? '#7c98a4' : glass);
        }
    }
    const BUILDERS = {
        block(S, a, b, floors, n) { // panel-built flats
            const wall = ['#b9b4a6', '#c4bda9', '#a9aca6', '#bfb0a0'][n % 4], h = floors * 3 + 1, long = a >= b, A = long ? a : b, B = long ? b : a;
            S.box(-A, -4, -B, A, h, B, wall, '#77756d'); for (let f = 1; f <= floors; f++) for (const side of [-1, 1]) inkOn(S, side, 0, f * 3 + .35, A, .14, B + .03, '#8f8b7f');
            windows(S, A, B, floors, 3.6, n, '#e2ded1', '#48585f');
            for (let q = -A + 5; q < A - 3; q += 10.8) for (let f = 1; f < floors; f++) if (hash(n + q, f) > .16) S.box(q - 1.7, f * 3 + .5, B, q + 1.7, f * 3 + 1.7, B + 1.3, f % 2 ? '#a08f78' : '#8d9aa0', '#6f6a60');
            for (let q = -A + 9; q < A; q += 18) { S.box(q - 1.3, 0, -B - 1.1, q + 1.3, 2.7, -B, '#8b867b', '#6d6961'); S.box(q - 1.8, h, -2, q + 1.8, h + 2, 2, '#9a968b', '#6d6961'); }
            for (const side of [-1, 1]) S.box(-A, h, side * B - .25, A, h + .7, side * B + .25, '#a29d90'); for (const side of [-1, 1]) S.box(side * A - .25, h, -B, side * A + .25, h + .7, B, '#a29d90');
            if (n % 3 === 1) { const u = A * .55; S.box(u - 4, h - 3.6, B - 1.2, u + 4, h + .75, B + .35, '#3a3631', '#2b2825'); for (let q = 0; q < 14; q++) { const x = u + (hash(q, n) - .5) * 13, z = B + 1 + hash(n, q) * 5, k = .5 + hash(q, q) * 1.1; S.box(x - k, -1, z - k, x + k, k, z + k * .8, ['#a8a396', '#8c877b', '#6b665d'][q % 3]); } }
        },
        school(S, a, b, floors, n) {
            const h = floors * 3 + .6, long = a >= b, A = long ? a : b, B = long ? b : a, eave = h - .1, top = h + 3.2;
            S.box(-A, -4, -B, A, h, B, '#d9c59b', '#6a5a48'); windows(S, A, B, floors, 4, n, '#f3eee0', '#4d6470'); S.box(-2.2, 0, B, 2.2, 3, B + 1.6, '#c9b78e', '#8d5a44');
            for (const s of [-1, 1]) { const L = [[-A - .6, eave, s * (B + .6)], [A + .6, eave, s * (B + .6)], [A - B, top, 0], [B - A, top, 0]]; s > 0 ? S.quad(L[0], L[1], L[2], L[3], '#8d5a44') : S.quad(L[1], L[0], L[3], L[2], '#8d5a44'); const e = s * (A + .6), k = s * (A - B); s > 0 ? S.tri([e, eave, B + .6], [e, eave, -B - .6], [k, top, 0], '#7f503d') : S.tri([e, eave, -B - .6], [e, eave, B + .6], [k, top, 0], '#7f503d'); }
        },
        hall(S, a, b, floors, n) { // brick workshop with a saw-tooth roof
            const h = floors * 3 + .5, long = a >= b, A = long ? a : b, B = long ? b : a, brick = ['#a5644c', '#9c6a52', '#8f7466'][n % 3], teeth = Math.max(2, Math.round(A / 5.5));
            S.box(-A, -4, -B, A, h, B, brick, '#5c5650');
            for (let q = 0; q < teeth; q++) { const x0 = -A + 2 * A * q / teeth, x1 = -A + 2 * A * (q + 1) / teeth, y = h + 3; S.quad([x0, h, -B], [x0, h, B], [x0, y, B], [x0, y, -B], hash(q, n) < .3 ? '#3a3c3c' : '#8fb0b8'); S.quad([x0, y, -B], [x0, y, B], [x1, h, B], [x1, h, -B], q % 2 ? '#8a8d8a' : '#7d807e', .92 + hash(n, q) * .14); S.tri([x0, h, B], [x1, h, B], [x0, y, B], brick); S.tri([x1, h, -B], [x0, h, -B], [x0, y, -B], brick); }
            for (const side of [-1, 1]) { const count = Math.max(2, Math.round(A / 3)); for (let q = 0; q < count; q++) { const u = -A + (q + .5) * 2 * A / count; if (q === count >> 1) { inkOn(S, side, u, 0, 2.2, 4.4, B + .06, '#5d6a63'); inkOn(S, side, u, 0, .08, 4.4, B + .1, '#39433f'); } else { inkOn(S, side, u, 1.8, 1.7, h - 3.2, B + .06, '#ddd5c4'); inkOn(S, side, u, 2, 1.5, h - 3.6, B + .1, hash(q, n + side) < .25 ? '#2a2724' : '#5f7a80'); } } }
        },
        chimney(S, a, b, floors, n) { const h = floors * 3 + 2, k = Math.min(a, b) * .72; S.box(-a, -4, -b, a, 2.4, b, '#8f7466', '#6d6961'); tube(S, [[k, 2], [k * .8, h * .5], [k * .66, h * .8], [k * .62, h * .87], [k * .6, h * .94], [k * .58, h]], ['#a5644c', '#a5644c', '#e4ddd0', '#b2473a', '#e4ddd0'], 10); tube(S, [[k * .58, h], [0, h - .1]], ['#2b2724'], 10); },
        garages(S, a, b, floors, n) { const long = a >= b, A = long ? a : b, B = long ? b : a, count = Math.round(A / 2); S.box(-A, -4, -B, A, 3, B, '#a39d8e', '#6e6a61'); for (let q = 0; q < count; q++) { const u = -A + (q + .5) * 2 * A / count; for (const side of [-1, 1]) inkOn(S, side, u, .05, 1.55, 2.5, B + .06, ['#6f7f72', '#7d5a46', '#5d6f80', '#8a7a4e', '#7a7d7c'][(q * 3 + n + side + 5) % 5]); if (q % 3 === n % 3) S.box(u - 1.4, 3, -B * .7, u + 1.4, 3.15, B * .5, '#5b5751'); } },
        stack(S, a, b, floors, n) { // shipping containers
            const long = a >= b, A = long ? a : b, B = long ? b : a, across = Math.max(1, Math.round(B / 2.6)), along = Math.max(1, Math.round(A / 6.6)), C = ['#9a4636', '#3f6480', '#5d7a4c', '#b08a3c', '#7d7f80', '#7a4a5a'];
            for (let f = 0; f < floors + 1; f++) for (let i = 0; i < along; i++) for (let j = 0; j < across; j++) { if (f && hash(i + f * 3, j + n) < .4) continue; const x0 = -A + 2 * A * i / along + .25, x1 = -A + 2 * A * (i + 1) / along - .25, z0 = -B + 2 * B * j / across + .15, z1 = -B + 2 * B * (j + 1) / across - .15, y = f * 2.7, col = C[(n + i * 5 + j * 3 + f * 7) % 6]; S.box(x0, y - (f ? 0 : 3), z0, x1, y + 2.6, z1, col); for (let q = x0 + 1; q < x1 - .4; q += 1.5) for (const [side, z] of [[1, z1], [-1, z0]]) S.quad([q - .3 * side, y + .25, z + side * .04], [q + .3 * side, y + .25, z + side * .04], [q + .3 * side, y + 2.35, z + side * .04], [q - .3 * side, y + 2.35, z + side * .04], col, .78); }
        },
        silo(S, a, b, floors, n) { const h = floors * 3 + 1, k = Math.min(a, b) * .94; tube(S, [[k, -3], [k, h * .33], [k * 1.02, h * .34], [k, h * .35], [k, h * .67], [k * 1.02, h * .68], [k, h * .69], [k, h], [k * .35, h + 2.2], [0, h + 2.4]], ['#c2c5c2', '#9da2a0', '#9da2a0', '#cdd0cc', '#9da2a0', '#9da2a0', '#c2c5c2', '#a9aeab', '#8a8f8c'], 12); S.box(k - .2, 0, -.5, k + .3, h + .6, .5, '#7d827f'); },
        church(S, a, b, floors, n) {
            const wall = '#f3efe4', roof = '#5f8577', gold = ['#d9a92e', '#efc94f'], long = a >= b, A = long ? a : b, B = long ? b : a, h = 6.4, top = h + B * .8; // nave along x, tower at the front end
            S.box(-A, -4, -B + 1, A, h, B - 1, wall, '#6a5a48'); for (const s of [-1, 1]) { const q = [[-A - .4, top, 0], [-A - .4, h - .3, s * (B - .3)], [A + .4, h - .3, s * (B - .3)], [A + .4, top, 0]]; s > 0 ? S.quad(q[0], q[1], q[2], q[3], roof) : S.quad(q[3], q[2], q[1], q[0], roof, .9); }
            for (const e of [-1, 1]) { const q = [[e * A, h, B - 1], [e * A, h, 1 - B], [e * A, top - .5, 0]]; e > 0 ? S.tri(q[0], q[1], q[2], wall) : S.tri(q[1], q[0], q[2], wall); }
            for (const side of [-1, 1]) for (let q = -A + 3; q < A - 1; q += 4.2) { inkOn(S, side, q, 1.6, .8, 3.2, B - .94, '#dcc98d'); inkOn(S, side, q, 1.8, .55, 2.8, B - .9, '#47606e'); }
            const onion = (x, y, k) => { tube(S, [[k * .7, y - 1.6], [k * .7, y], [k * 1.05, y + k * .55], [k * 1.02, y + k * 1.0], [k * .55, y + k * 1.6], [k * .14, y + k * 2.15], [.07, y + k * 2.6]], [wall, ...gold, ...gold, ...gold], 12, x); S.box(x - .1, y + k * 2.4, -.1, x + .1, y + k * 2.4 + 2.2, .1, gold[0]); S.box(x - .1, y + k * 2.4 + 1.3, -.7, x + .1, y + k * 2.4 + 1.5, .7, gold[0]); };
            const t = A - 3.6; S.box(t - 3.2, -3, -3.2, t + 3.2, 10.5, 3.2, wall, roof); S.box(t - 2.4, 10.5, -2.4, t + 2.4, 14.6, 2.4, wall, roof); for (const side of [-1, 1]) { S.quad([t - .8 * side, 11.2, side * 2.45], [t + .8 * side, 11.2, side * 2.45], [t + .8 * side, 13.8, side * 2.45], [t - .8 * side, 13.8, side * 2.45], '#3c4a50'); }
            S.box(t + 3.2, 0, -1.1, t + 3.26, 3.2, 1.1, '#6b4c33'); onion(t, 16, 2.5); onion(-A * .35, top + 1.2, 2);
        },
        tower(S, a, b, floors, n) { // winding tower of the mine: four steel legs, braces, two wheels
            const h = floors * 3 + 2, steel = '#6d5f55', k = .55; for (const x of [-1, 1]) for (const z of [-1, 1]) S.beam([x * a, -2, z * b], [x * a * k, h, z * b * k], .32, steel);
            for (let f = 0; f < 4; f++) { const at = v => mix(1, k, v), v0 = f / 4, v1 = (f + 1) / 4, y0 = h * v0, y1 = h * v1; for (const s of [-1, 1]) { S.beam([-a * at(v0), y0, s * b * at(v0)], [a * at(v1), y1, s * b * at(v1)], .16, steel); S.beam([s * a * at(v0), y0, -b * at(v0)], [s * a * at(v1), y1, b * at(v1)], .16, steel); S.beam([-a * at(v1), y1, s * b * at(v1)], [a * at(v1), y1, s * b * at(v1)], .2, steel); S.beam([s * a * at(v1), y1, -b * at(v1)], [s * a * at(v1), y1, b * at(v1)], .2, steel); } }
            S.box(-a * k - .8, h, -b * k - .8, a * k + .8, h + .4, b * k + .8, '#7d6f62', '#8a7c6e'); for (const z of [-1.1, 1.1]) for (let q = 0; q < 14; q++) { const p = (i, R) => [Math.cos(i / 14 * TAU) * R, h + 3 + Math.sin(i / 14 * TAU) * R, z]; S.beam(p(q, 2.5), p(q + 1, 2.5), .2, '#4b4742'); if (q % 2) S.beam(p(q, 2.5), p(q + 7, 2.5), .08, '#5a554e'); }
            S.box(-a * .8, 0, -b * .8, a * .8, 4.4, b * .8, '#8f7466', '#77716a'); S.beam([a * k, h, 0], [a * 3.4, 2, 0], .3, steel);
        },
    };
    function building(S, H, n) {
        const [x, z, w, l, t, floors, style = 'house'] = H; if (!BUILDERS[style]) return house(S, H, n);
        S.at(x, seat(x, z, w, l, t), z, w >= l ? t : t + Math.PI / 2); return BUILDERS[style](S, w, l, floors, n);
    }

    // ── THINGS THAT LIE ABOUT ── real size here; at() makes them as large as the rules take them to be
    const PROP_BUILDERS = {
        car(S, n) { const c = ['#7d3f30', '#5b6a72', '#8a8064', '#4a4642'][n % 4]; S.box(-.9, .35, -2.1, .9, .95, 2.1, c); S.box(-.78, .95, -1.1, .78, 1.45, .95, '#2d2b29', c); for (const x of [-.92, .92]) for (const z of [-1.35, 1.35]) S.box(x - .12, 0, z - .34, x + .12, .66, z + .34, '#23211f'); if (n % 2) S.box(-.7, .96, -1.95, .7, 1.05, -1.2, '#201e1c'); },
        bus(S, n) { const c = n % 2 ? '#b08a3c' : '#7f8f94'; S.box(-1.3, .4, -4.1, 1.3, 2.9, 4.1, c, '#5f5a52'); for (const s of [-1, 1]) for (let q = -3.3; q < 3.6; q += 1.25) { const X = s * 1.33; s > 0 ? S.quad([X, 1.4, q + .5], [X, 1.4, q - .5], [X, 2.4, q - .5], [X, 2.4, q + .5], '#262523') : S.quad([X, 1.4, q - .5], [X, 1.4, q + .5], [X, 2.4, q + .5], [X, 2.4, q - .5], '#262523'); } for (const x of [-1.25, 1.25]) for (const z of [-2.7, 2.6]) S.box(x - .16, 0, z - .5, x + .16, .95, z + .5, '#23211f'); S.box(-1, .5, -4.16, 1, 1.9, -4.1, '#262523'); },
        wreck(S, n) { const c = '#5b463a', d = '#3a302a'; S.box(-1.75, .15, -3.2, -1.15, .95, 3.2, d); S.box(1.15, .15, -3.2, 1.75, .95, 3.2, d); S.box(-1.4, .45, -3.1, 1.4, 1.3, 3.1, c, '#6b4f3f'); tube(S, [[1.2, 1.3], [1.15, 1.75], [.7, 2.05], [0, 2.1]], ['#4d3c33', '#5b463a', '#6b4f3f'], 10, .25, .2); S.beam([.3, 1.65, -.8], [.9, 1.15, -4.4], .12, d); S.box(-.5, 1.3, 1.7, .6, 1.5, 2.6, '#211c19'); },
        tractor(S) { S.box(-.5, .7, -1.9, .5, 1.5, .2, '#a8402f'); S.box(-.75, .8, .1, .75, 2.4, 1.4, '#4d6470', '#a8402f'); for (const x of [-.95, .95]) { S.box(x - .22, 0, .15, x + .22, 1.6, 1.75, '#262422'); S.box(x - .16, 0, -1.8, x + .16, .9, -.95, '#262422'); } S.box(-.35, 1.5, -1.4, -.2, 2.3, -1.25, '#3a3836'); },
        sandbags(S, n) { for (let f = 0; f < 3; f++) for (let q = 0; q < 7 - f; q++) for (const z of f < 2 ? [-.32, .32] : [0]) { const x = -2.7 + f * .4 + q * .84, k = hash(q + n, f); S.box(x - .4, f * .36 - (f ? 0 : .6), z - .3, x + .4, f * .36 + .36, z + .3, k < .5 ? '#b9a878' : '#a89868', '#c6b688'); } },
        blocks(S, n) { for (let q = 0; q < 3; q++) { const x = -1.75 + q * 1.75, c = q % 2 ? '#aaa69a' : '#b8b3a6'; S.loft4(x, .72, .55, .3, 1.05, c); } },
        hedgehog(S) { for (const [a, b] of [[[-.95, 0, -.7], [.95, 1.35, .7]], [[.95, 0, -.7], [-.95, 1.35, .7]], [[0, 0, 1], [0, 1.35, -1]]]) S.beam(a, b, .13, '#6b4a36'); },
        logs(S) { for (const [y, list] of [[.3, [-.75, 0, .75]], [.85, [-.38, .38]], [1.35, [0]]]) for (const z of list) { S.box(-2.5, y - .3, z - .3, 2.5, y + .28, z + .3, '#7a5a3c', '#8d6b49'); for (const s of [-1, 1]) S.box(s * 2.5 - .04, y - .2, z - .2, s * 2.5 + .04, y + .2, z + .2, '#c9a873'); } },
        bales(S) { for (const [x, y, z] of [[-1.2, 0, -.6], [0, 0, -.6], [1.2, 0, -.6], [-1.2, 0, .6], [0, 0, .6], [1.2, 0, .6], [-.6, .8, 0], [.6, .8, 0]]) S.box(x - .56, y - (y ? 0 : .4), z - .55, x + .56, y + .78, z + .55, '#cdae5d', '#e0c57a'); },
        barrels(S, n) { [[-.8, -.4], [0, -.5], [.8, -.3], [-.4, .5], [.5, .55]].forEach(([x, z], i) => { tube(S, [[.36, -.3], [.38, .35], [.36, .4], [.38, .7], [.36, 1.05], [0, 1.06]], i % 2 ? ['#3f6480', '#3f6480', '#55778f', '#3f6480', '#6b8da4'] : ['#9a4636', '#9a4636', '#ad5c4a', '#9a4636', '#7d3a2d'], 8, x, z); }); },
        crates(S) { for (const [x, y, z, k] of [[-.8, 0, 0, .75], [.75, 0, -.2, .7], [-.5, 1.5, .1, .55]]) { S.box(x - k, y - (y ? 0 : .4), z - k, x + k, y + k * 1.9, z + k, '#7a7a4c', '#8f8d5c'); S.box(x - k - .03, y + k * .8, z - k - .03, x + k + .03, y + k * 1, z + k + .03, '#5a5a38'); } },
        rubble(S, n) { for (let q = 0; q < 20; q++) { const a = q * 2.4, d = Math.sqrt(q / 20) * 2.5, x = Math.cos(a) * d * 1.1, z = Math.sin(a) * d * .85, k = .3 + hash(q, n) * .55, h = (1.25 - d * .38) * (.7 + hash(n, q) * .5); S.box(x - k, -.5, z - k * .8, x + k, Math.max(.2, h), z + k * .8, ['#a8a396', '#a5644c', '#8c877b', '#c0b8a8', '#6b665d'][q % 5]); } S.beam([-1.4, .3, .4], [1.2, 1.6, -.6], .09, '#5a4534'); S.beam([.3, .2, 1.4], [-.5, 1.5, -.9], .07, '#6b4a36'); },
        cart(S) { S.box(-.8, .55, -1.4, .8, 1.35, 1.4, '#6d5f55', '#2b2724'); for (const x of [-.65, .65]) for (const z of [-.85, .85]) S.box(x - .1, .05, z - .3, x + .1, .6, z + .3, '#3a3836'); },
        well(S) { tube(S, [[.85, -.5], [.85, .9], [.6, .92], [.6, .5]], ['#a29c8e', '#b8b2a4', '#4a463f'], 9); for (const s of [-1, 1]) S.box(s * .8 - .07, .8, -.07, s * .8 + .07, 2, .07, '#7d6348'); S.beam([-.8, 1.5, 0], [.8, 1.5, 0], .1, '#94784f'); for (const s of [-1, 1]) { const q = [[-1.05, 2.45, 0], [-1.05, 1.85, s * .8], [1.05, 1.85, s * .8], [1.05, 2.45, 0]]; s > 0 ? S.quad(q[0], q[1], q[2], q[3], '#8d5a44') : S.quad(q[3], q[2], q[1], q[0], '#8d5a44'); } },
    };
    function things(S) {
        PROPS.forEach(({ k, x, z, turn }, n) => { const make = PROP_BUILDERS[k]; if (!make) return; S.at(x, ground(x, z), z, turn, PROP_SCALE); make(S, n); });
    }
    /** Track on its bed: sleepers and two rails that follow the ground. */
    function railway(S, L) {
        for (let i = 1; i < L.length; i++) { const [ax, az] = L[i - 1], [bx, bz] = L[i], d = Math.hypot(bx - ax, bz - az), ux = (bx - ax) / d, uz = (bz - az) / d, N = Math.round(d / 3.2), P = (q, o, h) => { const f = q / N, x = mix(ax, bx, f) - uz * o, z = mix(az, bz, f) + ux * o; return [x, meshHeight(x, z) + h, z]; };
            for (let q = 0; q < N; q++) { const c = P(q + .5, 0, 0); if (nearRoad(c[0], c[2]) > 7) { S.at(c[0], c[1], c[2], Math.atan2(uz, ux)); S.box(-.5, -.3, -2.6, .5, .22, 2.6, '#5d4c3c', '#6d5a47'); S.at(0, 0, 0); } for (const o of [-1.5, 1.5]) S.quad(P(q, o - .16, .42), P(q, o + .16, .42), P(q + 1, o + .16, .42), P(q + 1, o - .16, .42), '#8b8780'); } }
    }

    function fences(S) {
        HOUSES.forEach(([x, z, w, l, t, , style = 'house'], n) => {
            if (style !== 'house' && style !== 'church' || riverD(x, z) < 40) return; const c = Math.cos(t), s = Math.sin(t), W = w + 8, L = l + 8, gap = n % 4, col = ['#b8a88a', '#8f7a5c', '#d5cdbb'][n % 3], loop = [[-W, -L], [W, -L], [W, L], [-W, L]];
            const ok = (X, Z) => X > 3 && Z > 3 && X < MW - 3 && Z < MH - 3 && rawKind(X, Z) === G.FIELD && nearHouse(X, Z) > 4 && nearRoad(X, Z) > 9 && nearTrench(X, Z) > 9 && nearProp(X, Z) > 1.5 && riverD(X, Z) > 27;
            for (let k = 0; k < 4; k++) { if (k === gap) continue; const a = loop[k], b = loop[(k + 1) % 4], len = Math.hypot(b[0] - a[0], b[1] - a[1]), N = Math.round(len / 3.2); for (let i = 0; i < N; i++) {
                if (hash(n * 7 + k, i) < .07) continue; const P = f => { const u = mix(a[0], b[0], f), v = mix(a[1], b[1], f); return [x + u * c - v * s, z + u * s + v * c]; }, p = P(i / N), q = P((i + 1) / N); if (!ok(...p) || !ok(...q)) continue;
                const y0 = ground(...p), y1 = ground(...q); S.at(0, 0, 0); S.box(p[0] - .17, y0 - .5, p[1] - .17, p[0] + .17, y0 + 1.75, p[1] + .17, col); S.beam([p[0], y0 + 1.35, p[1]], [q[0], y1 + 1.35, q[1]], .13, col); S.beam([p[0], y0 + .7, p[1]], [q[0], y1 + .7, q[1]], .13, col);
            } }
        });
    }
    function poles(S, wires) { // a power line beside the main road
        if (!MAP.road) return; let last = null; for (let z = -170; z < MH + 180; z += 52) {
            const x = mainX(z) + 15, y = meshHeight(x, z); if (z > 0 && z < MH && (BRIDGES.length && Math.abs(z - BRIDGES[0].z) < 34 || nearHouse(x, z) < 4 || nearProp(x, z) < 2 || nearDirt(x, z) < 8)) { continue; }
            const turn = Math.atan2(mainX(z - 1) - mainX(z + 1), 2); S.at(x, y, z, turn); S.box(-.24, -1, -.24, .24, 11, .24, '#7d6348'); S.box(-1.9, 9.7, -.16, 1.9, 10.05, .16, '#6d553d'); for (const u of [-1.7, 1.7]) S.box(u - .13, 10.05, -.13, u + .13, 10.5, .13, '#dfe5e2');
            const tips = [-1.7, 1.7].map(u => [x + u * Math.cos(turn), y + 10.45, z + u * Math.sin(turn)]);
            if (last) tips.forEach((b, i) => { const a = last[i], P = f => [mix(a[0], b[0], f), mix(a[1], b[1], f) - 5.6 * f * (1 - f), mix(a[2], b[2], f)]; for (let q = 0; q < 6; q++) wires.push(...P(q / 6), ...P((q + 1) / 6)); }); last = tips;
        }
    }
    function bridge(S, b, n) {
        const stone = '#a29c8e', main = !n, y = DECK_Y; S.at(b.x, 0, b.z);
        S.box(-8, y - .9, -36, 8, y - .03, 36, main ? '#a8a49a' : '#7a6046');
        if (main) { for (let q = -36; q < 36; q += 4) { S.quad([-6.4, y, q], [-6.4, y, q + 4], [6.4, y, q + 4], [6.4, y, q], '#85837f', .96 + hash(q, 3) * .08); if ((q / 4 | 0) % 2 === 0) S.quad([-.16, y + .02, q + .4], [-.16, y + .02, q + 3.4], [.16, y + .02, q + 3.4], [.16, y + .02, q + .4], '#d9d6cc'); } for (const s of [-1, 1]) S.box(s * 7.1 - .7, y - .05, -36, s * 7.1 + .7, y + .25, 36, '#bdb8ac'); }
        else for (let q = -36, i = 0; q < 36; q += 1.2, i++) S.quad([-7.6, y, q], [-7.6, y, q + 1.08], [7.6, y, q + 1.08], [7.6, y, q], i % 3 ? '#a58560' : '#957651', .86 + hash(i, n) * .26);
        for (const s of [-1, 1]) { const rail = main ? '#dcd8cd' : '#8a6b4b'; for (let q = -36; q <= 36; q += 4) S.box(s * 7.7 - .2, y - .3, q - .2, s * 7.7 + .2, y + 1.75, q + .2, rail); for (const h of main ? [1.65, .95] : [1.6, .85]) S.beam([s * 7.7, y + h, -36], [s * 7.7, y + h, 36], main ? .17 : .15, rail); }
        for (const q of [-20, -7, 7, 20]) main ? S.box(-7, -3, q - 1.2, 7, y - .8, q + 1.2, stone) : [-6, 0, 6].forEach(u => S.box(u - .5, -3, q - .5, u + .5, y - .8, q + .5, '#6b543d'));
        for (const s of [-1, 1]) { // ends: stone abutment and a short ramp that meets the bank
            const G1 = (u, q) => ground(b.x + u, b.z + q) + .1, col = main ? '#817f7b' : '#b0946a', R = [[36, u => y], [39, u => Math.max(y - .15, G1(u, s * 39))], [46, u => G1(u, s * 46) - .16]];
            S.box(-9, -1, s > 0 ? 34.5 : -36.6, 9, y - .06, s > 0 ? 36.6 : -34.5, stone); for (const u of [-8.4, 8.4]) S.box(u - .7, 0, s * 36.4 - .8, u + .7, y + 2.1, s * 36.4 + .8, stone, '#b9b3a4');
            for (let i = 0; i < 2; i++) { const [q0, h0] = R[i], [q1, h1] = R[i + 1], W = main ? 6.4 : 5.6, a = [-W, h0(-W), s * q0], c = [W, h0(W), s * q0], d = [W, h1(W), s * q1], e = [-W, h1(-W), s * q1]; s > 0 ? S.quad(a, e, d, c, col) : S.quad(c, d, e, a, col); for (const [p, q, k] of [[a, e, -1], [c, d, 1]]) { const o = 3.4 * k, P = [p[0] + o, G1(p[0] + o, p[2]) - 1.6, p[2]], Q = [q[0] + o, G1(q[0] + o, q[2]) - .5, q[2]]; k * s > 0 ? S.quad(p, q, Q, P, '#8f8a5a') : S.quad(q, p, P, Q, '#8f8a5a'); } }
        }
    }
    function trench(S, L, n) { // floor with boards, timber walls, earth banks both sides, sandbags on the lip
        const pts = []; let run = 0; for (let i = 1; i < L.length; i++) { const a = L[i - 1], b = L[i], d = Math.hypot(b[0] - a[0], b[1] - a[1]), N = Math.round(d / 2.5); for (let q = i > 1 ? 1 : 0; q <= N; q++) { const x = mix(a[0], b[0], q / N), z = mix(a[1], b[1], q / N), w = .7 * Math.sin((run + d * q / N) / 4.5); pts.push([x - (b[1] - a[1]) / d * w, z + (b[0] - a[0]) / d * w]); } run += d; }
        const row = pts.map((p, i) => { const a = pts[Math.max(0, i - 1)], b = pts[Math.min(pts.length - 1, i + 1)], d = Math.hypot(b[0] - a[0], b[1] - a[1]), nx = -(b[1] - a[1]) / d, nz = (b[0] - a[0]) / d, end = Math.min(1, Math.min(i, pts.length - 1 - i) / 2 + .15); return (o, h) => { const x = p[0] + nx * o, z = p[1] + nz * o; return [x, ground(x, z) + (h > .3 ? h * end : h), z]; }; });
        S.at(0, 0, 0); const jag = (i, s) => .8 + .4 * hash(i * 3 + s, n);
        for (let i = 1; i < row.length; i++) { const A = row[i - 1], B = row[i], strip = (o0, h0, o1, h1, col, k = 1) => S.quad(A(o0, h0), A(o1, h1), B(o1, h1), B(o0, h0), col, k);
            strip(-2.9, .14, 2.9, .14, '#55422f', .9 + hash(i, 1) * .15); if (i % 4) strip(-.85, .24, .85, .24, i % 2 ? '#94784f' : '#836943');
            for (const s of [-1, 1]) { const f = (o0, h0, o1, h1, c, k) => s > 0 ? strip(o0, h0, o1, h1, c, k) : strip(-o1, h1, -o0, h0, c, k), g = 1.7, j0 = jag(i, s); f(2.6, .1, 2.9, g, i % 2 ? '#7a5f41' : '#6b5338', 1); f(2.9, g, 4.6, g + .05, '#a58860', j0 * .2 + .82); f(4.6, g + .05, 7.4, -.15, '#8f7750', j0 * .2 + .8); }
            if ((i + n) % 3 === 0) for (const s of [-1, 1]) for (let q = 0; q < 2; q++) { const p = row[i](s * (3.4 + q * .1), 1.7); S.at(p[0], p[1], p[2], Math.atan2(B(0, 0)[2] - A(0, 0)[2], B(0, 0)[0] - A(0, 0)[0]) + hash(i, q) * .3); S.box(-1 + q * .5 - .5, -.2, -.45, .1 + q, .5 + q * .3, .45, '#c3b48c', '#d0c29b'); S.at(0, 0, 0); }
        }
        for (const [A, s] of [[row[0], 1], [row.at(-1), -1]]) { const a = A(-2.9, .1), b = A(2.9, .1), c = A(2.9, .55), d = A(-2.9, .55); s > 0 ? S.quad(b, a, d, c, '#8f7750') : S.quad(a, b, c, d, '#8f7750'); }
    }

    // ── TREES ── four kinds, each one small shape drawn many times
    function lump(S, x, y, z, r, tall, light, dark, seed) {
        const g = new T.IcosahedronGeometry(1, 0).attributes.position, a = new T.Color(light), b = new T.Color(dark), c = new T.Color();
        for (let i = 0; i < g.count; i++) { let X = g.getX(i), Y = g.getY(i), Z = g.getZ(i); const k = .84 + .32 * hash(X * 3.1 + seed, Y * 2.3 + Z * 5.7); X *= k; Y *= k; Z *= k; c.copy(b).lerp(a, smooth(-.8, .9, Y)); S.p.push(x + X * r, y + Y * r * tall, z + Z * r); S.c.push(c.r, c.g, c.b); }
    }
    function stick(S, r, h, col) { S.at(0, 0, 0); for (let i = 0; i < 4; i++) { const a = i / 4 * TAU, b = (i + 1) / 4 * TAU; S.quad([Math.cos(b) * r, -1, Math.sin(b) * r], [Math.cos(a) * r, -1, Math.sin(a) * r], [Math.cos(a) * r * .7, h, Math.sin(a) * r * .7], [Math.cos(b) * r * .7, h, Math.sin(b) * r * .7], col); } }
    function cone(S, y, r, h, light, dark, turn) { S.at(0, 0, 0); for (let i = 0; i < 7; i++) { const a = turn + i / 7 * TAU, b = turn + (i + 1) / 7 * TAU, k = i % 2 ? 1 : .86; S.tri([Math.cos(b) * r, y, Math.sin(b) * r], [Math.cos(a) * r, y, Math.sin(a) * r], [0, y + h, 0], i % 2 ? light : dark, k + .1); } }
    const TREES = [
        S => { stick(S, .5, 4, '#6b5039'); lump(S, 0, 5.4, 0, 3.7, .8, '#7ea045', '#486a30', 1); lump(S, 1.7, 6.9, .8, 2.3, .8, '#8fae50', '#55783a', 2); lump(S, -1.5, 6.5, -1.2, 2.2, .85, '#86a74a', '#4e7134', 3); }, // oak
        S => { stick(S, .42, 4, '#77604a'); lump(S, 0, 5.6, 0, 2.3, 1.45, '#6d9446', '#3f6431', 4); lump(S, .2, 8.4, .1, 1.5, 1.6, '#7ba24d', '#4b7237', 5); }, // poplar
        S => { stick(S, .32, 5, '#ddd8cb'); lump(S, .3, 5.8, .2, 2.7, .95, '#a3b957', '#6a8a3e', 6); lump(S, -.8, 7.7, -.4, 1.8, .95, '#b1c463', '#7b9a48', 7); }, // birch
        S => { stick(S, .4, 3, '#6a4a34'); cone(S, 1.8, 3.3, 3.8, '#4d7848', '#426b41', 0); cone(S, 4, 2.6, 3.5, '#578450', '#4a7547', .4); cone(S, 6.2, 1.8, 3.4, '#639059', '#54804e', .9); }, // pine
    ];
    function plant(scene, make, spots, material, bands) { // split into bands so off-screen trees cost nothing
        if (!spots.length) return; const S = new Shapes(); make(S); const geometry = S.geometry(), sets = Array.from({ length: bands }, () => []); for (const p of spots) sets[mid(p.z / MH * bands | 0, 0, bands - 1)].push(p);
        const o = new T.Object3D(), c = new T.Color(); for (const L of sets) { if (!L.length) continue; const m = new T.InstancedMesh(geometry, material, L.length); L.forEach((p, i) => { o.position.set(p.x, meshHeight(p.x, p.z) + (p.up || 0), p.z); o.rotation.set(p.tip || 0, p.turn, 0); o.scale.set(p.s * p.wide, p.s, p.s * p.wide); o.updateMatrix(); m.setMatrixAt(i, o.matrix); m.setColorAt(i, c.setRGB(p.tone * (p.warm || 1), p.tone, p.tone * .96)); }); m.castShadow = m.receiveShadow = true; m.computeBoundingSphere(); scene.add(m); }
    }
    function scatter(fields) {
        const rnd = maker(903), trees = [[], [], [], []], bushes = [], bales = [], taken = new Map(), key = (x, z) => (x / 20 | 0) + ',' + (z / 20 | 0);
        const free = (x, z, r) => { for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const p of taken.get(key(x + i * 20, z + j * 20)) || []) if (Math.hypot(p[0] - x, p[1] - z) < r) return false; return true; };
        const add = (list, x, z, s, more) => { const k = key(x, z); taken.set(k, [...(taken.get(k) || []), [x, z]]); list.push({ x, z, s, wide: .88 + rnd() * .26, turn: rnd() * TAU, tone: .86 + rnd() * .26, warm: .95 + rnd() * .16, ...more }); };
        const clearOf = (x, z, m) => x > 2 && z > 2 && x < MW - 2 && z < MH - 2 && nearHouse(x, z) > m && nearRoad(x, z) > 6 + m * .4 && nearTrench(x, z) > 8 && nearProp(x, z) > 2 && nearRails(x, z) > 7 && riverD(x, z) > 24;
        const onYard = (x, z) => LOOK.yards.some(([cx, cz, w, l, t]) => insideHouse(x, z, [cx, cz, w + 3, l + 3, t])) || HEAPS.some(([cx, cz, radius]) => Math.hypot(x - cx, z - cz) < radius * 1.1);
        WOODS.forEach((m, n) => { const pine = n % 5 === 1 || n % 5 === 4; // tighter at the rim so the shape reads, open inside so units show
            for (let i = 0; i < 2600; i++) { const a = rnd() * TAU, r = Math.sqrt(rnd()), x = m[0] + Math.cos(a) * m[2] * r * 1.2, z = m[1] + Math.sin(a) * m[3] * r * 1.2, v = inOval(x, z, m); if (v > .97 || rawKind(x, z) !== G.WOODS || !clearOf(x, z, 5) || !free(x, z, v > .72 ? 9 : 13.5)) continue; const q = rnd(); add(trees[pine ? q < .72 ? 3 : q < .88 ? 2 : 0 : q < .6 ? 0 : q < .88 ? 2 : 1], x, z, .85 + rnd() * .3); }
            for (let i = 0; i < 46; i++) { const a = rnd() * TAU, k = .93 + rnd() * .1, x = m[0] + Math.cos(a) * m[2] * k, z = m[1] + Math.sin(a) * m[3] * k; if (clearOf(x, z, 3) && free(x, z, 4.5)) add(bushes, x, z, .8 + rnd() * .7); }
            for (let i = 0; i < m[2] * m[3] / 160; i++) { const a = rnd() * TAU, k = Math.sqrt(rnd()) * .92, x = m[0] + Math.cos(a) * m[2] * k, z = m[1] + Math.sin(a) * m[3] * k; if (rawKind(x, z) === G.WOODS && clearOf(x, z, 4) && free(x, z, 5)) add(bushes, x, z, .4 + rnd() * .45, { tone: .8 + rnd() * .2 }); } });
        LINES.forEach((L, n) => { const [a, b] = L, d = Math.hypot(b[0] - a[0], b[1] - a[1]); for (let q = 3, i = 0; q < d - 2; q += 6.2, i++) { const o = (i % 2 ? 2.8 : -2.8) + rnd() - .5, x = mix(a[0], b[0], q / d) - (b[1] - a[1]) / d * o, z = mix(a[1], b[1], q / d) + (b[0] - a[0]) / d * o; if (clearOf(x, z, 4)) add(rnd() < .72 ? trees[n % 4 < 2 ? 1 : 0] : bushes, x, z, .85 + rnd() * .3); } });
        // riverside bushes, field-edge scrub, garden trees
        if (RIVERS) for (let x = 6; x < MW; x += 11) for (const s of [-1, 1]) { const X = x + rnd() * 8, z = riverZ(X) + s * (27 + rnd() * 13) / .87; if (rnd() < .5 && clearOf(X, z, 4) && BRIDGES.every(b => Math.abs(b.x - X) > 16)) add(bushes, X, z, .6 + rnd() * .8, { tone: 1 + rnd() * .15 }); }
        fields.forEach(f => f.p.forEach((a, i) => { const b = f.p[(i + 1) % f.p.length], d = Math.hypot(b[0] - a[0], b[1] - a[1]); if (rnd() < .8) return; for (let q = 6; q < d; q += 9 + rnd() * 22) { const x = mix(a[0], b[0], q / d), z = mix(a[1], b[1], q / d); if ((x < splitX(z)) === !!f.east || (z < splitZ(x)) === !!f.south || onYard(x, z)) continue; if (clearOf(x, z, 6) && free(x, z, 6) && rawKind(x, z) === G.FIELD) add(bushes, x, z, .55 + rnd() * .6); } }));
        HOUSES.forEach(([x, z, w, l, , , style = 'house']) => { if (!isGreen(style)) return; const many = isHome(style) ? 5 : 16; for (let i = 0; i < many; i++) { const a = rnd() * TAU, r = isHome(style) ? Math.max(w, l) + 6 + rnd() * 8 : Math.min(w, l) + 6 + rnd() * Math.max(w, l), X = x + Math.cos(a) * r, Z = z + Math.sin(a) * r; if (clearOf(X, Z, 3.2) && rawKind(X, Z) === G.FIELD && free(X, Z, 7)) isHome(style) ? add(rnd() < .4 ? trees[2] : bushes, X, Z, .5 + rnd() * .22) : add(rnd() < .7 ? trees[rnd() < .5 ? 2 : 0] : bushes, X, Z, .62 + rnd() * .3); } });
        for (const f of fields) if (f.kind === 'stubble') { const c = Math.cos(f.A), s = Math.sin(f.A), p = shrink(f.p, 9); if (p.length < 3) continue; for (let u = -120; u <= 120; u += 27) for (let v = -90; v <= 90; v += 24) { const x = f.mid[0] + c * u - s * v + rnd() * 7, z = f.mid[1] + s * u + c * v + rnd() * 7; if (rnd() < .3 || shrink([...p, [x, z]], 0).length < 0) continue; let inside = true; for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length], side = (b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0]), ref = (b[0] - a[0]) * (f.mid[1] - a[1]) - (b[1] - a[1]) * (f.mid[0] - a[0]); if (side * ref < 0) inside = false; } if (!inside || (x < splitX(z)) === !!f.east || (z < splitZ(x)) === !!f.south || onYard(x, z) || !clearOf(x, z, 14) || riverD(x, z) < 58 || rawKind(x, z) !== G.FIELD) continue; add(bales, x, z, 1, { turn: -f.A + (rnd() - .5) * .5, wide: 1, tone: .95 + rnd() * .1, warm: 1 }); } }
        return { trees, bushes, bales };
    }

    // ── GROUND MESHES ──
    function groundGeometry(xs, zs, skip) {
        const nx = xs.length, nz = zs.length, P = new Float32Array(nx * nz * 3), N = new Float32Array(nx * nz * 3), I = [];
        for (let j = 0, k = 0; j < nz; j++) for (let i = 0; i < nx; i++, k += 3) { const x = xs[i], z = zs[j], hx = (rawHeight(x - 4, z) - rawHeight(x + 4, z)) / 8, hz = (rawHeight(x, z - 4) - rawHeight(x, z + 4)) / 8, L = Math.hypot(hx, 1, hz); P[k] = x; P[k + 1] = meshHeight(x, z); P[k + 2] = z; N[k] = hx / L; N[k + 1] = 1 / L; N[k + 2] = hz / L; }
        for (let j = 0; j < nz - 1; j++) for (let i = 0; i < nx - 1; i++) { if (skip && skip(xs[i], zs[j])) continue; const a = j * nx + i, b = a + nx; I.push(a, b, a + 1, a + 1, b, b + 1); }
        const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(P, 3)); g.setAttribute('normal', new T.BufferAttribute(N, 3)); g.setIndex(I); return g;
    }
    const steps = (a, b, d) => Array.from({ length: Math.round((b - a) / d) + 1 }, (_, i) => a + i * d);

    let noise = null; // shared by all maps

    /** Draws the map in play. */
    function build(scene, quality) {
        prepare(); noise ||= noiseTexture();
        const time = { value: 0 }, low = quality < 1, group = new T.Group(); group.name = 'terrain'; scene.add(group);
        const fields = makeFields(), blank = dataTexture(new Uint8Array([255]), 1, 1, T.RedFormat), none = dataTexture(new Uint8Array([0]), 1, 1, T.RedFormat);
        const sw = low ? 500 : 1000, sh = sw * MH / MW, scarData = new Uint8Array(sw * sh), scarMap = dataTexture(scarData, sw, sh, T.RedFormat);
        const shared = { uNoise: { value: noise }, uFogA: { value: blank }, uFogB: { value: blank }, uReach: { value: none }, uScar: { value: scarMap }, uMap: { value: new T.Vector2(MW, MH) }, uGoal: { value: new T.Vector3(MAP.goal.x, MAP.goal.z, MAP.goal.r) }, uFogMix: { value: 1 }, uFogOn: { value: 0 }, uReachOn: { value: 0 } };
        const box = { x: 0, z: 0, w: MW, h: MH }, mapScale = (low ? 1024 : 2048) / MW, rowScale = low ? .75 : 1.024;

        // the playable ground, and the plain land around it that shares its edge exactly
        const xs = steps(0, MW, low ? 10 : CELL), zs = steps(0, MH, CELL), far = [15, 40, 80, 140, 230, 360, 540, 800], ring = (L, end) => [...far.map(v => -v).reverse(), ...L, ...far.map(v => end + v)];
        const inside = { uPaint: { value: paint(fields, box, mapScale, 'colour') }, uRows: { value: paint(fields, { x: -SPILL, z: -SPILL, w: MW + SPILL * 2, h: MH + SPILL * 2 }, rowScale, 'rows') }, uDist: { value: distanceTexture() }, uBox: { value: new T.Vector4(0, 0, MW, MH) } };
        const earth = new T.Mesh(groundGeometry(xs, zs), dress(new T.MeshLambertMaterial(), shared, { reach: 1, colour: GROUND, extra: inside, key: 'ground' })); earth.receiveShadow = true; earth.name = 'ground'; group.add(earth);
        const outside = { ...inside, uPaint: { value: paint(fields, OUT, (low ? 768 : 1280) / OUT.w, 'far') }, uBox: { value: new T.Vector4(OUT.x, OUT.z, OUT.w, OUT.h) } };
        const plain = new T.Mesh(groundGeometry(ring(xs, MW), ring(zs, MH), (x, z) => x >= 0 && z >= 0 && x < MW && z < MH), dress(new T.MeshLambertMaterial(), shared, { colour: GROUND, extra: outside, defs: '#define OUTSIDE\n', key: 'outside' })); plain.receiveShadow = true; group.add(plain);

        // water
        if (RIVERS) {
        const W = { p: [], n: [], d: [], i: [] }; for (let x = OUT.x, k = 0; x <= OUT.x + OUT.w; x += 10, k += 2) { for (const s of [-1, 1]) { W.p.push(x, WATER_Y, riverZ(x) + s * 25); W.n.push(0, 1, 0); W.d.push(s * 25 * .87); } if (k) W.i.push(k - 2, k - 1, k, k, k - 1, k + 1); }
        const wg = new T.BufferGeometry(); wg.setAttribute('position', new T.Float32BufferAttribute(W.p, 3)); wg.setAttribute('normal', new T.Float32BufferAttribute(W.n, 3)); wg.setAttribute('across', new T.Float32BufferAttribute(W.d, 1)); wg.setIndex(W.i);
        const wm = dress(new T.MeshLambertMaterial({ transparent: true, depthWrite: false }), shared, { reach: 1, colour: WATER, extra: { uTime: time }, defs: '#define OUTSIDE\nvarying float vWaterD;\n', key: 'water' }), first = wm.onBeforeCompile;
        wm.onBeforeCompile = s => { first(s); s.vertexShader = 'attribute float across; varying float vWaterD;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\nvWaterD = across;'); };
        const water = new T.Mesh(wg, wm); water.receiveShadow = true; water.renderOrder = -1; group.add(water); }

        // bridges and trenches carry the reach tint; houses, fences and poles only the fog
        const solid = (S, reach, key) => { const m = new T.Mesh(S.geometry(), dress(new T.MeshLambertMaterial({ vertexColors: true }), shared, { reach, key, defs: '#define OUTSIDE\n' })); m.castShadow = m.receiveShadow = true; group.add(m); return m; };
        const decks = new Shapes(); BRIDGES.forEach((b, n) => bridge(decks, b, n)); TRENCHES.forEach((L, n) => trench(decks, L, n)); solid(decks, 1, 'decks');
        const built = new Shapes(), wires = []; HOUSES.forEach((h, n) => building(built, h, n)); things(built); LOOK.rails.forEach(L => railway(built, L)); fences(built); poles(built, wires); solid(built, 0, 'built');
        const lines = new T.BufferGeometry(); lines.setAttribute('position', new T.Float32BufferAttribute(wires, 3)); group.add(new T.LineSegments(lines, new T.LineBasicMaterial({ color: '#2f2f2c', transparent: true, opacity: .4 })));

        // plants
        const leaf = dress(new T.MeshLambertMaterial({ vertexColors: true, color: new T.Color(...LOOK.leaves) }), shared, { key: 'leaf' }), straw = dress(new T.MeshLambertMaterial({ vertexColors: true }), shared, { key: 'leaf' }), { trees, bushes, bales } = scatter(fields);
        trees.forEach((L, k) => plant(group, TREES[k], L, leaf, 4)); plant(group, S => { lump(S, 0, .9, 0, 1.8, .75, '#8fab52', '#5a7a3c', 8); lump(S, 1.3, .7, .7, 1.2, .8, '#9ab45c', '#64843f', 9); }, bushes, leaf, 2);
        plant(group, S => { const R = 1.5, H = 1.3; S.at(0, 0, 0); for (let i = 0; i < 9; i++) { const a = i / 9 * TAU, b = (i + 1) / 9 * TAU, p = (t, x) => [x, R + Math.sin(t) * R, Math.cos(t) * R]; S.quad(p(a, -H), p(a, H), p(b, H), p(b, -H), i % 2 ? '#d9bb6a' : '#cdae5d'); S.tri(p(b, H), p(a, H), [H, R, 0], '#e6cd87'); S.tri(p(a, -H), p(b, -H), [-H, R, 0], '#e6cd87'); } }, bales, straw, 1);

        // ── WHAT THE GAME CALLS ──
        let last = null, fogA = null, fogB = null, reachMap = null, fade = 1, wantReach = 0;
        const blur = (src, w, h) => { const a = new Float32Array(w * h), out = new Uint8Array(w * h); for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) { const k = j * w + i; a[k] = (src[i ? k - 1 : k] + src[k] * 2 + src[i < w - 1 ? k + 1 : k]) / 4; } for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) { const k = j * w + i; out[k] = (a[j ? k - w : k] + a[k] * 2 + a[j < h - 1 ? k + w : k]) / 4 + .5; } return out; };
        const load = (old, data, w, h) => { if (old && old.image.width === w && old.image.height === h) { old.image.data.set(data); old.needsUpdate = true; return old; } if (old) old.dispose(); return dataTexture(data, w, h, T.RedFormat); };
        return {
            // The river only drifts while frames are being drawn; it never asks for frames itself, so the phone can rest.
            update(t) {
                const dt = last === null ? 0 : mid(t - last, 0, .05); last = t; time.value += dt; let busy = false;
                if (fade < 1) { fade = Math.min(1, fade + dt / .45); shared.uFogMix.value = fade; busy = true; }
                const r = shared.uReachOn; if (r.value !== wantReach) { r.value = wantReach ? Math.min(1, r.value + dt / .16) : 0; busy = true; }
                return busy;
            },
            setFog(grid, w, h) {
                const next = blur(blur(grid, w, h), w, h), old = fogB && fogB.image;
                if (old && old.width === w && old.height === h) { const now = new Uint8Array(next.length), a = fogA.image.data, b = old.data; for (let i = 0; i < now.length; i++) now[i] = a[i] + (b[i] - a[i]) * fade; fogA = load(fogA, now, w, h); fogB = load(fogB, next, w, h); fade = 0; }
                else { fogA = load(fogA, next.slice(), w, h); fogB = load(fogB, next, w, h); fade = 1; }
                shared.uFogA.value = fogA; shared.uFogB.value = fogB; shared.uFogMix.value = fade; shared.uFogOn.value = 1;
            },
            setGoal({ x, z, r }) { shared.uGoal.value.set(x, z, r); },
            setReach(F) {
                if (!F) { wantReach = 0; return; } const m = new Uint8Array(GX * GZ); for (let c = 0; c < m.length; c++) m[c] = F.cost[c] <= F.limit ? 255 : 0;
                reachMap = load(reachMap, blur(m, GX, GZ), GX, GZ); shared.uReach.value = reachMap; wantReach = 1; shared.uReachOn.value = Math.min(shared.uReachOn.value, .3);
            },
            addScar(x, z, r) { // stored as a cone of darkness; the shader gives it a ragged edge
                const k = sw / MW, R = Math.max(r * 1.45, 2.5) * k, cx = x * k - .5, cz = z * k - .5;
                for (let j = Math.max(0, Math.floor(cz - R)); j <= Math.min(sh - 1, cz + R); j++) for (let i = Math.max(0, Math.floor(cx - R)); i <= Math.min(sw - 1, cx + R); i++) { const v = 255 * (1 - Math.hypot(i - cx, j - cz) / R), q = j * sw + i; if (v > scarData[q]) scarData[q] = v; }
                scarMap.needsUpdate = true;
            },
            clearScars() { scarData.fill(0); scarMap.needsUpdate = true; for (const p of PROPS) if (p.k === 'crater') this.addScar(p.x, p.z, PROP_KINDS.crater.l * PROP_SCALE * .72); }, // for a new battle; the map's own craters stay
            dispose() {
                scene.remove(group);
                group.traverse(part => { part.geometry?.dispose(); part.material?.dispose(); if (part.isInstancedMesh) part.dispose(); });
                for (const t of [blank, none, scarMap, fogA, fogB, reachMap, inside.uPaint.value, inside.uRows.value, inside.uDist.value, outside.uPaint.value]) t?.dispose();
            },
        };
    }

    /**
     * The battlefield for the whole time the page is open. show() draws the map in play (see useMap); everything else
     * goes to the one that is up.
     */
    function create(scene, { quality = 1 } = {}) {
        let shown = null, id = null;
        return {
            isShown: map => map === id,
            get isEmpty() { return id === null; }, // nothing drawn yet, while the page is still opening
            show() { if (MAP.id === id) return; shown?.dispose(); shown = build(scene, quality); shown.clearScars(); id = MAP.id; },
            update: seconds => shown ? shown.update(seconds) : false,
            setFog: (...grid) => shown.setFog(...grid), setGoal: goal => shown.setGoal(goal), setReach: field => shown.setReach(field),
            addScar: (x, z, radius) => shown.addScar(x, z, radius), clearScars: () => shown?.clearScars(),
        };
    }
    /** Where the fields, trees, bushes and bales of the map in play are, for the PC version. */
    function layout() {
        prepare();
        const fields = makeFields();
        return { fields, ...scatter(fields) };
    }
    return { create, layout };
})();
