# Measures rendered reverbs and delays (folders written by render.py, or by import-suite).
# Usage: python -I refkit/analyze.py [renders_dir] [--only <regex>] [--png] [--results <dir>]
# Writes metrics.json in each render folder, and summary.md + summary.json in renders_dir and in the
# results dir (default refs/results, which goes to git so the measurements can be read anywhere).
# All times in ms, levels in dB. Metric meanings: see refkit/README.md.
import json, math, os, re, sys
import numpy as np
from scipy import signal as sps
from scipy.special import erfc

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from render import read_wav  # noqa: E402

OCT = [63, 125, 250, 500, 1000, 2000, 4000, 8000]
EPS = 1e-30


def dbp(x):
    return 10 * np.log10(np.maximum(x, EPS))


def r1(x, n=1):
    if x is None or (isinstance(x, float) and not math.isfinite(x)):
        return None
    return round(float(x), n)


# ---------------------------------------------------------------- common helpers

def strip_dry(y, lead, sr, amp):
    """Removes a dry impulse at the input position, if the render has one. Returns (y, had_dry)."""
    y = y.copy()
    a, b = lead - 2, lead + 3
    around = np.max(np.abs(y[:, b:b + int(sr * 0.001)])) if y.shape[1] > b else 0.0
    here = np.max(np.abs(y[:, a:b]))
    if here > 0.05 * amp and here > 3 * around:
        y[:, a:b] = 0.0
        return y, True
    return y, False


def energy_env(e, sr, ms):
    n = max(1, int(sr * ms / 1000))
    return np.convolve(e, np.ones(n) / n, mode='same')


def octave_filter(x, sr, fc):
    lo, hi = fc / np.sqrt(2), min(fc * np.sqrt(2), 0.45 * sr)
    sos = sps.butter(3, [lo, hi], 'bandpass', fs=sr, output='sos')
    return sps.sosfilt(sos, x[::-1])[::-1]  # filtered backwards in time: decay not stretched by the filter


def noise_cut(e, sr):
    """Index where the decay meets the noise floor (energy e, after the peak). None if never noisy."""
    env = energy_env(e, sr, 30)
    tail = env[int(len(env) * 0.9):]
    noise = np.mean(tail)
    pk = int(np.argmax(env))
    if noise <= np.max(env) * 1e-10:  # > 100 dB of range: treat as noiseless
        return len(e), noise
    above = np.where(env[pk:] < noise * 10)[0]  # 10 dB above the floor
    return (pk + int(above[0]) if len(above) else len(e)), noise


def schroeder(e, sr):
    cut, noise = noise_cut(e, sr)
    e2 = e[:cut]
    edc = np.cumsum(e2[::-1])[::-1]
    return dbp(edc / max(edc[0], EPS)), cut


def fit_decay(edc_db, sr, top, bottom):
    i0 = np.where(edc_db <= top)[0]
    i1 = np.where(edc_db <= bottom)[0]
    if not len(i0) or not len(i1) or i1[0] - i0[0] < 4:
        return None
    seg = slice(i0[0], i1[0])
    t = np.arange(seg.start, seg.stop) / sr
    k, _ = np.polyfit(t, edc_db[seg], 1)
    return -60.0 / k if k < 0 else None


def decay_times(x, sr):
    """x: channels from the first arrival (energy of all channels summed). Returns EDT, T20, T30 in seconds."""
    x = np.atleast_2d(x)
    edc, _ = schroeder(np.sum(x * x, axis=0), sr)
    return {'edt': fit_decay(edc, sr, 0, -10), 't20': fit_decay(edc, sr, -5, -25), 't30': fit_decay(edc, sr, -5, -35)}


