class Component extends DCLogic {
  cur() {
    if (!this._init) {
      const pr = PRESETS.find((x) => x.name === (this.props.preset || 'Default')) || PRESETS[0];
      const base = Object.assign({}, DEF, pr); delete base.name;
      this._init = { slot: 'A', A: base, B: Object.assign({}, base), adv: !!this.props.advanced, help: 'idle', bypass: false, preset: PRESETS.indexOf(pr) };
    }
    return this.state && this.state.A ? this.state : this._init;
  }
  P() { const c = this.cur(); return c[c.slot]; }
  upd(patch) { this.setState(Object.assign({}, this.cur(), patch)); }
  setP(o) { const c = this.cur(); this.upd({ [c.slot]: Object.assign({}, c[c.slot], o) }); }
  loadPreset(i) {
    const n = (i + PRESETS.length) % PRESETS.length, pr = Object.assign({}, DEF, PRESETS[n]); delete pr.name;
    const c = this.cur(); this.upd({ preset: n, [c.slot]: pr });
  }
  componentDidMount() {
    this.sim = newSim(); this.last = performance.now();
    const loop = () => { this.raf = requestAnimationFrame(loop); this.frame(); };
    this.raf = requestAnimationFrame(loop);
  }
  componentWillUnmount() { cancelAnimationFrame(this.raf); }
  frame() {
    const now = performance.now(); let dt = Math.min(0.1, (now - this.last) / 1000); this.last = now;
    const c = this.cur(), p = c[c.slot], m = model(p);
    if (!this.sim) this.sim = newSim();
    while (dt > 1e-6) { const h = Math.min(dt, 1 / 60); stepSim(this.sim, p, m, h, c.bypass); dt -= h; }
    const cv = this.cv;
    if (!cv || !cv.getContext) return;
    const g = cv.getContext('2d');
    g.setTransform(2, 0, 0, 2, 0, 0); g.clearRect(0, 0, 1000, 178);
    drawVisual(g, 1000, 178, p, m, this.sim, { hover: this.vHover, drag: !!this.drag, dragT: this.drag ? this.drag.T : null, bypass: c.bypass });
  }
  vpos(e) { const r = e.currentTarget.getBoundingClientRect(); return [(e.clientX - r.left) * 1000 / r.width, (e.clientY - r.top) * 178 / r.height]; }
  renderVals() {
    const c = this.cur(), p = c[c.slot];
    const help = (k) => () => this.upd({ help: k });
    const num = (e) => +e.target.value;
    const pct = (x) => (clamp(x, 0, 1000) / 10).toFixed(2);
    const decX = xFromDecay(p.decay), toneX = (p.tone + 100) * 5, preX = p.sync ? p.note * 1000 / 3 : p.pre * 5;
    const segOn = 'height: 28px; padding: 0 12px; border: 0; border-radius: 14px; background: #F2B53B; color: #141414; font-family: inherit; font-size: 12.5px; font-weight: 600; cursor: pointer';
    const segOff = 'height: 28px; padding: 0 12px; border: 0; border-radius: 14px; background: none; color: #A8A8A8; font-family: inherit; font-size: 12.5px; font-weight: 500; cursor: pointer';
    const abOn = 'width: 36px; height: 36px; border: 0; border-radius: 18px; background: #F2B53B; color: #141414; font-family: inherit; font-size: 13px; font-weight: 700; cursor: pointer';
    const abOff = 'width: 36px; height: 36px; border: 0; border-radius: 18px; background: none; color: #A8A8A8; font-family: inherit; font-size: 13px; font-weight: 500; cursor: pointer';
    const btnOn = 'width: 100%; height: 38px; border-radius: 19px; border: 1px solid rgba(242,181,59,0.75); background: #3A2E17; color: #F2B53B; font-family: inherit; font-size: 11px; font-weight: 700; letter-spacing: 0.18em; cursor: pointer';
    const btnOff = 'width: 100%; height: 38px; border-radius: 19px; border: 1px solid #2A2A2A; background: #1A1A1A; color: #DCDCDC; font-family: inherit; font-size: 11px; font-weight: 700; letter-spacing: 0.18em; cursor: pointer';
    const preset = PRESETS[c.preset];
    const pr = Object.assign({}, DEF, preset); delete pr.name;
    const dirty = Object.keys(DEF).some((k) => pr[k] !== p[k]);
    const toneL = Math.min(50, toneX / 10), toneW = Math.abs(toneX / 10 - 50);
    const adv = (key, x, txt) => ({ pct: pct(x), x, txt, set: (e) => this.setP({ [key]: ADVMAP[key](num(e)) }), dbl: () => this.setP({ [key]: DEF[key] }), hover: help(key) });
    const ADVMAP = { deess: (x) => Math.round(x / 1000 * 24) / 2, duck: (x) => Math.round(x / 10), hp: hpFromX, lp: lpFromX, motion: (x) => Math.round(x / 10), width: (x) => Math.round(x * 0.15) };
    return {
      setCanvas: (el) => { this.cv = el; },
      presetName: preset.name, presetDot: dirty ? '•' : '',
      prevPreset: () => this.loadPreset(c.preset - 1), nextPreset: () => this.loadPreset(c.preset + 1),
      mixTxt: `${p.mix}%`, outTxt: `${p.out.toFixed(1)} dB`,
      aStyle: c.slot === 'A' ? abOn : abOff, bStyle: c.slot === 'B' ? abOn : abOff,
      pickA: () => this.upd({ slot: 'A' }), pickB: () => this.upd({ slot: 'B' }),
      bypassBg: c.bypass ? '#1A1A1A' : '#2A2214', bypassRing: c.bypass ? '#2A2A2A' : 'rgba(242,181,59,0.55)', bypassIcon: c.bypass ? '#7A7A7A' : '#F2B53B',
      toggleBypass: () => this.upd({ bypass: !c.bypass }),
      distTxt: `${p.dist}`, distPct: p.dist, distX: p.dist * 10,
      onDist: (e) => this.setP({ dist: Math.round(num(e) / 10) }), dblDist: () => this.setP({ dist: DEF.dist }),
      types: TYPES.map((t) => ({ name: t, style: t === p.type ? segOn : segOff, pick: () => this.setP({ type: t }) })),
      decTxt: fmtDecay(p.decay), decPct: pct(decX), decX: Math.round(decX),
      onDec: (e) => { const s = decayFromX(num(e)); this.setP({ decay: s < 1 ? Math.round(s * 100) / 100 : Math.round(s * 20) / 20 }); }, dblDec: () => this.setP({ decay: DEF.decay }),
      toneTxt: fmtTone(p.tone), tonePct: pct(toneX), toneL: toneL.toFixed(2), toneW: toneW.toFixed(2), toneX,
      onTone: (e) => this.setP({ tone: Math.round(num(e) / 5) - 100 }), dblTone: () => this.setP({ tone: 0 }),
      preTxt: fmtPre(p), prePct: pct(preX), preX: Math.round(preX),
      onPre: (e) => this.setP(p.sync ? { note: Math.round(num(e) / 1000 * 3) } : { pre: Math.round(num(e) / 5) }),
      dblPre: () => this.setP(p.sync ? { note: DEF.note } : { pre: DEF.pre }),
      syncBg: p.sync ? '#3A2E17' : '#141414', syncRing: p.sync ? 'rgba(242,181,59,0.75)' : '#2A2A2A', syncColor: p.sync ? '#F2B53B' : '#858585',
      toggleSync: () => this.setP({ sync: !p.sync }),
      adv: c.adv, toggleAdv: () => this.upd({ adv: !c.adv }), moreRing: c.adv ? 'rgba(242,181,59,0.8)' : '#2A2A2A',
      a: {
        deess: adv('deess', p.deess / 12 * 1000, p.deess > 0 ? `−${p.deess.toFixed(1)} dB` : 'Off'),
        duck: adv('duck', p.duck * 10, `${p.duck}%`),
        hp: adv('hp', xFromHp(p.hp), fmtHz(p.hp)),
        lp: adv('lp', xFromLp(p.lp), fmtHz(p.lp)),
        motion: adv('motion', p.motion * 10, `${p.motion}`),
        width: adv('width', p.width / 0.15, `${p.width}%`)
      },
      lowMonoStyle: p.lowMono ? btnOn : btnOff, toggleLowMono: () => this.setP({ lowMono: !p.lowMono }),
      monoStyle: p.monoCheck ? btnOn : btnOff, toggleMono: () => this.setP({ monoCheck: !p.monoCheck }),
      helpTxt: c.help === 'visual' ? VISUAL_HELP : (HELP[c.help] || HELP.idle),
      h: { presets: help('presets'), mix: help('mix'), out: help('out'), ab: help('ab'), bypass: help('bypass'), distance: help('distance'), type: help('type'),
        decay: help('decay'), tone: help('tone'), pre: help('pre'), sync: help('sync'), more: help('more'), lowMono: help('lowMono'), monoCheck: help('monoCheck'), visual: help('visual') },
      hOff: help('idle'),
      vEnter: () => { this.vHover = true; this.upd({ help: 'visual' }); },
      vLeave: () => { this.vHover = false; if (!this.drag) this.upd({ help: 'idle' }); },
      vDown: (e) => {
        const [x, y] = this.vpos(e), cc = this.cur(), pp = cc[cc.slot];
        const st = visualDragStart(x, y, 1000, 178, pp, model(pp));
        if (!st) return;
        this.drag = st; try { e.currentTarget.setPointerCapture(e.pointerId); } catch (err) {}
      },
      vMove: (e) => {
        if (!this.drag) return;
        const [x, y] = this.vpos(e), cc = this.cur(), pp = cc[cc.slot];
        const o = visualDragMove(this.drag, x, y, 1000, 178, pp, model(pp));
        if (o) this.setP(o);
      },
      vUp: () => { this.drag = null; },
      visualCursor: typeof visualDragStart === 'function' && visualDragStart(0, 0, 1000, 178, p, model(p)) ? 'ns-resize' : 'default'
    };
  }
}
