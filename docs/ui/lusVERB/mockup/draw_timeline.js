// Direction B — timeline: voice, pre-delay gap, early reflections and the tail falling (level in dB over time).
// The time axis is warped (fine at the start, compressed later) so 0.2 s and 10 s both read well.
function timelineGeom(W, H, p, m, fix) {
  const x0 = 70, x1 = W - 58, yTop = 40, yBot = H - 30;
  const tp = m.preMs / 1000;
  // two linear zones: the start (voice, gap, early reflections) magnified on the left 30%, the tail on the rest
  const ts = fix ? fix.ts : Math.max(0.03, tp + m.T.erSpan * (1 - 0.35 * m.d) / 1000 + 0.02);
  const T = fix ? fix.T : Math.max(ts * 1.6, (tp + m.tEnd) * 1.05);
  const xs = x0 + (x1 - x0) * 0.3;
  const X = (t) => t <= ts ? x0 + (xs - x0) * Math.max(0, t) / ts : xs + (x1 - xs) * (t - ts) / (T - ts);
  const tOf = (x) => x <= xs ? (x - x0) / (xs - x0) * ts : ts + (x - xs) / (x1 - xs) * (T - ts);
  const range = 60 - m.tailDb; // the baseline is where the tail has fallen 60 dB: the curve meets it at Decay
  const Y = (db) => yTop + (yBot - yTop) * clamp(-db / range, 0, 1);
  return { x0, x1, xs, yTop, yBot, T, ts, X, tOf, Y };
}
function niceTicks(a, b, n) {
  const span = b - a, raw = span / n, mag = Math.pow(10, Math.floor(Math.log10(raw)));
  const step = [1, 2, 2.5, 5, 10].map((k) => k * mag).find((v) => v >= raw) || 10 * mag;
  const out = [];
  for (let t = Math.ceil(a / step - 1e-9) * step; t <= b + 1e-9; t += step) out.push(+t.toFixed(6));
  return out;
}
function drawVisual(g, W, H, p, m, s, ui) {
  const G = timelineGeom(W, H, p, m, ui.dragT || null);
  const { x0, x1, xs, yTop, yBot, T, ts, X, Y } = G;
  const tp = m.preMs / 1000;
  drawHeader(g, W, p, m, s, [[WHITE, 'VOICE'], [AMBER, 'EARLY'], [mixc(m.start, m.end, 0.3), 'TAIL']]);
  // grid: time lines with labels, and -20 / -40 dB
  setFont(g, 400, 10, 0.8); g.textAlign = 'center';
  const tk = niceTicks(0, ts, 3).filter((t) => t > 0 && t < ts * 0.92).concat(niceTicks(ts, T, 5).filter((t) => t > ts * 1.08 || t === 0));
  let lastX = -99;
  for (const t of tk) {
    const x = X(t);
    g.fillStyle = 'rgba(255,255,255,0.035)'; g.fillRect(x - 0.5, yTop - 8, 1, yBot - yTop + 8);
    if (x - lastX > 40 && x < x1 + 2) { g.fillStyle = '#5E5E5E'; g.fillText(fmtT(t), x, yBot + 14); lastX = x; }
  }
  // the scale changes here: a small break on the baseline
  g.strokeStyle = 'rgba(255,255,255,0.18)'; g.lineWidth = 1;
  g.beginPath(); g.moveTo(xs - 4, yBot + 4); g.lineTo(xs - 1, yBot - 4); g.moveTo(xs + 1, yBot + 4); g.lineTo(xs + 4, yBot - 4); g.stroke();
  g.textAlign = 'left';
  for (const db of [-20, -40]) { g.fillStyle = 'rgba(255,255,255,0.025)'; g.fillRect(x0, Y(db) - 0.5, x1 - x0, 1); }
  g.fillStyle = 'rgba(255,255,255,0.07)'; g.fillRect(x0 - 16, yBot - 0.5, x1 - x0 + 16, 1);
  setFont(g, 400, 10, 0.8); g.fillStyle = '#5E5E5E'; g.textAlign = 'right';
  g.fillText('0 dB', x0 - 22, Y(0) + 1); g.textAlign = 'left';
  // pre-delay gap
  const xp = X(tp);
  if (xp - x0 > 2) {
    g.fillStyle = 'rgba(255,255,255,0.022)'; g.fillRect(x0, yTop - 8, xp - x0, yBot - yTop + 8);
    g.strokeStyle = rgba(AMBER, 0.55); g.lineWidth = 1; g.setLineDash([3, 3]);
    g.beginPath(); g.moveTo(xp + 0.5, yTop - 8); g.lineTo(xp + 0.5, yBot); g.stroke(); g.setLineDash([]);
    if (xp - x0 > 44) {
      setFont(g, 500, 10, 1.4); g.fillStyle = rgba(AMBER, 0.85); g.textAlign = 'center';
      g.fillText('PRE', (x0 + xp) / 2, yTop + 4); g.textAlign = 'left';
    }
  }
  // tail: mid band filled, low and high bands as lines; it falls further while Ducking acts
  const live = clamp((liveDb(s, m, 'mid') - m.tailDb + 40) / 40, 0, 1);
  const wob = (t) => p.motion > 0 ? (p.motion / 100) * 1.8 * Math.sin(2 * Math.PI * (0.7 * s.t + t * 3.1)) * Math.min(1, t * 4) : 0;
  const N = 160, pts = { low: [], mid: [], high: [] };
  for (const b of ['low', 'mid', 'high']) {
    const tEnd = Math.min(T - tp, m.rt[b] * 1.02);
    for (let i = 0; i <= N; i++) {
      const t = tEnd * Math.pow(i / N, 1.6);
      pts[b].push([X(tp + t), Y(tailDb(m, t, b) + s.duckDb + wob(t))]);
    }
  }
  const xEnd = X(tp + m.rt.mid);
  const gr = g.createLinearGradient(xp, 0, Math.max(xp + 1, xEnd), 0);
  gr.addColorStop(0, rgba(m.start, 0.20 + 0.42 * live)); gr.addColorStop(1, rgba(m.end, 0.10 + 0.14 * live));
  g.fillStyle = gr; g.beginPath(); g.moveTo(xp, yBot);
  for (const [x, y] of pts.mid) g.lineTo(x, y);
  g.lineTo(pts.mid[N][0], yBot); g.closePath(); g.fill();
  const sg = g.createLinearGradient(xp, 0, Math.max(xp + 1, xEnd), 0);
  sg.addColorStop(0, rgba(m.start, 0.95)); sg.addColorStop(1, rgba(m.end, 0.9));
  g.strokeStyle = sg; g.lineWidth = 1.6; g.beginPath();
  pts.mid.forEach(([x, y], i) => i ? g.lineTo(x, y) : g.moveTo(x, y)); g.stroke();
  const line = (arr, c, a, wdt, dash) => {
    g.strokeStyle = rgba(c, a); g.lineWidth = wdt; g.setLineDash(dash || []); g.beginPath();
    arr.forEach(([x, y], i) => i ? g.lineTo(x, y) : g.moveTo(x, y)); g.stroke(); g.setLineDash([]);
  };
  line(pts.low, DEEP, 0.9, 1.1);
  const hiC = m.tone >= 0 ? mixc(m.end, CREAM, 0.4) : mixc(m.start, [120, 140, 170], 0.5);
  line(pts.high, hiC, 0.75, 1.1, [4, 3]);
  setFont(g, 500, 9.5, 1.2);
  const lab = (arr, txt, c) => { const q = arr[Math.floor(N * 0.62)]; g.fillStyle = rgba(c, 0.8); g.fillText(txt, q[0] + 4, q[1] - 5); };
  lab(pts.high, 'HIGHS', hiC); lab(pts.low, 'LOWS', [70, 110, 170]);
  // early reflections
  for (const e of m.ers) {
    const x = X(tp + e.t / 1000), y = Y(e.db + (s.duckDb * 0.3));
    g.fillStyle = rgba(AMBER, 0.22 + 0.55 * s.er); g.fillRect(x - 0.6, y, 1.2, yBot - y);
    glowDot(g, x, y, 2.4, AMBER, 0.6 + 0.4 * s.er, s.er);
  }
  // the voice at time 0 (live level)
  const yv = Y(-(60 - m.tailDb) * (1 - clamp(s.vNow, 0, 1)) - 2);
  const vg = g.createLinearGradient(0, yBot, 0, yv);
  vg.addColorStop(0, 'rgba(242,242,242,0.25)'); vg.addColorStop(1, 'rgba(242,242,242,0.95)');
  g.fillStyle = vg; g.beginPath(); g.roundRect(x0 - 3, yv, 6, Math.max(1, yBot - yv), 3); g.fill();
  if (s.vNow > 0.05) glowDot(g, x0, yv, 0.1, WHITE, 0, s.vNow * 0.8);
  // live tail meter (right edge)
  const mx = W - 30, yl = Y(clamp(liveDb(s, m, 'mid'), m.tailDb - 60, 0));
  g.fillStyle = 'rgba(255,255,255,0.05)'; g.beginPath(); g.roundRect(mx - 2, yTop, 4, yBot - yTop, 2); g.fill();
  g.fillStyle = rgba(m.start, 0.95); g.beginPath(); g.roundRect(mx - 2, yl, 4, Math.max(0, yBot - yl), 2); g.fill();
  setFont(g, 400, 9, 1.2); g.fillStyle = '#5E5E5E'; g.textAlign = 'center'; g.fillText('TAIL', mx, yBot + 14); g.textAlign = 'left';
  // handles: end of the tail (Decay) and the gap edge (Pre-delay)
  const hx = X(tp + p.decay), hot = ui.hover || ui.drag;
  g.strokeStyle = rgba(WHITE, hot ? 0.9 : 0.35); g.lineWidth = 1.4; g.fillStyle = '#141414';
  g.beginPath(); g.arc(hx, yBot, hot ? 5 : 4, 0, 7); g.fill(); g.stroke();
  if (hot) {
    setFont(g, 500, 10, 1); g.fillStyle = '#DCDCDC'; g.textAlign = 'center';
    g.fillText(fmtDecay(p.decay), hx, yBot - 10); g.textAlign = 'left';
    g.fillStyle = rgba(AMBER, 0.9); g.beginPath(); g.arc(xp, yTop - 8, 3.5, 0, 7); g.fill();
  }
  if (ui.bypass) { g.fillStyle = 'rgba(14,14,14,0.55)'; g.fillRect(0, 0, W, H); }
}
// drag in the display: tail end = Decay, gap edge = Pre-delay, anywhere else up/down = Distance
function visualDragStart(x, y, W, H, p, m) {
  const G = timelineGeom(W, H, p, m);
  const tp = m.preMs / 1000;
  if (Math.abs(x - G.X(tp + p.decay)) < 18) return { mode: 'decay', T: { T: G.T, ts: G.ts } };
  if (Math.abs(x - G.X(tp)) < 12 && !p.sync) return { mode: 'pre', T: { T: G.T, ts: G.ts } };
  return { mode: 'dist', y0: y, d0: p.dist, T: { T: G.T, ts: G.ts } };
}
function visualDragMove(st, x, y, W, H, p, m) {
  const G = timelineGeom(W, H, p, m, st.T);
  const t = G.tOf(x);
  if (st.mode === 'decay') return { decay: clamp(+(t - m.preMs / 1000).toFixed(3), 0.2, 10) };
  if (st.mode === 'pre') return { pre: clamp(Math.round(t * 1000), 0, 200) };
  return { dist: clamp(Math.round(st.d0 - (y - st.y0) * 0.6), 0, 100) };
}
const VISUAL_HELP = 'Display — voice, pre-delay gap, early reflections and the tail falling. Drag the tail end = Decay · the gap edge = Pre-delay · up/down = Distance';
