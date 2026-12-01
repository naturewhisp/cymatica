"""D-M2-57 and D-M2-58 in the integrated engine (ADR-0008): kick margins with the bass inside Corpo.

The production render (now_v0 of bass_prototype_v1, built after D-M2-57) against the D-M2-58 render without the bass
(c2_v0 of bass_prototype_v1 at build cac788c, byte-identical to the D-M2-58 production; copied to --ref). Same measures
and thresholds as docs/research/M2_5_CP3_I1_I3_Kick_Bass_Joint_Results.md (J3, J4, J5, J7), plus B3-B5 of the
declaration in docs/progress.md.

  python -I integrated_measures.py --new artifacts/cacp/bass_prototype_v1 --ref artifacts/cacp/d58_reference
         --proto artifacts/cacp/tempo_ramp_v1/bass_line.wav --plan artifacts/cacp/plan_export_v1/fixture_intents_seed1337.csv --out <json>
"""
import argparse
import csv
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
for q in (HERE.parent / 'm25_cp3_bass', HERE.parent / 'expert_production_analysis', HERE.parent / 'm25_cp3_kick'):
    sys.path.insert(0, str(q))
import bass_investigation as B  # noqa: E402
import bass_prototype as BP  # noqa: E402
import kick_presence as K  # noqa: E402
import stem_analysis as S  # noqa: E402

FS = 48000
GAIN_DB = (1.9778700563168066, 1.3465195633607498, 1.4909743671615452)  # prototype bass level, -3 LU under Corpo
BASS_SUBBUS = 0.3981071705 * 1.2557219992592579                    # kCorpoGain x kBassLevelGain


def edges(n):
    b = [int(x * FS) for x in (*BP.START, BP.START[2] + 64.0)]
    return [(b[i], min(b[i + 1], n)) for i in range(3)]


def main():
    ap = argparse.ArgumentParser()
    for o in ('new', 'ref', 'proto', 'plan', 'out'):
        ap.add_argument('--' + o, required=True)
    a = ap.parse_args()
    new = {k: BP.wav(Path(a.new) / f'now_v0_{k}.wav') for k in ('pulso', 'corpo', 'trama', 'vettore', 'mix')}
    ref = {k: BP.wav(Path(a.ref) / f'c2_v0_{k}.wav') for k in ('pulso', 'corpo', 'trama', 'vettore', 'mix')}
    n = min(len(x) for x in (*new.values(), *ref.values()))
    new = {k: v[:n] for k, v in new.items()}
    ref = {k: v[:n] for k, v in ref.items()}
    rows = [r for r in csv.DictReader(open(a.plan)) if not r['event_id'].startswith('#')]
    onk = np.array(sorted(int(r['sample_frame']) for r in rows if r['role'] == '0'))
    bass_on = np.array(sorted(int(r['sample_frame']) for r in rows if r.get('lane') == '1'))
    bass = new['corpo'] - ref['corpo']
    proto = BP.wav(a.proto).mean(axis=1)
    proto = np.pad(proto, (0, max(0, n - len(proto))))[:n]
    g = np.ones(n)
    for s, (i, j) in enumerate(edges(n)):
        g[i:j] = 10 ** (GAIN_DB[s] / 20)
    g[edges(n)[2][1]:] = 10 ** (GAIN_DB[2] / 20)
    pb = np.column_stack([proto * g] * 2)
    out = {'same_stems': {k: bool(np.array_equal(new[k], ref[k])) for k in ('pulso', 'trama', 'vettore')}}
    out['B3_bass_minus_prototype_lu'] = [S.integrated_lufs(bass[i:j], FS) - S.integrated_lufs(pb[i:j], FS) for i, j in edges(n)]
    out['B4_mix_lufs'] = S.integrated_lufs(new['mix'], FS)
    out['B4_offline_sum_lufs'] = S.integrated_lufs(ref['mix'] + pb, FS)
    out['B4_diff_lu'] = out['B4_mix_lufs'] - out['B4_offline_sum_lufs']
    out['mix_peak_dbfs'] = float(20 * np.log10(np.abs(new['mix']).max()))
    out['B5_bass_subbus_input_peak_dbfs'] = float(20 * np.log10(np.abs(bass).max() / BASS_SUBBUS))
    others_new = new['corpo'] + new['trama'] + new['vettore']
    others_ref = ref['corpo'] + ref['trama'] + ref['vettore']
    kb, bb = B.bp(new['pulso'], 40, 160), B.bp(bass, 40, 160)
    kp = K.kweight(new['pulso'])
    for s, (i, j) in enumerate(edges(n)):
        o = onk[(onk >= i) & (onk < j - int(0.2 * FS))]
        q = {}
        for tag, oth in (('with_bass', others_new), ('without_bass', others_ref)):
            bp, bo = K.band(new['pulso'], 40, 160), K.band(oth, 40, 160)
            cp, co = K.band(new['pulso'], 2000, 5000), K.band(oth, 2000, 5000)
            q[tag] = {'P_body_db': float(np.median(K.db(K.win_energy(bp, o, .020, .120)) - K.db(K.win_energy(bo, o, .020, .120)))),
                      'P_click_db': float(np.median(K.db(K.win_energy(cp, o, 0, .015)) - K.db(K.win_energy(co, o, 0, .015))))}
        q['Q100'] = float(K.q100(new['pulso'], o))
        q['E_K_db'] = float(K.db(K.win_energy(kp, o, 0, .120).mean()))
        co_k = [k for k in o if len(bass_on) and np.abs(bass_on - k).min() <= int(0.060 * FS)]
        rr = [B.db((kb[k:k + 2880] ** 2).sum()) - B.db((bb[k:k + 2880] ** 2).sum()) for k in co_k if (bb[k:k + 2880] ** 2).sum() > 1e-9]
        q['J4_R_coincident_db'] = float(np.median(rr)) if rr else None
        q['coincident'] = len(rr)
        q['kicks'] = int(len(o))
        out['ABC'[s]] = q
    w, wo = (lambda s: out[s]['with_bass']), (lambda s: out[s]['without_bass'])
    out['criteria'] = {
        'J3_P_body_ge_6': all(w(s)['P_body_db'] >= 6 for s in 'ABC'),
        'J4_R_ge_6': all(out[s]['J4_R_coincident_db'] is not None and out[s]['J4_R_coincident_db'] >= 6 for s in 'ABC'),
        'J5_P_click_ge_0': all(w(s)['P_click_db'] >= 0 for s in 'ABC'),
        'J5_click_drop_le_0_5': all(wo(s)['P_click_db'] - w(s)['P_click_db'] <= 0.5 for s in 'ABC'),
        'J7_Q100_ge_0_75': all(out[s]['Q100'] >= 0.75 for s in 'ABC'),
        'B3_within_0_1_lu': all(abs(x) <= 0.1 for x in out['B3_bass_minus_prototype_lu']),
        'B4_within_0_5_lu': abs(out['B4_diff_lu']) <= 0.5,
        'B5_subbus_le_minus_6': out['B5_bass_subbus_input_peak_dbfs'] <= -6.0,
        'stems_identical': all(out['same_stems'].values()),
    }
    Path(a.out).write_text(json.dumps(out, indent=1) + '\n', encoding='utf-8', newline='\n')
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
