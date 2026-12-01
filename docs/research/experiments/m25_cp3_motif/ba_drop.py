"""I10 bis, drop of kick and Trama before the 2->3 boundary (docs/research/M2_5_CP3_I10b_BAprime_Drop_Preregistration.md).

  python -I ba_drop.py write   --plan <csv> --dir artifacts/cacp/tempo_ramp_v1   (empty directory)
  cymatica_game --cacp-run warped_plan_render_v1
  python -I ba_drop.py measure --plan <csv> --dir ... --ref <I10 folder> --out <json> --pkg <new folder> --key <new file>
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
import ba_texture as BT  # noqa: E402

I, R, N, P, T, BP, MP, C, FS = BT.I, BT.R, BT.N, BT.P, BT.T, BT.BP, BT.MP, BT.C, 48000
NAMES = ('W', 'K2', 'K4')
DROP = {'K2': (62, 63), 'K4': (60, 61, 62, 63)}
BOUNDARY = BT.BOUNDARY


def plan(ev, name):
    out = BT.plan(ev, 'W')
    bars = DROP.get(name, ())
    return [e for e in out if not (e['role'] in (0, 2) and P.slot(e['f']) // 16 in bars)]


def write(a):
    ev = T.read(a.plan)
    d = Path(a.dir)
    d.mkdir(parents=True, exist_ok=True)
    for n in NAMES:
        R.CM3.rows(d, f'k3_{n}', plan(ev, n))
    R.CM3.rows(d, 'bass_line', R.A.bass_rows(R.A.bass_line(ev, 'g0')))


QUESTIONS = BT.QUESTIONS.replace("1. Il passaggio a meta' e'", "1. Il passaggio a circa 0:24 e'").replace('A circa 0:12', 'A circa 0:24').replace('Quattro estratti di 24 secondi', 'Quattro estratti di 40 secondi').replace(
    '2. Che cosa lo rende cosi\'? (descrivi quello che senti)',
    '2. Che cosa lo rende cosi\'? (descrivi quello che senti)\n3. Il tempo cambia al passaggio? Se si\', accelera o rallenta?')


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
    old = T.wav(ref / 'k3_W.wav')
    f1 = (d / 'k3_W.csv').read_bytes() == (ref / 'k3_W.csv').read_bytes() and len(old) == len(k['W']) and float(np.abs(old - k['W']).max()) <= 1e-3
    plans = {v: plan(ev, v) for v in NAMES}

    def outside(o):
        return R.notes([e for e in o if not (e['role'] in (0, 2) and 60 <= P.slot(e['f']) // 16 <= 63)])
    f1 = bool(f1 and all(outside(plans[v]) == outside(plans['W']) for v in NAMES))
    f2 = all(not any(e['role'] in (0, 2) and P.slot(e['f']) // 16 in DROP[v] for e in plans[v]) for v in ('K2', 'K4'))
    removed = {v: len(plans['W']) - len(plans[v]) for v in ('K2', 'K4')}
    mix = {v: k[v][:n] + bass for v in NAMES}
    seed = secrets.randbits(32)
    rng = random.Random(seed)
    order = list(NAMES) + [rng.choice(NAMES)]
    rng.shuffle(order)
    raw = [MP.cut(mix[v], BOUNDARY - 24.0, 40.0) for v in order]
    fin, spread, peak = I.H.level(raw)
    peaks = {v: float(20 * np.log10(np.abs(mix[v]).max())) for v in NAMES}
    out = {'events_removed': removed, 'peaks_dbfs': peaks, 'clips_lufs_spread': spread, 'clips_peak_dbfs': peak, 'manifest': man, 'outcome': {
        'F1': f1, 'F2': bool(f2),
        'F3': man['status'] == 'MEASURED' and len(man['renders']) == 4 and all(r['max_gain_reduction_db'] == 0 and r['staged_at_end'] == 0 and r['backpressure_drops'] == 0 for r in man['renders'])
        and max(peaks.values()) <= -1 and peak <= -1 and spread <= 0.1}}
    if out['outcome']['F1'] and out['outcome']['F3']:
        folder = Path(a.pkg)
        folder.mkdir(parents=True)
        for i, x in enumerate(fin, 1):
            wavfile.write(folder / f'estratto_{i}.wav', FS, np.round(x * 32767).astype(np.int16))
        (folder / 'LEGGIMI.txt').write_text(QUESTIONS, encoding='utf-8', newline='\r\n')
        z = C.make_zip(folder)
        with open(a.key, 'x', encoding='utf-8') as f:
            f.write(f'CHIAVE - non aprire prima delle risposte\nseed {seed}\n' + ''.join(f'estratto_{i} = {v}\n' for i, v in enumerate(order, 1)) + f'zip {C.sha(z)}\n')
        out['zip_sha256'] = C.sha(z)
    Path(a.out).write_text(json.dumps(out, indent=1, default=lambda x: x.item()) + '\n', encoding='utf-8', newline='\n')
    print(out['outcome'], removed, out.get('zip_sha256'), spread, peak)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=('write', 'measure'))
    for o in ('plan', 'dir', 'ref', 'out', 'pkg', 'key'):
        ap.add_argument('--' + o)
    a = ap.parse_args()
    (write if a.mode == 'write' else measure)(a)
