// Every sound of the game is made here from noise and sine waves when the page loads. There are no recordings.
// src/audio/sound.cpp decides what is heard, how loud and from where. The names below are in the same order as in sound.h.
var FractureSound = (() => {
  const R = 24000, TAU = Math.PI * 2;                                // samples a second
  let seed = 12345;
  const rnd = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296;
  const between = (a, b) => a + (b - a) * rnd(), white = () => rnd() * 2 - 1;
  const silence = s => new Float32Array(Math.ceil(s * R));

  // Building blocks. Each adds to a buffer `o` from time `at`.
  const each = (o, at, len, f) => { const a = Math.max(0, Math.floor(at * R)), n = Math.min(o.length - a, Math.floor(len * R)); for (let i = 0; i < n; i++) o[a + i] += f(i / R, i); };
  const ring = (o, at, freq, decay, amp) => { const p = between(0, TAU); each(o, at, decay * 6, t => Math.sin(p + TAU * freq * t) * Math.exp(-t / decay) * amp); };
  // Noise through a band filter: middle frequency, width (0.1 narrow, 2 wide), fading out.
  const hiss = (o, at, freq, width, decay, amp, attack = 0.001) => {
    let lo = 0, band = 0; const f = 2 * Math.sin(Math.PI * Math.min(freq, R / 6.5) / R), q = Math.min(1.6, width);
    each(o, at, decay * 7 + attack, t => { lo += f * band; band += f * (white() - lo - q * band); return band * amp * Math.min(1, t / attack) * Math.exp(-Math.max(0, t - attack) / decay); });
  };
  const thump = (o, at, from, to, decay, amp) => { let p = 0; each(o, at, decay * 6, t => { p += TAU * (to + (from - to) * Math.exp(-t / (decay * 0.35))) / R; return Math.sin(p) * Math.exp(-t / decay) * amp; }); };
  const lowpass = (o, f, passes = 1) => { for (; passes--;) { const k = 1 - Math.exp(-TAU * f / R); let y = 0; for (let i = 0; i < o.length; i++) o[i] = y += k * (o[i] - y); } return o; };
  const finish = (o, peak = 0.9, drive = 0) => {
    let m = 1e-9; for (const v of o) m = Math.max(m, Math.abs(v));
    if (drive) { for (let i = 0; i < o.length; i++) o[i] = Math.tanh(o[i] / m * drive); m = Math.tanh(drive); }
    const n = o.length, out = Math.min(n, Math.floor(0.03 * R)); for (let i = 0; i < n; i++) o[i] *= peak / m * Math.min(1, (n - 1 - i) / out);
    return o;
  };
  // Runs on without a seam: the end is faded into the beginning.
  const endless = (s, make, peak = 0.6) => {
    const f = Math.floor(0.25 * R), n = Math.floor(s * R), long = make(new Float32Array(n + f)), o = long.slice(0, n);
    for (let i = 0; i < f; i++) { const k = i / f; o[i] = long[i] * Math.sqrt(k) + long[n + i] * Math.sqrt(1 - k); }
    let m = 1e-9; for (const v of o) m = Math.max(m, Math.abs(v)); for (let i = 0; i < n; i++) o[i] *= peak / m;
    return o;
  };
  const drizzle = (o, from, len, count, grain) => { for (let i = 0; i < count; i++) { const x = rnd(); grain(from + len * x * x, 1 - x * 0.8); } };

  const once = {
    Blast: [3, () => { const o = silence(2.6);
      thump(o, 0, 130, 32, 0.42, 1.3); hiss(o, 0, 2200, 1.6, 0.05, 1.2); hiss(o, 0, 420, 1.5, 0.28, 1.1); hiss(o, 0.02, 120, 1.4, 0.55, 1.6);
      drizzle(o, 0.25, 1.8, 36, (t, a) => hiss(o, t, between(500, 2600), 0.6, between(0.008, 0.03), 0.10 * a)); return finish(o, 0.95, 2.2); }],
    Concrete: [4, () => { const o = silence(0.95);
      thump(o, 0, 170, 62, 0.07, 0.8); hiss(o, 0, 900, 1.5, 0.05, 0.9);
      drizzle(o, 0.01, 0.6, 46, (t, a) => hiss(o, t, between(260, 1900), 0.45, between(0.006, 0.03), between(0.2, 0.75) * a)); return finish(o, 0.9, 1.4); }],
    Brick: [4, () => { const o = silence(0.8);
      hiss(o, 0, 1300, 1.3, 0.035, 0.8); thump(o, 0, 240, 110, 0.04, 0.5);
      drizzle(o, 0.01, 0.5, 34, (t, a) => { hiss(o, t, between(700, 3000), 0.35, between(0.005, 0.016), between(0.3, 0.8) * a); ring(o, t, between(1300, 3100), 0.007, 0.25 * a); }); return finish(o, 0.9, 1.2); }],
    Wood: [4, () => { const o = silence(0.7), f = between(260, 420);
      for (const [t, a] of [[0, 1], [between(0.02, 0.05), 0.7], [between(0.07, 0.14), 0.5], [between(0.16, 0.3), 0.3]]) {
        hiss(o, t, between(1500, 2800), 1.2, 0.007, a); for (const m of [1, 2.3, 3.9, 6.1]) ring(o, t, f * m * between(0.94, 1.06), 0.035 / Math.sqrt(m), 0.42 * a / m); }
      drizzle(o, 0.02, 0.4, 22, (t, a) => hiss(o, t, between(1800, 3600), 0.5, 0.005, 0.35 * a)); return finish(o); }],
    Steel: [3, () => { const o = silence(1.7), f = between(150, 230);
      hiss(o, 0, 2500, 1.4, 0.012, 0.8); thump(o, 0, 160, 80, 0.05, 0.5);
      for (const m of [1, 2.32, 2.9, 4.25, 5.63, 7.1, 9.4, 12.2]) ring(o, 0, f * m * between(0.97, 1.03), 0.42 / Math.pow(m, 0.45), 0.55 / Math.pow(m, 0.35)); return finish(o); }],
    Glass: [4, () => { const o = silence(1.1);
      hiss(o, 0, 3600, 1.6, 0.03, 1.2);
      drizzle(o, 0, 0.75, 52, (t, a) => { const f = between(2200, 8200); ring(o, t, f, between(0.008, 0.05), between(0.12, 0.42) * a); ring(o, t, f * 1.37, between(0.006, 0.03), 0.14 * a); }); return finish(o, 0.8); }],
    Soft: [2, () => { const o = silence(0.35); thump(o, 0, 190, 90, 0.05, 1); hiss(o, 0, 600, 1.2, 0.02, 0.5); return finish(o, 0.7); }],
    KnockStone: [4, () => { const o = silence(0.3); thump(o, 0, between(200, 280), 95, 0.03, 0.9); hiss(o, 0, between(700, 1300), 0.9, 0.012, 0.9); hiss(o, between(0.02, 0.05), 1500, 0.7, 0.008, 0.3); return finish(o, 0.8); }],
    KnockWood: [3, () => { const o = silence(0.3), f = between(300, 430); hiss(o, 0, 1200, 1.2, 0.005, 0.6); for (const m of [1, 2.4, 4.1]) ring(o, 0, f * m, 0.03 / m, 0.8 / m); return finish(o, 0.75); }],
    KnockSteel: [3, () => { const o = silence(0.8), f = between(420, 640); hiss(o, 0, 3000, 1.2, 0.004, 0.6); for (const m of [1, 1.84, 2.76, 4.1, 5.4]) ring(o, 0, f * m * between(0.98, 1.02), 0.16 / m, 0.5 / m); return finish(o, 0.7); }],
    KnockGlass: [2, () => { const o = silence(0.3); for (const f of [2300, 3650, 5200]) ring(o, 0, f * between(0.95, 1.05), 0.04, 0.5); return finish(o, 0.55); }],
    Groan: [3, () => { const o = silence(1.3), f0 = between(62, 95); let p = 0, a = 0, b = 0, c = 0, d = 0;
      each(o, 0, 1.3, t => { p += f0 * (1 + 0.35 * Math.sin(t * 5.1 + f0) + 0.06 * white()) / R; const s = (p % 1 < 0.13 ? 1 : 0) - 0.13;
        a += 0.12 * b; b += 0.12 * (s - a - 0.10 * b); c += 0.30 * d; d += 0.30 * (s - c - 0.08 * d); return (b + d * 0.7) * Math.sin(Math.PI * Math.min(1, t / 1.25)); }); return finish(o, 0.8, 1.3); }],
    Scatter: [2, () => { const o = silence(0.9); hiss(o, 0, 1800, 1.6, 0.03, 1.5); thump(o, 0, 180, 55, 0.09, 1.2); hiss(o, 0.01, 480, 1.4, 0.14, 0.9); return finish(o, 0.95, 2.4); }],
    Rifle: [2, () => { const o = silence(1.2); hiss(o, 0, 3200, 1.6, 0.012, 1.8); thump(o, 0, 240, 70, 0.05, 0.9); hiss(o, 0.01, 800, 1.5, 0.10, 0.6); hiss(o, 0.05, 300, 1.2, 0.26, 0.4); return finish(o, 0.95, 2); }],
    Rotary: [3, () => { const o = silence(0.22); hiss(o, 0, 2000, 1.6, 0.012, 1.5); thump(o, 0, 200, 90, 0.025, 0.9); return finish(o, 0.85, 1.8); }],
    Cannon: [2, () => { const o = silence(1.5); thump(o, 0, 150, 40, 0.24, 1.4); hiss(o, 0, 700, 1.5, 0.08, 1.1); hiss(o, 0.02, 180, 1.4, 0.3, 0.8); return finish(o, 0.95, 2); }],
    Launch: [2, () => { const o = silence(1.1); hiss(o, 0, 900, 1.3, 0.28, 1, 0.03); hiss(o, 0, 2600, 1.2, 0.12, 0.6, 0.01); thump(o, 0, 120, 60, 0.08, 0.6); return finish(o, 0.85, 1.3); }],
    Swish: [2, () => { const o = silence(0.3); hiss(o, 0, between(700, 1000), 0.8, 0.05, 1, 0.08); return finish(o, 0.5); }],
    Click: [1, () => { const o = silence(0.12); ring(o, 0, 1700, 0.006, 0.8); ring(o, 0.035, 2300, 0.006, 0.6); hiss(o, 0, 2500, 1, 0.003, 0.5); return finish(o, 0.5); }],
    Beep: [1, () => { const o = silence(0.12); each(o, 0, 0.09, t => Math.sin(TAU * 1760 * t) * Math.min(1, t * 400, (0.09 - t) * 400)); return finish(o, 0.4); }],
    Step: [4, () => { const o = silence(0.16); thump(o, 0, between(130, 170), 80, 0.018, 0.7); hiss(o, 0, between(800, 1300), 1, 0.012, 0.6); hiss(o, 0.03, between(1500, 2200), 0.9, 0.012, 0.25, 0.008); return finish(o, 0.6); }],
    StepSoft: [3, () => { const o = silence(0.2); hiss(o, 0, between(900, 1500), 1.3, 0.03, 0.7, 0.02); thump(o, 0, 110, 70, 0.02, 0.5); return finish(o, 0.5); }],
    Mend: [2, () => { const o = silence(0.25); const f = between(620, 760); each(o, 0, 0.22, t => Math.sin(TAU * (f * t + 900 * t * t)) * Math.exp(-t / 0.05) * Math.min(1, t * 300)); hiss(o, 0, 1500, 0.8, 0.006, 0.3); return finish(o, 0.45); }],
    Award: [1, () => { const o = silence(1.5); [659, 831, 988, 1319].forEach((f, i) => { ring(o, i * 0.09, f, 0.24, 0.5); ring(o, i * 0.09, f * 2, 0.12, 0.14); }); return finish(o, 0.5); }],
    Lost: [1, () => { const o = silence(1.3); [392, 330, 262].forEach((f, i) => { ring(o, i * 0.17, f, 0.22, 0.5); ring(o, i * 0.17, f * 2, 0.1, 0.1); }); return finish(o, 0.5); }],
    Whistle: [1, () => { const o = silence(1.9); let p = 0; each(o, 0, 1.9, t => { p += TAU * (1500 - 560 * t) / R; return (Math.sin(p) + 0.15 * white()) * Math.min(1, t * 1.2) * 0.6; }); return finish(o, 0.5); }],
    Thunder: [3, () => { const o = silence(5.5); hiss(o, 0, 1700, 1.4, 0.05, 0.7); hiss(o, 0.02, 520, 1.4, 0.16, 0.9);
      for (let i = 0; i < 9; i++) { const t = 0.05 + i * between(0.12, 0.42); hiss(o, t, between(70, 190), 1.2, between(0.25, 0.6), between(0.5, 1.2) * Math.exp(-t / 2.2), 0.05); } return finish(lowpass(o, 1500), 0.9, 1.6); }],
    Splash: [3, () => { const o = silence(1.3); hiss(o, 0, 900, 1.3, 0.09, 1, 0.012); hiss(o, 0.03, 2400, 1, 0.16, 0.5, 0.03); thump(o, 0, 130, 60, 0.06, 0.6);
      drizzle(o, 0.1, 0.9, 26, (t, a) => ring(o, t, between(500, 1500), 0.02, 0.22 * a)); return finish(o, 0.8, 1.2); }],
    Bell: [1, () => { const o = silence(6); for (const [m, d, a] of [[0.5, 3, 0.5], [1, 2.2, 0.8], [1.19, 1.7, 0.5], [1.5, 1.2, 0.35], [2, 1.0, 0.5], [2.74, 0.6, 0.3], [3.76, 0.35, 0.2]]) { ring(o, 0, 330 * m, d, a); ring(o, 0, 330 * m * 1.003, d, a * 0.5); } hiss(o, 0, 2200, 1, 0.01, 0.4); return finish(o, 0.85); }],
  };

  // Engines: one turn of the loop holds whole firing cycles, so it closes by itself.
  const engine = (fires, len, bright, body, rough) => () => {
    const n = Math.floor(len * R), o = new Float32Array(n), pulses = fires, wob = Array.from({ length: pulses }, () => 1 + rough * white());
    for (let k = 0; k < pulses; k++) { const a = Math.floor(k * n / pulses); for (let i = 0; i < R * 0.05; i++) { const t = i / R; o[(a + i) % n] += wob[k] * (Math.sin(TAU * body * t) * Math.exp(-t / 0.012) + (rnd() - 0.5) * bright * Math.exp(-t / 0.006)); } }
    const k = 1 - Math.exp(-TAU * 1900 / R); let y = 0; for (let i = 0; i < 2 * n; i++) { y += k * (o[i % n] - y); if (i >= n) o[i - n] = y; }
    let m = 1e-9; for (const v of o) m = Math.max(m, Math.abs(v)); for (let i = 0; i < n; i++) o[i] = Math.tanh(1.6 * o[i] / m) * 0.62;
    return o;
  };
  const wash = (s, freq, width, peak, wave = () => 1) => () => endless(s, o => { hiss(o, 0, freq, width, 1e6, 1, 0.0001); for (let i = 0; i < o.length; i++) o[i] *= wave(i / R); return o; }, peak);
  const loops = {
    City: () => endless(9, o => { hiss(o, 0, 220, 1.3, 1e6, 1, 0.0001);
      for (let i = 0; i < 7; i++) { const at = between(0, 7.2), w = between(0.5, 0.9), f = between(260, 520); let lo = 0, b = 0; const k = 2 * Math.sin(Math.PI * f / R); each(o, at, w * 2.4, t => { lo += k * b; b += k * (white() - lo - 0.9 * b); return b * 0.5 * Math.pow(Math.sin(Math.PI * t / (w * 2.4)), 2); }); }
      return o; }, 0.5),
    Wind: wash(7, 420, 0.7, 0.5, t => 0.65 + 0.35 * Math.sin(TAU * t / 3.5) * Math.sin(TAU * t / 7 + 1)),
    Rumble: () => endless(4, o => { hiss(o, 0, 110, 1.3, 1e6, 1.6, 0.0001); for (let i = 0; i < 260; i++) hiss(o, between(0, 4.2), between(150, 900), 0.6, between(0.01, 0.05), between(0.1, 0.5)); return o; }, 0.8),
    Engine: engine(16, 0.5, 0.9, 96, 0.10),
    Diesel: engine(12, 0.6, 1.5, 62, 0.22),
    Tracks: () => endless(2, o => { for (let i = 0; i < 27; i++) { const t = i / 12; ring(o, t, between(900, 1300), 0.02, 0.3); hiss(o, t, 1700, 0.9, 0.015, 0.7); } return o; }, 0.5),
    Skid: () => endless(1.6, o => { let p = 0; each(o, 0, 9, t => { p += TAU * (820 + 60 * Math.sin(t * 23) + 90 * white()) / R; return Math.sin(p) * 0.5 + Math.sin(p * 1.51) * 0.3; }); hiss(o, 0, 1500, 0.6, 1e6, 0.5, 0.0001); return o; }, 0.45),
    Fire: () => endless(5, o => { hiss(o, 0, 240, 1.2, 1e6, 0.5, 0.0001); for (let i = 0; i < 150; i++) hiss(o, between(0, 5.2), between(1200, 3600), 0.8, between(0.001, 0.006), between(0.3, 1.6)); return o; }, 0.7),
    Torch: wash(3, 650, 1.5, 0.6, t => 0.85 + 0.15 * Math.sin(TAU * t * 9)),
    Laser: () => endless(2, o => { each(o, 0, 9, t => Math.sin(TAU * 110 * t) * 0.6 + Math.sin(TAU * 221 * t) * 0.4 + Math.sin(TAU * 1760 * t) * 0.12 * (1 + Math.sin(TAU * 30 * t))); return o; }, 0.4),
    Cutter: () => endless(1.5, o => { hiss(o, 0, 3300, 0.5, 1e6, 1, 0.0001); each(o, 0, 9, t => (((t * 120) % 1) - 0.5) * 0.35 + (((t * 241) % 1) - 0.5) * 0.2); return o; }, 0.45),
    Drill: () => endless(1, o => { for (let i = 0; i < 13; i++) { const t = i / 10; hiss(o, t, 1300, 1.4, 0.02, 1); thump(o, t, 160, 85, 0.03, 0.9); ring(o, t, 2100, 0.015, 0.2); } return o; }, 0.75),
    Booster: wash(3, 380, 1.5, 0.75),
    Winch: () => endless(1, o => { each(o, 0, 9, t => (((t * 90) % 1) - 0.5) * 0.5); for (let i = 0; i < 24; i++) ring(o, i / 18, 1500, 0.008, 0.35); return lowpass(o, 2600); }, 0.4),
    Siren: () => { const s = 3, n = s * R, o = new Float32Array(n); let p = 0; const f = i => 760 - 330 * Math.cos(TAU * i / n); let sum = 0; for (let i = 0; i < n; i++) sum += f(i) / R; const fix = Math.round(sum) / sum; for (let i = 0; i < n; i++) { p += TAU * f(i) * fix / R; o[i] = Math.tanh(1.8 * Math.sin(p)) * 0.35; } return o; },
    Rain: () => endless(5, o => { hiss(o, 0, 2600, 1.4, 1e6, 0.45, 0.0001); hiss(o, 0, 700, 1.2, 1e6, 0.20, 0.0001); for (let i = 0; i < 420; i++) hiss(o, between(0, 5.2), between(1500, 4000), 0.7, between(0.002, 0.007), between(0.1, 0.7)); return o; }, 0.5),
    Waves: () => endless(8, o => { hiss(o, 0, 480, 1.4, 1e6, 1, 0.0001); for (let i = 0; i < o.length; i++) { const t = i / R; o[i] *= 0.35 + 0.65 * Math.pow(0.5 - 0.5 * Math.cos(TAU * t / 4), 2) * (0.7 + 0.3 * Math.cos(TAU * t / 8)); } return o; }, 0.5),
  };

  const made = { once: [], loops: [] }, onceNames = Object.keys(once), loopNames = Object.keys(loops), jobs = [];
  onceNames.forEach((n, i) => { made.once[i] = []; for (let k = 0; k < once[n][0]; k++) jobs.push(() => { seed = 7919 * (i + 1) + 104729 * k; made.once[i][k] = once[n][1](); }); });
  loopNames.forEach((n, i) => jobs.push(() => { seed = 31337 * (i + 3); made.loops[i] = loops[n](); }));
  // One sound at a time, so that loading the page stays smooth.
  const prepare = () => { const j = jobs.shift(); if (j) { j(); setTimeout(prepare, 4); } };

  const kVoices = 28;
  let ctx = null, master = null, volume = 0.8, running = [], voices = [], played = 0, dropped = 0, heard = {}, hidden = false;
  const buffer = x => { if (!x) return null; if (x instanceof Float32Array) { const b = ctx.createBuffer(1, x.length, R); b.copyToChannel(x, 0); return b; } return x; };
  const wake = () => { if (ctx && ctx.state !== 'running' && !hidden) ctx.resume().catch(() => {}); };
  const start = () => {                                              // browsers allow sound only after a click or a key
    if (ctx) { wake(); return; }
    const C = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (!C) return;
    try { ctx = new C({ latencyHint: 'interactive' }); } catch (e) { return; }
    const squeeze = ctx.createDynamicsCompressor();                  // a falling tower must not crackle
    squeeze.threshold.value = -16; squeeze.knee.value = 14; squeeze.ratio.value = 8; squeeze.attack.value = 0.004; squeeze.release.value = 0.22;
    master = ctx.createGain(); master.gain.value = volume;
    squeeze.connect(master); master.connect(ctx.destination); start.into = squeeze;
    wake();
  };
  const chain = (gain, pan, cutoff) => {
    const g = ctx.createGain(), f = ctx.createBiquadFilter(), p = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
    f.type = 'lowpass'; f.Q.value = 0.4; f.frequency.value = Math.min(cutoff, ctx.sampleRate * 0.45); g.gain.value = gain;
    f.connect(g); if (p) { p.pan.value = pan; g.connect(p); p.connect(start.into); } else g.connect(start.into);
    return { g, f, p };
  };
  const play = (kind, gain, rate, pan, cutoff, delay) => {
    if (!ctx || ctx.state !== 'running' || volume <= 0) return;
    const set = made.once[kind], k = set ? Math.floor(Math.random() * set.length) : 0, b = set && (set[k] = buffer(set[k]));
    if (!b) return;
    if (voices.length >= kVoices) {                                  // full: the quietest makes room, or this one is left out
      let q = 0; voices.forEach((v, i) => { if (v.gain < voices[q].gain) q = i; });
      if (voices[q].gain >= gain) { dropped++; return; }
      voices[q].src.stop(); voices.splice(q, 1);
    }
    const c = chain(gain, pan, cutoff), src = ctx.createBufferSource(), v = { src, gain };
    src.buffer = b; src.playbackRate.value = rate; src.connect(c.f); src.start(ctx.currentTime + delay);
    src.onended = () => { const i = voices.indexOf(v); if (i >= 0) voices.splice(i, 1); (c.p || c.g).disconnect(); };
    voices.push(v); played++; heard[onceNames[kind]] = (heard[onceNames[kind]] || 0) + 1;
  };
  const loop = (kind, gain, rate, pan, cutoff) => {
    if (!ctx || ctx.state !== 'running') return;
    let l = running[kind];
    if (gain < 0.002) { if (l && !l.ending) { l.ending = true; l.c.g.gain.setTargetAtTime(0, ctx.currentTime, 0.05); l.src.stop(ctx.currentTime + 0.35); l.src.onended = () => (l.c.p || l.c.g).disconnect(); running[kind] = null; } return; }
    if (!l) {
      const b = made.loops[kind] = buffer(made.loops[kind]);
      if (!b) return;
      const c = chain(0, pan, cutoff), src = ctx.createBufferSource();
      src.buffer = b; src.loop = true; src.connect(c.f); src.start(0, Math.random() * b.duration);
      l = running[kind] = { src, c };
    }
    const t = ctx.currentTime;
    l.gain = gain;
    l.c.g.gain.setTargetAtTime(gain, t, 0.05); l.src.playbackRate.setTargetAtTime(rate, t, 0.05); l.c.f.frequency.setTargetAtTime(Math.min(cutoff, ctx.sampleRate * 0.45), t, 0.05);
    if (l.c.p) l.c.p.pan.setTargetAtTime(pan, t, 0.05);
  };
  if (typeof document !== 'undefined') {
    document.addEventListener('visibilitychange', () => { hidden = document.hidden; if (ctx) hidden ? ctx.suspend() : wake(); });
    for (const e of ['pointerdown', 'keydown']) addEventListener(e, wake);
    setTimeout(prepare, 50);
  }
  return {
    start, play, loop, onceNames, loopNames, once, loops, rate: R,
    setVolume: v => { volume = v; if (master) master.gain.setTargetAtTime(v, ctx.currentTime, 0.03); },
    output: () => master,                                            // for the browser tests
    state: () => JSON.stringify({ state: ctx ? ctx.state : 'none', played, dropped, heard, voices: voices.length, volume, waiting: jobs.length, loops: Object.fromEntries(loopNames.map((n, i) => [n, running[i] && +running[i].gain.toFixed(3)]).filter(x => x[1])) }),
  };
})();
if (typeof module !== 'undefined' && typeof document === 'undefined') module.exports = FractureSound;
