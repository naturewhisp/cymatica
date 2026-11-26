"""I9 septies, phrase openings (docs/research/M2_5_CP3_I9g_Incipit_Preregistration.md).

  python -I incipit.py write   --plan <csv> --dir artifacts/cacp/tempo_ramp_v1   (empty directory)
  cymatica_game --cacp-run warped_plan_render_v1
  python -I incipit.py measure --plan <csv> --dir ... --ref <I9 sexies folder> --out <json> [--clips <new dir> --key <new file>]
"""
import argparse
import json
import random
import secrets
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import rhythm as H  # noqa: E402

R, N, P, T, S, BP, FS = H.R, H.N, H.P, H.T, H.S, H.BP, 48000
NAMES = ('R1', 'T2', 'T3')
INCIPIT = {1: [(0, 4, 1), (4, 4, 0), (8, 4, 2), (12, 4, 3)], 2: [(4, 4, 0), (8, 4, 2), (12, 4, 3)],
           3: [(0, 8, 2), (8, 4, 3), (12, 4, 4)], 6: [(0, 8, 4), (8, 4, 3), (12, 4, 2)]}
_phrase = R.phrase  # rhythm.phrase, already installed


def phrase(sec, p, name):
    if name != 'T3':
        return _phrase(sec, p, name)
    q = _phrase(sec, p, 'T2')
    if p in INCIPIT:
        q = [x for x in q if x[0] >= 16] + [(s, d, 7 - g if sec == 1 else g) for s, d, g in INCIPIT[p]]
        q.sort()
    return q


R.phrase = phrase
plan = R.plan


def write(a):
    ev = T.read(a.plan)
    d = Path(a.dir)
    d.mkdir(parents=True, exist_ok=True)
    for n in NAMES:
        x, moved = plan(ev, n)
        R.CM3.rows(d, f'k3_{n}', x)
        print(n, moved)
    R.CM3.rows(d, 'bass_line', R.A.bass_rows(R.A.bass_line(ev, 'g0')))


def measure(a):
    ev, d, ref = T.read(a.plan), Path(a.dir), Path(a.ref)
    man = json.loads((d / 'warped_plan_render_v1_manifest.json').read_text())
    k = {v: T.wav(d / f'k3_{v}.wav') for v in NAMES}
    n = min(len(x) for x in k.values())
    edges = [int(x * FS) for x in (*BP.START, BP.START[2] + 64.0)]
    g = np.full(n, 10 ** (N.GAIN_DB[2] / 20))
    for s in range(3):
        g[edges[s]:edges[s + 1]] = 10 ** (N.GAIN_DB[s] / 20)
    bass = np.column_stack([R.CM3.mono(T.wav(d / 'bass_line.wav'), n)] * 2) * g[:, None]
    l1 = True
    for v in ('R1', 'T2'):
        old = T.wav(ref / f'k3_{v}.wav')
        l1 &= (d / f'k3_{v}.csv').read_bytes() == (ref / f'k3_{v}.csv').read_bytes() and len(old) == len(k[v]) and float(np.abs(old - k[v]).max()) <= 1e-3
    plans = {v: plan(ev, v) for v in NAMES}
    heads = {s * 8 + p for s in range(3) for p in INCIPIT}

    def outside(o):
        return R.notes([e for e in o if not (e['role'] == 3 and P.slot(e['f']) // 64 in heads and P.slot(e['f']) % 64 < 16)])
    l1 &= outside(plans['T3'][0]) == outside(plans['T2'][0])
    l1 &= R.notes([e for e in plans['T3'][0] if e['role'] != 3]) == R.notes([e for e in ev if e['role'] != 3])
    V, mix = {}, {}
    for v in NAMES:
        o, moved = plans[v]
        mix[v] = k[v][:n] + bass
        r = R.sym(ev, o)
        r.pop('rhythm')
        q = sorted((e for e in o if e['role'] == 3), key=lambda e: e['f'])
        b1 = [tuple((P.slot(e['f']) % 64, P.midi(e)) for e in q if P.slot(e['f']) // 64 == p and P.slot(e['f']) % 64 < 16) for p in range(8)]
        r.update(moved=moved, peak_dbfs=float(20 * np.log10(np.abs(mix[v]).max())), distinct_bar1_A=len(set(b1)), original_bar1_A=sum(x == b1[0] for x in b1),
                 max_midi_A_Aprime=max(P.midi(e) for e in q if P.slot(e['f']) // 512 != 1))
        V[v] = r
    seed = secrets.randbits(32)
    rng = random.Random(seed)
    dup = rng.choice(('T2', 'T3'))
    order = list(NAMES) + [dup]
    rng.shuffle(order)
    raw = [H.cut(mix[v], 0.0, 64) for v in order]
    fin, spread, peak = H.level(raw)
    out = {'versions': V, 'clips_lufs_spread': spread, 'clips_peak_dbfs': peak, 'manifest': man, 'outcome': {
        'L1': bool(l1),
        'L2': all(V[v]['conflicts'] == 0 and all(V[v]['moved'][s] <= 0.2 * V[v]['notes_per_section'][s] for s in range(3)) for v in NAMES),
        'L3': all(V[v]['above_min_share'] >= 0.5 for v in NAMES),
        'L4': V['T3']['max_midi_A_Aprime'] <= 84 and V['T3']['max_leap'] <= 9 and V['T3']['boundary_AB'] <= 9 and V['T3']['boundary_BA'] <= 9,
        'L5': V['T2']['distinct_bar1_A'] == 1 and V['T3']['distinct_bar1_A'] == 5 and V['T3']['original_bar1_A'] == 4,
        'L6': man['status'] == 'MEASURED' and len(man['renders']) == 4 and all(r['max_gain_reduction_db'] == 0 and r['staged_at_end'] == 0 and r['backpressure_drops'] == 0 for r in man['renders']) and
        all(V[v]['peak_dbfs'] <= -1 for v in NAMES) and peak <= -1 and spread <= 0.1}}
    if a.clips and out['outcome']['L1'] and out['outcome']['L6']:
        c = Path(a.clips)
        c.mkdir(parents=True)
        for i, x in enumerate(fin, 1):
            wavfile.write(c / f'brano_{i}.wav', FS, np.round(x * 32767).astype(np.int16))
        with open(a.key, 'x', encoding='utf-8') as f:
            f.write(f'CHIAVE - non aprire prima di aver risposto\nseed {seed}\nduplicato: {dup}\n' + ''.join(f'brano_{i} = {v}\n' for i, v in enumerate(order, 1)))
    Path(a.out).write_text(json.dumps(out, indent=1, default=lambda x: x.item()) + '\n', encoding='utf-8', newline='\n')
    print(out['outcome'], spread, peak)
    for v in NAMES:
        print(v, V[v])


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=('write', 'measure'))
    for o in ('plan', 'dir', 'ref', 'out', 'clips', 'key'):
        ap.add_argument('--' + o)
    a = ap.parse_args()
    (write if a.mode == 'write' else measure)(a)
