// Kombat-War: Frontline — page, input and animation. Rules live in engine.js.
{
const $ = id => document.getElementById(id), SAVE = 'kombat-frontline-1', PREFS = 'kombat-frontline-prefs';
const cv = $('board'), cx = cv.getContext('2d'), calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
const NAMES = { UA: 'Ukraine', RU: 'Russia' }, esc = s => String(s).replace(/[&<>"']/g, c => `&#${c.charCodeAt(0)};`);
const store = { get(k) { try { return JSON.parse(localStorage.getItem(k)); } catch { return null; } }, set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch { } } };
const sfx = n => { if (!prefs.mute) try { AudioController[n](); } catch { } };
let prefs = { side: 'UA', map: 'coast', level: 'normal', mute: false, ...store.get(PREFS) };
let S, T = 40, ground, groundKey, view = [], fx = [], sel = null, aim = null, mode = null, moves = null, hits = [], busy = false, undo = [], hoverId = null, run = 0;

// ── PHOTOS ── real photo if there is one, otherwise the unit's own drawing
const slug = n => n.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const drawn = {};
function drawing(d) {
    if (!drawn[d.id]) { const c = document.createElement('canvas'); c.width = 480; c.height = 320; const g = c.getContext('2d'); g.fillStyle = d.dom === 'naval' ? '#2b6c80' : '#8d9548'; g.fillRect(0, 0, 480, 320); drawPiece(g, d, d.sides[0], 240, 158, 290); drawn[d.id] = c.toDataURL(); }
    return drawn[d.id];
}
const pic = (d, cls = '') => `<img class="pic ${cls}" alt="" data-d="${d.id}" src="photos/${slug(d.name)}.jpg">`;
document.addEventListener('error', e => { const i = e.target; if (i.dataset?.d && !i.dataset.f) { i.dataset.f = 1; i.src = drawing(DEFS[i.dataset.d]); } }, true);

// ── FULL CARD ── everything the original card and dossier showed, plus what it means on the board
const TIER = r => r >= 13 ? 'Legendary' : r >= 10 ? 'Epic' : r >= 6 ? 'Rare' : 'Common';
const FLAG = { UA: '🇺🇦 Ukraine', RU: '🇷🇺 Russia', BOTH: '🇺🇦 Ukraine and 🇷🇺 Russia' }, STAT = { fp: 'Firepower', def: 'Defense', spd: 'Speed', rng: 'Range', tec: 'Tech level' };
const reachText = d => d.min > 1 ? `${d.min}–${d.range}` : d.range;
function cardHTML(d, u) {
    const c = d.card, one = d.role === 'strike';
    return `<article class="card"><div>${pic(d, 'photo')}
    <div><h2>${esc(c.name)}</h2><p class="sub">${esc(c.type)}</p><p><span class="tag ${c.country}">${FLAG[c.country] || ''}</span> · Tier ${c.rank} ${TIER(c.rank)} · NATO: ${esc(c.nato)}</p></div>
    ${u ? `<p><b>Strength ${u.hp} of ${d.maxHp}</b>${u.mark ? ' · Marked: the next hit does 30% more' : ''}<br>On ${TERRAIN[tile(S, u.x, u.y)].name.toLowerCase()}${d.dom === 'ground' && TERRAIN[tile(S, u.x, u.y)].cover ? `, which cuts damage by ${TERRAIN[tile(S, u.x, u.y)].cover * 100}%` : ''}</p>` : ''}
    <div class="four"><span><b>${d.cost}</b>Cost</span><span><b>${one ? '–' : d.move}</b>Moves</span><span><b>${one ? 'Any' : reachText(d)}</b>Range</span><span><b>${one ? '–' : d.sight}</b>Sees</span></div>
    <p><b>${ROLES[d.role].label}.</b> ${ROLES[d.role].tip}${d.hyper ? ' Too fast for most air defence: only S-400 and Patriot can stop it.' : ''}${d.ignoresCover ? ' Ignores cover.' : ''}</p>
    <div>${Object.entries(c.stats).map(([k, v]) => `<div class="bar"><span>${STAT[k] || k}</span><i><u style="width:${v}%"></u></i><b>${v}</b></div>`).join('')}</div></div>
    <div><div><h3>Specifications</h3><dl>${Object.entries(c.specs).map(([k, v]) => `<dt>${esc(k)}</dt><dd>${esc(v)}</dd>`).join('')}</dl></div>
    <div><h3>About this unit</h3><p>${esc(c.description)}</p></div><p class="cite">Source: ${esc(c.citation)}</p></div></article>`;
}
function openCard(d, u) { $('sheet-body').innerHTML = cardHTML(d, u); $('sheet').showModal(); $('sheet').scrollTop = 0; }

// ── DRAWING ──
const px = v => (v + .5) * T;
function seenNow() { return visibleTiles(S, 0); }
function draw() {
    if (!S) return;
    const key = S.map + T; if (key !== groundKey) { ground = paintTerrain(S, T); groundKey = key; }
    const vis = seenNow(), m = mapOf(S), C = f => SIDE_COLOR[S.factions[f]][0], c = cx;
    c.setTransform(1, 0, 0, 1, 0, 0); c.drawImage(ground, 0, 0);
    for (const [x, y] of S.scars || []) if (!'WB'.includes(tile(S, x, y))) for (const [r, a] of [[.42, .22], [.28, .3], [.14, .35]]) { c.fillStyle = `rgba(22,18,10,${a})`; c.beginPath(); c.ellipse(px(x), px(y), T * r, T * r * .85, .4, 0, 7); c.fill(); }
    // headquarters and hubs
    m.hqs.forEach(([x, y], i) => { c.lineWidth = T * .07; c.strokeStyle = C(i); c.strokeRect(x * T + T * .05, y * T + T * .05, T * .9, T * .9); flag(x, y, C(i)); });
    m.hubs.forEach(([x, y], i) => { const o = S.hubs[i]; c.beginPath(); c.arc(px(x), px(y), T * .45, 0, 7); c.fillStyle = o === null ? 'rgba(255,250,225,.55)' : C(o) + 'aa'; c.fill(); c.lineWidth = T * .06; c.strokeStyle = o === null ? '#fffbe6' : C(o); c.stroke(); flag(x, y, o === null ? '#fffbe6' : C(o)); });
    c.fillStyle = 'rgba(16,20,14,.5)';
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if (!vis.has(y * W + x)) c.fillRect(x * T, y * T, T, T);
    // options for the selected unit
    const wash = (x, y, f, b) => { c.fillStyle = f; c.fillRect(x * T + 1, y * T + 1, T - 2, T - 2); c.strokeStyle = b; c.lineWidth = Math.max(1.5, T * .04); c.strokeRect(x * T + 2, y * T + 2, T - 4, T - 4); };
    if (mode?.d) (mode.tiles || []).forEach(p => wash(p.x, p.y, 'rgba(240,201,79,.4)', '#ffe48a'));
    const u = sel && S.units.find(o => o.id === sel);
    if (u && !busy) {
        const d = defOf(u);
        if (moves) for (const e of moves.values()) if (!e.pass && (e.x !== u.x || e.y !== u.y)) wash(e.x, e.y, 'rgba(255,255,255,.3)', 'rgba(255,255,255,.75)');
        if (u.side || canFire(S, u)) { c.strokeStyle = '#ff6b4f'; c.lineWidth = Math.max(2, T * .05); c.setLineDash([T * .14, T * .1]); edge(u, d.range); c.setLineDash([]); }
    }
    for (const v of [...view].sort((a, b) => (defOf(a).dom === 'air') - (defOf(b).dom === 'air'))) {
        const rx = Math.round(v.x), ry = Math.round(v.y); if (v.side && !canSee(S, 0, { ...v, x: rx, y: ry }, vis)) continue;
        const d = defOf(v), X = px(v.x) + (v.shake || 0), Y = px(v.y);
        if (v.id === sel) { c.fillStyle = '#ffe48a'; RR(c, v.x * T, v.y * T, T, T, T * .16); c.fill(); }
        drawPiece(c, d, S.factions[v.side], X, Y, T, v.face, !v.side && !S.side && v.acted);
        const w = T * .72, hp = v.hp / d.maxHp; c.fillStyle = '#14170e'; c.fillRect(X - w / 2 - 1, Y + T * .34, w + 2, T * .12); c.fillStyle = hp > .6 ? '#a7dc5b' : hp > .3 ? '#ffd24a' : '#ff6a4d'; c.fillRect(X - w / 2, Y + T * .355, w * hp, T * .09);
        if (!v.side && !S.side && !v.acted) { const n = d.move, l = movesLeft(v), g = T * .14; for (let i = 0; i < n; i++) { c.beginPath(); c.arc(X + (i - (n - 1) / 2) * g, Y - T * .4, T * .055, 0, 7); c.fillStyle = i < l ? '#fff' : '#14170e'; c.fill(); c.lineWidth = Math.max(1, T * .02); c.strokeStyle = '#14170e'; c.stroke(); } }
        if (v.mark) { c.strokeStyle = '#ffe48a'; c.lineWidth = T * .05; c.beginPath(); c.arc(X, Y, T * .3, 0, 7); c.moveTo(X - T * .46, Y); c.lineTo(X + T * .46, Y); c.moveTo(X, Y - T * .46); c.lineTo(X, Y + T * .4); c.stroke(); }
    }
    for (const t of hits) { const a = aim === t.id; c.strokeStyle = a ? '#fff' : '#ff4a2e'; c.lineWidth = T * (a ? .1 : .07); c.strokeRect(t.x * T + 2, t.y * T + 2, T - 4, T - 4); }
    fx.forEach(f => f(c));
}
function flag(x, y, col) { const c = cx, X = x * T + T * .3, Y = y * T; c.fillStyle = '#1b1f14'; c.fillRect(X, Y + T * .16, T * .06, T * .64); c.fillStyle = col; c.beginPath(); c.moveTo(X + T * .06, Y + T * .16); c.lineTo(X + T * .5, Y + T * .3); c.lineTo(X + T * .06, Y + T * .46); c.fill(); c.strokeStyle = '#1b1f14'; c.lineWidth = 1; c.stroke(); }
function edge(u, r) { const ok = (x, y) => Math.abs(x - u.x) + Math.abs(y - u.y) <= r && inside(x, y), c = cx; c.beginPath(); for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if (ok(x, y)) { if (!ok(x, y - 1)) { c.moveTo(x * T, y * T); c.lineTo(x * T + T, y * T); } if (!ok(x, y + 1)) { c.moveTo(x * T, y * T + T); c.lineTo(x * T + T, y * T + T); } if (!ok(x - 1, y)) { c.moveTo(x * T, y * T); c.lineTo(x * T, y * T + T); } if (!ok(x + 1, y)) { c.moveTo(x * T + T, y * T); c.lineTo(x * T + T, y * T + T); } } c.stroke(); }
function fit() {
    const b = $('stage').getBoundingClientRect(), r = Math.min(devicePixelRatio || 1, 2.5), css = Math.floor(Math.min(b.width / W, b.height / H));
    if (css < 8) return; T = Math.round(css * r); cv.width = T * W; cv.height = T * H; cv.style.width = css * W + 'px'; cv.style.height = css * H + 'px'; draw();
}

// ── ANIMATION ── plays the list of events the engine returns
function tween(ms, f) { return new Promise(ok => { if (calm) ms = Math.min(ms, 60); const t0 = performance.now(); const step = () => { const k = Math.min(1, (performance.now() - t0) / ms); f(k); draw(); k < 1 ? requestAnimationFrame(step) : ok(); }; step(); }); }
async function effect(ms, paint) { let k = 0; const f = c => paint(c, k); fx.push(f); await tween(ms, v => k = v); fx.splice(fx.indexOf(f), 1); }
function floatText(x, y, text, col = '#fff') { return effect(650, (c, k) => { c.globalAlpha = 1 - k * k; c.font = `800 ${T * .44}px "Saira Condensed", "Arial Narrow", sans-serif`; c.textAlign = 'center'; c.lineWidth = T * .1; c.lineJoin = 'round'; c.strokeStyle = '#14170e'; const X = clamp(px(x), T, T * (W - 1)), Y = px(y) - T * (.1 + k * .5); c.strokeText(text, X, Y); c.fillStyle = col; c.fillText(text, X, Y); c.globalAlpha = 1; }); }
function boom(x, y, size) { return effect(420, (c, k) => { for (const [r, col] of [[1, '#ff8a3c'], [.65, '#ffe48a'], [.3, '#fff']]) { c.globalAlpha = 1 - k; c.fillStyle = col; c.beginPath(); c.arc(px(x), px(y), T * size * r * (.3 + k * .7), 0, 7); c.fill(); } c.globalAlpha = 1; }); }
// One-way drones and missiles: flash, fireball, shockwave, debris and smoke, leaving a scorch mark
function blast(x, y, size) {
    const bits = Array.from({ length: 16 }, (_, i) => [i * .393 + Math.random() * .3, .7 + Math.random() * .9, .04 + Math.random() * .06]), puffs = Array.from({ length: 7 }, (_, i) => [i * .9 + Math.random(), .25 + Math.random() * .35, .2 + Math.random() * .18]);
    try { navigator.vibrate?.(prefs.mute ? 0 : 40); } catch { }
    return effect(800, (c, k) => {
        const X = px(x), Y = px(y), R = T * size, out = 1 - (1 - k) ** 3, disc = (a, b, q, col, al) => { c.globalAlpha = Math.max(0, al); c.fillStyle = col; c.beginPath(); c.arc(a, b, Math.max(0, q), 0, 7); c.fill(); };
        for (const [a, d, q] of puffs) disc(X + Math.cos(a) * d * R * out, Y + Math.sin(a) * d * R * out - k * T * .35, R * q * (1 + out), '#2c2a24', .75 * (1 - k));
        if (k < .6) { const f = 1 - k / .6; disc(X, Y, R * (.35 + out * .6), '#ff7a2c', f); disc(X, Y, R * (.25 + out * .4), '#ffd45c', f); disc(X, Y, R * (.3 + out * .1) * f, '#fff', f); }
        c.globalAlpha = (1 - k) * .8; c.strokeStyle = '#fff3cf'; c.lineWidth = T * .1 * (1 - k); c.beginPath(); c.arc(X, Y, R * 1.5 * out, 0, 7); c.stroke();
        for (const [a, d, q] of bits) disc(X + Math.cos(a) * d * R * out, Y + Math.sin(a) * d * R * out + k * k * T * .3, T * q, k < .35 ? '#ffe48a' : '#3a342a', 1 - k * k);
        c.globalAlpha = 1;
    });
}
const scorch = (x, y) => { S.scars = [...(S.scars || []), [x, y]].slice(-30); };
async function banner(text, ms = 750) { $('banner').textContent = text; $('banner').classList.add('on'); await new Promise(r => setTimeout(r, ms)); $('banner').classList.remove('on'); }
async function play(evs) {
    const token = run, stopped = evs.some(e => e.t === 'stop'), bang = evs[0]?.t === 'fire' && DEFS[evs[0].d].oneWay, V = id => view.find(v => v.id === id), vis = seenNow(), lit = (x, y) => vis.has(Math.round(y) * W + Math.round(x));
    let hitYet = false;
    for (const e of evs) {
        if (token !== run) return;
        const v = V(e.id);
        if (e.t === 'move' && v) {
            const show = !e.side || e.path.some(p => lit(...p));
            if (show && e.path.length > 1) await tween(110 * (e.path.length - 1), k => { const n = k * (e.path.length - 1), i = Math.min(Math.floor(n), e.path.length - 2), f = n - i, [a, b] = [e.path[i], e.path[i + 1]]; v.x = a[0] + (b[0] - a[0]) * f; v.y = a[1] + (b[1] - a[1]) * f; v.face = faceTo(...a, ...b); });
            [v.x, v.y] = e.path.at(-1);
        } else if (e.t === 'fire') {
            sfx(e.big ? 'war' : 'draw'); if (v) v.face = e.face ?? v.face;
            const d = DEFS[e.d], [a, b] = [e.from, e.to], ride = d.oneWay && !e.big, ang = Math.atan2(b[1] - a[1], b[0] - a[0]);
            if (ride && v) await tween((stopped ? 60 : 90) * dist({ x: a[0], y: a[1] }, { x: b[0], y: b[1] }) + 80, k => { const n = k * (stopped ? .7 : 1); v.x = a[0] + (b[0] - a[0]) * n; v.y = a[1] + (b[1] - a[1]) * n; });
            else await effect(e.big ? 620 : 240, (c, k) => { const X = px(a[0] + (b[0] - a[0]) * k), Y = px(a[1] + (b[1] - a[1]) * k), L = T * (e.big ? 1 : .4); c.lineCap = 'round'; c.lineWidth = T * (e.big ? .22 : .12); c.strokeStyle = '#ff8a3c'; c.beginPath(); c.moveTo(X, Y); c.lineTo(X - Math.cos(ang) * L, Y - Math.sin(ang) * L); c.stroke(); c.lineWidth *= .5; c.strokeStyle = '#fff'; c.beginPath(); c.moveTo(X, Y); c.lineTo(X - Math.cos(ang) * L / 2, Y - Math.sin(ang) * L / 2); c.stroke(); });
        } else if (e.t === 'spent') view = view.filter(o => o.id !== e.id);
        else if (e.t === 'stop') { sfx('beep'); const o = evs[0].from, n = evs[0].big ? .85 : .7; e.x = o[0] + (e.x - o[0]) * n; e.y = o[1] + (e.y - o[1]) * n + .4; blast(e.x, e.y - .4, .5); effect(300, (c, k) => { c.globalAlpha = 1 - k; c.strokeStyle = '#d6f3ff'; c.lineWidth = T * .09; c.beginPath(); c.moveTo(px(e.from[0]), px(e.from[1])); c.lineTo(px(e.x), px(e.y - .4)); c.stroke(); c.globalAlpha = 1; }); await floatText(e.x, e.y, 'Shot down', '#d6f3ff'); }
        else if (e.t === 'hit') { if (v) v.hp = e.hp; if (lit(e.x, e.y) || !e.side) { if (bang && !hitYet) { hitYet = true; sfx('war'); scorch(e.x, e.y); const big = evs[0].big ? 1.5 : 1; blast(e.x, e.y, big); tween(350, k => { cv.style.transform = calm || k === 1 ? '' : `translate(${Math.sin(k * 40) * (1 - k) * 5 * big}px,${Math.cos(k * 33) * (1 - k) * 4 * big}px)`; }); } else boom(e.x, e.y, .5); if (v) tween(250, k => v.shake = Math.sin(k * 25) * (1 - k) * T * .07); await floatText(e.x, e.y, '−' + e.dmg, e.side ? '#ffe48a' : '#ff9c86'); } }
        else if (e.t === 'die') { sfx(e.side ? 'win' : 'lose'); view = view.filter(o => o.id !== e.id); await boom(e.x, e.y, .95); }
        else if (e.t === 'spawn') { if (!e.side || lit(e.x, e.y)) { view = clone(S.units); await boom(e.x, e.y, .4); } }
        else if (e.t === 'hub') { const [x, y] = mapOf(S).hubs[e.i]; sfx('beep'); if (!e.side || lit(x, y)) await floatText(x, y, e.side ? 'Hub lost' : 'Hub taken', e.side ? '#ff9c86' : '#c9f28a'); else header(); }
        else if (e.t === 'heal') { if (v) v.hp = e.hp; if (!e.side) floatText(e.x, e.y, '+15', '#c9f28a'); }
        else if (e.t === 'note' && (!e.side || lit(e.x, e.y))) floatText(e.x, e.y, e.text);
    }
    if (token === run) { view = clone(S.units); draw(); }
}
const clone = o => JSON.parse(JSON.stringify(o));

// ── PANELS ──
function header() {
    for (const i of [0, 1]) { const f = S.factions[i]; $('score-' + i).innerHTML = `<span class="${f}">${i ? NAMES[f] : NAMES[f] + ' (you)'}</span><br><b>${S.vp[i]}</b> of ${WIN_POINTS} points<i><u style="width:${Math.min(100, S.vp[i] / WIN_POINTS * 100)}%;background:var(--${f.toLowerCase()})"></u></i>`; }
    $('turn').textContent = `Turn ${S.turn}`; $('supply').textContent = `${S.cp[0]} supply (+${income(S, 0)})`;
}
function info() {
    const box = $('info'), u = S.units.find(o => o.id === sel), t = S.units.find(o => o.id === aim); box.className = '';
    if (t && (u || mode?.d)) {
        const d = u ? defOf(u) : mode.d, f = u ? forecast(S, u, t) : strikeForecast(S, 0, d, t);
        box.innerHTML = `${pic(defOf(t))}<div><h2>${esc(d.name)} → ${esc(defOf(t).name)}</h2><p class="big">${f.kill ? 'Destroys it' : `Does ${f.dmg}, leaving ${t.hp - f.dmg}`}</p><p class="${f.risk ? 'warn' : ''}">${f.risk ? 'Air defence nearby will shoot this down.' : f.used ? `Used up when it strikes.${f.near ? ` Also hits ${f.near} next to it.` : ''}` : f.counter ? `It hits back for ${f.counter}.` : 'It can’t hit back.'}</p></div><button class="go" id="b-fire">Attack</button>`;
        $('b-fire').onclick = fire;
    } else if (mode?.d) {
        box.innerHTML = `${pic(mode.d)}<div><h2>${esc(mode.d.name)}</h2><p>${mode.d.role === 'strike' ? 'Tap an enemy outlined in red.' : 'Tap a highlighted tile to place it. It can act next turn.'}</p></div><button id="b-cancel">Cancel</button>`; $('b-cancel').onclick = clear;
    } else if (u) {
        const d = defOf(u), mine = !u.side, tip = !mine ? 'Dashed line shows how far it can hit.' : u.acted ? 'Done for this turn.' : hits.length ? 'Tap a red target to see what an attack would do.' : canStep(u) ? (u.moved ? 'Tap a white tile to keep moving.' : d.heavy ? 'Tap a white tile to move. It can’t attack after moving.' : 'Tap a white tile to move.') : d.heavy && u.moved ? 'Moved, so it can’t attack until next turn.' : 'No moves or targets left.';
        box.innerHTML = `${pic(d)}<div><h2>${esc(d.name)}</h2><p>${ROLES[d.role].label} · Strength ${u.hp}/${d.maxHp}<br>${mine ? `<b style="color:var(--ink)">${movesLeft(u)} of ${d.move} moves left</b>` : `Moves ${d.move}`} · Range ${reachText(d)} · Sees ${sightOf(S, u)}</p><p class="${mine && hits.length ? 'warn' : ''}">${tip}</p></div><button class="full" id="b-card">Full<br>card</button>`; $('b-card').onclick = () => openCard(d, u);
    } else { box.className = 'plain'; const n = S.units.filter(ready).length; box.innerHTML = `<h2>${S.side ? `${NAMES[S.factions[1]]} is moving` : n ? `${n} unit${n > 1 ? 's' : ''} ready` : 'All units have acted'}</h2><p>Hold the round flag hubs: each one scores a point every turn. First to ${WIN_POINTS} wins, or drive a ground unit onto the enemy headquarters.</p>`; }
    $('b-undo').disabled = !undo.length || busy; $('b-next').disabled = $('b-end').disabled = $('b-buy').disabled = busy || !!S.over;
}
function side(d, u) { if (innerWidth >= 900) $('side').innerHTML = d ? cardHTML(d, u) : '<article class="card"><h2>Unit card</h2><p class="sub">Point at any unit on the map to see its full card here.</p></article>'; }
function refresh() {
    const u = S.units.find(o => o.id === sel), t = S.units.find(o => o.id === aim); if (!u) sel = null; if (!t) aim = null;
    moves = u && !u.side && canMove(S, u) && !busy ? reach(S, u) : null;
    hits = busy ? [] : u && !u.side ? targets(S, u) : mode?.d?.role === 'strike' ? strikeTargets(S, 0, mode.d) : [];
    for (const o of S.units) if (canSee(S, 0, o) && !S.stats.seen.includes(o.d)) S.stats.seen.push(o.d);
    header(); info(); draw();
}
function clear() { sel = aim = mode = null; refresh(); }
const canStep = u => canMove(S, u) && [...reach(S, u).values()].some(e => !e.pass && (e.x !== u.x || e.y !== u.y));
const ready = u => !u.side && !u.acted && (canStep(u) || targets(S, u).length > 0);
const save = () => store.set(SAVE, S);

// ── PLAYER ACTIONS ──
async function act(ev) {
    if (!ev) return; const token = run; busy = true; aim = null; mode = null; hits = []; moves = null; hoverOff(); header(); info(); save();
    await play(ev); if (token !== run) return; busy = false; save(); refresh(); if (S.over) finish();
}
function select(u) { mode = aim = null; sel = u.id; sfx('beep'); refresh(); side(defOf(u), u); }
function fire() {
    const t = S.units.find(o => o.id === aim), u = S.units.find(o => o.id === sel); if (!t || busy) return; undo = [];
    act(mode?.d ? doStrike(S, 0, mode.d, t) : doAttack(S, u, t));
}
function tap(x, y) {
    if (busy || S.over || S.side) return;
    const at = S.units.find(o => o.x === x && o.y === y && canSee(S, 0, o)), u = S.units.find(o => o.id === sel);
    if (mode?.d && mode.d.role !== 'strike') { if (mode.tiles.some(p => p.x === x && p.y === y)) { undo = []; act(doDeploy(S, 0, mode.d, x, y)); } else clear(); return; }
    if (at && hits.some(h => h.id === at.id)) { if (aim === at.id) return fire(); aim = at.id; sfx('beep'); side(defOf(at), at); return refresh(); }
    if (mode) return clear();
    if (at) return at.id === sel ? clear() : select(at);
    const e = moves?.get(y * W + x);
    if (u && e && !e.pass) { const before = clone(S), ev = doMove(S, u, x, y); if (ev) undo = ev.revealed ? [] : [...undo, before]; return act(ev); }
    clear();
}
$('b-next').onclick = () => { const r = S.units.filter(ready); if (r.length) select(r[(r.findIndex(o => o.id === sel) + 1) % r.length]); };
$('b-undo').onclick = () => { if (!undo.length || busy) return; S = undo.pop(); aim = mode = null; view = clone(S.units); save(); refresh(); };
$('b-end').onclick = async () => { if (busy || S.over || S.side) return; undo = []; sel = aim = mode = null; endTurn(S); save(); enemyTurn(); };
async function enemyTurn() {
    const token = run; busy = true; refresh(); await banner(`${NAMES[S.factions[1]]}’s turn`);
    let ev, n = 0;
    while (token === run && !S.over && n++ < 80 && (ev = aiStep(S))) { await play(ev); if (token !== run) return; header(); if (ev.some(e => 'fire hit hub'.includes(e.t))) await new Promise(r => setTimeout(r, 150)); }
    if (token !== run) return;
    aiFinish(S);
    if (!S.over) { const e = endTurn(S); save(); await play(e); if (token !== run) return; if (!S.over) { sfx('beep'); header(); await banner('Your turn', 600); } }
    if (token !== run) return; busy = false; refresh(); if (S.over) finish();
}

// ── REINFORCEMENTS ──
$('b-buy').onclick = () => {
    clear(); const groups = [['Ground forces', ['tank', 'ifv']], ['Artillery and air defence', ['arty', 'ad']], ['Drones', ['recon', 'kami', 'ucav']], ['Aircraft', ['heli', 'jet']], ['Naval', ['sub', 'usv']], ['Missile strikes', ['strike']]], R = roster(S.factions[0]);
    $('sheet-body').innerHTML = `<div class="shop"><h2 style="font:800 26px/1.1 var(--head)">You have ${S.cp[0]} supply</h2><p class="sub">Tap a picture for the full card, or the cost to buy.</p>${groups.map(([n, rs]) => { const L = R.filter(d => rs.includes(d.role)); return L.length ? `<h3>${n}</h3>` + L.map(d => { const no = whyNot(S, 0, d); return `<div class="item"><button data-card="${d.id}" aria-label="Full card for ${esc(d.name)}">${pic(d)}</button><button data-card="${d.id}"><b>${esc(d.name)}</b><span>${no || (d.role === 'strike' ? 'Hits any enemy you can see' : `Moves ${d.move} · Range ${reachText(d)} · Sees ${d.sight}`)}</span></button><button class="go" data-buy="${d.id}" ${no ? 'disabled' : ''}>${costOf(S, 0, d)}<small>supply</small></button></div>`; }).join('') : ''; }).join('')}</div>`;
    $('sheet').showModal(); $('sheet').scrollTop = 0;
};
$('sheet-body').onclick = e => {
    const b = e.target.closest('button'); if (!b) return;
    if (b.dataset.card) { const d = DEFS[b.dataset.card]; $('sheet-body').innerHTML = `<button id="b-back" style="margin-bottom:12px">Back to list</button>` + cardHTML(d); $('b-back').onclick = ev => { ev.stopPropagation(); $('sheet').close(); $('b-buy').click(); }; $('sheet').scrollTop = 0; }
    if (b.dataset.buy) { const d = DEFS[b.dataset.buy]; $('sheet').close(); sel = aim = null; mode = { d, tiles: d.role === 'strike' ? null : deployTiles(S, 0, d) }; side(d); refresh(); }
};
$('b-close').onclick = () => $('sheet').close();
for (const id of ['sheet', 'menu']) $(id).onclick = e => { if (e.target === $(id) && (id !== 'menu' || S?.started)) $(id).close(); };
$('menu').addEventListener('cancel', e => { if (!S?.started) e.preventDefault(); });

// ── MENU ──
function menu(result) {
    const P = (k, opts) => `<div class="pick" data-k="${k}">${opts.map(([v, n, s]) => `<button data-v="${v}" aria-pressed="${prefs[k] === v}">${n}${s ? `<small>${s}</small>` : ''}</button>`).join('')}</div>`;
    $('menu-body').innerHTML = `${result || '<h1>Kombat-War: Frontline</h1>'}
    ${P('side', [['UA', 'Ukraine', 'Fewer units, one extra supply a turn'], ['RU', 'Russia', 'Bigger choice of units and missiles']])}
    ${P('map', MAPS.map(m => [m.id, m.name, m.blurb]))}
    ${P('level', [['easy', 'Easy'], ['normal', 'Normal'], ['hard', 'Hard']])}
    <button class="go" id="b-start" style="min-height:54px;font-size:21px">Start new battle</button>
    ${S?.started && !S.over ? '<button id="b-resume">Back to battle</button>' : ''}
    <ul><li><b>Goal:</b> hold hubs to score. First to ${WIN_POINTS} points wins. Starting your turn with a ground unit on the enemy headquarters wins at once.</li>
    <li><b>Each turn:</b> each unit has movement points to spend in as many steps as you like, shown as dots above it. Forests and hills cost ground units 2. Attacking ends that unit’s turn. Artillery, submarines and one-way drones can’t attack after moving.</li>
    <li><b>Fog:</b> you only see what your units can see. Forest hides ground units until you are 2 tiles away.</li>
    <li><b>Air defence:</b> each battery stops one drone or missile near it per round, so a cheap drone can clear the way for a costly missile.</li>
    <li><b>Cover:</b> towns, forests and hills cut damage. Ground units on a town or your own hub repair 15 a turn.</li>
    <li><b>Cards:</b> point at a unit with a mouse, or press and hold it on a phone, to read its full card.</li></ul>
    <button id="b-mute">Sound: ${prefs.mute ? 'off' : 'on'}</button>`;
    if (!$('menu').open) $('menu').showModal(); $('menu').scrollTop = 0;
}
$('menu-body').onclick = e => {
    const b = e.target.closest('button'); if (!b) return; const k = b.parentElement.dataset.k;
    if (k) { prefs[k] = b.dataset.v; b.parentElement.querySelectorAll('button').forEach(o => o.setAttribute('aria-pressed', o === b)); }
    if (b.id === 'b-mute') { prefs.mute = !prefs.mute; b.textContent = `Sound: ${prefs.mute ? 'off' : 'on'}`; }
    if (b.id === 'b-resume') $('menu').close();
    if (b.id === 'b-start') { $('menu').close(); start(newGame(prefs.side, prefs.map, prefs.level)); }
    store.set(PREFS, prefs);
};
$('b-menu').onclick = () => menu();
function finish() {
    const w = S.over.winner === 0; sfx(w ? 'win' : 'lose');
    const why = { hq: w ? 'Your ground forces took the enemy headquarters.' : 'The enemy took your headquarters.', points: w ? 'You held the hubs long enough to win.' : 'The enemy held the hubs for longer.', time: 'The battle ran out of turns, so points decided it.' }[S.over.why];
    menu(`<h1>${w ? 'Victory' : 'Defeat'} on turn ${S.turn}</h1><p>${why} You lost ${S.stats.lost[0]} unit${S.stats.lost[0] === 1 ? '' : 's'} and destroyed ${S.stats.lost[1]}. You came across ${S.stats.seen.length} of the ${DEFS.length} different units.</p>`);
}
function start(s) { run++; S = s; S.started = true; busy = false; undo = []; fx = []; view = clone(S.units); $('banner').classList.remove('on'); clear(); side(); fit(); save(); if (S.over) finish(); else if (S.side) enemyTurn(); }

// ── POINTER ── tap to act, hover (mouse) or press and hold (touch) for the full card
const spot = e => { const b = cv.getBoundingClientRect(); return [Math.floor((e.clientX - b.left) / b.width * W), Math.floor((e.clientY - b.top) / b.height * H)]; };
const seenAt = (x, y) => S?.units.find(o => o.x === x && o.y === y && canSee(S, 0, o));
let hold = 0, held = false, down = null;
function hoverOff() { hoverId = null; $('hover').hidden = true; }
cv.addEventListener('pointermove', e => {
    if (down && Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 10) clearTimeout(hold);
    if (e.pointerType !== 'mouse' || !S || busy) return;
    const u = seenAt(...spot(e)); if (!u) return hoverOff(); if (u.id === hoverId) return; hoverId = u.id;
    if (innerWidth >= 900) return side(defOf(u), u);
    const h = $('hover'); h.innerHTML = cardHTML(defOf(u), u); h.hidden = false; const b = h.getBoundingClientRect();
    h.style.left = (innerWidth - b.width) / 2 + 'px'; h.style.top = clamp(e.clientY > innerHeight / 2 ? e.clientY - b.height - 40 : e.clientY + 40, 6, Math.max(6, innerHeight - b.height - 6)) + 'px';
});
cv.addEventListener('pointerleave', hoverOff);
cv.addEventListener('pointerdown', e => { held = false; down = [e.clientX, e.clientY]; clearTimeout(hold); if (e.pointerType !== 'mouse') { const p = spot(e); hold = setTimeout(() => { const u = seenAt(...p); if (u) { held = true; openCard(defOf(u), u); } }, 420); } });
cv.addEventListener('pointerup', () => { clearTimeout(hold); down = null; });
cv.addEventListener('pointercancel', () => { clearTimeout(hold); down = null; });
cv.addEventListener('contextmenu', e => e.preventDefault());
cv.addEventListener('click', e => { if (held) { held = false; return; } hoverOff(); tap(...spot(e)); });
addEventListener('keydown', e => { if (document.querySelector('dialog[open]') || !S) return; if (e.key === 'Escape' && !busy) clear(); if (e.key === 'n') $('b-next').click(); if (e.key === 'u') $('b-undo').click(); if (e.key === 'e') $('b-end').click(); });

// ── START ──
const sizeWatch = new ResizeObserver(fit); sizeWatch.observe($('stage'));
document.fonts?.ready.then(() => draw());
const saved = store.get(SAVE);
if (saved?.v === 1 && saved.started && !saved.over && saved.units.every(u => DEFS[u.d])) start(saved);
else { start(newGame(prefs.side, prefs.map, prefs.level)); S.started = false; menu(); }
if ('serviceWorker' in navigator && location.protocol === 'https:') navigator.serviceWorker.register('./sw.js').catch(() => { });
}
