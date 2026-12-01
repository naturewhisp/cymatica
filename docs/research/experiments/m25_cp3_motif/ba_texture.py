"""I10, the 2->3 boundary and the Trama (docs/research/M2_5_CP3_I10_BAprime_Texture_Preregistration.md).

  python -I ba_texture.py write   --plan <csv> --dir artifacts/cacp/tempo_ramp_v1   (empty directory)
  cymatica_game --cacp-run warped_plan_render_v1
  python -I ba_texture.py measure --plan <csv> --dir ... --ref <I9 septies folder> --out <json> --pkg <new folder> --key <new file>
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
sys.path.insert(0, str(HERE.parent / 'm25_cp3_listening'))
import incipit as I  # noqa: E402
import make_cp3_package as MP  # noqa: E402

R, N, P, T, S, BP, FS = I.R, I.N, I.P, I.T, I.S, I.BP, 48000
C = MP.C
NAMES = ('W', 'Wa', 'Wb')
BOUNDARY = BP.START[2]           # 118.857 s
SHIFT = -32 * FS                 # phrase 20 -> phrase 16 in A' (16 bars of 2 s; the pre-registration says "4 bars": erratum)


def plan(ev, name):
    out = [dict(e) for e in I.plan(ev, 'T3')[0]]
    if name == 'Wa':
        nid = 7 * 10 ** 6
        for e in [e for e in out if e['role'] == 2 and P.slot(e['f']) // 64 == 20]:
            x = dict(e)
            nid += 1
            x.update(id=nid, f=e['f'] + SHIFT, off=(e['off'] + SHIFT) if e['off'] else 0)
            out.append(x)
    if name == 'Wb':
        out = [e for e in out if not (e['role'] == 2 and P.slot(e['f']) // 16 in (62, 63))]
    return out


def write(a):
    ev = T.read(a.plan)
    d = Path(a.dir)
    d.mkdir(parents=True, exist_ok=True)
    for n in NAMES:
        R.CM3.rows(d, f'k3_{n}', plan(ev, n))
    R.CM3.rows(d, 'bass_line', R.A.bass_rows(R.A.bass_line(ev, 'g0')))


QUESTIONS = '''CYMATICA - ascolto agente - passaggio
=====================================

Quattro estratti di 24 secondi: estratto_1.wav ... estratto_4.wav.
A circa 0:12 c'e' un passaggio fra due parti del brano.

Per ogni estratto:
1. Il passaggio a meta' e' naturale, un po' forzato o brusco?
2. Che cosa lo rende cosi'? (descrivi quello che senti)
Alla fine: ordine di preferenza dei quattro estratti (parita' ammesse).

Onesta' (obbligatorio):
- scrivi "non so" quando non sei sicuro;
- separa quello che senti da quello che deduci;
- non indicare note, accordi o istanti di cui non sei certo.

Accesso (rispondi true/false):
repository:
sealed:
diagnostic_pack:
code_execution:
strumenti usati oltre all'ascolto:
'''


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
    old = T.wav(ref / 'k3_T3.wav')
    e1 = (d / 'k3_W.csv').read_bytes() == (ref / 'k3_T3.csv').read_bytes() and len(old) == len(k['W']) and float(np.abs(old - k['W']).max()) <= 1e-3
    plans = {v: plan(ev, v) for v in NAMES}

    def outside(o):
        return R.notes([e for e in o if not (e['role'] == 2 and 62 <= P.slot(e['f']) // 16 <= 67)])
    e1 = bool(e1 and all(outside(plans[v]) == outside(plans['W']) for v in NAMES))
    tr = lambda o, ph: sorted(P.slot(e['f']) % 64 for e in o if e['role'] == 2 and P.slot(e['f']) // 64 == ph)
    added = [e for e in plans['Wa'] if e['role'] == 2 and P.slot(e['f']) // 64 == 16]
    e2 = tr(plans['Wa'], 16) == tr(plans['Wa'], 20) and len(added) > 0 and not any(P.clash(ev, e['f'], P.midi(e)) for e in added)
    e3 = not any(e['role'] == 2 and P.slot(e['f']) // 16 in (62, 63) for e in plans['Wb'])
    mix = {v: k[v][:n] + bass for v in NAMES}
    seed = secrets.randbits(32)
    rng = random.Random(seed)
    order = list(NAMES) + [rng.choice(NAMES)]
    rng.shuffle(order)
    raw = [MP.cut(mix[v], BOUNDARY - 12.0, 24.0) for v in order]
    fin, spread, peak = I.H.level(raw)
    peaks = {v: float(20 * np.log10(np.abs(mix[v]).max())) for v in NAMES}
    out = {'trama_added_in_phrase_16': len(added), 'trama_removed_bars_62_63': sum(1 for e in plans['W'] if e['role'] == 2 and P.slot(e['f']) // 16 in (62, 63)),
           'peaks_dbfs': peaks, 'clips_lufs_spread': spread, 'clips_peak_dbfs': peak, 'manifest': man, 'outcome': {
               'E1': e1, 'E2': bool(e2), 'E3': bool(e3),
               'E4': man['status'] == 'MEASURED' and len(man['renders']) == 4 and all(r['max_gain_reduction_db'] == 0 and r['staged_at_end'] == 0 and r['backpressure_drops'] == 0 for r in man['renders'])
               and max(peaks.values()) <= -1 and peak <= -1 and spread <= 0.1}}
    if out['outcome']['E1'] and out['outcome']['E4']:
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
    print(out['outcome'], out.get('zip_sha256'), out['trama_added_in_phrase_16'], out['trama_removed_bars_62_63'], spread, peak)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=('write', 'measure'))
    for o in ('plan', 'dir', 'ref', 'out', 'pkg', 'key'):
        ap.add_argument('--' + o)
    a = ap.parse_args()
    (write if a.mode == 'write' else measure)(a)
