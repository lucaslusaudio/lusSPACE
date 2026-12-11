# Test signals for measuring reference reverbs and delays (lusSPACE reference kit).
# Usage: python -I refkit/make_signals.py [out_dir] [--sr 48000]
# Writes one float WAV per signal (stereo), signals.json (what each one is), and two "suites"
# (all reverb or all delay signals back to back) for rendering by hand in Reaper.
# Every signal starts with LEAD seconds of silence; the event starts exactly at that sample.
import json, os, sys
import numpy as np
from scipy.io import wavfile
from scipy import signal as sps

LEAD = 0.5          # seconds of silence before every event
SEED = 20261210     # fixed: the same kit on every machine


def db(x):
    return 10 ** (x / 20)


def fade(x, sr, ms=10.0):
    n = int(sr * ms / 1000)
    if n > 0:
        w = 0.5 - 0.5 * np.cos(np.linspace(0, np.pi, n))
        x[:n] *= w
        x[-n:] *= w[::-1]
    return x


def pink(n, rng):
    # Voss-McCartney-free version: white noise shaped by a -3 dB/oct filter (Kellet's coefficients).
    w = rng.standard_normal(n)
    b = [0.049922035, -0.095993537, 0.050612699, -0.004408786]
    a = [1, -2.494956002, 2.017265875, -0.522189400]
    p = sps.lfilter(b, a, w)
    return p / np.sqrt(np.mean(p ** 2))


def ess(sr, T, f1, f2):
    t = np.arange(int(sr * T)) / sr
    L = T / np.log(f2 / f1)
    return np.sin(2 * np.pi * f1 * L * (np.exp(t / L) - 1)), L


def snare(sr, rng):
    n = int(sr * 0.35)
    t = np.arange(n) / sr
    body = np.sin(2 * np.pi * (180 + 60 * np.exp(-t / 0.01)) * t) * np.exp(-t / 0.06)
    noise = sps.lfilter(*sps.butter(2, [1500 / (sr / 2), 9000 / (sr / 2)], 'band'), rng.standard_normal(n))
    noise = noise / np.max(np.abs(noise)) * np.exp(-t / 0.08)
    x = 0.6 * body + 0.7 * noise
    return x / np.max(np.abs(x))


