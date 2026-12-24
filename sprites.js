// Kombat-War: Frontline — everything drawn on the board: terrain, unit pieces.

const SIDE_COLOR = { UA: ['#2f7de0', '#123a75', '#9cc6ff'], RU: ['#d2452f', '#6d1a12', '#ffb3a3'] };
const RR = (c, x, y, w, h, r) => { c.beginPath(); c.roundRect(x, y, w, h, r); };

// Each piece is drawn nose-up in a box from -1 to 1
const PIECES = {
    tracks(c, k, w = .46, h = .66) { c.fillStyle = k.dk; RR(c, -w, -h, .2, h * 2, .07); c.fill(); RR(c, w - .2, -h, .2, h * 2, .07); c.fill(); },
    wheels(c, k, n, w = .42, h = .7) { c.fillStyle = k.dk; for (let i = 0; i < n; i++) { const y = -h + .1 + i * (h * 2 - .3) / (n - 1); for (const x of [-w, w - .14]) { RR(c, x, y, .14, .2, .04); c.fill(); } } },
    tank(c, k) {
        PIECES.tracks(c, k); c.fillStyle = k.md; RR(c, -.32, -.6, .64, 1.2, .08); c.fill();
        c.fillStyle = k.lt; c.beginPath(); c.ellipse(0, .06, .29, .32, 0, 0, 7); c.fill(); c.fillRect(-.055, -1, .11, .85);
        c.fillStyle = k.dk; c.beginPath(); c.arc(.1, .12, .08, 0, 7); c.fill();
    },
    ifv(c, k) {
        PIECES.wheels(c, k, 4); c.fillStyle = k.lt; c.beginPath(); c.moveTo(-.3, -.55); c.lineTo(-.14, -.78); c.lineTo(.14, -.78); c.lineTo(.3, -.55); c.lineTo(.3, .72); c.lineTo(-.3, .72); c.fill();
        c.fillStyle = k.dk; c.beginPath(); c.arc(0, -.08, .17, 0, 7); c.fill(); c.fillRect(-.035, -.62, .07, .5); c.fillRect(-.2, .35, .4, .05);
    },
    truck(c, k) { PIECES.wheels(c, k, 4, .4, .82); c.fillStyle = k.md; RR(c, -.27, -.84, .54, 1.66, .06); c.fill(); c.fillStyle = k.lt; RR(c, -.27, -.84, .54, .36, .07); c.fill(); c.fillStyle = k.dk; c.fillRect(-.2, -.76, .4, .1); },
    arty(c, k) { PIECES.truck(c, k); for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) { c.fillStyle = k.lt; c.beginPath(); c.arc(-.16 + i * .16, -.18 + j * .32, .075, 0, 7); c.fill(); } },
    gun(c, k) { PIECES.truck(c, k); c.fillStyle = k.lt; RR(c, -.2, .2, .4, .45, .06); c.fill(); c.fillRect(-.05, -1, .1, 1.3); },
    ad(c, k) {
        PIECES.truck(c, k); c.fillStyle = k.lt; for (const x of [-.24, .05]) { RR(c, x, -.36, .19, .66, .06); c.fill(); }
        c.strokeStyle = k.lt; c.lineWidth = .08; c.beginPath(); c.arc(0, .72, .26, Math.PI * 1.1, Math.PI * 1.9); c.stroke();
    },
    heli(c, k, t) {
        c.fillStyle = k.lt; c.beginPath(); c.ellipse(0, -.2, .2, .48, 0, 0, 7); c.fill(); c.fillRect(-.06, .1, .12, .75); c.fillRect(-.22, .74, .44, .09); c.fillRect(-.46, -.12, .92, .13);
        c.fillStyle = k.dk; c.beginPath(); c.ellipse(0, -.42, .1, .16, 0, 0, 7); c.fill();
        c.strokeStyle = 'rgba(255,255,255,.75)'; c.lineWidth = .06; c.beginPath(); for (let i = 0; i < 4; i++) { const a = .5 + i * Math.PI / 2; c.moveTo(0, -.12); c.lineTo(Math.cos(a) * .86, -.12 + Math.sin(a) * .86); } c.stroke();
    },
    jet(c, k) {
        c.fillStyle = k.lt; c.beginPath(); [[0, -1], [.13, -.6], [.15, -.2], [.8, .3], [.8, .45], [.17, .38], [.17, .6], [.42, .82], [.42, .92], [0, .82], [-.42, .92], [-.42, .82], [-.17, .6], [-.17, .38], [-.8, .45], [-.8, .3], [-.15, -.2], [-.13, -.6]].forEach(p => c.lineTo(...p)); c.fill();
        c.fillStyle = k.dk; c.beginPath(); c.ellipse(0, -.58, .06, .16, 0, 0, 7); c.fill();
    },
    ucav(c, k) { c.fillStyle = k.lt; c.beginPath(); c.ellipse(0, -.1, .11, .6, 0, 0, 7); c.fill(); RR(c, -.92, -.18, 1.84, .17, .06); c.fill(); c.beginPath(); c.moveTo(-.34, .8); c.lineTo(0, .4); c.lineTo(.34, .8); c.lineTo(.22, .82); c.lineTo(0, .58); c.lineTo(-.22, .82); c.fill(); },
    rotor(c, k, n) {
        c.strokeStyle = k.lt; c.lineWidth = .1; for (let i = 0; i < n; i++) { const a = Math.PI / n + i * 2 * Math.PI / n - Math.PI / 2, x = Math.cos(a) * .58, y = Math.sin(a) * .58; c.beginPath(); c.moveTo(0, 0); c.lineTo(x, y); c.stroke(); c.fillStyle = 'rgba(255,255,255,.35)'; c.beginPath(); c.arc(x, y, .27, 0, 7); c.fill(); c.fillStyle = k.lt; c.beginPath(); c.arc(x, y, .08, 0, 7); c.fill(); }
        c.fillStyle = k.lt; RR(c, -.2, -.26, .4, .52, .1); c.fill(); c.fillStyle = k.dk; c.beginPath(); c.arc(0, -.14, .08, 0, 7); c.fill();
    },
    recon(c, k) { c.fillStyle = k.lt; RR(c, -.88, -.3, 1.76, .2, .08); c.fill(); RR(c, -.09, -.66, .18, 1.35, .08); c.fill(); RR(c, -.32, .55, .64, .13, .05); c.fill(); c.fillStyle = k.dk; c.beginPath(); c.arc(0, -.2, .12, 0, 7); c.fill(); },
    delta(c, k) { c.fillStyle = k.lt; c.beginPath(); [[0, -.8], [.14, -.5], [.74, .5], [.74, .66], [.16, .56], [0, .7], [-.16, .56], [-.74, .66], [-.74, .5], [-.14, -.5]].forEach(p => c.lineTo(...p)); c.fill(); c.fillStyle = k.dk; c.beginPath(); c.arc(0, -.5, .08, 0, 7); c.fill(); },
    sub(c, k) { c.fillStyle = k.lt; c.beginPath(); c.ellipse(0, 0, .22, .92, 0, 0, 7); c.fill(); c.fillRect(-.36, .62, .72, .1); c.fillRect(-.34, -.5, .68, .08); c.fillStyle = k.dk; c.beginPath(); c.ellipse(0, -.16, .09, .26, 0, 0, 7); c.fill(); },
    usv(c, k) { c.fillStyle = k.lt; c.beginPath(); c.moveTo(0, -.9); c.quadraticCurveTo(.34, -.3, .28, .72); c.lineTo(-.28, .72); c.quadraticCurveTo(-.34, -.3, 0, -.9); c.fill(); c.fillStyle = k.dk; RR(c, -.14, -.1, .28, .5, .08); c.fill(); c.fillRect(-.03, -.5, .06, .3); },
    strike(c, k) { c.fillStyle = k.lt; c.beginPath(); c.moveTo(0, -.95); c.quadraticCurveTo(.17, -.7, .15, -.4); c.lineTo(.15, .5); c.lineTo(.42, .85); c.lineTo(-.42, .85); c.lineTo(-.15, .5); c.lineTo(-.15, -.4); c.quadraticCurveTo(-.17, -.7, 0, -.95); c.fill(); c.fillStyle = k.dk; c.fillRect(-.15, -.35, .3, .08); },
};
function pieceFor(d) {
    if (d.role === 'arty') return /howitzer/i.test(d.card.type) ? 'gun' : 'arty';
    if (d.role === 'ucav') return /copter/i.test(d.card.type) ? ['rotor', 6] : 'ucav';
    if (d.role === 'kami') return /loitering|kamikaze/i.test(d.card.type) ? 'delta' : ['rotor', 4];
    return PIECES[d.role] ? d.role : 'ifv';
}
function drawPiece(c, d, faction, cx, cy, size, face = 0, spent = false) {
    const [mid, dark, light] = SIDE_COLOR[faction], r = size * .43;
    c.save(); c.translate(cx, cy);
    const shape = o => { if (d.dom === 'air' || d.role === 'strike') { c.beginPath(); c.arc(0, o, r, 0, 7); } else RR(c, -r, -r + o, r * 2, r * 2, d.dom === 'naval' ? r * .75 : r * .3); };
    c.fillStyle = 'rgba(10,12,6,.45)'; shape(size * .07); c.fill();
    c.fillStyle = dark; shape(size * .03); c.fill();
    c.fillStyle = spent ? dark : mid; shape(0); c.fill();
    c.lineWidth = Math.max(1, size * .03); c.strokeStyle = spent ? 'rgba(255,255,255,.2)' : light; c.stroke();
    c.rotate(face * Math.PI / 2); c.scale(size * .41, size * .41); c.globalAlpha = spent ? .6 : 1;
    const p = [].concat(pieceFor(d));
    PIECES[p[0]](c, { lt: '#fbf6e2', md: '#cfc9ac', dk: '#22261a' }, p[1]);
    c.restore();
}

