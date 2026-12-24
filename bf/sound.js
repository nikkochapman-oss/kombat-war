// Kombat-War 3D — sound. Everything is synthesised with Web Audio; there are no audio files.
//
//   Sound.unlock()               call inside every tap: starts the sound, or starts it afresh after the page was hidden
//   Sound.play(name, opts)       near 0..1, pan -1..1, size 0..1
//                                optional: shots (rounds in a burst), dur (seconds, for incoming and drone_dive)
//                                returns { stop() }; one call plays a whole burst; calls for each round merge into it
//   Sound.loop(name, on, opts)   near and pan are optional and can be changed by calling again
//   Sound.render(name, opts)     test helper: renders a sound or loop off-line to an AudioBuffer
//
// How it fits together: a Rig owns one audio context (live or offline) with its master chain and reverb.
// Each play() makes a Voice: synth layers -> distance low-pass -> level -> pan -> master, plus a reverb send.
const Sound = (() => {
    'use strict';
    const MAX_VOICES = 24;
    const rand = (a, b) => a + Math.random() * (b - a);
    const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
    const num = (v, fallback) => Number.isFinite(v) ? v : fallback;

    // ---------------------------------------------------------------- shared buffers, built once per sample rate
    const cache = new Map();
    function cached(ctx, key, make) {
        const id = key + '@' + ctx.sampleRate;
        if (!cache.has(id)) cache.set(id, make());
        return cache.get(id);
    }
    function bake(ctx, seconds, channels, fill) {
        const n = Math.floor(seconds * ctx.sampleRate), buf = ctx.createBuffer(channels, n, ctx.sampleRate);
        for (let c = 0; c < channels; c++) fill(buf.getChannelData(c), ctx.sampleRate, c);
        return buf;
    }
    function normalise(d, peak) {
        let m = 1e-9;
        for (let i = 0; i < d.length; i++) m = Math.max(m, Math.abs(d[i]));
        for (let i = 0; i < d.length; i++) d[i] *= peak / m;
    }
    // Blend the end into the start so a long noise loop has no click at the join.
    function seamless(d, fade) {
        const n = d.length;
        for (let i = 0; i < fade; i++) { const k = i / fade; d[n - fade + i] = d[n - fade + i] * (1 - k) + d[i] * k * k; }
        const last = d[n - 1] - d[0];
        for (let i = 0; i < fade; i++) d[n - fade + i] -= last * (i / fade);
    }
    const BUFFERS = {
        white: ctx => bake(ctx, 2, 1, d => { for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1; }),
        pink: ctx => bake(ctx, 3, 1, (d, sr) => {
            let a = 0, b = 0, c = 0;
            for (let i = 0; i < d.length; i++) {
                const w = Math.random() * 2 - 1;
                a = .99765 * a + w * .099; b = .963 * b + w * .2965; c = .57 * c + w * 1.0527;
                d[i] = a + b + c + w * .1848;
            }
            normalise(d, 1); seamless(d, sr * .05 | 0);
        }),
        brown: ctx => bake(ctx, 4, 1, (d, sr) => {
            let v = 0;
            for (let i = 0; i < d.length; i++) { v = v * .995 + (Math.random() * 2 - 1) * .1; d[i] = v; }
            normalise(d, 1); seamless(d, sr * .1 | 0);
        }),
        // Open-air echo: a few early slaps off tree lines, then a tail that gets duller as it fades.
        echo: ctx => bake(ctx, 1.9, 2, (d, sr, ch) => {
            let lp = 0;
            for (let i = 0; i < d.length; i++) {
                const t = i / sr, k = .55 * Math.exp(-t * 1.6) + .05;
                lp += ((Math.random() * 2 - 1) - lp) * k;
                d[i] = lp * Math.exp(-t * 3.6) * Math.min(1, t / .03) * .5;
            }
            for (const [at, g] of [[.047, .5], [.11, .42], [.19, .33], [.31, .22], [.47, .14]]) {
                const s = Math.floor((at + ch * .009) * sr), len = Math.floor(.02 * sr);
                for (let i = 0; i < len; i++) d[s + i] += (Math.random() * 2 - 1) * g * (1 - i / len);
            }
        }),
        // Track links clattering over the wheels.
        clatter: ctx => bake(ctx, 2.4, 1, (d, sr) => {
            const links = 26;
            for (let k = 0; k < links; k++) {
                const at = Math.floor((k + rand(-.12, .12)) / links * d.length), f = rand(620, 1500), g = rand(.35, 1);
                for (let i = 0; i < sr * .07; i++) {
                    const t = i / sr, e = Math.exp(-t * 70) * Math.min(1, i / 30);
                    d[(at + i + d.length) % d.length] += g * e * (Math.sin(6.283 * f * t) * .5 + Math.sin(6.283 * f * 1.73 * t) * .25 + (Math.random() - .5) * .8);
                }
            }
            normalise(d, .8);
        }),
        // Six people walking on dry grass: soft heel, then a crunch.
        steps: ctx => bake(ctx, 3.3, 1, (d, sr) => {
            for (let man = 0; man < 6; man++) for (let s = 0; s < 6; s++) {
                const at = Math.floor(((s + man * .163 + rand(-.05, .05)) / 6) * d.length), g = rand(.35, 1), bright = rand(.12, .35);
                let lp = 0, lp2 = 0;
                for (let i = 0; i < sr * .16; i++) {
                    const t = i / sr, grit = Math.random() < .3 ? 1 : .35;
                    lp += ((Math.random() * 2 - 1) - lp) * bright; lp2 += (lp - lp2) * .02;
                    const e = Math.min(1, t / .012) * Math.exp(-t * 32);
                    d[(at + i + d.length) % d.length] += g * ((lp - lp2) * grit * e + Math.sin(6.283 * (150 - t * 400) * t) * .16 * Math.exp(-t * 45) * Math.min(1, t / .004));
                }
            }
            normalise(d, .8);
        }),
        // A sparse summer field: skylark-like trills and single calls, left and right.
        birds: ctx => bake(ctx, 29, 2, (d, sr, ch) => {
            for (let k = 0; k < 9; k++) {
                const start = (k + rand(.1, .8)) / 9 * 28, base = rand(2300, 3900), notes = Math.floor(rand(2, 8)), g = rand(.15, .8), gap = rand(.085, .19), bend = rand(-700, 800);
                for (let n = 0; n < notes; n++) {
                    const s = Math.floor((start + n * gap) * sr), len = Math.floor(rand(.045, .085) * sr), f0 = base * rand(.93, 1.09);
                    let ph = 0;
                    for (let i = 0; i < len && s + i < d.length; i++) {
                        const u = i / len; ph += 6.283 * (f0 + bend * u) / sr;
                        d[s + i] += Math.sin(ph) * g * Math.pow(Math.sin(Math.PI * u), 2);
                    }
                }
            }
        }),
        // Far-off shelling: dull rolls with long gaps.
        rumble: ctx => bake(ctx, 41, 1, (d, sr) => {
            for (const at of [3, 4.1, 13.5, 21, 21.7, 23.2, 33]) {
                const s = Math.floor((at + rand(0, 1.5)) * sr), g = rand(.4, 1);
                let a = 0, b = 0;
                for (let i = 0; i < sr * 3 && s + i < d.length; i++) {
                    const t = i / sr; a += ((Math.random() * 2 - 1) - a) * .03; b += (a - b) * .03;
                    d[s + i] += b * g * Math.min(1, t / .09) * Math.exp(-t * 1.9) * (1 + .5 * Math.sin(t * 17));
                }
            }
            normalise(d, .9);
        }),
    };
    const buffer = (ctx, name) => cached(ctx, name, () => BUFFERS[name](ctx));

    // Soft-clip curve. The input is divided by `span` first, because a WaveShaper only accepts -1..1.
    function clipCurve(span, drive, ceiling) {
        const c = new Float32Array(2049);
        for (let i = 0; i < c.length; i++) c[i] = Math.tanh((i / 1024 - 1) * span * drive) * ceiling;
        return c;
    }
    const GUN_CURVE = clipCurve(4, 1.5, .8), MASTER_CURVE = clipCurve(4, 1, .92);
    function clipper(ctx, curve) {
        const pre = ctx.createGain(), sh = ctx.createWaveShaper();
        pre.gain.value = .25; sh.curve = curve; pre.connect(sh);
        return { input: pre, output: sh };
    }

    // ---------------------------------------------------------------- a voice: one sound being played
    class Voice {
        constructor(rig, name, level, o) {
            const ctx = rig.ctx;
            this.rig = rig; this.ctx = ctx; this.name = name; this.nodes = []; this.live = 0; this.done = false;
            this.pitch = 1; this.size = o.size; this.o = o; this.loudness = level * (.25 + .75 * o.near);
            this.fade = this.add(ctx.createGain());
            this.far = this.add(ctx.createBiquadFilter()); this.far.type = 'lowpass'; this.far.Q.value = .3;
            this.gain = this.add(ctx.createGain());
            this.send = this.add(ctx.createGain());
            this.pan = ctx.createStereoPanner ? this.add(ctx.createStereoPanner()) : null;
            this.level = level; this.wet = o.wet;
            this.place(o.near, o.pan, 0);
            this.fade.connect(this.far); this.far.connect(this.gain);
            if (this.pan) { this.gain.connect(this.pan); this.pan.connect(rig.input); } else this.gain.connect(rig.input);
            this.gain.connect(this.send); this.send.connect(rig.echo);
            this.out = this.fade;
        }
        // Far sounds are quieter, duller and have more echo.
        place(near, pan, glide) {
            const t = this.ctx.currentTime, set = (p, v) => glide ? p.setTargetAtTime(v, t, glide) : (p.value = v);
            set(this.far.frequency, Math.min(this.ctx.sampleRate * .45, 700 * Math.pow(28, near)));
            set(this.gain.gain, this.level * (.2 + .8 * Math.pow(near, 1.3)));
            set(this.send.gain, this.wet * (1.5 - .5 * near));
            if (this.pan) set(this.pan.pan, pan * .8);
        }
        add(node) { this.nodes.push(node); return node; }
        // Route the layers that follow through soft clipping, for weight.
        driven() { const c = clipper(this.ctx, GUN_CURVE); this.add(c.input); this.add(c.output); c.output.connect(this.fade); return c.input; }
        source(node, t, end, offset) {
            this.add(node); this.live++;
            node.onended = () => { if (--this.live <= 0) this.free(); };
            offset === undefined ? node.start(t) : node.start(t, offset);
            if (end !== undefined) node.stop(end);
            return node;
        }
        envelope(t, attack, hold, dur, g) {
            const e = this.add(this.ctx.createGain()), p = e.gain;
            p.setValueAtTime(0, t); p.linearRampToValueAtTime(g, t + attack);
            if (hold) p.setValueAtTime(g, t + attack + hold);
            p.exponentialRampToValueAtTime(g * .001, t + Math.max(dur, attack + hold + .01));
            p.linearRampToValueAtTime(0, t + Math.max(dur, attack + hold + .01) + .005);
            return e;
        }
        // Noise layer: buf, type of filter, sweep f0 -> f1 over `sweep` seconds, q, dur, g, attack, hold.
        noise(t, { buf = 'white', type = 'lowpass', f0 = 1000, f1 = f0, q = .7, dur = .2, sweep = dur, g = 1, attack = .001, hold = 0, to = this.out }) {
            const s = this.ctx.createBufferSource(), f = this.add(this.ctx.createBiquadFilter()), e = this.envelope(t, attack, hold, dur, g);
            const b = buffer(this.ctx, buf), top = this.ctx.sampleRate * .45;
            s.buffer = b; s.loop = true; f.type = type; f.Q.value = q;
            f.frequency.setValueAtTime(Math.min(top, f0 * this.pitch), t);
            if (f1 !== f0) f.frequency.exponentialRampToValueAtTime(Math.min(top, f1 * this.pitch), t + sweep);
            this.source(s, t, t + dur + .02, Math.random() * (b.duration - .1));
            s.connect(f); f.connect(e); e.connect(to);
        }
        // Tone layer: wave, sweep f0 -> f1 over `sweep` seconds, dur, g, attack, hold.
        tone(t, { wave = 'sine', f0 = 200, f1 = f0, dur = .2, sweep = dur, g = 1, attack = .002, hold = 0, detune = 0, to = this.out }) {
            const s = this.ctx.createOscillator(), e = this.envelope(t, attack, hold, dur, g);
            s.type = wave; s.detune.value = detune;
            s.frequency.setValueAtTime(f0 * this.pitch, t);
            if (f1 !== f0) s.frequency.exponentialRampToValueAtTime(f1 * this.pitch, t + sweep);
            this.source(s, t, t + dur + .02);
            s.connect(e); e.connect(to);
        }
        stop(seconds = .03) {
            if (this.done || this.stopping) return;
            this.stopping = true;
            const t = this.ctx.currentTime, p = this.fade.gain;
            try {
                p.cancelScheduledValues(t); p.setValueAtTime(p.value, t); p.linearRampToValueAtTime(0, t + seconds);
                for (const n of this.nodes) if (n.stop) n.stop(t + seconds + .01);
                setTimeout(() => this.free(), seconds * 1000 + 120);   // in case a browser never reports the end
            } catch (e) { this.free(); }
        }
        free() {
            if (this.done) return;
            this.done = true;
            for (const n of this.nodes) { n.onended = null; try { n.disconnect(); } catch (e) { /* already gone */ } }
            this.nodes.length = 0;
            this.rig.voices.delete(this);
        }
    }

    // ---------------------------------------------------------------- the sounds. v = voice, t = start time, z = size 0..1
    // A single gunshot: crack (what a phone plays), punch (weight in the low mids), thump (sub-bass for headphones).
    function shot(v, t, to, { crack, crackHz, crackDur, punch, punchHz, punchDur, low, lowEnd, lowDur, lowG }) {
        v.noise(t, { type: 'highpass', f0: crackHz, dur: crackDur, g: crack, attack: .0005, to });
        v.noise(t, { f0: punchHz, f1: punchHz * .2, q: 1, dur: punchDur, g: punch, to });
        v.tone(t, { wave: 'triangle', f0: low, f1: lowEnd, dur: lowDur, sweep: lowDur * .6, g: lowG, attack: .001, to });
    }
    function boom(v, t, z, { bright, body, tail, sub }) {
        const d = v.driven();
        v.noise(t, { type: 'highpass', f0: 1200, dur: .04 + .03 * z, g: bright, attack: .0005, to: d });
        v.noise(t, { f0: 2600 - 900 * z, f1: 170, q: .9, dur: body, g: 1.5, attack: .002, to: d });
        v.tone(t, { f0: 150 - 45 * z, f1: 36, dur: sub, sweep: sub * .5, g: .85, to: d });
        v.tone(t, { wave: 'triangle', f0: 330 - 90 * z, f1: 85, dur: sub * .55, sweep: sub * .4, g: .8, to: d });
        v.noise(t + .03, { buf: 'pink', f0: 1500, f1: 200, dur: tail, g: 1, attack: .05, to: d });
        // The tail rolls: a few softer swells, each duller than the last.
        for (let i = 1; i <= 3; i++) v.noise(t + tail * (.13 * i + rand(0, .05)), { buf: 'pink', f0: 900 / i, f1: 160, dur: tail * .6, g: .75 / i, attack: .07, to: d });
    }
    // Loose earth and stones coming back down.
    function debris(v, t, count, spread, g) {
        for (let i = 0; i < count; i++) v.noise(t + rand(.1, 1) * spread, { type: 'bandpass', f0: rand(700, 3200), q: 2.5, dur: rand(.025, .07), g: g * rand(.3, 1) });
    }
    function clang(v, t, base, dur, g) {
        [1, 1.51, 2.27, 3.13, 4.41].forEach((r, i) => v.tone(t, { f0: base * r, f1: base * r * .985, dur: dur / (1 + i * .45), g: g / (1 + i * .6), attack: .001 }));
    }
    // Soft mallet note for the interface: a round tone, a quick quiet overtone and a felt tap.
    function mallet(v, t, f, dur, g) {
        v.tone(t, { f0: f, dur, g, attack: .006 });
        v.tone(t, { f0: f * 2, dur: dur * .5, g: g * .22, attack: .005 });
        v.tone(t, { f0: f * 3.98, dur: dur * .16, g: g * .1, attack: .003 });
        v.noise(t, { f0: 900, dur: .03, g: g * .25, attack: .003 });
    }
    function pad(v, t, notes, dur, g) {
        for (const f of notes) for (const cents of [-5, 5]) v.tone(t, { wave: 'triangle', f0: f, dur, g: g / notes.length, attack: dur * .22, hold: dur * .15, detune: cents });
    }
    function whoosh(v, t, dur, f0, peak, g) {
        v.noise(t, { type: 'bandpass', f0, f1: peak, q: .9, dur, sweep: dur * .35, g, attack: dur * .12 });
        v.noise(t, { buf: 'pink', f0: peak * .9, f1: 260, q: .6, dur, g: g * 1.1, attack: dur * .1 });
    }
    function rotors(v, t, dur, f0, f1, g, cut) {
        const lp = v.add(v.ctx.createBiquadFilter()); lp.type = 'lowpass'; lp.Q.value = 1.2; lp.connect(v.out);
        lp.frequency.setValueAtTime(f0 * 4, t); lp.frequency.exponentialRampToValueAtTime(f1 * 5, t + dur);
        for (const r of [1, 1.013, 1.037, 1.5]) v.tone(t, { wave: 'sawtooth', f0: f0 * r, f1: f1 * r, dur: cut ? dur + 1.2 : dur, sweep: cut ? dur : dur * .7, hold: cut ? dur * .8 : dur * .3, g: g * (r === 1.5 ? .5 : 1), attack: cut ? dur * .15 : .06, to: lp });
        if (cut) { v.out.gain.setValueAtTime(1, t + dur - .006); v.out.gain.linearRampToValueAtTime(0, t + dur); }
    }

    // [synth, level, echo send]. Levels were set by measuring every sound off-line so blasts > guns > impacts > movement > interface > ambient.
    const S = {
        tank_gun: [(v, t, z) => boom(v, t, z, { bright: 2.6, body: .38, tail: 3.4, sub: .5 }), 1.2, .5],
        autocannon: [(v, t, z, o) => {
            const d = v.driven(), n = o.shots || 3;
            for (let i = 0; i < n; i++) {
                const s = t + i * .175 + rand(0, .008);
                shot(v, s, d, { crack: 1.1, crackHz: 1500, crackDur: .035, punch: 1.8, punchHz: 1900, punchDur: .15, low: 270, lowEnd: 62, lowDur: .17, lowG: 1.5 });
                v.tone(s + .07, { f0: 980, f1: 900, dur: .035, g: .1 });
            }
            v.noise(t + n * .175 - .1, { buf: 'pink', f0: 900, f1: 220, dur: .7, g: .5, attack: .03, to: d });
        }, 1.41, .35],
        hmg: [(v, t, z, o) => {
            const d = v.driven(), n = o.shots || 4;
            for (let i = 0; i < n; i++) shot(v, t + i * .135 + rand(0, .006), d, { crack: 1.2, crackHz: 1900, crackDur: .028, punch: 1.5, punchHz: 2500, punchDur: .1, low: 340, lowEnd: 95, lowDur: .1, lowG: 1.1 });
        }, 1.51, .3],
        mg: [(v, t, z, o) => {
            const d = v.driven(), n = o.shots || 8;
            for (let i = 0; i < n; i++) shot(v, t + i * .074 + rand(0, .005), d, { crack: 1, crackHz: 2300, crackDur: .02, punch: 1, punchHz: 3300, punchDur: .052, low: 520, lowEnd: 190, lowDur: .045, lowG: .55 });
        }, 1.41, .25],
        rifles: [(v, t, z, o) => {
            const d = v.driven(), n = o.shots || 11;
            for (let i = 0; i < n; i++) {
                const g = rand(.45, 1), hz = rand(1500, 2900);
                shot(v, t + (i ? (i + rand(-.6, .6)) * .1 : 0), d, { crack: 1.2 * g, crackHz: hz, crackDur: .022, punch: .8 * g, punchHz: hz * 1.1, punchDur: rand(.05, .085), low: rand(430, 620), lowEnd: 180, lowDur: .04, lowG: .4 * g });
            }
        }, 1.39, .4],
        rocket: [(v, t) => {
            const d = v.driven();
            shot(v, t, d, { crack: 1, crackHz: 1000, crackDur: .03, punch: 1.6, punchHz: 1500, punchDur: .16, low: 260, lowEnd: 70, lowDur: .18, lowG: 1.2 });
            whoosh(v, t + .07, .95, 600, 2100, .9);
        }, 1.17, .35],
        missile: [(v, t) => {
            // Soft launch: a dull pop, a short gap, then the motor lights.
            v.noise(t, { f0: 900, f1: 180, dur: .13, g: 1.1, attack: .002 });
            v.tone(t, { wave: 'triangle', f0: 230, f1: 85, dur: .15, g: .9 });
            whoosh(v, t + .19, 1.25, 420, 1500, .95);
            v.tone(t + .19, { wave: 'sawtooth', f0: 170, f1: 110, dur: .9, g: .12, attack: .06 });
        }, 1.2, .35],
        artillery: [(v, t) => {
            v.noise(t, { f0: 1000, f1: 210, q: .8, dur: .55, g: 1.8, attack: .008 });
            v.tone(t, { f0: 105, f1: 38, dur: .7, sweep: .3, g: .7, attack: .006 });
            v.tone(t, { wave: 'triangle', f0: 260, f1: 105, dur: .45, g: 1, attack: .006 });
            for (let i = 0; i < 4; i++) v.noise(t + .15 + i * .3 + rand(0, .1), { buf: 'pink', f0: 520 - i * 80, f1: 140, dur: 1.3, g: .8 / (1 + i * .7), attack: .1 });
        }, .694, .8],
        incoming: [(v, t, z, o) => {
            const dur = clamp(num(o.dur, 1.3), .3, 4);
            v.tone(t, { f0: 1750, f1: 620, dur: dur + .6, sweep: dur, g: .42, attack: dur * .55, hold: dur * .3 });
            v.tone(t, { wave: 'triangle', f0: 1765, f1: 612, dur: dur + .6, sweep: dur, g: .2, attack: dur * .7, hold: dur * .15 });
            v.noise(t, { type: 'bandpass', f0: 2300, f1: 850, q: 3, dur: dur + .6, sweep: dur, g: 1, attack: dur * .8, hold: dur * .1 });
            v.out.gain.setValueAtTime(1, t + dur - .03); v.out.gain.linearRampToValueAtTime(0, t + dur);
        }, .327, .3],
        blast_small: [(v, t, z) => { boom(v, t, z * .5, { bright: 1.7, body: .24, tail: .85, sub: .3 }); debris(v, t, 7, .6, .35); }, 1.08, .4],
        blast_big: [(v, t, z) => { boom(v, t, z, { bright: 2, body: .55, tail: 3, sub: .75 }); debris(v, t + .2, 12, 1.4, .4); }, 1.19, .55],
        airburst: [(v, t) => {
            const d = v.driven();
            shot(v, t, d, { crack: 2.4, crackHz: 1500, crackDur: .06, punch: 1.6, punchHz: 4200, punchDur: .16, low: 480, lowEnd: 120, lowDur: .12, lowG: .9 });
            v.noise(t + .02, { type: 'bandpass', f0: 2400, f1: 700, dur: .7, g: .6, attack: .02 });
            debris(v, t + .1, 12, .5, .3);
        }, 1.06, .7],
        grenade: [(v, t) => {
            const d = v.driven();
            shot(v, t, d, { crack: 1.9, crackHz: 1300, crackDur: .035, punch: 1.8, punchHz: 2400, punchDur: .2, low: 300, lowEnd: 65, lowDur: .2, lowG: 1.2 });
            v.noise(t + .02, { buf: 'pink', f0: 1300, f1: 240, dur: .55, g: .6, attack: .02 });
            debris(v, t, 6, .5, .3);
        }, 1.13, .45],
        smoke_pop: [(v, t) => {
            v.noise(t, { f0: 1100, f1: 260, dur: .1, g: 1, attack: .002 });
            v.tone(t, { wave: 'triangle', f0: 280, f1: 120, dur: .11, g: .8 });
            v.noise(t + .07, { type: 'bandpass', f0: 1800, f1: 950, q: .6, dur: 1.5, g: .5, attack: .12, hold: .15 });
        }, .957, .2],
        bounce: [(v, t) => {
            clang(v, t, 820, .22, .5);
            v.noise(t, { type: 'highpass', f0: 1800, dur: .025, g: .8 });
            const f = rand(1900, 2500);
            v.tone(t + .015, { wave: 'triangle', f0: f, f1: f * .42, dur: .5, g: .32, attack: .01 });
            v.noise(t + .015, { type: 'bandpass', f0: f * 1.1, f1: f * .45, q: 7, dur: .5, g: .9, attack: .01 });
        }, .625, .35],
        hit_metal: [(v, t) => {
            const d = v.driven();
            v.noise(t, { f0: 2600, f1: 350, dur: .12, g: 1.5, to: d });
            v.tone(t, { wave: 'triangle', f0: 260, f1: 90, dur: .16, g: 1.1, to: d });
            clang(v, t, rand(520, 640), .6, .75);
        }, .41, .3],
        drone_dive: [(v, t, z, o) => {
            const dur = clamp(num(o.dur, 1.5), .3, 5);
            rotors(v, t, dur, 230, 640, .2, true);
            v.noise(t, { type: 'bandpass', f0: 700, f1: 2400, q: 1.2, dur: dur + .8, sweep: dur, g: .5, attack: dur * .9 });
        }, .642, .2],
        move_track: [(v, t) => {
            const d = v.driven();
            for (const [f, g] of [[52, .25], [104, .45], [157, .4], [312, .25]]) v.tone(t, { wave: 'sawtooth', f0: f, f1: f * 1.5, dur: .95, sweep: .35, g, attack: .08, hold: .15, to: d });
            v.noise(t, { type: 'bandpass', f0: 380, f1: 620, q: .8, dur: .9, sweep: .4, g: .8, attack: .1, hold: .1, to: d });
            for (let i = 0; i < 6; i++) v.noise(t + .12 + i * .1 + rand(0, .02), { type: 'bandpass', f0: rand(800, 1500), q: 5, dur: .05, g: 1.1 });
        }, .336, .12],
        move_wheel: [(v, t) => {
            const d = v.driven();
            for (const [f, g] of [[78, .25], [157, .45], [236, .35], [390, .2]]) v.tone(t, { wave: 'sawtooth', f0: f, f1: f * 1.6, dur: .85, sweep: .4, g, attack: .07, hold: .15, to: d });
            v.noise(t, { type: 'bandpass', f0: 500, f1: 900, q: .7, dur: .85, sweep: .4, g: .5, attack: .12, hold: .1, to: d });
        }, .33, .12],
        move_foot: [(v, t) => {
            for (let i = 0; i < 5; i++) {
                const s = t + i * .115 + rand(0, .03);
                v.noise(s, { type: 'bandpass', f0: rand(900, 1700), q: .8, dur: .09, g: rand(.5, 1), attack: .008 });
                v.tone(s, { f0: 190, f1: 110, dur: .06, g: .35, attack: .004 });
            }
        }, 1, .06],
        move_drone: [(v, t) => rotors(v, t, .75, 170, 330, .22, false), .462, .1],
        // Interface: notes from one D major pentatonic set, so any two sound fine together.
        select: [(v, t) => mallet(v, t, 587.3, .22, .5), .336, .08],
        tap: [(v, t) => mallet(v, t, 440, .09, .5), .35, 0],
        confirm: [(v, t) => { mallet(v, t, 440, .2, .45); mallet(v, t + .085, 659.3, .32, .5); }, .315, .1],
        denied: [(v, t) => { mallet(v, t, 293.7, .16, .5); mallet(v, t + .11, 246.9, .26, .5); }, .466, .05],
        turn: [(v, t) => { pad(v, t, [293.7, 440, 587.3], 1.2, .55); mallet(v, t, 293.7, .7, .5); mallet(v, t + .16, 440, .7, .4); }, .239, .25],
        hub: [(v, t) => { [440, 587.3, 740].forEach((f, i) => mallet(v, t + i * .11, f, .55, .5)); pad(v, t + .1, [293.7, 440], 1, .3); }, .286, .25],
        win: [(v, t) => {
            [293.7, 370, 440, 587.3, 740].forEach((f, i) => mallet(v, t + i * .15, f, 1.1, .45));
            pad(v, t, [220, 293.7, 370], 1.5, .5); pad(v, t + .75, [293.7, 440, 587.3, 740], 2.6, .75);
        }, .267, .35],
        lose: [(v, t) => {
            [440, 349.2, 293.7, 220].forEach((f, i) => mallet(v, t + i * .27, f, 1, .45));
            pad(v, t, [220, 293.7, 349.2], 1.6, .5); pad(v, t + .95, [174.6, 220, 293.7], 2.5, .7);
        }, .246, .35],
    };
    const UI = new Set(['select', 'tap', 'confirm', 'denied', 'turn', 'hub', 'win', 'lose']);
    // An explosion silences whatever was still falling towards it.
    const IMPACT = new Set(['blast_small', 'blast_big', 'airburst']), FALLING = new Set(['drone_dive', 'incoming']);
    // Seconds a burst lasts. The game may call play() once per round; calls inside a running burst join it.
    const BURST = { autocannon: .42, hmg: .5, mg: .56, rifles: 1.05 };

    // ---------------------------------------------------------------- loops
    function loopBuffer(v, t, buf, rate, g, filter) {
        const s = v.ctx.createBufferSource(), e = v.add(v.ctx.createGain()), b = buffer(v.ctx, buf);
        s.buffer = b; s.loop = true; s.playbackRate.value = rate; e.gain.value = g;
        let last = s;
        if (filter) { const f = v.add(v.ctx.createBiquadFilter()); f.type = filter[0]; f.frequency.value = filter[1]; f.Q.value = filter[2]; s.connect(f); last = f; v.lastFilter = f; }
        last.connect(e); e.connect(v.out);
        v.source(s, t, undefined, Math.random() * b.duration);
        return { rate: s.playbackRate, gain: e.gain, freq: filter && v.lastFilter.frequency };
    }
    function wobble(v, t, param, hz, depth) {
        const s = v.ctx.createOscillator(), g = v.add(v.ctx.createGain());
        s.frequency.value = hz; g.gain.value = depth; s.connect(g); g.connect(param); v.source(s, t);
    }
    // A diesel: low saws through soft clipping and a body resonance, revving up as it sets off.
    function diesel(v, t, f, partials, cutoff, g) {
        const lp = v.add(v.ctx.createBiquadFilter()), out = v.add(v.ctx.createGain()), c = clipper(v.ctx, GUN_CURVE);
        v.add(c.input); v.add(c.output);
        lp.type = 'lowpass'; lp.frequency.value = cutoff; lp.Q.value = 1.6; out.gain.value = g;
        c.output.connect(lp); lp.connect(out); out.connect(v.out);
        for (const [r, amp] of partials) {
            const s = v.ctx.createOscillator(), e = v.add(v.ctx.createGain());
            s.type = 'sawtooth'; e.gain.value = amp; s.connect(e); e.connect(c.input);
            s.frequency.setValueAtTime(f * r * .7, t); s.frequency.exponentialRampToValueAtTime(f * r, t + .5);
            wobble(v, t, s.frequency, .37 * r + .2, f * r * .012);
            v.source(s, t);
        }
        wobble(v, t, out.gain, f / 4, g * .22);
    }
    const LOOPS = {
        ambient: [(v, t) => {
            const wind = loopBuffer(v, t, 'pink', .8, .5, ['bandpass', 420, .5]);
            wobble(v, t, wind.freq, .071, 150); wobble(v, t, wind.gain, .113, .2);
            const leaves = loopBuffer(v, t, 'white', 1, .02, ['bandpass', 3200, .6]);
            wobble(v, t, leaves.gain, .087, .012);
            loopBuffer(v, t, 'birds', 1, .16);
            loopBuffer(v, t, 'rumble', 1, .75, ['lowpass', 420, .5]);
        }, .136, 0, 2.5],
        engine_track: [(v, t) => {
            diesel(v, t, 52, [[1, .4], [2.01, .5], [3, .5], [6.02, .35]], 900, .55);
            loopBuffer(v, t, 'clatter', 1, 1);
            loopBuffer(v, t, 'pink', 1, .9, ['bandpass', 560, .7]);
        }, .245, .06, .2],
        engine_wheel: [(v, t) => {
            diesel(v, t, 78, [[1, .4], [2.01, .5], [3.02, .4], [5, .2]], 1100, .5);
            loopBuffer(v, t, 'pink', 1.2, 1.1, ['bandpass', 800, .6]);
        }, .268, .06, .2],
        drone: [(v, t) => {
            const lp = v.add(v.ctx.createBiquadFilter()); lp.type = 'lowpass'; lp.frequency.value = 1500; lp.Q.value = .8; lp.connect(v.out);
            for (const [f, g, hz] of [[212, .2, .9], [215.5, .2, 1.3], [221, .18, .7], [327, .09, 1.1]]) {
                const s = v.ctx.createOscillator(), e = v.add(v.ctx.createGain());
                s.type = 'sawtooth'; e.gain.value = g; s.connect(e); e.connect(lp);
                s.frequency.setValueAtTime(f * .75, t); s.frequency.exponentialRampToValueAtTime(f, t + .3);
                wobble(v, t, s.frequency, hz, f * .012); v.source(s, t);
            }
            loopBuffer(v, t, 'pink', 1.4, .16, ['bandpass', 1500, .7]);
        }, .264, .05, .15],
        steps: [(v, t) => loopBuffer(v, t, 'steps', 1, .9), .459, .05, .1],
    };

    // ---------------------------------------------------------------- rig: one context and its master chain
    class Rig {
        constructor(ctx, raw) {
            this.ctx = ctx; this.voices = new Set(); this.loops = {};
            this.input = ctx.createGain(); this.echo = ctx.createGain();
            const room = ctx.createConvolver(), wet = ctx.createGain(), low = ctx.createBiquadFilter(), comp = ctx.createDynamicsCompressor(), clip = clipper(ctx, MASTER_CURVE);
            room.buffer = buffer(ctx, 'echo'); wet.gain.value = .6;
            low.type = 'highpass'; low.frequency.value = 32; low.Q.value = .6;
            comp.threshold.value = -12; comp.knee.value = 10; comp.ratio.value = 4; comp.attack.value = .004; comp.release.value = .22;
            this.echo.connect(room); room.connect(wet); wet.connect(this.input);
            this.input.connect(low);
            if (raw) { low.connect(ctx.destination); return; }   // tests: levels before the master chain
            low.connect(comp); comp.connect(clip.input); clip.output.connect(ctx.destination);
        }
        play(name, opts, at) {
            const def = S[name];
            if (!def) return null;
            const o = Object.assign({}, opts), ui = UI.has(name);
            o.near = ui ? 1 : clamp(num(o.near, 1), 0, 1); o.pan = ui ? 0 : clamp(num(o.pan, 0), -1, 1); o.size = clamp(num(o.size, .5), 0, 1);
            o.shots = Number.isFinite(o.shots) ? clamp(Math.round(o.shots), 1, 14) : 0; o.wet = def[2];
            if (BURST[name] && !o.shots) for (const v of this.voices) if (v.name === name && !v.stopping && this.ctx.currentTime - v.born < BURST[name]) return v;
            const level = def[1] * (ui ? 1 : .75 + .5 * o.size);
            if (IMPACT.has(name)) for (const v of this.voices) if (FALLING.has(v.name)) v.stop(.02);
            if (!this.makeRoom(name, level * (.25 + .75 * o.near), ui)) return null;
            const v = new Voice(this, name, level, o);
            this.voices.add(v);
            v.pitch = ui ? rand(.995, 1.005) : rand(.95, 1.05) * (1.1 - .2 * o.size);
            const t = (at === undefined ? this.ctx.currentTime + .005 : at) + (1 - o.near) * .16;
            v.born = t;
            try { def[0](v, t, o.size, o); } catch (e) { v.free(); return null; }
            return v;
        }
        // At the cap, the quietest sound gives way; a newcomer quieter than everything is skipped.
        makeRoom(name, loudness, ui) {
            const now = this.ctx.currentTime;
            let count = 0, same = 0, weakest = null;
            for (const v of this.voices) {
                if (v.stopping) continue;
                count++;
                if (v.name === name && now - v.born < .05) same++;
                if (!weakest || v.loudness < weakest.loudness) weakest = v;
            }
            if (same >= 3) return false;
            if (count < MAX_VOICES) return true;
            if (!ui && weakest.loudness > loudness) return false;
            weakest.stop(.02);
            return true;
        }
        loop(name, on, opts) {
            const def = LOOPS[name], o = opts || {}, near = clamp(num(o.near, 1), 0, 1), pan = clamp(num(o.pan, 0), -1, 1);
            if (!def) return;
            let v = this.loops[name];
            if (!on) { if (v) { delete this.loops[name]; v.stop(.35); } return; }
            if (v) { if (opts) v.place(near, pan, .1); return; }
            v = new Voice(this, name, def[1], { near, pan, size: .5, wet: def[2] });
            const t = this.ctx.currentTime + .005;
            v.fade.gain.setValueAtTime(0, t); v.fade.gain.linearRampToValueAtTime(1, t + def[3]);
            this.loops[name] = v;
            try { def[0](v, t); } catch (e) { v.free(); delete this.loops[name]; }
        }
    }

    // ---------------------------------------------------------------- live playback
    const SILENT = { stop() {} };
    let rig = null, broken = false, muted = false, unlockedAt = -1e9;
    const wanted = {};                       // loops asked for, so they can start once audio is allowed
    const quiet = p => { if (p && p.catch) p.catch(() => {}); };
    // Phones take the speaker away when the page goes to the background or a call comes in. Afterwards the old context
    // may stay silent or crackle for good while claiming to run, so it is never woken again: the next tap builds a new one.
    let stale = false;
    function retire() {
        if (!rig) return;
        stale = true;
        try { quiet(rig.ctx.suspend()); } catch (e) { /* already gone */ }
    }
    document.addEventListener('visibilitychange', () => { if (document.hidden) retire(); });
    window.addEventListener('pagehide', retire);

    function build() {
        const AC = window.AudioContext || window.webkitAudioContext, old = rig;
        if (!AC) { broken = true; return; }
        rig = new Rig(new AC({ latencyHint: 'interactive' }));
        stale = false;
        const { ctx } = rig;
        ctx.addEventListener('statechange', () => { if (ctx.state === 'interrupted' && rig.ctx === ctx) retire(); });
        if (old) { try { quiet(old.ctx.close()); } catch (e) { /* already closed */ } }
        for (const n in wanted) rig.loop(n, true, wanted[n]);
    }
    function wake() {
        if (!rig || stale || muted || rig.ctx.state === 'running') return;
        try {
            // iPhones only open the speaker once something is started inside a tap.
            const s = rig.ctx.createBufferSource(); s.buffer = rig.ctx.createBuffer(1, 1, 22050); s.connect(rig.ctx.destination); s.start();
            quiet(rig.ctx.resume());
        } catch (e) { /* still blocked */ }
    }
    function unlock() {
        if (broken || document.hidden) return;
        try {
            if (!rig || stale) build();
            if (rig && rig.ctx.state !== 'running') unlockedAt = Date.now();
            wake();
        } catch (e) { if (!rig) broken = true; }
    }
    // While the context is asleep nothing is queued, except just after a tap when it is about to start.
    const ready = () => rig && !stale && !muted && (rig.ctx.state === 'running' || Date.now() - unlockedAt < 800);
    return {
        unlock,
        get muted() { return muted; },
        setMuted(b) {
            muted = !!b;
            if (!rig) return;
            try {
                if (muted) { for (const v of rig.voices) v.stop(.02); quiet(rig.ctx.suspend()); }
                else { unlockedAt = Date.now(); wake(); }
            } catch (e) { /* ignore */ }
        },
        play(name, opts) {
            try { return ready() && rig.play(name, opts) || SILENT; } catch (e) { return SILENT; }
        },
        loop(name, on, opts) {
            if (!LOOPS[name]) return;
            if (on) wanted[name] = opts || wanted[name]; else delete wanted[name];
            try { if (rig) rig.loop(name, !!on, opts); } catch (e) { /* ignore */ }
        },
        names: Object.keys(S),
        loops: Object.keys(LOOPS),
        get voices() { return rig ? rig.voices.size : 0; },
        get state() { return !rig ? 'none' : stale ? 'stale' : rig.ctx.state; }, // for tests
        // list: a name, or [[name, opts, atSeconds], ...] to test a mix.
        async render(list, opts, seconds = 5, raw = false, rate = 44100) {
            const ctx = new (window.OfflineAudioContext || window.webkitOfflineAudioContext)(2, Math.ceil(seconds * rate), rate), r = new Rig(ctx, raw);
            // Browsers' compressors open up over the first moments, so sounds start at 0.3 s.
            for (const [n, o, at] of Array.isArray(list) ? list : [[list, opts, 0]]) LOOPS[n] ? r.loop(n, true, o) : r.play(n, o, .3 + (at || 0));
            return ctx.startRendering();
        },
    };
})();
