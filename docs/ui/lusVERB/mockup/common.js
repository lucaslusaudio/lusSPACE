// lusVERB mockup — shared logic (parameters, simulated voice, reverb model, chrome handlers).
// Direction-specific drawing is appended after this file: function drawVisual(g, W, H, p, m, s, ui).
const TYPES = ['Room', 'Chamber', 'Plate', 'Hall'];
const NOTES = [{ n: '1/64', q: 0.0625 }, { n: '1/32', q: 0.125 }, { n: '1/16', q: 0.25 }, { n: '1/8', q: 0.5 }];
const BPM = 120;
const TSPEC = {
  Room:    { erN: 9,  erSpan: 28, build: 5,  seed: 11, room: [300, 112], tunnel: [640, 150], depth: 0.75 },
  Chamber: { erN: 12, erSpan: 52, build: 14, seed: 23, room: [430, 128], tunnel: [820, 160], depth: 1.0 },
  Plate:   { erN: 0,  erSpan: 0,  build: 2,  seed: 37, room: [560, 88],  tunnel: [900, 120], depth: 0.9 },
  Hall:    { erN: 14, erSpan: 88, build: 38, seed: 41, room: [680, 138], tunnel: [940, 166], depth: 1.35 }
};
const DEF = { type: 'Chamber', dist: 35, decay: 1.5, tone: 0, pre: 10, sync: false, note: 2, mix: 100, out: 0,
  deess: 0, duck: 0, hp: 0, lp: 0, motion: 0, width: 100, lowMono: false, monoCheck: false };
// Demo presets (names are placeholders) so the short Room tails can be seen at once.
const PRESETS = [
  { name: 'Default' },
  { name: 'Vocal Chamber', type: 'Chamber', dist: 42, decay: 1.25, tone: -35, pre: 20 },
  { name: 'Tight Room', type: 'Room', dist: 22, decay: 0.32, tone: -20, pre: 0 },
  { name: 'Drum Room', type: 'Room', dist: 58, decay: 0.75, tone: -10, pre: 4, duck: 0 },
  { name: 'Dark Plate', type: 'Plate', dist: 45, decay: 2.1, tone: -55, pre: 30 },
  { name: 'Ducked Vocal Hall', type: 'Hall', dist: 70, decay: 2.9, tone: -30, pre: 0, sync: true, note: 2, duck: 45, deess: 6 }
];
const HELP = {
  idle: 'Hover a control to see what it does · Drag to adjust · Double-click = default · Drag the corner to resize',
  presets: 'Presets — arrows step through them; click the name for the list. Your own presets live in Documents/Lucas Lus Audio/lusVERB.',
  mix: 'Mix — dry/wet balance. On an aux send keep it at 100% (reverb only); lower it only when lusVERB sits on the track.',
  out: 'Out — output level of the plugin, ±12 dB.',
  ab: 'A/B — two complete settings to compare; click the other letter to switch.',
  bypass: 'Bypass — lit = lusVERB is on. Off = the signal passes untouched.',
  distance: 'Distance — moves the voice from near to far: fewer early reflections, more tail, a darker and denser space. Pre-delay stays as you set it.',
  type: 'Type — the kind of space: Room (small, short, down to 0.2 s), Chamber (dense and smooth), Plate (instant, no early echoes), Hall (large, slow bloom).',
  decay: 'Decay — how long the tail lasts (time to fall 60 dB), 0.2 to 10 s.',
  tone: 'Tone — how the tail colours while it falls: Dark lets the highs die first, Bright keeps them to the end.',
  pre: 'Pre-delay — the gap between the voice and the reverb, 0 to 200 ms. With Sync on, in notes of the song tempo (1/64 to 1/8).',
  sync: 'Sync — pre-delay in notes of the song tempo instead of milliseconds.',
  more: 'Advanced — De-ess, Ducking, HP/LP, Motion, Width, Low Mono and Mono Check.',
  deess: 'De-ess — holds the "s" sounds back before they enter the reverb, up to 12 dB. The dry voice is never touched.',
  duck: 'Ducking — the reverb steps back while the voice sings and comes back in the gaps.',
  hp: 'HP — cuts the lows of the reverb (Off to 500 Hz). The dry voice is never touched.',
  lp: 'LP — cuts the highs of the reverb (Off to 2 kHz). The dry voice is never touched.',
  motion: 'Motion — slow movement in the tail (modulation). 0 = still, like most of your presets.',
  width: 'Width — stereo opening of the reverb: 0% = mono, 100% = natural, up to 150%.',
  lowMono: 'Low Mono — keeps the lows of the tail in mono (below 150 Hz). Off by default.',
  monoCheck: 'Mono Check — listens to the reverb folded to mono, to check it. Not saved with the session.'
};