// ── TERRAIN ── painted once per map and size, then reused
function paintTerrain(s, T) {
    const cv = document.createElement('canvas'); cv.width = W * T; cv.height = H * T;
    const c = cv.getContext('2d'), m = mapOf(s);
    let seed = 7 + s.map.length * 31; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
    const at = (x, y) => inside(x, y) ? tile(s, x, y) : null, fields = ['#b59f4e', '#a39a4c', '#8d9548', '#c2a955', '#7f8d45', '#9a8a4d'];
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { // farm fields seen from above
        const X = x * T, Y = y * T, col = fields[Math.floor(rnd() * fields.length)], v = rnd() < .5;
        c.fillStyle = col; c.fillRect(X, Y, T + 1, T + 1);
        c.strokeStyle = 'rgba(50,45,10,.13)'; c.lineWidth = Math.max(1, T * .025);
        for (let i = 1; i < 8; i++) { c.beginPath(); const o = i * T / 8; v ? (c.moveTo(X + o, Y), c.lineTo(X + o, Y + T)) : (c.moveTo(X, Y + o), c.lineTo(X + T, Y + o)); c.stroke(); }
    }
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if ('WB'.includes(at(x, y))) { // water
        c.fillStyle = '#2b6c80'; c.fillRect(x * T, y * T, T + 1, T + 1);
        c.strokeStyle = 'rgba(190,230,230,.28)'; c.lineWidth = T * .03;
        for (let i = 0; i < 3; i++) { const X = (x + .15 + rnd() * .5) * T, Y = (y + .2 + i * .28) * T; c.beginPath(); c.moveTo(X, Y); c.quadraticCurveTo(X + T * .1, Y - T * .06, X + T * .2, Y); c.stroke(); }
        c.fillStyle = '#d9c98a';
        for (const [dx, dy] of NEXT) { const n = at(x + dx, y + dy); if (n && !'WB'.includes(n)) c.fillRect((x + (dx > 0 ? .93 : 0)) * T, (y + (dy > 0 ? .93 : 0)) * T, dx ? T * .07 : T, dy ? T * .07 : T); }
    }
    const road = '=TB'; // roads join up with neighbouring roads, towns and bridges
    for (const [w, col] of [[.26, '#6b6248'], [.18, '#d8cda6']]) for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if ('=B'.includes(at(x, y))) {
        c.strokeStyle = col; c.lineWidth = T * w; c.lineCap = 'round'; const X = (x + .5) * T, Y = (y + .5) * T;
        c.beginPath(); c.moveTo(X, Y); c.lineTo(X, Y);
        for (const [dx, dy] of NEXT) { const n = at(x + dx, y + dy); if (n && road.includes(n) && !(n === 'B' && at(x, y) === 'B')) { c.moveTo(X, Y); c.lineTo(X + dx * T / 2, Y + dy * T / 2); } else if (at(x, y) === 'B' && dy) { c.moveTo(X, Y); c.lineTo(X, Y + dy * T / 2); } }
        c.stroke();
    }
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
        const t = at(x, y), X = x * T, Y = y * T;
        if (t === 'B') { c.fillStyle = '#e9dfbd'; c.fillRect(X + T * .24, Y, T * .07, T); c.fillRect(X + T * .69, Y, T * .07, T); }
        if (t === 'F') { c.fillStyle = '#53672f'; RR(c, X + 1, Y + 1, T - 2, T - 2, T * .22); c.fill(); const n = []; for (let i = 0; i < 11; i++) n.push([X + T * (.17 + rnd() * .66), Y + T * (.17 + rnd() * .66), T * (.12 + rnd() * .06)]); n.sort((a, b) => a[1] - b[1]); for (const [a, b, r] of n) { c.fillStyle = 'rgba(15,25,5,.5)'; c.beginPath(); c.arc(a + r * .35, b + r * .45, r, 0, 7); c.fill(); c.fillStyle = '#2f4a22'; c.beginPath(); c.arc(a, b, r, 0, 7); c.fill(); c.fillStyle = '#4d6d31'; c.beginPath(); c.arc(a - r * .25, b - r * .3, r * .6, 0, 7); c.fill(); } }
        if (t === 'T') { c.fillStyle = '#8b8468'; RR(c, X + 1, Y + 1, T - 2, T - 2, T * .08); c.fill(); for (const [a, b, w, h] of [[.08, .1, .34, .28], [.54, .08, .36, .36], [.1, .52, .3, .38], [.52, .58, .38, .3]]) { c.fillStyle = 'rgba(20,18,8,.45)'; c.fillRect(X + (a + .05) * T, Y + (b + .06) * T, w * T, h * T); c.fillStyle = ['#b0654a', '#c9c0a4', '#96543f', '#a59c80'][Math.floor(rnd() * 4)]; c.fillRect(X + a * T, Y + b * T, w * T, h * T); c.fillStyle = 'rgba(255,255,255,.17)'; w > h ? c.fillRect(X + a * T, Y + b * T, w * T, h * T / 2) : c.fillRect(X + a * T, Y + b * T, w * T / 2, h * T); } }
        if (t === 'H') for (let i = 0; i < 4; i++) { const k = 1 - i * .23; c.fillStyle = ['#8f8242', '#a3954e', '#b8a95f', '#cfc07a'][i]; c.beginPath(); c.ellipse(X + T * (.5 - i * .03), Y + T * (.52 - i * .04), T * .47 * k, T * .42 * k, .35, 0, 7); c.fill(); c.strokeStyle = 'rgba(60,45,10,.35)'; c.lineWidth = 1; c.stroke(); }
    }
    c.strokeStyle = 'rgba(25,25,8,.2)'; c.lineWidth = 1;
    for (let x = 1; x < W; x++) { c.beginPath(); c.moveTo(x * T + .5, 0); c.lineTo(x * T + .5, H * T); c.stroke(); }
    for (let y = 1; y < H; y++) { c.beginPath(); c.moveTo(0, y * T + .5); c.lineTo(W * T, y * T + .5); c.stroke(); }
    return cv;
}
