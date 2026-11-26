"""I9 sexies, phrase rhythm and rewritten V (docs/research/M2_5_CP3_I9f_Rhythm_Preregistration.md).

  python -I rhythm.py write   --plan <csv> --dir artifacts/cacp/tempo_ramp_v1   (empty directory)
  cymatica_game --cacp-run warped_plan_render_v1
  python -I rhythm.py measure --plan <csv> --dir ... --ref <I9 quinquies folder> --out <json> [--clips <new dir> --key <new file>]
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
import n2_revision as R  # noqa: E402

N, P, T, S, BP, FS = R.N, R.P, R.T, R.S, R.BP, 48000
NAMES = ('R1', 'T1', 'T2')
CELL = {'x': ((16, 8), [(16, 4, 5), (20, 4, 4)]), 'y': ((32, 12), [(32, 6, 6), (38, 6, 5)]), 'z': ((48, 6), [(48, 4, 2), (52, 4, 1)])}
USE = {'T1': {(0, 2): 'xy', (0, 6): 'xy', (2, 2): 'xy', (2, 6): 'xy'},
       'T2': {**{(s, 1): 'x' for s in range(3)}, **{(s, 2): 'xy' for s in range(3)}, **{(s, 6): 'xyz' for s in range(3)}}}
_phrase = R.phrase


def phrase(sec, p, name):
    cells = USE.get(name, {}).get((sec, p))
    if not cells:
        return _phrase(sec, p, 'R1')
    kind = R.FORMS[sec][p]
    q = list(N.MOTIFS['N2'])
    if kind == 'S':
        q[-1] = (*q[-1][:2], 4)
    for c in cells:
        (s0, d0), new = CELL[c]
        if c == 'z':
            q = [x for x in q if x[0] not in (48, 54)] + new
        else:
            q = [x for x in q if (x[0], x[1]) != (s0, d0)] + new
    q.sort()
    return [(s, d, 7 - g) for s, d, g in q] if sec == 1 else q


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


def cut(x, t, length):
    s = round(t * FS)
    y = x[s:s + length * FS].copy()
    assert len(y) == length * FS
    return y


def level(raw):
    lu = [S.integrated_lufs(x, FS) for x in raw]
    nf, out = FS // 2, []
    for x, l in zip(raw, lu):
        x = x * 10 ** ((min(lu) - l) / 20)
        x[:nf] *= np.linspace(0, 1, nf)[:, None]
        x[-nf:] *= np.linspace(1, 0, nf)[:, None]
        out.append(x)
    lf = [S.integrated_lufs(x, FS) for x in out]
    return out, max(lf) - min(lf), max(float(20 * np.log10(np.abs(x).max())) for x in out)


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
    old = T.wav(ref / 'k3_R1.wav')
    k1 = (d / 'k3_R1.csv').read_bytes() == (ref / 'k3_R1.csv').read_bytes() and len(old) == len(k['R1'])
    diff = float(np.abs(old - k['R1']).max()) if k1 else None
    k1 = k1 and diff <= 1e-3
    plans = {v: plan(ev, v) for v in NAMES}
    changed = {(s * 8 + p) for s, p in USE['T1']}
    k1 &= R.notes([e for e in plans['T1'][0] if not (e['role'] == 3 and P.slot(e['f']) // 64 in changed)]) == \
        R.notes([e for e in plans['R1'][0] if not (e['role'] == 3 and P.slot(e['f']) // 64 in changed)])
    k1 &= all(R.notes([e for e in plans[v][0] if e['role'] != 3]) == R.notes([e for e in ev if e['role'] != 3]) for v in NAMES)
    V, mix = {}, {}
    for v in NAMES:
        o, moved = plans[v]
        mix[v] = k[v][:n] + bass
        r = R.sym(ev, o)
        q = sorted((e for e in o if e['role'] == 3), key=lambda e: e['f'])
        rh = [tuple(x) for x in r.pop('rhythm')]
        r.update(moved=moved, peak_dbfs=float(20 * np.log10(np.abs(mix[v]).max())),
                 distinct_rhythms_A=len(set(rh[:8])), original_rhythm_A=sum(x == rh[0] for x in rh[:8]),
                 max_midi_A_Aprime=max(P.midi(e) for e in q if P.slot(e['f']) // 512 != 1))
        V[v] = r
    C = ('T1', 'T2')
    seed = secrets.randbits(32)
    rng = random.Random(seed)
    bar3 = {10: 20.0, 74: 64.0 + 32 * 240 / 140 + 20.0}
    p1 = [('V', b, v, rng.uniform(6, 14)) for b in bar3 for v in NAMES] + [('ctrl', 'A', 'R1', rng.uniform(24, 28)), ('ctrl', "A'", 'R1', bar3[74] + 2 * 12 - 20 + rng.uniform(0, 4))]
    rng.shuffle(p1)
    raw1 = [cut(mix[v], bar3[b] - o if kind == 'V' else o, 20) for kind, b, v, o in p1]
    dup = rng.choice(NAMES)
    p2 = list(NAMES) + [dup]
    rng.shuffle(p2)
    raw2 = [cut(mix[v], 0.0, 64) for v in p2]
    f1, s1, pk1 = level(raw1)
    f2, s2, pk2 = level(raw2)
    out = {'versions': V, 'R1_render_difference': diff, 'part1_lufs_spread': s1, 'part2_lufs_spread': s2, 'clips_peak_dbfs': max(pk1, pk2), 'manifest': man, 'outcome': {
        'K1': bool(k1),
        'K2': all(V[v]['conflicts'] == 0 and all(V[v]['moved'][s] <= 0.2 * V[v]['notes_per_section'][s] for s in range(3)) for v in NAMES),
        'K3': all(V[v]['above_min_share'] >= 0.5 for v in NAMES),
        'K4': all(V[v]['max_midi_A_Aprime'] <= 84 and V[v]['max_leap'] <= 9 for v in C),
        'K5': [V[v]['distinct_rhythms_A'] for v in NAMES] == [2, 3, 5] and V['T2']['original_rhythm_A'] == 4,
        'K6': all(V['T2']['notes_per_section'][s] <= 1.1 * V['R1']['notes_per_section'][s] for s in range(3)),
        'K7': man['status'] == 'MEASURED' and len(man['renders']) == 4 and all(r['max_gain_reduction_db'] == 0 and r['staged_at_end'] == 0 and r['backpressure_drops'] == 0 for r in man['renders']) and
        all(V[v]['peak_dbfs'] <= -1 for v in NAMES) and max(pk1, pk2) <= -1 and s1 <= 0.1 and s2 <= 0.1}}
    if a.clips and out['outcome']['K1'] and out['outcome']['K7']:
        c = Path(a.clips)
        c.mkdir(parents=True)
        for i, x in enumerate(f1, 1):
            wavfile.write(c / f'parte1_{i}.wav', FS, np.round(x * 32767).astype(np.int16))
        for i, x in enumerate(f2, 1):
            wavfile.write(c / f'parte2_{i}.wav', FS, np.round(x * 32767).astype(np.int16))
        with open(a.key, 'x', encoding='utf-8') as f:
            f.write(f'CHIAVE - non aprire prima di aver risposto\nseed {seed}\n')
            for i, (kind, b, v, o) in enumerate(p1, 1):
                f.write(f'parte1_{i} = ' + (f'battuta {b}, {v}, battuta 3 di V a {o:.2f} s' if kind == 'V' else f'controllo senza V, {b}, {v}, da {o:.2f} s del brano') + '\n')
            for i, v in enumerate(p2, 1):
                f.write(f'parte2_{i} = {v}' + (' (duplicato)' if v == dup and p2.index(v) != i - 1 else '') + '\n')
    Path(a.out).write_text(json.dumps(out, indent=1, default=lambda x: x.item()) + '\n', encoding='utf-8', newline='\n')
    print(out['outcome'], diff, s1, s2, max(pk1, pk2))
    for v in NAMES:
        print(v, V[v])


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=('write', 'measure'))
    for o in ('plan', 'dir', 'ref', 'out', 'clips', 'key'):
        ap.add_argument('--' + o)
    a = ap.parse_args()
    (write if a.mode == 'write' else measure)(a)