def ned_curve(x, sr, step_ms=1.0, win_ms=20.0):
    """Normalised echo density (Abel & Huang): ~1 = noise-like (dense), lower = separate echoes."""
    w = int(sr * win_ms / 1000) | 1
    step = max(1, int(sr * step_ms / 1000))
    if len(x) < w:
        return np.array([]), np.array([])
    h = np.hanning(w)
    h /= h.sum()
    frames = np.lib.stride_tricks.sliding_window_view(x, w)[::step]
    sd = np.sqrt(np.sum(frames ** 2 * h, axis=1)) + EPS
    frac = np.sum((np.abs(frames) > sd[:, None]) * h, axis=1)
    t = (np.arange(len(frames)) * step + w // 2) / sr
    return t, frac / erfc(1 / np.sqrt(2))


def resonance(y, sr, a, b, nfft=8192, fmin=200, fmax=8000, rng_seed=1):
    """Persistent peaks in the decaying tail (metallic ringing), relative to what noise with the same
    decay gives. Returns (excess_db, top frequencies, frames); None when the tail is too short to tell."""
    if b - a < nfft * 2:
        return None, [], 0

    def avg_ratio(sig):
        acc, cnt = 0, 0
        for ch in sig:
            f, t, Z = sps.stft(ch[a:b], sr, nperseg=nfft, noverlap=nfft * 3 // 4, window='hann', boundary=None)
            P = np.abs(Z) ** 2
            keep = P.sum(axis=0) > 0
            P = P[:, keep]
            if P.shape[1] == 0:
                continue
            med = sps.medfilt2d(P, kernel_size=[61, 1])  # ~360 Hz running median per frame
            acc = acc + np.sum(P / (med / np.log(2) + EPS), axis=1)
            cnt += P.shape[1]
        return f, (acc / max(cnt, 1)) if cnt else None, cnt

    f, R, cnt = avg_ratio(y)
    if R is None:
        return None, [], 0
    band = (f >= fmin) & (f <= fmax)
    env = np.sqrt(energy_env(np.sum(y[:, a:b] ** 2, axis=0) / y.shape[0], sr, 20))
    g = np.random.default_rng(rng_seed)
    ref = g.standard_normal((y.shape[0], b - a)) * env
    padded = np.zeros_like(y)
    padded[:, a:b] = ref
    _, Rn, _ = avg_ratio(padded)
    excess = dbp(np.max(R[band])) - dbp(np.max(Rn[band]))
    order = np.argsort(R[band])[::-1]
    fb, Rb = f[band], R[band]
    tops, used = [], []
    for i in order:
        if len(tops) == 5:
            break
        if all(abs(fb[i] - u) > 30 for u in used):
            used.append(fb[i])
            tops.append([r1(fb[i], 0), r1(dbp(Rb[i]), 1)])
    return excess, tops, cnt


def spectrum_db(x, sr, nfft):
    X = np.fft.rfft(x, nfft)
    return np.fft.rfftfreq(nfft, 1 / sr), dbp(np.abs(X) ** 2)


def third_octave_smooth(f, p_db, centers):
    out = []
    p = 10 ** (p_db / 10)
    for c in centers:
        m = (f >= c / 2 ** (1 / 6)) & (f < c * 2 ** (1 / 6))
        out.append(dbp(np.mean(p[m])) if np.any(m) else None)
    return out


def sweep_nonlinear(y, info, sr, lead):
    """Deconvolves the sweep (exact input known). With a sweep, distortion products land BEFORE the linear
    response; this is their energy (plus anything from time variation) relative to the linear response.
    Lower = cleaner and steadier."""
    from make_signals import ess, fade
    sw, _ = ess(sr, info['T'], info['f1'], info['f2'])
    sw = fade(sw * info['amp'], sr, 20)
    x = np.zeros(y.shape[1])
    x[lead:lead + len(sw)] = sw
    n = 1 << int(np.ceil(np.log2(2 * len(x))))
    X = np.fft.rfft(x, n)
    Y = np.fft.rfft(np.mean(y, axis=0), n)
    f = np.fft.rfftfreq(n, 1 / sr)
    lo, hi = info['f1'] * 2, min(info['f2'] / 2, 0.4 * sr)  # smooth one-octave tapers: no ringing from the mask
    with np.errstate(divide='ignore'):
        lf = np.log2(np.maximum(f, 1e-9))
    w = np.clip(lf - np.log2(lo) + 1, 0, 1) * np.clip(np.log2(hi) - lf + 1, 0, 1)
    w = 0.5 - 0.5 * np.cos(np.pi * w)
    H = w * Y * np.conj(X) / (np.abs(X) ** 2 + 1e-9 * np.max(np.abs(X)) ** 2)
    h = np.fft.irfft(H, n)
    dt2 = int(sr * info['L'] * np.log(2))
    lin = np.sum(h[:dt2] ** 2)
    pre = np.sum(h[n - dt2 - int(sr * 0.05):n - int(sr * 0.1)] ** 2)
    return r1(dbp(pre / (lin + EPS)))


def noise_floor(y, sr):
    m = y[:, int(sr * 0.5):]
    rms = np.sqrt(np.mean(m ** 2))
    if rms < 1e-12:
        return {'noise_dbfs': None, 'noise_tilt_db': None}
    f, p = sps.welch(np.mean(m, axis=0), sr, nperseg=4096)
    lo = np.mean(p[(f > 100) & (f < 500)])
    hi = np.mean(p[(f > 2000) & (f < 8000)])
    return {'noise_dbfs': r1(dbp(rms ** 2)), 'noise_tilt_db': r1(dbp(hi / (lo + EPS)))}


# ---------------------------------------------------------------- reverb

def analyze_reverb(d, meta, png=False):
    sr = meta['sr']
    sig = meta['signals']
    out, notes = {}, []
    lead = int(sr * sig['imp']['lead_s'])
    amp = sig['imp']['amp']
    _, y = read_wav(os.path.join(d, 'imp.wav'))
    y, dry = strip_dry(y, lead, sr, amp)
    if dry:
        notes.append('dry detected in the impulse and removed (render 100% wet for exact numbers)')
    m = np.mean(y, axis=0)
    e = np.sum(y ** 2, axis=0)
    peak = np.max(np.abs(y[:, lead:]))
    if peak < 1e-9:
        return {'error': 'no output on the impulse'}, notes
    first = lead + int(np.argmax(np.max(np.abs(y[:, lead:]), axis=0) > 0.1 * peak))
    out['predelay_ms'] = r1((first - lead) / sr * 1000)
    env = energy_env(e, sr, 5)
    out['peak_ms'] = r1((lead + np.argmax(env[lead:]) - lead) / sr * 1000)
    out['level_db'] = r1(dbp(np.sum(e[lead:]) / (2 * amp ** 2)))  # wet energy vs the input impulse
    x = y[:, first:]
    bt = decay_times(x, sr)
    out['rt60_s'] = r1(bt['t30'] or bt['t20'], 2)
    out['edt_s'] = r1(bt['edt'], 2)
    bands = {}
    for fc in OCT:
        if fc * np.sqrt(2) > 0.45 * sr:
            continue
        b = decay_times(np.vstack([octave_filter(c, sr, fc) for c in x]), sr)
        bands[str(fc)] = {'rt60': r1(b['t30'] or b['t20'], 2), 'edt': r1(b['edt'], 2)}
    out['rt60_bands'] = {k: v['rt60'] for k, v in bands.items()}
    out['edt_bands'] = {k: v['edt'] for k, v in bands.items()}
    rt = [bands[k]['rt60'] for k in ('500', '1000') if bands.get(k, {}).get('rt60')]
    if rt:
        mid = np.mean(rt)
        if bands.get('125', {}).get('rt60'):
            out['bass_ratio'] = r1(bands['125']['rt60'] / mid, 2)
        if bands.get('4000', {}).get('rt60'):
            out['treble_ratio'] = r1(bands['4000']['rt60'] / mid, 2)
    ef = e[first:]
    for ms in (50, 80):
        k = int(sr * ms / 1000)
        out[f'c{ms}_db'] = r1(dbp(np.sum(ef[:k]) / (np.sum(ef[k:]) + EPS)))
    t, ned = ned_curve(m[first:first + int(sr * 1.2)], sr)
    if len(ned):
        for ms in (10, 50, 100):
            i = np.searchsorted(t, ms / 1000)
            out[f'ned_{ms}ms'] = r1(ned[min(i, len(ned) - 1)], 2)
        sm = np.convolve(ned, np.ones(10) / 10, mode='same')
        hit = np.where(sm >= 0.9)[0]
        out['dense_ms'] = r1(t[hit[0]] * 1000) if len(hit) else None
        late = (t > 0.2) & (t < 0.6)
        out['ned_late'] = r1(np.mean(ned[late]), 2) if np.any(late) else None
    # tail region: from -5 dB to -35 dB of the broadband decay (or the noise floor)
    edc, cut = schroeder(np.sum(x ** 2, axis=0), sr)
    a = first + int(np.argmax(edc <= -5))
    bi = np.where(edc <= -35)[0]
    b = first + (int(bi[0]) if len(bi) else len(edc) - 1)
    exc, tops, frames = resonance(y, sr, a, b)
    out['resonance_db'] = r1(exc)
    out['resonance_peaks'] = tops
    k80 = first + int(sr * 0.08)

    def corr(s0, s1):
        L, R = y[0, s0:s1], y[1, s0:s1]
        den = np.sqrt(np.sum(L * L) * np.sum(R * R))
        return r1(np.sum(L * R) / den, 2) if den > 0 else None
    out['corr_early'] = corr(first, k80)
    out['corr_tail'] = corr(k80, max(b, k80 + 1))
    mid_e = np.sum((y[0, k80:b] + y[1, k80:b]) ** 2)
    side_e = np.sum((y[0, k80:b] - y[1, k80:b]) ** 2)
    out['side_mid_db'] = r1(dbp(side_e / (mid_e + EPS)))
    for nm in ('imp_L', 'imp_R'):
        if nm in sig and os.path.exists(os.path.join(d, nm + '.wav')):
            _, z = read_wav(os.path.join(d, nm + '.wav'))
            z, _ = strip_dry(z, lead, sr, amp)
            src, oth = (0, 1) if nm == 'imp_L' else (1, 0)
            out[f'cross_{nm[-1]}_db'] = r1(dbp(np.sum(z[oth, lead:] ** 2) / (np.sum(z[src, lead:] ** 2) + EPS)))
    # modulation: the same impulse twice in one render; how differently the two tails come out
    if 'imp2' in sig and os.path.exists(os.path.join(d, 'imp2.wav')):
        out.update(time_variance(d, sig['imp2'], sr, lead, first - lead, max(b - first, int(sr * 0.3))))
    # colour: spectrum of the whole wet answer, and of its late part (how the tail darkens), 1 kHz = 0 dB
    cent = [63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]

    def colour(s0, s1):
        seg = y[:, s0:s1]
        nfft = 1 << int(np.ceil(np.log2(max(seg.shape[1], 8192))))
        p = np.sum(np.abs(np.fft.rfft(seg, nfft, axis=1)) ** 2, axis=0)
        f = np.fft.rfftfreq(nfft, 1 / sr)
        v = third_octave_smooth(f, dbp(p), cent)
        ref = v[cent.index(1000)]
        return {str(c): r1(x_ - ref) for c, x_ in zip(cent, v) if x_ is not None and c < 0.45 * sr}
    out['color_db'] = colour(first, y.shape[1])
    out['color_late_db'] = colour(a, b)
    if 'sweep' in sig and os.path.exists(os.path.join(d, 'sweep.wav')):
        _, z = read_wav(os.path.join(d, 'sweep.wav'))
        out['sweep_nonlinear_db'] = sweep_nonlinear(z, sig['sweep'], sr, lead)
    if 'silence' in sig and os.path.exists(os.path.join(d, 'silence.wav')):
        _, z = read_wav(os.path.join(d, 'silence.wav'))
        out.update(noise_floor(z, sr))
    if png:
        plot_reverb(d, x, sr, out)
    return out, notes


def time_variance(d, info, sr, lead, off, length):
    """Compares the answers to two identical impulses (gap_s apart). Static = identical.
    tv_db: energy of the difference vs the answer (whole tail, and per octave); decorr_ms: time after the
    first arrival when the two tails stop looking alike (correlation < 0.5 in 50 ms windows)."""
    _, z = read_wav(os.path.join(d, 'imp2.wav'))
    gap = int(round(info['gap_s'] * sr))
    n = min(length, z.shape[1] - (lead + gap + off))
    if n < int(sr * 0.1):
        return {}
    a = np.mean(z[:, lead + off:lead + off + n], axis=0)
    b = np.mean(z[:, lead + gap + off:lead + gap + off + n], axis=0)
    res = {'tv_db': r1(dbp(np.sum((a - b) ** 2) / (np.sum(a * a) + EPS)))}
    bands = {}
    for fc in (250, 1000, 4000):
        fa, fb = octave_filter(a, sr, fc), octave_filter(b, sr, fc)
        bands[str(fc)] = r1(dbp(np.sum((fa - fb) ** 2) / (np.sum(fa * fa) + EPS)))
    res['tv_bands_db'] = bands
    w = int(sr * 0.05)
    dec = None
    for i in range(0, n - w, w // 2):
        x, y = a[i:i + w], b[i:i + w]
        den = np.sqrt(np.sum(x * x) * np.sum(y * y))
        if den > 0 and np.sum(x * y) / den < 0.5:
            dec = (i + w / 2) / sr * 1000
            break
    res['decorr_ms'] = r1(dec)
    return res


# ---------------------------------------------------------------- delay

def idle_noise(d, sr):
    """Energy of the plugin's own noise (hiss, hum) with no input: (highest 2 ms average, mean)."""
    f = os.path.join(d, 'silence.wav')
    if not os.path.exists(f):
        return 0.0, 0.0
    _, z = read_wav(f)
    e = np.sum(z[:, z.shape[1] // 3:] ** 2, axis=0)  # the first third may still hold a transient
    return float(np.max(energy_env(e, sr, 2))), float(np.mean(e))


def find_echoes(y, sr, lead, amp, max_n=24, noise=(0.0, 0.0)):
    e = np.sum(y ** 2, axis=0)
    env = energy_env(e, sr, 2)
    after = env.copy()
    after[:lead + int(sr * 0.002)] = 0
    top = np.max(after)
    if top <= 0:
        return []
    # an echo stands above the plugin's own noise and -70 dB, rises at least 8 dB out of what
    # surrounds it, and is not a ripple in the tail or floor another echo leaves behind
    floor = max(top * 10 ** (-70 / 10), 2 * noise[0])
    db = dbp(np.maximum(after, top * 1e-9))
    pk, _ = sps.find_peaks(db, height=dbp(floor), distance=int(sr * 0.02), prominence=8)
    g, w = int(sr * 0.012), int(sr * 0.08)
    good = []
    for p in pk:
        if after[p] < 0.25 * np.max(after[max(lead, p - int(sr * 0.015)):p + int(sr * 0.015)]):
            continue
        sides = [np.percentile(q, 75) for q in (after[max(lead, p - w):max(lead, p - g)], after[p + g:p + w])
                 if len(q) > g]
        if sides and after[p] < 10 ** 0.8 * max(sides):
            continue
        good.append(p)
    raw = np.max(np.abs(y), axis=0)
    r = int(sr * 0.003)
    good = [max(lead + 1, p - r) + int(np.argmax(raw[max(lead + 1, p - r):p + r])) for p in good]
    echoes = []
    for i, p in enumerate(good[:max_n]):
        prev = good[i - 1] if i else lead
        nxt = good[i + 1] if i + 1 < len(good) else min(p + (p - prev), y.shape[1])
        a, b = (prev + p) // 2, (p + nxt) // 2
        ee = max(np.sum(e[a:b]) - noise[1] * (b - a), EPS)
        lvl = dbp(ee / (2 * amp ** 2))
        bal = np.clip(dbp((np.sum(y[0, a:b] ** 2) + 1e-20) / (np.sum(y[1, a:b] ** 2) + 1e-20)), -60, 60)
        w = env[a:b]
        width = np.sum(w > after[p] * 0.01) / sr * 1000  # -20 dB width
        echoes.append({'t_ms': r1((p - lead) / sr * 1000), 'level_db': r1(lvl), 'lr_db': r1(bal),
                       'width_ms': r1(width), 'a': int(a), 'b': int(b), 'p': int(p)})
    return echoes


def echo_spectrum(y, sr, a, b):
    m = np.mean(y[:, a:b], axis=0)
    n = 1 << int(np.ceil(np.log2(max(len(m), 2048))))
    f, p = spectrum_db(m * np.hanning(len(m)), sr, n)
    cent = 2.0 ** np.arange(np.log2(40), np.log2(min(20000, 0.45 * sr)), 1 / 6)
    sm = np.array([v if v is not None else -300 for v in third_octave_smooth(f, p, cent)])
    ref = np.max(sm)
    i = int(np.argmax(sm))
    hi = next((cent[j] for j in range(i, len(cent)) if sm[j] < ref - 3), None)
    lo = next((cent[j] for j in range(i, -1, -1) if sm[j] < ref - 3), None)
    return r1(lo, 0), r1(hi, 0)


_FLOOR = {}


def _flutter_floor(n, sr, f0):
    key = (n, sr, f0)
    if key not in _FLOOR:
        seg = np.sin(2 * np.pi * f0 * np.arange(n) / sr)
        sos = sps.butter(2, [f0 / 1.3, f0 * 1.3], 'bandpass', fs=sr, output='sos')
        ph = np.unwrap(np.angle(sps.hilbert(sps.sosfiltfilt(sos, seg))))
        fi = np.diff(ph) * sr / (2 * np.pi)
        k = int(sr * 0.01)
        fi = fi[k:-k] if len(fi) > 3 * k else fi
        _FLOOR[key] = float(np.std(1200 * np.log2(np.maximum(fi, 1) / f0)))
    return _FLOOR[key]


def tone_metrics(seg, sr, f0):
    n = len(seg)
    w = np.blackman(n)
    X = np.abs(np.fft.rfft(seg * w, 8 * n))
    f = np.fft.rfftfreq(8 * n, 1 / sr)

    def amp_at(fx):
        m = (f > fx * 0.97) & (f < fx * 1.03)
        return np.max(X[m]) if np.any(m) else EPS
    a1 = amp_at(f0)
    h = {f'h{k}_db': r1(20 * np.log10(amp_at(k * f0) / a1 + EPS)) for k in (2, 3, 4, 5) if k * f0 < 0.45 * sr}
    # instantaneous frequency of the fundamental: wow (mean offset) and flutter (spread)
    sos = sps.butter(2, [f0 / 1.3, f0 * 1.3], 'bandpass', fs=sr, output='sos')
    z = sps.hilbert(sps.sosfiltfilt(sos, seg))
    ph = np.unwrap(np.angle(z))
    fi = np.diff(ph) * sr / (2 * np.pi)
    k = int(sr * 0.01)
    fi = fi[k:-k] if len(fi) > 3 * k else fi
    cents = 1200 * np.log2(np.maximum(fi, 1) / f0)
    base = _flutter_floor(len(seg), sr, f0)
    fl = np.sqrt(max(np.std(cents) ** 2 - base ** 2, 0.0))
    out = {'pitch_cents': r1(np.median(cents), 1), 'flutter_cents': r1(fl, 1)}
    out.update(h)
    return out, a1


def analyze_delay(d, meta, png=False):
    sr = meta['sr']
    sig = meta['signals']
    out, notes = {}, []
    lead = int(sr * sig['imp']['lead_s'])
    amp = sig['imp']['amp']
    _, y = read_wav(os.path.join(d, 'imp.wav'))
    y, dry = strip_dry(y, lead, sr, amp)
    if dry:
        notes.append('dry detected in the impulse and removed (render 100% wet for exact numbers)')
    noise = idle_noise(d, sr)
    ech = find_echoes(y, sr, lead, amp, noise=noise)
    if not ech:
        return {'error': 'no echoes found'}, notes
    for e_ in ech[:8]:
        e_['hp_hz'], e_['lp_hz'] = echo_spectrum(y, sr, e_['a'], e_['b'])
    out['first_ms'] = ech[0]['t_ms']
    ts = [e_['t_ms'] for e_ in ech]
    out['spacing_ms'] = r1(np.median(np.diff(ts))) if len(ts) > 1 else None
    lv = [e_['level_db'] for e_ in ech]
    out['first_level_db'] = lv[0]
    out['fb_db_per_repeat'] = r1(np.median(np.diff(lv)), 2) if len(lv) > 1 else None
    out['repeats_60db'] = int(sum(1 for v in lv if v > lv[0] - 60))
    out['pingpong'] = None
    out['echoes'] = [{k: v for k, v in e_.items() if k not in ('a', 'b', 'p')} for e_ in ech[:12]]
    if 'imp_L' in sig and os.path.exists(os.path.join(d, 'imp_L.wav')):
        _, z = read_wav(os.path.join(d, 'imp_L.wav'))
        z, _ = strip_dry(z, lead, sr, amp)
        el = find_echoes(z, sr, lead, amp, 6, noise)
        lr = [e_['lr_db'] for e_ in el]
        out['from_L_lr_db'] = lr
        out['pingpong'] = bool(len(lr) > 2 and all(abs(v) > 6 for v in lr[:4])
                               and all(np.sign(lr[i]) != np.sign(lr[i + 1]) for i in range(min(3, len(lr) - 1))))
    # level steps: gain, harmonics, pitch per repeat
    steps = {}
    for nm, info in sorted(sig.items()):
        if info.get('type') != 'burst' or not os.path.exists(os.path.join(d, nm + '.wav')):
            continue
        _, z = read_wav(os.path.join(d, nm + '.wav'))
        zm = np.mean(z, axis=0)
        dur = int(sr * info['dur'])
        f0 = info['freq']
        in_amp = 10 ** (info['rms_dbfs'] / 20) * np.sqrt(2)
        rows = []
        for i, e_ in enumerate(ech[:4]):
            s = lead + int(round(e_['t_ms'] * sr / 1000))
            if i + 1 < len(ech) and ech[i + 1]['t_ms'] - e_['t_ms'] < info['dur'] * 1000 + 10:
                notes.append(f'{nm}: repeats closer than the burst; level-step metrics skipped')
                rows = []
                break
            seg = zm[s + int(sr * 0.01):s + dur - int(sr * 0.01)]
            if len(seg) < int(sr * 0.04):
                break
            tm, a1 = tone_metrics(seg, sr, f0)
            gain = 20 * np.log10(np.sqrt(2) * np.sqrt(np.mean(seg ** 2)) / in_amp + EPS)
            rows.append(dict(repeat=i + 1, gain_db=r1(gain), **tm))
        if rows:
            steps[str(info['rms_dbfs'])] = rows
    out['level_steps'] = steps
    if '-30' in steps and '-6' in steps:
        out['comp_db'] = r1(steps['-6'][0]['gain_db'] - steps['-30'][0]['gain_db'])
        out['h3_at_-6_db'] = steps['-6'][0].get('h3_db')
        out['h2_at_-6_db'] = steps['-6'][0].get('h2_db')
        out['flutter_cents'] = steps['-18'][0]['flutter_cents'] if '-18' in steps else None
        out['pitch_drift_cents'] = r1(steps['-18'][-1]['pitch_cents'] - steps['-18'][0]['pitch_cents'], 1) \
            if '-18' in steps and len(steps['-18']) > 1 else None
    if 'imp2' in sig and os.path.exists(os.path.join(d, 'imp2.wav')):
        tv = time_variance(d, sig['imp2'], sr, lead, 0, int(sr * 6))
        out['tv_db'] = tv.get('tv_db')
    if 'sweep' in sig and os.path.exists(os.path.join(d, 'sweep.wav')):
        _, z = read_wav(os.path.join(d, 'sweep.wav'))
        out['sweep_nonlinear_db'] = sweep_nonlinear(z, sig['sweep'], sr, lead)
    if 'silence' in sig and os.path.exists(os.path.join(d, 'silence.wav')):
        _, z = read_wav(os.path.join(d, 'silence.wav'))
        out.update(noise_floor(z, sr))
    if png:
        plot_delay(d, y, sr, lead, ech)
    return out, notes


# ---------------------------------------------------------------- plots (optional, needs matplotlib)

def plot_reverb(d, x, sr, out):
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
    except ImportError:
        return
    fig, ax = plt.subplots(1, 2, figsize=(12, 4))
    for fc in OCT:
        if fc * np.sqrt(2) > 0.45 * sr:
            continue
        edc, _ = schroeder(sum(octave_filter(c, sr, fc) ** 2 for c in x), sr)
        ax[0].plot(np.arange(len(edc)) / sr, edc, label=f'{fc} Hz', lw=1)
    ax[0].set_ylim(-70, 2); ax[0].set_xlabel('s'); ax[0].set_ylabel('dB'); ax[0].set_title('Decay per octave')
    ax[0].legend(fontsize=7); ax[0].grid(alpha=.3)
    t, ned = ned_curve(np.mean(x, axis=0)[:int(sr * 1.2)], sr)
    ax[1].plot(t * 1000, ned, lw=1); ax[1].axhline(1, color='k', lw=.5)
    ax[1].set_xlabel('ms'); ax[1].set_title('Echo density (1 = dense)'); ax[1].grid(alpha=.3)
    fig.tight_layout(); fig.savefig(os.path.join(d, 'plot.png'), dpi=90); plt.close(fig)


def plot_delay(d, y, sr, lead, ech):
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
    except ImportError:
        return
    env = dbp(energy_env(np.sum(y ** 2, axis=0), sr, 2))
    t = (np.arange(len(env)) - lead) / sr * 1000
    fig, ax = plt.subplots(figsize=(12, 3.5))
    ax.plot(t, env, lw=.8)
    for e_ in ech:
        ax.axvline(e_['t_ms'], color='orange', lw=.5)
    ax.set_xlim(0, t[-1]); ax.set_ylim(np.max(env) - 90, np.max(env) + 3)
    ax.set_xlabel('ms'); ax.set_ylabel('dB'); ax.set_title('Echoes'); ax.grid(alpha=.3)
    fig.tight_layout(); fig.savefig(os.path.join(d, 'plot.png'), dpi=90); plt.close(fig)


# ---------------------------------------------------------------- summary

REVERB_COLS = [('predelay_ms', 'pre ms'), ('peak_ms', 'pico ms'), ('rt60_s', 'RT60 s'), ('edt_s', 'EDT s'),
               ('bass_ratio', 'grave×'), ('treble_ratio', 'agudo×'), ('c80_db', 'C80'), ('dense_ms', 'denso ms'),
               ('ned_late', 'dens.'), ('color_125', 'cor 125'), ('color_8000', 'cor 8k'),
               ('resonance_db', 'resson.'), ('corr_tail', 'corr'), ('side_mid_db', 'S/M'),
               ('tv_db', 'variação'), ('decorr_ms', 'descorr. ms'), ('sweep_nonlinear_db', 'n-lin'),
               ('noise_dbfs', 'ruído')]
DELAY_COLS = [('first_ms', '1º ms'), ('spacing_ms', 'interv.'), ('first_level_db', 'nível'),
              ('fb_db_per_repeat', 'dB/rep'), ('repeats_60db', 'reps'), ('pingpong', 'pp'), ('comp_db', 'compr.'),
              ('h2_at_-6_db', 'H2 -6'), ('h3_at_-6_db', 'H3 -6'), ('flutter_cents', 'flutter ¢'),
              ('pitch_drift_cents', 'deriva ¢'), ('tv_db', 'variação'), ('sweep_nonlinear_db', 'n-lin'),
              ('noise_dbfs', 'ruído')]


def cell(v, key):
    if v is None and key.startswith('color_'):
        return '–'
    if v is None:
        return '–'
    if isinstance(v, bool):
        return 'sim' if v else 'não'
    return str(v)


def main():
    args = sys.argv[1:]
    png = '--png' in args
    only = None
    if '--only' in args:
        i = args.index('--only'); only = args[i + 1]; del args[i:i + 2]
    results = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'refs', 'results')
    if '--results' in args:
        i = args.index('--results'); results = args[i + 1]; del args[i:i + 2]
    args = [a for a in args if a != '--png']
    root = args[0] if args else os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'refs', 'renders')
    rows = {'reverb': [], 'delay': []}
    for name in sorted(os.listdir(root)):
        d = os.path.join(root, name)
        mp = os.path.join(d, 'meta.json')
        if not os.path.isfile(mp) or (only and not re.search(only, name)):
            continue
        meta = json.load(open(mp, encoding='utf-8'))
        fn = analyze_reverb if meta['kind'] == 'reverb' else analyze_delay
        m, notes = fn(d, meta, png)
        res = {'name': name, 'kind': meta['kind'], 'plugin': meta.get('plugin', {}).get('name'),
               'combo': meta.get('combo'), 'metrics': m, 'notes': notes}
        with open(os.path.join(d, 'metrics.json'), 'w', encoding='utf-8') as f:
            json.dump(res, f, indent=1, ensure_ascii=False)
        rows[meta['kind']].append(res)
        print(name, 'ok' + (' | ' + '; '.join(notes) if notes else ''))
    lines = ['# Medições das referências', '']
    for kind, cols in (('reverb', REVERB_COLS), ('delay', DELAY_COLS)):
        if not rows[kind]:
            continue
        lines += [f'## {kind.capitalize()}', '', '| render | ' + ' | '.join(c[1] for c in cols) + ' |',
                  '|---' * (len(cols) + 1) + '|']
        for r in rows[kind]:
            mt = dict(r['metrics'])
            for c in ('125', '8000'):
                mt['color_' + c] = (mt.get('color_db') or {}).get(c)
            lines.append(f"| {r['name']} | " + ' | '.join(cell(mt.get(k), k) for k, _ in cols) + ' |')
        if kind == 'reverb':
            lines += ['', 'RT60 por oitava (s):', '', '| render | ' + ' | '.join(map(str, OCT)) + ' |',
                      '|---' * (len(OCT) + 1) + '|']
            for r in rows[kind]:
                b = r['metrics'].get('rt60_bands', {})
                lines.append(f"| {r['name']} | " + ' | '.join(cell(b.get(str(f)), '') for f in OCT) + ' |')
        lines.append('')
    for dd in (root, results):
        os.makedirs(dd, exist_ok=True)
        with open(os.path.join(dd, 'summary.md'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines))
        with open(os.path.join(dd, 'summary.json'), 'w', encoding='utf-8') as f:
            json.dump(rows, f, indent=1, ensure_ascii=False)
        print('->', os.path.join(dd, 'summary.md'))


if __name__ == '__main__':
    main()
