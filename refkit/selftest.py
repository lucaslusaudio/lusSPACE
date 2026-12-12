# Checks the measuring kit against systems whose answers are known (synthetic reverbs and delays,
# and pedalboard's own Delay). Run after any change to analyze.py: python -I refkit/selftest.py
# Ends with "ALL PASSED" or lists what failed.
import json, os, shutil, subprocess, sys, tempfile
import numpy as np
from scipy import signal as sps

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import analyze as A  # noqa: E402
from render import read_wav, write_wav  # noqa: E402

SIG = os.path.join(HERE, 'signals')
fails = []


def check(name, value, lo, hi):
    ok = value is not None and lo <= value <= hi
    print(f"  {'ok ' if ok else 'FAIL'} {name} = {value}  (expected {lo} .. {hi})")
    if not ok:
        fails.append(name)


def fake_render(root, tag, kind, fn):
    smeta = json.load(open(os.path.join(SIG, 'signals.json')))
    sr = smeta['sr']
    d = os.path.join(root, tag)
    os.makedirs(d, exist_ok=True)
    for n in smeta['signals'][kind]:
        _, x = read_wav(os.path.join(SIG, kind, n + '.wav'))
        write_wav(os.path.join(d, n + '.wav'), sr, fn(x, sr))
    meta = {'name': tag, 'kind': kind, 'sr': sr, 'combo': {}, 'plugin': {'name': tag},
            'signals': smeta['signals'][kind]}
    json.dump(meta, open(os.path.join(d, 'meta.json'), 'w'))
    return d, meta


def noise_ir(sr, rt, pre_ms, seconds, seed, mode_hz=None):
    g = np.random.default_rng(seed)
    n = int(sr * seconds)
    t = np.arange(n) / sr
    env = 10 ** (-3 * t / rt)  # -60 dB at t = rt
    h = g.standard_normal((2, n)) * env
    if mode_hz:  # a ringing mode that lasts twice as long (metallic)
        h += 0.02 * np.sin(2 * np.pi * mode_hz * t) * 10 ** (-3 * t / (2 * rt))
    p = int(sr * pre_ms / 1000)
    h = np.pad(h, ((0, 0), (p, 0)))[:, :n]
    return h * 0.05


def conv_system(h):
    def fn(x, sr):
        return np.vstack([sps.fftconvolve(x[c], h[c])[:x.shape[1]] for c in range(2)])
    return fn


def wobble(fn_inner, cents, rate):
    """Static system followed by a slowly varying delay (pitch wobble of +-cents at rate Hz)."""
    def fn(x, sr):
        y = fn_inner(x, sr)
        n = y.shape[1]
        t = np.arange(n) / sr
        # delay modulation d(t) = D sin(2 pi r t); pitch dev = -D 2 pi r cos(...) -> D = ratio / (2 pi r)
        D = (2 ** (cents / 1200) - 1) / (2 * np.pi * rate)
        pos = np.arange(n) - (0.002 + D * (1 + np.sin(2 * np.pi * rate * t))) * sr
        return np.vstack([np.interp(pos, np.arange(n), y[c], left=0, right=0) for c in range(2)])
    return fn


def delay_system(ms, fb, lp_hz=None, drive=None, pingpong=False):
    def fn(x, sr):
        n = x.shape[1]
        d = int(sr * ms / 1000)
        y = np.zeros_like(x)
        buf = np.zeros_like(x)  # what goes into the line
        a = np.exp(-2 * np.pi * lp_hz / sr) if lp_hz else 0.0
        z = np.zeros(2)
        for i in range(n):
            out = buf[:, i - d] if i >= d else np.zeros(2)
            if pingpong:
                out = out[::-1]
            y[:, i] = out
            v = x[:, i] + fb * out
            if lp_hz:
                z = (1 - a) * v + a * z
                v = z
            if drive:
                v = np.tanh(drive * v) / drive
            buf[:, i] = v
        if pingpong:
            pass
        return y
    return fn


