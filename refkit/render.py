# Renders the test signals through reference plugins (VST3) without a DAW, using pedalboard.
# Needs: pip install pedalboard numpy scipy   (run with python -I)
#
#   python -I refkit/render.py params  --plugin <file.vst3> [--shell <name>]
#       Lists the plugin's parameters (names to use in a plan) and, for a shell (WaveShell),
#       the plugins inside it.
#   python -I refkit/render.py capture --plugin <file.vst3> [--shell <name>] --state <out.state>
#       Opens the plugin's own window: choose a preset / settings, close the window, and the
#       state is saved (plus a readable .params.json next to it).
#   python -I refkit/render.py render  --plan <plan.json> [--only <name>] [--signals <dir>] [--out <dir>]
#       Renders every entry of the plan (see plan.example.json) through every signal of its kind.
#   python -I refkit/render.py import-suite --file <rendered_suite.wav> --kind <reverb|delay> --name <name>
#       Fallback for plugins that will not load here: render signals/suite_<kind>.wav through the
#       plugin in Reaper (100% wet, nothing else on the track), then split it with this command.
#
# "builtin:Reverb" / "builtin:Delay" as --plugin or plan path use pedalboard's own effects
# (used by the self-test).
import itertools, json, os, re, sys
import numpy as np
from scipy.io import wavfile

HERE = os.path.dirname(os.path.abspath(__file__))


def opt(args, key, default=None):
    if key in args:
        i = args.index(key)
        return args[i + 1]
    return default


def read_wav(path):
    sr, x = wavfile.read(path)
    if x.dtype.kind == 'i':
        x = x.astype(np.float64) / float(np.iinfo(x.dtype).max)
    x = np.asarray(x, dtype=np.float64)
    if x.ndim == 1:
        x = x[:, None]
    return sr, x.T  # (channels, samples)


def write_wav(path, sr, x):
    wavfile.write(path, sr, np.asarray(x, dtype=np.float32).T)


def load_plugin(path, shell=None, params=None):
    import pedalboard
    if path.startswith('builtin:'):
        return getattr(pedalboard, path.split(':', 1)[1])(**(params or {}))
    if shell:
        return pedalboard.load_plugin(path, plugin_name=shell, initialization_timeout=30)
    try:
        return pedalboard.load_plugin(path, initialization_timeout=30)
    except Exception as e:  # shell without a name: show what is inside
        try:
            names = pedalboard.VST3Plugin.get_plugin_names_for_file(path)
        except Exception:
            names = None
        if names and len(names) > 1:
            raise SystemExit(f'{path} contains several plugins; pass --shell with one of:\n  ' + '\n  '.join(names))
        raise


def norm(s):
    return re.sub(r'[^a-z0-9]', '', s.lower())


def set_param(plugin, key, value):
    if not hasattr(plugin, 'parameters'):
        setattr(plugin, key, value)  # builtin effects
        return
    ps = plugin.parameters
    k = key if key in ps else next((p for p in ps if norm(p) == norm(key)), None)
    if k is None:
        raise SystemExit(f'Parameter "{key}" not found. Available: {", ".join(ps)}')
    if isinstance(value, str) and value.startswith('raw:'):
        ps[k].raw_value = float(value[4:])
    else:
        try:
            setattr(plugin, k, value)
        except Exception as e:
            p = ps[k]
            hint = getattr(p, 'valid_values', None) or getattr(p, 'range', None)
            raise SystemExit(f'Could not set {k}={value!r}: {e}. Valid: {hint}')


def snapshot(plugin):
    if not hasattr(plugin, 'parameters'):
        return {}
    out = {}
    for k, p in plugin.parameters.items():
        try:
            out[k] = {'value': str(p.string_value), 'raw': float(p.raw_value)}
        except Exception:
            pass
    return out


def plugin_info(plugin, path, shell):
    info = {'path': path, 'shell': shell}
    for a in ('name', 'version', 'manufacturer_name', 'reported_latency_samples'):
        try:
            info[a] = getattr(plugin, a)
        except Exception:
            pass
    return info


def cmd_params(args):
    pl = load_plugin(opt(args, '--plugin'), opt(args, '--shell'))
    for k, v in snapshot(pl).items():
        p = pl.parameters[k]
        extra = ''
        vv = getattr(p, 'valid_values', None)
        if vv and len(vv) <= 12:
            extra = '  options: ' + ' | '.join(map(str, vv))
        elif getattr(p, 'range', None):
            extra = f'  range: {p.range}'
        print(f'{k:40s} = {v["value"]}{extra}')


def cmd_capture(args):
    path, shell, out = opt(args, '--plugin'), opt(args, '--shell'), opt(args, '--state')
    if not out:
        raise SystemExit('--state <file.state> is required')
    pl = load_plugin(path, shell)
    print('Window open: choose the preset/settings and close the window to save.')
    pl.show_editor()
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, 'wb') as f:
        f.write(pl.raw_state)
    with open(os.path.splitext(out)[0] + '.params.json', 'w', encoding='utf-8') as f:
        json.dump({'plugin': plugin_info(pl, path, shell), 'params': snapshot(pl)}, f, indent=1, ensure_ascii=False)
    print('saved', out)