// ---------------------------------------------------------------- helpers
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const lerp = (a, b, t) => a + (b - a) * t;
const mixc = (c1, c2, t) => [lerp(c1[0], c2[0], t), lerp(c1[1], c2[1], t), lerp(c1[2], c2[2], t)];
const rgba = (c, a) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${clamp(a, 0, 1).toFixed(3)})`;
const AMBER = [242, 181, 59], BLUE = [45, 90, 148], DEEP = [25, 56, 99], NIGHT = [22, 34, 58], CREAM = [244, 228, 196], WHITE = [242, 242, 242];
function rng(seed) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}
const decayFromX = (x) => 0.2 * Math.pow(50, x / 1000);
const xFromDecay = (s) => 1000 * Math.log(s / 0.2) / Math.log(50);
const hpFromX = (x) => x < 20 ? 0 : 20 * Math.pow(25, (x - 20) / 980);
const xFromHp = (h) => h <= 0 ? 0 : 20 + 980 * Math.log(h / 20) / Math.log(25);
const lpFromX = (x) => x >= 985 ? 0 : 2000 * Math.pow(10, x / 985);
const xFromLp = (h) => h <= 0 ? 1000 : 985 * Math.log10(h / 2000);
const fmtDecay = (s) => s < 1 ? `${Math.round(s * 1000)} ms` : s < 10 ? `${s.toFixed(2)} s` : `${s.toFixed(1)} s`;
const fmtTone = (v) => v === 0 ? '0' : v < 0 ? `Dark ${-v}` : `Bright ${v}`;
const fmtHz = (h) => h <= 0 ? 'Off' : h >= 1000 ? `${(h / 1000).toFixed(h >= 10000 ? 0 : 1)} kHz` : `${Math.round(h)} Hz`;
const fmtT = (t) => t < 1 ? `${Math.round(t * 1000)} ms` : `${+t.toFixed(1)} s`;
const preMsOf = (p) => p.sync ? NOTES[p.note].q * 60000 / BPM : p.pre;
const fmtPre = (p) => p.sync ? NOTES[p.note].n : `${Math.round(p.pre)} ms`;

// ---------------------------------------------------------------- reverb model (what the display shows)
function model(p) {
  const T = TSPEC[p.type], d = p.dist / 100, tone = p.tone / 100;
  const preMs = preMsOf(p);
  const hiMul = Math.max(0.22, 0.66 + 0.34 * tone) * (1 - 0.2 * d);
  const lowMul = 1.12 + 0.08 * d;
  const rt = { low: p.decay * lowMul, mid: p.decay, high: p.decay * hiMul };
  const erDb = -3 - 11 * d;     // early reflections vs the voice
  const tailDb = -16 + 11 * d;  // where the tail starts vs the voice
  const lowCut = p.hp > 0 ? -16 * Math.log(p.hp / 20) / Math.log(25) - 2 : 0;
  const highCut = p.lp > 0 ? -16 * (1 - Math.log10(p.lp / 2000)) - 2 : 0;
  const r = rng(T.seed), ers = [];
  const span = T.erSpan * (1 - 0.35 * d);
  const w = Math.min(1.5, p.width / 100);
  for (let i = 0; i < T.erN; i++) {
    const f = Math.pow(clamp((i + 0.5 + 0.7 * (r() - 0.5)) / T.erN, 0.02, 1), 1.25);
    ers.push({ t: 1.5 + span * f, db: erDb - 15 * f - 4 * r() - (i % 3 ? 2 : 0), pan: (r() * 2 - 1) * w * 0.9, h: r() });
  }
  const build = T.build * (1 + 0.6 * d);
  const start = mixc(AMBER, BLUE, d);
  const end = tone >= 0 ? mixc(mixc(start, NIGHT, 0.35), CREAM, tone) : mixc(mixc(start, NIGHT, 0.35), [12, 20, 36], -tone);
  return { T, d, tone, preMs, rt, erDb, tailDb, lowCut, highCut, ers, build, start, end, tEnd: p.decay * lowMul * 1.03 };
}
// tail level (dB vs the voice) at a time after the pre-delay, for one band
function tailDb(m, t, band) {
  const b = m.build / 1000;
  const grow = t < b ? Math.max(-30, 20 * Math.log10(Math.max(t, 1e-4) / b)) : 0;
  const off = band === 'low' ? m.lowCut + 1 : band === 'high' ? m.highCut - 2 - 6 * m.d : 0;
  return m.tailDb + off + grow - 60 * t / m.rt[band];
}

// ---------------------------------------------------------------- simulated voice (a sung phrase, looped)
const PHRASE = [[0.00, 0.28, 0.80, 0], [0.34, 0.20, 0.62, 1], [0.60, 0.52, 0.92, 0], [1.24, 0.24, 0.70, 0],
  [1.54, 0.70, 1.00, 1], [2.42, 0.18, 0.58, 0], [2.66, 0.95, 0.86, 0], [4.70, 0.14, 0.95, 0], [4.92, 0.42, 0.76, 1]];
const LOOP = 6.8;
function voiceAt(t) {
  let v = 0, sib = 0;
  for (const [s0, l, a, si] of PHRASE) {
    const u = t - s0;
    if (u < 0 || u > l + 0.3) continue;
    const e = a * Math.min(1, u / 0.018) * (u > l ? Math.exp(-(u - l) / 0.05) : 1) * (1 + 0.05 * Math.sin(2 * Math.PI * 5.5 * u));
    v = Math.max(v, e);
    if (si && u > l - 0.08 && u < l) sib = 1;
  }
  return { v, sib };
}

function newSim() {
  return { t: 0.2, hist: [], E: { low: 0, mid: 0, high: 0 }, er: 0, vf: 0, prevV: 0, onsets: [], vNow: 0, duckDb: 0, deessDb: 0 };
}
function stepSim(s, p, m, dt, bypass) {
  s.t += dt;
  const vo = voiceAt(s.t % LOOP);
  s.hist.push([s.t, vo.v, vo.sib]);
  while (s.hist.length > 2 && s.hist[0][0] < s.t - 0.6) s.hist.shift();
  const td = s.t - m.preMs / 1000;
  let vd = 0, sd = 0;
  for (let i = s.hist.length - 1; i >= 0; i--) if (s.hist[i][0] <= td) { vd = s.hist[i][1]; sd = s.hist[i][2]; break; }
  const deess = p.deess > 0 && sd ? -p.deess * 0.85 : 0;
  s.deessDb += (deess - s.deessDb) * (1 - Math.exp(-dt / 0.02));
  const inp = bypass ? 0 : vd * Math.pow(10, s.deessDb / 20);
  const k = vo.v > s.vf ? 1 - Math.exp(-dt / 0.02) : 1 - Math.exp(-dt / 0.35);
  s.vf += (vo.v - s.vf) * k;
  s.duckDb = -(p.duck / 100) * 14 * Math.min(1, s.vf * 1.3);
  for (const b of ['low', 'mid', 'high']) {
    const a = Math.exp(-6.91 * dt / m.rt[b]);
    s.E[b] = s.E[b] * a + (1 - a) * inp * inp;
  }
  s.er = Math.max(s.er * Math.exp(-dt / 0.07), m.T.erN ? inp : 0);
  if (!bypass && vo.v > 0.35 && s.prevV <= 0.35) s.onsets.push({ t: s.t + m.preMs / 1000, a: vo.v });
  s.prevV = vo.v;
  s.vNow = vo.v;
  while (s.onsets.length && s.t - s.onsets[0].t > m.tEnd + 0.2) s.onsets.shift();
}
const liveDb = (s, m, b) => 10 * Math.log10(s.E[b] + 1e-9) + m.tailDb + s.duckDb;

// ---------------------------------------------------------------- shared canvas pieces
function setFont(g, w, px, ls) { g.font = `${w} ${px}px Satoshi, system-ui, sans-serif`; try { g.letterSpacing = (ls || 0) + 'px'; } catch (e) {} }
function drawHeader(g, W, p, m, s, legend) {
  setFont(g, 400, 11, 1.8);
  g.textBaseline = 'middle';
  let x = 24;
  for (const [c, label] of legend) {
    g.fillStyle = rgba(c, 1); g.beginPath(); g.arc(x + 4, 16, 4, 0, 7); g.fill();
    g.fillStyle = '#7A7A7A'; g.fillText(label, x + 15, 16.5);
    x += 30 + g.measureText(label).width;
  }
  const parts = [`DECAY ${fmtDecay(p.decay).toUpperCase()}`, `PRE ${p.sync ? NOTES[p.note].n + ' = ' + Math.round(m.preMs) + ' MS' : Math.round(m.preMs) + ' MS'}`];
  if (p.duck > 0) parts.push(`DUCK ${s.duckDb.toFixed(1)} DB`);
  if (p.deess > 0) parts.push(`DE-ESS ${s.deessDb.toFixed(1)} DB`);
  const txt = parts.join('  ·  ');
  g.textAlign = 'right'; g.fillStyle = '#7A7A7A'; g.fillText(txt.replace(/-/g, '−').replace('DE−ESS', 'DE-ESS'), W - 24, 16.5);
  g.textAlign = 'left';
}
function glowDot(g, x, y, r, c, a, glow) {
  if (glow > 0) {
    const gr = g.createRadialGradient(x, y, 0, x, y, r * 4.5);
    gr.addColorStop(0, rgba(c, 0.45 * glow * a)); gr.addColorStop(1, rgba(c, 0));
    g.fillStyle = gr; g.beginPath(); g.arc(x, y, r * 4.5, 0, 7); g.fill();
  }
  g.fillStyle = rgba(c, a); g.beginPath(); g.arc(x, y, r, 0, 7); g.fill();
}
function voiceNode(g, x, y, r, v) {
  const gr = g.createRadialGradient(x, y, 0, x, y, r * 3.2);
  gr.addColorStop(0, `rgba(255,255,255,${(0.10 + 0.22 * v).toFixed(3)})`); gr.addColorStop(1, 'rgba(255,255,255,0)');
  g.fillStyle = gr; g.beginPath(); g.arc(x, y, r * 3.2, 0, 7); g.fill();
  g.fillStyle = '#141414'; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill();
  g.strokeStyle = '#F2F2F2'; g.lineWidth = 1.6; g.beginPath(); g.arc(x, y, r, 0, 7); g.stroke();
  g.fillStyle = '#F2F2F2'; g.beginPath(); g.arc(x, y, r * 0.32, 0, 7); g.fill();
}