def hissing(fn_inner, blur_ms, noise_dbfs):
    """A delay whose output is smeared by a short noise burst and sits on hiss."""
    def fn(x, sr):
        g = np.random.default_rng(7)
        n = int(sr * blur_ms / 1000 * 3)
        h = g.standard_normal(n) * np.exp(-np.arange(n) / (sr * blur_ms / 1000))
        h /= np.sqrt(np.sum(h ** 2))
        y = np.vstack([sps.fftconvolve(c, h)[:x.shape[1]] for c in fn_inner(x, sr)])
        return y + g.standard_normal(y.shape) * 10 ** (noise_dbfs / 20)
    return fn


def main():
    if not os.path.exists(os.path.join(SIG, 'signals.json')):
        subprocess.run([sys.executable, '-I', os.path.join(HERE, 'make_signals.py')], check=True)
    root = tempfile.mkdtemp(prefix='lusspace_selftest_')
    sr = 48000
    try:
        print('Synthetic reverb: RT60 2.0 s everywhere, pre-delay 20 ms, static, independent L/R')
        h = noise_ir(sr, 2.0, 20, 4.0, 1)
        d, meta = fake_render(root, 'verb', 'reverb', conv_system(h))
        m, _ = A.analyze_reverb(d, meta)
        check('rt60_s', m['rt60_s'], 1.9, 2.1)
        for b in ('125', '500', '2000', '8000'):
            check(f'rt60 {b} Hz', m['rt60_bands'][b], 1.85, 2.15)
        check('edt_s', m['edt_s'], 1.8, 2.2)
        check('predelay_ms', m['predelay_ms'], 19.5, 21)
        check('resonance_db (noise: ~0)', m['resonance_db'], -1.5, 1.5)
        check('corr_tail (independent: ~0)', m['corr_tail'], -0.1, 0.1)
        check('tv_db (static)', m['tv_db'], -400, -60)
        check('ned_late (dense: ~1)', m['ned_late'], 0.9, 1.1)
        check('sweep_nonlinear_db (linear)', m['sweep_nonlinear_db'], -400, -60)
        check('color 4000 (flat)', m['color_db']['4000'], -1.5, 1.5)
        check('color 125 (flat)', m['color_db']['125'], -2, 2)

        print('Same reverb through a one-pole low-pass at 3 kHz (darker: 8 kHz -8.6 dB vs 1 kHz)')
        lp = sps.lfilter([1 - np.exp(-2 * np.pi * 3000 / sr)], [1, -np.exp(-2 * np.pi * 3000 / sr)], h, axis=1)
        d, meta = fake_render(root, 'verb_dark', 'reverb', conv_system(lp))
        md, _ = A.analyze_reverb(d, meta)
        check('color 8000 (dark)', md['color_db']['8000'], -11, -7)

        print('Same reverb with a ringing mode at 1500 Hz (metallic)')
        h2 = noise_ir(sr, 2.0, 20, 4.0, 1, mode_hz=1500)
        d, meta = fake_render(root, 'verb_ring', 'reverb', conv_system(h2))
        m2, _ = A.analyze_reverb(d, meta)
        check('resonance_db rises', m2['resonance_db'], 6, 60)
        check('top peak near 1500 Hz', m2['resonance_peaks'][0][0], 1490, 1510)

        print('Same reverb with pitch wobble (modulated): 1 cent at 0.7 Hz')
        d, meta = fake_render(root, 'verb_mod', 'reverb', wobble(conv_system(h), 1, 0.7))
        m3, _ = A.analyze_reverb(d, meta)
        check('tv_db (modulated)', m3['tv_db'], -25, 6)
        check('decorr_ms found', m3['decorr_ms'], 1, 3000)
        check('tv 4k > tv 250 (more at the top)', m3['tv_bands_db']['4000'] - m3['tv_bands_db']['250'], 3, 60)

        print('Very short room: RT60 0.2 s (too short for the resonance measure, the rest still works)')
        d, meta = fake_render(root, 'verb_short', 'reverb', conv_system(noise_ir(sr, 0.2, 5, 1.0, 2)))
        ms, _ = A.analyze_reverb(d, meta)
        check('rt60_s', ms['rt60_s'], 0.185, 0.215)
        check('edt_s', ms['edt_s'], 0.17, 0.23)
        check('resonance skipped', 1.0 if ms['resonance_db'] is None else 0.0, 1, 1)

        print('Synthetic delay: 320 ms, feedback 0.6 (-4.44 dB), LP 4 kHz in the loop')
        d, meta = fake_render(root, 'dly', 'delay', delay_system(320, 0.6, lp_hz=4000))
        m, _ = A.analyze_delay(d, meta)
        check('first_ms', m['first_ms'], 319.5, 320.5)
        check('spacing_ms', m['spacing_ms'], 319.5, 320.5)
        check('repeat 3 lp_hz falls', (m['echoes'][0]['lp_hz'] or 1e9) - (m['echoes'][2]['lp_hz'] or 0), 100, 1e9)
        check('flutter (none; resolution ~1 cent)', m['flutter_cents'], 0, 1.0)
        check('comp_db (linear)', m['comp_db'], -0.2, 0.2)
        check('tv_db (static)', m['tv_db'], -400, -60)

        print('Same delay, flat loop, with saturation (tanh drive 4) and ping-pong')
        d, meta = fake_render(root, 'dly_sat', 'delay', delay_system(320, 0.6, drive=4, pingpong=True))
        m, _ = A.analyze_delay(d, meta)
        check('fb_db_per_repeat (-4.44 at low level)', m['fb_db_per_repeat'], -6.5, -4.0)
        check('comp_db (saturating: < 0)', m['comp_db'], -20, -0.5)
        check('h3_at_-6 audible', m['h3_at_-6_db'], -45, -5)
        check('pingpong', 1.0 if m['pingpong'] else 0.0, 1, 1)
        check('sweep_nonlinear_db (distorting)', m['sweep_nonlinear_db'], -50, 0)

        print('Delay with wow: 12 cents at 0.5 Hz')
        d, meta = fake_render(root, 'dly_wow', 'delay', wobble(delay_system(320, 0.5), 12, 0.5))
        m, _ = A.analyze_delay(d, meta)
        check('pitch drift or flutter visible', max(abs(m['pitch_drift_cents'] or 0), m['flutter_cents'] or 0), 2, 40)
        check('tv_db (varying)', m['tv_db'], -40, 6)

        print('Hissing, smeared delay: 320 ms, feedback 0.5 (-6.02 dB), 8 ms blur per echo, noise at -70 dBFS')
        d, meta = fake_render(root, 'dly_hiss', 'delay', hissing(delay_system(320, 0.5), 8, -70))
        m, _ = A.analyze_delay(d, meta)
        check('first_ms', m['first_ms'], 316, 326)
        check('spacing_ms', m['spacing_ms'], 316, 324)
        check('fb_db_per_repeat', m['fb_db_per_repeat'], -7.0, -5.0)
        check('level steps measured (harmonics, compression)', len(m['level_steps']), 3, 3)

        try:
            import pedalboard  # noqa: F401
            print("pedalboard's Delay: 250 ms, feedback 0.5 (-6.02 dB), through render.py")
            plan = {'plugins': {'pb': {'path': 'builtin:Delay'}},
                    'renders': [{'name': 'pbd', 'plugin': 'pb', 'kind': 'delay',
                                 'params': {'delay_seconds': 0.25, 'feedback': 0.5, 'mix': 1.0}}]}
            pp = os.path.join(root, 'plan.json')
            json.dump(plan, open(pp, 'w'))
            out = os.path.join(root, 'pb')
            subprocess.run([sys.executable, '-I', os.path.join(HERE, 'render.py'), 'render', '--plan', pp, '--out', out], check=True)
            meta = json.load(open(os.path.join(out, 'pbd', 'meta.json')))
            m, _ = A.analyze_delay(os.path.join(out, 'pbd'), meta)
            check('first_ms', m['first_ms'], 249.9, 250.1)
            check('fb_db_per_repeat', m['fb_db_per_repeat'], -6.1, -5.9)
        except ImportError:
            print('(pedalboard not installed: render check skipped)')
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print('ALL PASSED' if not fails else f'FAILED: {", ".join(fails)}')
    sys.exit(1 if fails else 0)


if __name__ == '__main__':
    main()