def vowel_phrase(sr):
    # Sung "ah" with four notes and light vibrato: glottal pulse train through formant resonators.
    notes = [(220.0, 0.6), (246.94, 0.6), (293.66, 0.6), (261.63, 1.0)]
    f0 = np.concatenate([np.full(int(sr * d), f) for f, d in notes])
    k = int(sr * 0.04)  # 40 ms glide between notes
    f0 = np.convolve(np.pad(f0, (k // 2, k - k // 2 - 1), mode='edge'), np.ones(k) / k, mode='valid')
    t = np.arange(len(f0)) / sr
    f0 = f0 * (1 + 0.004 * np.sin(2 * np.pi * 5.5 * t) * np.clip((t - 0.3) / 0.5, 0, 1))
    phase = np.cumsum(f0 / sr)
    frac = phase % 1.0
    src = np.where(frac < 0.6, np.sin(np.pi * frac / 0.6) ** 2, 0.0)   # simple glottal pulse
    src = np.diff(src, prepend=0.0)                                     # radiation (+6 dB/oct)
    y = np.zeros_like(src)
    for fc, bw, g in [(730, 90, 1.0), (1090, 110, 0.5), (2440, 170, 0.25), (3400, 250, 0.1)]:
        r = np.exp(-np.pi * bw / sr)
        th = 2 * np.pi * fc / sr
        y += g * sps.lfilter([1 - r], [1, -2 * r * np.cos(th), r * r], src)
    env = np.minimum(1, np.minimum(t / 0.03, (t[-1] - t) / 0.08))
    y *= env
    return y / np.max(np.abs(y))


def build(sr):
    rng = np.random.default_rng(SEED)
    lead = int(sr * LEAD)
    sigs = []  # (name, kind, stereo array, info)

    def add(name, kinds, ev_l, ev_r, tail, info):
        n = lead + max(len(ev_l), len(ev_r)) + int(sr * tail)
        x = np.zeros((2, n))
        x[0, lead:lead + len(ev_l)] = ev_l
        x[1, lead:lead + len(ev_r)] = ev_r
        info = dict(info, lead_s=LEAD, tail_s=tail, length_s=n / sr)
        for k in kinds:
            sigs.append((name, k, x, info))

    imp = np.array([0.5])            # -6 dBFS
    none = np.zeros(1)

    # Reverb set (long tails)
    add('imp', ['reverb'], imp, imp, 16, dict(type='impulse', amp=0.5))
    # Two identical impulses far apart: a static reverb answers both the same way, a modulated one does not.
    gap = 12.3456
    two = np.zeros(int(sr * gap) + 1); two[0] = two[-1] = 0.5
    add('imp2', ['reverb'], two, two, 12, dict(type='impulse_pair', amp=0.5, gap_s=(len(two) - 1) / sr))
    add('imp_L', ['reverb'], imp, none, 10, dict(type='impulse', amp=0.5, channel='L'))
    add('imp_R', ['reverb'], none, imp, 10, dict(type='impulse', amp=0.5, channel='R'))
    sw, L = ess(sr, 8.0, 20.0, 20000.0)
    sw = fade(sw * db(-12), sr, 20)
    add('sweep', ['reverb'], sw, sw, 16, dict(type='ess', T=8.0, f1=20.0, f2=20000.0, L=L, amp=db(-12)))

    # Delay set (shorter tails, level steps for texture/saturation)
    add('imp', ['delay'], imp, imp, 8, dict(type='impulse', amp=0.5))
    add('imp_L', ['delay'], imp, none, 8, dict(type='impulse', amp=0.5, channel='L'))
    gap = 8.7654
    two = np.zeros(int(sr * gap) + 1); two[0] = two[-1] = 0.5
    add('imp2', ['delay'], two, two, 8, dict(type='impulse_pair', amp=0.5, gap_s=(len(two) - 1) / sr))
    add('sweep', ['delay'], sw, sw, 8, dict(type='ess', T=8.0, f1=20.0, f2=20000.0, L=L, amp=db(-12)))
    for lv in (-30, -18, -6):
        bt = fade(db(lv) * np.sqrt(2) * np.sin(2 * np.pi * 1000 * np.arange(int(sr * 0.1)) / sr), sr, 5)
        add(f'burst_{-lv}', ['delay'], bt, bt, 6, dict(type='burst', freq=1000, dur=0.1, rms_dbfs=lv))

    # Both sets: musical-ish material for listening, and silence for the noise floor
    sn = snare(sr, rng) * db(-6)
    vo = vowel_phrase(sr) * db(-6)
    for k, tail in (('reverb', 8), ('delay', 6)):
        add('snare', [k], sn, sn, tail, dict(type='snare'))
        add('vox', [k], vo, vo, tail, dict(type='vowel_phrase'))
        add('silence', [k], none, none, 5, dict(type='silence'))
    return sigs


def main():
    args = [a for a in sys.argv[1:]]
    sr = 48000
    if '--sr' in args:
        i = args.index('--sr')
        sr = int(args[i + 1])
        del args[i:i + 2]
    out = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'signals')
    meta = {'sr': sr, 'lead_s': LEAD, 'seed': SEED, 'signals': {'reverb': {}, 'delay': {}}, 'suites': {}}
    suites = {'reverb': [], 'delay': []}
    for name, kind, x, info in build(sr):
        d = os.path.join(out, kind)
        os.makedirs(d, exist_ok=True)
        wavfile.write(os.path.join(d, name + '.wav'), sr, x.T.astype(np.float32))
        meta['signals'][kind][name] = info
        suites[kind].append((name, x))
    for kind, items in suites.items():
        offs, pos = {}, 0
        for name, x in items:
            offs[name] = pos
            pos += x.shape[1]
        s = np.concatenate([x for _, x in items], axis=1)
        wavfile.write(os.path.join(out, f'suite_{kind}.wav'), sr, s.T.astype(np.float32))
        meta['suites'][kind] = {'file': f'suite_{kind}.wav', 'offsets': offs, 'length': pos}
    with open(os.path.join(out, 'signals.json'), 'w') as f:
        json.dump(meta, f, indent=1)
    for kind in suites:
        print(f"{kind}: {len(suites[kind])} signals, suite {meta['suites'][kind]['length'] / sr:.1f} s")
    print('->', out)


if __name__ == '__main__':
    main()
