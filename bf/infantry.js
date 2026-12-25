// Kombat-War 3D: infantry squads.
// Each soldier is one skinned mesh (one draw call) on a 13-bone skeleton. All soldiers share one material,
// and soldiers with the same role share one geometry. Hands follow the weapon with two-bone arm solving,
// so a pose only has to say where the weapon is. Built at real size, looking towards -z, feet at y = 0.
const Infantry = (() => {
    const V3 = THREE.Vector3;

    // ---------------------------------------------------------------- look
    const LOOK = {
        UA: { vest: 0x66683f, pouch: 0x7d7a4d, pack: 0x86805a, helmet: 0xe9ecd8, pads: 0x5c5f3c, boot: 0x7a6242, glove: 0x4c4a35, band: 0x3b86e0,
              camo: ['#98a070', '#7b8854', '#b7ad83', '#5c6a40'] },
        RU: { vest: 0x434a37, pouch: 0x565d49, pack: 0x525744, helmet: 0xd8dccb, pads: 0x33382c, boot: 0x2b2a27, glove: 0x262723, band: 0xd8483c,
              camo: ['#717661', '#5b614d', '#828674', '#474d3f'] },
    };
    const SKIN = 0xd9a985, STEEL = 0x2f3233, WOOD = 0x8a5a34, OUTLINE = 0x14170f;
    const RIM = .026;                       // outline thickness in metres

    // One small texture: UA camouflage, RU camouflage, then plain white for parts coloured by their vertices.
    const TW = 128, TH = 64, PANEL = 48, WHITE_U = 112 / TW, WHITE_V = .5;
    const CAMO_X = { UA: 0, RU: PANEL };
    let seed = 7;
    const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;

    function camoTexture() {
        const px = new Uint8Array(TW * TH * 4).fill(255), c = new THREE.Color();
        const rgb = hex => { c.set(hex).convertLinearToSRGB(); return [c.r * 255, c.g * 255, c.b * 255]; };
        for (const side of ['UA', 'RU']) {
            const cols = LOOK[side].camo.map(rgb), x0 = CAMO_X[side];
            const put = (x, y, w, h, col) => {
                for (let j = y; j < y + h; j++) for (let i = x; i < x + w; i++) {
                    if (i < 0 || i >= PANEL) continue;
                    px.set(col, (((j + TH) % TH) * TW + x0 + i) * 4);
                }
            };
            put(0, 0, PANEL, TH, cols[0]);
            // Blotches made of small blocks: square and scattered for UA, longer and calmer for RU.
            const cell = 2;
            for (let n = 0; n < 78; n++) {
                const col = cols[1 + n % 3], bx = rnd() * PANEL | 0, by = rnd() * TH | 0, k = side === 'UA' ? 7 : 5;
                for (let q = 0; q < k; q++) {
                    const w = side === 'UA' ? cell * (1 + rnd() * 2 | 0) : cell * (2 + rnd() * 3 | 0);
                    put(bx + ((rnd() * 5 | 0) - 2) * cell, by + ((rnd() * 4 | 0) - 2) * cell, w, cell, col);
                }
            }
        }
        const tex = new THREE.DataTexture(px, TW, TH);
        tex.colorSpace = THREE.SRGBColorSpace;
        tex.magFilter = THREE.NearestFilter;
        tex.minFilter = THREE.LinearMipmapLinearFilter;
        tex.generateMipmaps = true;
        tex.needsUpdate = true;
        return tex;
    }

    // ---------------------------------------------------------------- geometry
    const HIPS = 0, TORSO = 1, HEAD = 2, UARM_L = 3, FARM_L = 4, UARM_R = 5, FARM_R = 6, THIGH_L = 7, SHIN_L = 8, THIGH_R = 9, SHIN_R = 10, GUN = 11, TUBE = 12, BONES = 13;
    const UPPER = .29, FORE = .29, THIGH = .44, SHIN = .48;       // limb lengths, shin includes the boot
    const HIP_DROP = .03, SHOULDER_X = .235, SHOULDER_Y = .45;

    // Collects parts in the space of the bone they hang on.
    class Builder {
        constructor(side) { this.side = side; this.pos = []; this.nor = []; this.col = []; this.uv = []; this.skin = []; this.rim = { pos: [], nor: [], skin: [] }; }

        // A closed shape through stacked rings [y, halfWidth, halfDepth, centreX, centreZ] with cut corners.
        // o: { at, rot, cut, camo, rim }
        loft(bone, rings, color, o = {}) {
            const cut = o.cut ?? .35, m = new THREE.Matrix4();
            m.makeRotationFromEuler(new THREE.Euler(...(o.rot || [0, 0, 0]), 'ZYX')).setPosition(...(o.at || [0, 0, 0]));
            const R = rings.map(([y, w, d, cx = 0, cz = 0]) => {
                const c = cut * Math.min(w, d);
                return [[w, d - c], [w, c - d], [w - c, -d], [c - w, -d], [-w, c - d], [-w, d - c], [c - w, d], [w - c, d]]
                    .map(([x, z]) => new V3(x + cx, y, z + cz).applyMatrix4(m));
            });
            const tris = [], last = R.length - 1;
            for (let r = 0; r < last; r++) for (let i = 0; i < 8; i++) {
                const j = (i + 1) % 8, a = R[r], b = R[r + 1];
                tris.push([a[i], a[j], b[j]], [a[i], b[j], b[i]]);
            }
            for (let i = 1; i < 7; i++) tris.push([R[last][0], R[last][i], R[last][i + 1]], [R[0][0], R[0][i + 1], R[0][i]]);
            this.add(bone, tris, color, o);
        }
        // Box from sizes, centred on `at`.
        box(bone, w, h, d, color, o = {}) { this.loft(bone, [[-h / 2, w / 2, d / 2], [h / 2, w / 2, d / 2]], color, { cut: .18, ...o }); }
        // Rod along z from z0 (back) to z1 (front), radius r0 to r1.
        rod(bone, x, y, z0, z1, r0, r1, color, o = {}) {
            this.loft(bone, [[0, r0, r0], [Math.abs(z1 - z0), r1, r1]], color, { cut: .58, at: [x, y, z0], rot: [z1 < z0 ? -Math.PI / 2 : Math.PI / 2, 0, 0], ...o });
        }

        add(bone, tris, color, o) {
            const c = new THREE.Color(color), e1 = new V3(), e2 = new V3(), n = new V3();
            const ox = 4 + rnd() * 8, oy = 16 + rnd() * 30, texel = 38;       // texels per metre
            const smooth = new Map(), key = p => `${p.x.toFixed(4)},${p.y.toFixed(4)},${p.z.toFixed(4)}`;
            const faces = [];
            for (const t of tris) {
                n.crossVectors(e1.subVectors(t[1], t[0]), e2.subVectors(t[2], t[0]));
                if (n.lengthSq() < 1e-14) continue;
                n.normalize();
                faces.push(t);
                const ax = Math.abs(n.x), ay = Math.abs(n.y), az = Math.abs(n.z);
                for (const p of t) {
                    this.pos.push(p.x, p.y, p.z); this.nor.push(n.x, n.y, n.z); this.col.push(c.r, c.g, c.b); this.skin.push(bone);
                    if (o.camo) {
                        const u = ax > ay && ax > az ? p.z : p.x, v = ay > ax && ay > az ? p.z : p.y;
                        const tx = Math.min(PANEL - 3, Math.max(3, ox + (u + .4) * texel)), ty = oy + v * texel;
                        this.uv.push((CAMO_X[this.side] + tx) / TW, ty / TH);
                    } else this.uv.push(WHITE_U, WHITE_V);
                    const k = key(p);
                    if (!smooth.has(k)) smooth.set(k, new V3());
                    smooth.get(k).add(n);
                }
            }
            if (o.rim === 0) return;
            // Outline: the same shape pushed outwards and turned inside out, in the same draw call.
            const rim = o.rim || RIM;
            for (const v of smooth.values()) v.normalize();
            for (const t of faces) for (const p of [t[0], t[2], t[1]]) {
                const s = smooth.get(key(p));
                this.rim.pos.push(p.x + s.x * rim, p.y + s.y * rim, p.z + s.z * rim);
                this.rim.nor.push(0, 1, 0);
                this.rim.skin.push(bone);
            }
        }

        finish() {
            const g = new THREE.BufferGeometry(), c = new THREE.Color(OUTLINE), n = this.rim.skin.length;
            const pos = this.pos.concat(this.rim.pos), nor = this.nor.concat(this.rim.nor), skin = this.skin.concat(this.rim.skin);
            const col = this.col.slice(), uv = this.uv.slice();
            for (let i = 0; i < n; i++) { col.push(c.r, c.g, c.b); uv.push(WHITE_U, WHITE_V); }
            const idx = new Uint8Array(skin.length * 4), w = new Float32Array(skin.length * 4);
            skin.forEach((b, i) => { idx[i * 4] = b; w[i * 4] = 1; });
            g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
            g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
            g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
            g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
            g.setAttribute('skinIndex', new THREE.BufferAttribute(idx, 4));
            g.setAttribute('skinWeight', new THREE.BufferAttribute(w, 4));
            return g;
        }
    }

    // Weapons: origin at the pistol grip, barrel towards -z. `fore` is where the left hand holds.
    // Slightly thicker than life so they still read on a phone.
    const WEAPONS = {
        rifle: { muzzle: [0, .055, -.58], fore: [0, .02, -.27] },
        mg: { muzzle: [0, .06, -.80], fore: [0, .0, -.25] },
        nlaw: { muzzle: [0, .15, -.52], fore: [0, .03, -.2] },
        rpg: { muzzle: [0, .13, -.72], fore: [0, .03, -.17] },
        verba: { muzzle: [0, .15, -.95], fore: [0, .03, -.24] },
    };
    const buildWeapon = {
        rifle(b, side) {
            const furniture = side === 'UA' ? WOOD : 0x23262a;            // AK-74 wood, AK-12 black
            b.box(GUN, .055, .09, .3, STEEL, { at: [0, .045, -.06] });
            b.box(GUN, .062, .07, .2, furniture, { at: [0, .045, -.3] });
            b.rod(GUN, 0, .055, -.38, -.58, .017, .017, STEEL);
            b.box(GUN, .05, .085, .24, furniture, { at: [0, .025, .2], rot: [.12, 0, 0] });
            b.box(GUN, .04, .2, .075, side === 'UA' ? 0x5a3424 : STEEL, { at: [0, -.09, -.13], rot: [.3, 0, 0] });
            if (side === 'RU') b.box(GUN, .045, .06, .1, 0x17191b, { at: [0, .125, -.05] });
        },
        mg(b, side) {
            const furniture = side === 'UA' ? WOOD : 0x1f2225;            // PKM wood, PKP black
            b.box(GUN, .08, .12, .4, STEEL, { at: [0, .05, -.1] });
            b.rod(GUN, 0, .06, -.28, -.80, side === 'RU' ? .034 : .024, .022, STEEL);
            b.box(GUN, .055, .12, .26, furniture, { at: [0, .02, .23] });
            b.box(GUN, .15, .15, .19, side === 'UA' ? 0x5d6540 : 0x3c4232, { at: [.03, -.09, -.14] });       // ammunition box
            b.box(GUN, .02, .2, .025, STEEL, { at: [-.05, -.03, -.62], rot: [.35, 0, -.3] });               // bipod
            b.box(GUN, .02, .2, .025, STEEL, { at: [.05, -.03, -.62], rot: [.35, 0, .3] });
        },
        nlaw(b) {
            const green = 0x6d7748, dark = 0x2c3127;
            b.rod(TUBE, 0, .15, .48, -.48, .078, .078, green);
            b.rod(TUBE, 0, .15, .52, .38, .108, .108, dark);
            b.rod(TUBE, 0, .15, -.36, -.52, .108, .108, dark);
            b.box(TUBE, .11, .13, .24, dark, { at: [-.07, .1, -.09] });       // sight unit and grip
            b.box(TUBE, .045, .13, .05, dark, { at: [0, 0, 0] });
        },
        verba(b) {
            const green = 0x5f6a4a, dark = 0x2a2e29;
            b.rod(TUBE, 0, .15, .55, -.85, .05, .05, green);
            b.rod(TUBE, 0, .15, -.78, -.95, .072, .072, dark);
            b.rod(TUBE, 0, .15, .6, .5, .066, .066, dark);
            b.box(TUBE, .07, .15, .3, dark, { at: [0, .05, -.18] });          // grip stock and sight
            b.rod(TUBE, 0, .07, -.32, -.46, .055, .055, 0xb9a45a);            // battery
            b.box(TUBE, .05, .07, .12, dark, { at: [-.07, .22, -.25] });
        },
        rpg(b) {
            const metal = 0x42463c, green = 0x68734a;
            b.rod(TUBE, 0, .13, .42, -.36, .034, .034, metal);
            b.rod(TUBE, 0, .13, .42, .58, .036, .075, metal);
            b.rod(TUBE, 0, .13, .22, -.14, .056, .056, WOOD);
            b.box(TUBE, .04, .13, .05, WOOD, { at: [0, .02, 0] });
            b.loft(TUBE, [[0, .035, .035], [.1, .04, .04], [.17, .085, .085], [.25, .085, .085], [.42, .02, .02]], green, { cut: .58, at: [0, .13, -.34], rot: [-Math.PI / 2, 0, 0] });
        },
    };

    // In the order of JOBS in core/crews.js, so that each figure is the person with that name.
    const TEAMS = {
        squad: ['leader', 'at', 'mg', 'rifle', 'rifle', 'rifle'],
        stugna: ['leader', 'rifle', 'rifle'], kornet: ['leader', 'rifle', 'rifle'], verba: ['verba', 'leader'], pilot: ['pilot', 'leader'],
    };

    function buildSoldier(side, role) {
        const b = new Builder(side), L = LOOK[side], camo = { camo: 1 }, W = 0xffffff;
        // Pelvis, belt and torso
        b.loft(HIPS, [[-.12, .15, .115], [-.02, .185, .135], [.1, .175, .125]], W, camo);
        b.loft(HIPS, [[.05, .19, .14], [.11, .19, .14]], L.pads);
        b.loft(TORSO, [[.02, .165, .115], [.2, .19, .13], [.4, .235, .135], [.5, .19, .11], [.55, .085, .08]], W, camo);
        // Plate carrier with pouches
        b.loft(TORSO, [[.08, .2, .165], [.36, .215, .17], [.47, .17, .14]], L.vest);
        for (const x of [-.115, 0, .115]) b.box(TORSO, .095, .15, .07, L.pouch, { at: [x, .15, -.185], rim: 0 });
        b.box(TORSO, .07, .16, .1, L.pouch, { at: [.215, .16, 0], rim: 0 });
        // Head and helmet: a little oversized so the head reads from above
        b.loft(HEAD, [[-.04, .06, .06], [.04, .068, .07]], SKIN, { rim: 0 });
        b.loft(HEAD, [[.02, .06, .07, 0, -.02], [.08, .09, .105, 0, -.01], [.2, .095, .11, 0, -.01]], SKIN, { rim: .015 });
        b.loft(HEAD, [[.115, .152, .155, 0, .025], [.17, .16, .178, 0, .012], [.25, .152, .17, 0, .005], [.315, .11, .125], [.345, .05, .06]], L.helmet, { camo: 1, cut: .5 });
        b.loft(HEAD, [[.135, .164, .172, 0, .02], [.185, .166, .184, 0, .012]], L.band, { cut: .5, rim: 0 });    // helmet tape, seen from above
        b.box(HEAD, .2, .05, .06, 0x23272a, { at: [0, .245, -.165], rim: 0 });              // goggles on the brim
        b.box(HEAD, .05, .1, .1, L.pads, { at: [-.155, .11, .01], rim: 0 });
        b.box(HEAD, .05, .1, .1, L.pads, { at: [.155, .11, .01], rim: 0 });
        // Arms: straight down from the joint, hands at the end
        for (const [up, low] of [[UARM_L, FARM_L], [UARM_R, FARM_R]]) {
            b.loft(up, [[-UPPER - .02, .055, .06], [-.12, .072, .078], [.02, .085, .09], [.075, .05, .055]], W, camo);
            b.loft(up, [[-.2, .076, .081], [-.13, .083, .088]], L.band, { rim: 0 });         // coloured recognition tape
            b.loft(low, [[-FORE + .06, .042, .045], [-.1, .056, .06], [.03, .06, .062]], W, camo);
            b.loft(low, [[-FORE - .045, .035, .045], [-FORE + .07, .046, .054]], L.glove);
        }
        // Legs and boots
        for (const [th, sh] of [[THIGH_L, SHIN_L], [THIGH_R, SHIN_R]]) {
            b.loft(th, [[-THIGH - .02, .07, .075], [-.2, .092, .1], [.04, .1, .11]], W, camo);
            b.loft(sh, [[-.36, .056, .062], [-.18, .075, .082, 0, .012], [.03, .072, .076]], W, camo);
            b.box(sh, .12, .15, .05, L.pads, { at: [0, .0, -.085], rim: 0 });                 // knee pad
            b.loft(sh, [[-SHIN, .066, .145, 0, -.045], [-SHIN + .07, .064, .13, 0, -.035], [-SHIN + .1, .06, .075, 0, .005], [-.3, .064, .07]], L.boot);
        }
        // Pack by role
        if (role === 'rifle') {
            b.loft(TORSO, [[.05, .15, .085], [.32, .165, .1], [.45, .13, .07]], L.pack, { at: [0, 0, .24] });
            b.box(TORSO, .22, .13, .06, L.pouch, { at: [0, .16, .35], rim: .015 });
        } else if (role === 'leader') {
            b.box(TORSO, .2, .28, .12, L.pads, { at: [-.03, .28, .22] });                       // radio
            b.loft(TORSO, [[0, .012, .012], [.55, .006, .006]], 0x1d1f1c, { at: [-.1, .4, .25], rot: [.25, 0, 0], rim: .008 });
            b.box(TORSO, .12, .12, .1, L.pouch, { at: [.12, .12, .21], rim: .015 });
        } else if (role === 'mg') {
            b.loft(TORSO, [[.02, .17, .1], [.34, .185, .115], [.46, .14, .08]], L.pack, { at: [0, 0, .25] });
            b.box(TORSO, .16, .2, .1, L.pouch, { at: [.24, .06, .15], rim: .018 });             // spare belts
        } else if (role === 'pilot') {
            b.box(HEAD, .27, .13, .13, 0x15181a, { at: [0, .1, -.16], rim: .02 });              // video goggles over the eyes
            b.loft(TORSO, [[0, .02, .02], [.62, .012, .012]], 0x1d1f1c, { at: [.13, .34, .24], rim: .01 });       // antenna
            b.box(TORSO, .3, .34, .13, L.pack, { at: [0, .2, .23] });                           // the next drone rides on the pack
            for (const slant of [.8, -.8]) b.box(TORSO, .66, .05, .05, 0x202325, { at: [0, .26, .33], rot: [0, 0, slant], rim: .012 });
            for (const x of [-.23, .23]) for (const y of [.03, .49]) b.box(TORSO, .15, .15, .02, 0x3a4144, { at: [x, y, .35], rot: [0, 0, .8], rim: .01 });
        } else {
            b.box(TORSO, .26, .24, .09, L.pack, { at: [0, .24, .2] });                          // thin pack, the tube hangs on it
            if (side === 'RU' && role === 'at') for (const x of [-.09, .09]) {                                    // spare rockets
                b.loft(TORSO, [[0, .03, .03], [.22, .03, .03], [.3, .055, .055], [.36, .055, .055], [.47, .014, .014]], 0x68734a, { cut: .58, at: [x, .12, .24], rim: .015 });
            }
        }
        const gun = role === 'mg' ? 'mg' : 'rifle', tube = role === 'at' ? (side === 'UA' ? 'nlaw' : 'rpg') : role === 'verba' ? 'verba' : null;
        buildWeapon[gun](b, side);
        if (tube) buildWeapon[tube](b, side);
        const geo = b.finish();
        const vec = a => new V3(...a);
        return { geo, gun: { muzzle: vec(WEAPONS[gun].muzzle), fore: vec(WEAPONS[gun].fore) },
                 tube: tube && { muzzle: vec(WEAPONS[tube].muzzle), fore: vec(WEAPONS[tube].fore) } };
    }

    let material = null;
    const kits = {};
    const kit = (side, role) => kits[side + role] || (kits[side + role] = buildSoldier(side, role));

    // ---------------------------------------------------------------- poses
    // A pose is a list of numbers, so blending is a plain mix of two lists.
    const NAMES = ['hipY', 'hipZ', 'pitch', 'roll', 'chest', 'twist', 'nod', 'look',
        'gx', 'gy', 'gz', 'gPitch', 'gYaw', 'gSlant',            // weapon in torso space
        'tx', 'ty', 'tz', 'tPitch', 'tYaw', 'tSlant',            // launch tube in torso space
        'thL', 'knL', 'thR', 'knR', 'splay',
        'lx', 'ly', 'lz', 'lFree', 'rx', 'ry', 'rz', 'rFree',    // free hand targets and how much they count
        'onTube'];                                               // 0 hands on the weapon, 1 on the tube
    const I = {}; NAMES.forEach((n, i) => I[n] = i);
    const N = NAMES.length, H = Math.PI / 2;

    const STOWED = { tx: -.02, ty: .2, tz: .21, tPitch: H, tYaw: 0, tSlant: .62 };
    const mk = (...parts) => {
        const o = Object.assign({}, STOWED, ...parts), a = new Float32Array(N);
        for (const k in o) { if (!(k in I)) throw new Error('Unknown pose value ' + k); a[I[k]] = o[k]; }
        return a;
    };
    // Height of the hips that puts the lower foot on the ground.
    const reach = (th, kn) => HIP_DROP + THIGH * Math.cos(th) + SHIN * Math.cos(th + kn);
    const stand = o => ({ ...o, hipY: Math.max(reach(o.thL, o.knL), reach(o.thR, o.knR)) });
    const KNEEL = { hipY: .55, thL: 1.42, knL: -1.42, thR: -.08, knR: -1.45, splay: .16 };
    const LOW_READY = { gx: .13, gy: .16, gz: -.29, gPitch: -.42, gYaw: .75 };
    const SHOULDERED = { chest: -.1, twist: -.55, nod: .02, look: .5, gx: .06, gy: .43, gz: -.33, gPitch: .1, gYaw: .55 };
    const BRACED = stand({ thL: .42, knL: -.42, thR: -.22, knR: -.32, splay: .07 });

    const POSES = {
        idle: [mk(stand({ thL: .06, knL: -.08, thR: -.04, knR: -.06, splay: .1 }), LOW_READY),
               mk(stand({ thL: -.06, knL: -.06, thR: .1, knR: -.12, splay: .12 }), LOW_READY, { twist: .15, gPitch: -.55 })],
        aim: [mk(BRACED, SHOULDERED), mk(KNEEL, SHOULDERED)],
        launch: [mk(KNEEL, { chest: -.04, twist: -.25, look: .22, nod: .04, tx: .235, ty: .47, tz: -.2, tPitch: .06, tYaw: .25, tSlant: 0, onTube: 1,
                             gx: -.1, gy: .2, gz: .3, gPitch: H, gSlant: -.7 })],
        prone: [mk({ hipY: .17, hipZ: .5, pitch: -H, chest: .3, nod: 1.05, thL: .02, knL: -.06, thR: .02, knR: -.05, splay: .3,
                     gx: .1, gy: .74, gz: -.17, gPitch: H - .3 })],
        dead: [mk({ hipY: .17, hipZ: -.1, pitch: -H, roll: 0, chest: .04, look: .9, nod: .15, thL: .35, knL: -.75, thR: -.05, knR: -.1, splay: .24,
                    lx: -.42, ly: .72, lz: -.08, lFree: 1, rx: .5, ry: .3, rz: -.1, rFree: 1,
                    gx: .52, gy: .45, gz: -.1, gPitch: H, gSlant: -.35 }),
               mk({ hipY: .2, hipZ: .1, pitch: H, chest: -.22, look: -.6, nod: -.1, thL: .5, knL: -.95, thR: .04, knR: -.12, splay: .26,
                    lx: -.6, ly: .34, lz: .12, lFree: 1, rx: .5, ry: .68, rz: .12, rFree: 1,
                    gx: -.5, gy: .1, gz: .16, gPitch: H, gSlant: .5, tx: .5, ty: .12, tz: -.03, tSlant: -.3 })],
    };
    // Throw: the weapon drops to the left hand while the right arm winds up, swings over and follows through.
    const THROW_BODY = stand({ thL: .45, knL: -.4, thR: -.35, knR: -.25, splay: .08 });
    const HELD_LEFT = { gx: -.14, gy: .08, gz: -.24, gPitch: -.5, gYaw: .3, rFree: 1 };
    const THROW = [
        [0, mk(THROW_BODY, HELD_LEFT, { twist: -.7, look: .6, chest: .12, rx: .42, ry: .52, rz: .3 })],
        [.3, mk(THROW_BODY, HELD_LEFT, { twist: -.75, look: .65, chest: .14, rx: .42, ry: .58, rz: .32 })],
        [.44, mk(THROW_BODY, HELD_LEFT, { twist: .1, look: 0, chest: -.1, rx: .28, ry: .98, rz: -.16 })],
        [.58, mk(THROW_BODY, HELD_LEFT, { twist: .5, look: -.35, chest: -.34, rx: .08, ry: .3, rz: -.5 })],
        [.8, mk(THROW_BODY, HELD_LEFT, { twist: .45, look: -.35, chest: -.28, rx: .1, ry: .2, rz: -.45 })],
    ];
    const RUN = mk({ splay: .04 }, LOW_READY, { gx: .12, gy: .2, gPitch: -.12, gYaw: .95 });
    const BLEND = { dead: .45, prone: .3, launch: .28 };             // others .2 s

    const mix = (out, a, b, k) => { for (let i = 0; i < N; i++) out[i] = a[i] + (b[i] - a[i]) * k; };
    const ease = k => k * k * (3 - 2 * k);

    // Writes the current target of a soldier's pose into `out`.
    function target(s, out) {
        const c = s.clock;
        if (s.pose === 'run') {
            const p = c * 10 + s.offset, a = Math.sin(p), v = Math.cos(p);
            out.set(RUN);
            const thL = .16 + .74 * a, thR = .16 - .74 * a;
            const knL = -.22 - 1.15 * Math.max(0, v), knR = -.22 - 1.15 * Math.max(0, -v);
            out[I.thL] = thL; out[I.knL] = knL; out[I.thR] = thR; out[I.knR] = knR;
            out[I.hipY] = Math.max(reach(thL, knL), reach(thR, knR)) + .05 * Math.abs(v);
            out[I.chest] = -.3; out[I.nod] = .24;
            out[I.twist] = -.2 * a; out[I.look] = .18 * a;
            out[I.gx] += .05 * a; out[I.gz] += .03 * v; out[I.gYaw] += .14 * a; out[I.gSlant] = .1 * a;
        } else if (s.pose === 'throw') {
            let i = 1;
            while (i < THROW.length - 1 && c > THROW[i][0]) i++;
            const a = THROW[i - 1], b = THROW[i];
            mix(out, a[1], b[1], ease(Math.min(1, Math.max(0, (c - a[0]) / (b[0] - a[0])))));
        } else {
            const list = POSES[s.pose];
            out.set(list[s.variant % list.length]);
            if (s.pose === 'idle') {                                  // breathing and a slow look around
                const q = c + s.offset;
                out[I.chest] += .018 * Math.sin(q * 1.9);
                out[I.gy] += .007 * Math.sin(q * 1.9);
                out[I.look] += .55 * Math.sin(q * .43) * Math.sin(q * .29 + 1);
                out[I.twist] += .07 * Math.sin(q * .31);
            }
        }
    }

    // ---------------------------------------------------------------- skeleton
    const DOWN = new V3(0, -1, 0), S = new V3(), T = new V3(), E = new V3(), D = new V3(), P = new V3(), G = new V3();

    // Places upper arm and forearm (both children of the torso) so the hand reaches T.
    function solveArm(up, low, side) {
        S.set(SHOULDER_X * side, SHOULDER_Y, 0);
        D.subVectors(T, S);
        const full = UPPER + FORE - .005, len = Math.min(full, Math.max(.12, D.length()));
        D.normalize();
        const along = (UPPER * UPPER - FORE * FORE + len * len) / (2 * len), out = Math.sqrt(Math.max(0, UPPER * UPPER - along * along));
        P.set(.55 * side, -1, .25).addScaledVector(D, -P.dot(D)).normalize();      // elbows down and a little out
        E.copy(S).addScaledVector(D, along).addScaledVector(P, out);
        up.position.copy(S);
        up.quaternion.setFromUnitVectors(DOWN, G.subVectors(E, S).normalize());
        low.position.copy(E);
        low.quaternion.setFromUnitVectors(DOWN, G.copy(S).addScaledVector(D, len).sub(E).normalize());
    }
    // Where a hand goes: grip on the weapon, or on the tube, or a free point.
    function handTarget(s, gripGun, gripTube, free, a) {
        const B = s.bones;
        T.copy(gripGun).applyQuaternion(B[GUN].quaternion).add(B[GUN].position);
        if (gripTube && a[I.onTube] > 0) T.lerp(G.copy(gripTube).applyQuaternion(B[TUBE].quaternion).add(B[TUBE].position), a[I.onTube]);
        const w = a[free + 3];
        if (w > 0) T.lerp(G.set(a[free], a[free + 1], a[free + 2]), w);
    }
    const GRIP = new V3(0, -.02, .01);

    function apply(s) {
        const a = s.now, B = s.bones, k = s.kit;
        B[HIPS].position.set(0, a[I.hipY], a[I.hipZ]);
        B[HIPS].rotation.set(a[I.pitch], 0, a[I.roll]);
        B[TORSO].rotation.set(a[I.chest], a[I.twist], 0);
        B[HEAD].rotation.set(a[I.nod], a[I.look], 0);
        B[THIGH_L].rotation.set(a[I.thL], 0, -a[I.splay]);
        B[THIGH_R].rotation.set(a[I.thR], 0, a[I.splay]);
        B[SHIN_L].rotation.x = a[I.knL];
        B[SHIN_R].rotation.x = a[I.knR];
        B[GUN].position.set(a[I.gx], a[I.gy], a[I.gz]);
        B[GUN].rotation.set(a[I.gPitch], a[I.gYaw], a[I.gSlant]);
        B[TUBE].position.set(a[I.tx], a[I.ty], a[I.tz]);
        B[TUBE].rotation.set(a[I.tPitch], a[I.tYaw], a[I.tSlant]);
        handTarget(s, k.gun.fore, k.tube && k.tube.fore, I.lx, a);
        solveArm(B[UARM_L], B[FARM_L], -1);
        handTarget(s, GRIP, k.tube && GRIP, I.rx, a);
        solveArm(B[UARM_R], B[FARM_R], 1);
    }

    const NO_BIND = new THREE.Matrix4();                              // parts are modelled in bone space already
    const INVERSES = Array.from({ length: BONES }, () => new THREE.Matrix4());

    function makeMan(side, role, i) {
        const k = kit(side, role), man = new THREE.Object3D(), bones = [];
        for (let b = 0; b < BONES; b++) bones.push(new THREE.Bone());
        const mesh = new THREE.SkinnedMesh(k.geo, material);
        mesh.add(bones[HIPS]);
        bones[HIPS].add(bones[TORSO], bones[THIGH_L], bones[THIGH_R]);
        bones[TORSO].add(bones[HEAD], bones[UARM_L], bones[FARM_L], bones[UARM_R], bones[FARM_R], bones[GUN], bones[TUBE]);
        bones[THIGH_L].add(bones[SHIN_L]);
        bones[THIGH_R].add(bones[SHIN_R]);
        bones[TORSO].position.y = .05;
        bones[HEAD].position.y = .56;
        bones[THIGH_L].position.set(-.105, -HIP_DROP, 0);
        bones[THIGH_R].position.set(.105, -HIP_DROP, 0);
        bones[SHIN_L].position.y = bones[SHIN_R].position.y = -THIGH;
        bones[GUN].rotation.order = bones[TUBE].rotation.order = 'ZYX';
        bones[TORSO].rotation.order = bones[HEAD].rotation.order = 'YXZ';
        mesh.bind(new THREE.Skeleton(bones, INVERSES), NO_BIND);
        // Fixed bounds that hold every pose, so culling and picking never go stale.
        mesh.boundingSphere = new THREE.Sphere(new V3(0, .8, 0), 1.9);
        mesh.boundingBox = new THREE.Box3(new V3(-1.2, -.1, -1.6), new V3(1.2, 2.2, 1.6));
        mesh.castShadow = true;                                       // not receiving: at this size it only adds speckle
        man.add(mesh);
        const s = { kit: k, bones, pose: 'idle', rest: 'idle', variant: i, offset: i * 1.7, clock: 0, k: 1, dur: .2,
                    now: new Float32Array(N), from: new Float32Array(N), to: new Float32Array(N) };
        man.userData = { role, soldier: s };
        target(s, s.now);
        apply(s);
        return man;
    }

    // ---------------------------------------------------------------- contract
    // The missile launchers stand on the ground beside the crew. Looking towards -z, feet at y = 0.
    const launchers = {};
    function launcherGeometry(team) {
        const b = new Builder('RU'), dark = 0x2c302b, green = team === 'stugna' ? 0x76804f : 0x59634a, leg = (x, z) => {
            const length = Math.hypot(x, z, .5);
            b.loft(HIPS, [[0, .026, .026], [length, .022, .022]], dark, { at: [x, .02, z], rot: [-Math.atan2(z, Math.hypot(.5, x)), 0, Math.atan2(x, .5)] });
        };
        leg(-.42, .28); leg(.42, .28); leg(0, -.48);
        b.box(HIPS, .16, .16, .16, dark, { at: [0, .56, 0] });
        b.rod(HIPS, 0, .76, .62, -.66, .092, .092, green);                       // missile in its tube
        b.rod(HIPS, 0, .76, -.6, -.7, .112, .112, dark); b.rod(HIPS, 0, .76, .66, .56, .112, .112, dark);
        if (team === 'stugna') { b.box(HIPS, .17, .26, .3, 0x4a4f40, { at: [-.2, .72, -.08] }); b.rod(HIPS, -.2, .76, -.22, -.27, .05, .05, 0x2b4653); }
        else { b.box(HIPS, .2, .2, .34, 0x3c4136, { at: [-.02, .5, .02] }); b.box(HIPS, .13, .16, .3, 0x4a4f40, { at: [-.2, .62, .02] }); b.rod(HIPS, -.2, .62, -.12, -.17, .05, .05, 0x2b4653); }
        const geometry = b.finish();
        geometry.deleteAttribute('skinIndex'); geometry.deleteAttribute('skinWeight');
        return geometry;
    }
    function makeLauncher(team) {
        const mesh = new THREE.Mesh(launchers[team] ||= launcherGeometry(team), material), tip = new THREE.Object3D();
        mesh.castShadow = true;
        tip.position.set(0, .76, -.75);
        mesh.add(tip);
        mesh.userData.muzzle = tip;
        return mesh;
    }

    // team: 'squad' (six men), or a crew: 'stugna' and 'kornet' (three men and a launcher), 'verba' (two men), 'pilot' (a drone pilot and an assistant).
    function makeSquad(faction, team = 'squad') {
        if (!material) material = new THREE.MeshLambertMaterial({ map: camoTexture(), vertexColors: true });
        const side = faction === 'RU' ? 'RU' : 'UA', group = new THREE.Group(), men = [];
        TEAMS[team].forEach((role, i) => {
            const man = makeMan(side, role, team === 'squad' ? i : i + 1); // a crew's first man kneels at the launcher
            man.position.set((i % 3 - 1) * 1.6, 0, i < 3 ? -.8 : .8);  // a tidy default until the assembler places them
            men.push(man);
            group.add(man);
        });
        group.userData.men = men;
        if (team === 'stugna' || team === 'kornet') group.add(group.userData.launcher = makeLauncher(team));
        return group;
    }

    // A throw lasts .9 s (the hand opens at about .45 s) and then goes back to idle, or to prone if he was lying down.
    // Repeating 'throw' starts it again; repeating any other pose does nothing.
    // Only the anti-tank soldier has a tube, so for the others 'launch' means aim.
    function pose(man, name) {
        const s = man.userData.soldier;
        if (name === 'launch' && !s.kit.tube) name = 'aim';
        if (name !== 'run' && name !== 'throw' && !POSES[name]) return;
        if (s.pose === name && name !== 'throw') return;
        if (name === 'idle' || name === 'prone') s.rest = name; else if (name === 'run') s.rest = 'idle';
        s.from.set(s.now);
        s.pose = name;
        s.clock = 0;
        s.k = 0;
        s.dur = BLEND[name] || .2;
    }

    function tickMan(s, dt) {
        const blending = s.k < 1;
        if (!blending && s.pose !== 'run' && s.pose !== 'throw' && s.pose !== 'idle') return false;
        s.clock += dt;
        if (blending) s.k = Math.min(1, s.k + dt / s.dur);
        target(s, s.to);
        if (s.k < 1) mix(s.now, s.from, s.to, ease(s.k)); else s.now.set(s.to);
        apply(s);
        return s.k < 1 || s.pose === 'run' || s.pose === 'throw';
    }

    function tick(group, t, dt) {
        const men = group.userData.men, step = Math.min(.1, Math.max(0, dt || 0));
        let busy = false;
        for (let i = 0; i < men.length; i++) {
            const man = men[i], s = man.userData.soldier;
            if (!man.visible) continue;
            if (s.pose === 'throw' && s.clock > .9) pose(man, s.rest);
            if (tickMan(s, step)) busy = true;
        }
        return busy;
    }

    // World position of the barrel tip, the tube's front end while launching, or the throwing hand.
    function muzzle(man, out) {
        const s = man.userData.soldier, B = s.bones;
        man.updateWorldMatrix(true, true);
        if (s.pose === 'throw') return out.set(0, -FORE, 0).applyMatrix4(B[FARM_R].matrixWorld);
        const tube = s.pose === 'launch';
        return out.copy(tube ? s.kit.tube.muzzle : s.kit.gun.muzzle).applyMatrix4(B[tube ? TUBE : GUN].matrixWorld);
    }

    return { makeSquad, pose, tick, muzzle };
})();