def combos(sweep):
    if not sweep:
        return [{}]
    keys = list(sweep)
    return [dict(zip(keys, vals)) for vals in itertools.product(*[sweep[k] for k in keys])]


def slug(s):
    return re.sub(r'[^A-Za-z0-9._-]+', '-', str(s)).strip('-')


def cmd_render(args):
    plan_path = opt(args, '--plan')
    plan = json.load(open(plan_path, encoding='utf-8'))
    base = os.path.dirname(os.path.abspath(plan_path))
    sig_dir = opt(args, '--signals', os.path.join(HERE, 'signals'))
    out_dir = opt(args, '--out', os.path.join(os.path.dirname(HERE), 'refs', 'renders'))
    only = opt(args, '--only')
    bs = int(opt(args, '--buffer', plan.get('buffer_size', 512)))
    smeta = json.load(open(os.path.join(sig_dir, 'signals.json')))
    sr = smeta['sr']
    for entry in plan['renders']:
        if only and not re.fullmatch(only, entry['name']):
            continue
        pdef = plan['plugins'][entry['plugin']]
        kind = entry['kind']
        names = entry.get('signals') or list(smeta['signals'][kind])
        for combo in combos(entry.get('sweep')):
            params = dict(entry.get('params', {}), **combo)
            builtin = pdef['path'].startswith('builtin:')
            pl = load_plugin(pdef['path'], pdef.get('shell'), params if builtin else None)
            if entry.get('preset'):
                pl.load_preset(os.path.join(base, entry['preset']))
            if entry.get('state'):
                pl.raw_state = open(os.path.join(base, entry['state']), 'rb').read()
            if not builtin:
                for k, v in params.items():
                    set_param(pl, k, v)
            tag = entry['name'] + ''.join(f'__{slug(k)}-{slug(v)}' for k, v in combo.items())
            d = os.path.join(out_dir, tag)
            os.makedirs(d, exist_ok=True)
            report = []
            for n in names:
                _, x = read_wav(os.path.join(sig_dir, kind, n + '.wav'))
                y = pl.process(x.astype(np.float32), float(sr), buffer_size=bs, reset=True)
                if y.shape[-1] < x.shape[-1]:
                    y = np.pad(y, ((0, 0), (0, x.shape[-1] - y.shape[-1])))
                if y.shape[0] == 1:
                    y = np.vstack([y, y])
                bad = int(np.sum(~np.isfinite(y)))
                peak = float(np.max(np.abs(np.nan_to_num(y))))
                write_wav(os.path.join(d, n + '.wav'), sr, y)
                report.append(f'{n}: peak {20 * np.log10(peak + 1e-30):.1f} dBFS' + (f', {bad} NaN/Inf!' if bad else ''))
            meta = {'name': tag, 'entry': entry['name'], 'kind': kind, 'sr': sr, 'buffer_size': bs, 'combo': combo,
                    'params_set': params, 'plugin': plugin_info(pl, pdef['path'], pdef.get('shell')),
                    'params_final': snapshot(pl), 'signals': {n: smeta['signals'][kind][n] for n in names},
                    'source': 'pedalboard'}
            with open(os.path.join(d, 'meta.json'), 'w', encoding='utf-8') as f:
                json.dump(meta, f, indent=1, ensure_ascii=False, default=str)
            print(tag, '|', '; '.join(report))


def cmd_import_suite(args):
    f, kind, name = opt(args, '--file'), opt(args, '--kind'), opt(args, '--name')
    sig_dir = opt(args, '--signals', os.path.join(HERE, 'signals'))
    out_dir = opt(args, '--out', os.path.join(os.path.dirname(HERE), 'refs', 'renders'))
    smeta = json.load(open(os.path.join(sig_dir, 'signals.json')))
    sr, y = read_wav(f)
    if sr != smeta['sr']:
        raise SystemExit(f'render is {sr} Hz; the kit is {smeta["sr"]} Hz (render at the kit rate)')
    if y.shape[0] == 1:
        y = np.vstack([y, y])
    suite = smeta['suites'][kind]
    if y.shape[1] < suite['length']:
        y = np.pad(y, ((0, 0), (0, suite['length'] - y.shape[1])))
    d = os.path.join(out_dir, name)
    os.makedirs(d, exist_ok=True)
    order = sorted(suite['offsets'].items(), key=lambda kv: kv[1])
    for i, (n, off) in enumerate(order):
        end = order[i + 1][1] if i + 1 < len(order) else suite['length']
        write_wav(os.path.join(d, n + '.wav'), sr, y[:, off:end])
    meta = {'name': name, 'entry': name, 'kind': kind, 'sr': sr, 'combo': {}, 'source': 'suite:' + os.path.basename(f),
            'plugin': {'name': opt(args, '--plugin-name', name)}, 'signals': smeta['signals'][kind]}
    with open(os.path.join(d, 'meta.json'), 'w', encoding='utf-8') as fh:
        json.dump(meta, fh, indent=1, ensure_ascii=False)
    print('split into', d)


def main():
    if len(sys.argv) < 2:
        print(__doc__ or open(__file__).read().split('import')[0])
        return
    cmd, args = sys.argv[1], sys.argv[2:]
    {'params': cmd_params, 'capture': cmd_capture, 'render': cmd_render,
     'import-suite': cmd_import_suite}[cmd](args)


if __name__ == '__main__':
    main()
