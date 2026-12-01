"""Kick margins of the integrated production render with t3-melody-v1 (D-M2-56); writes kick_with_t3.json. Run from the repository root."""
import sys, json, csv
from pathlib import Path
import numpy as np
for q in ('m25_cp3_bass', 'expert_production_analysis', 'm25_cp3_kick'):
    sys.path.insert(0, 'docs/research/experiments/' + q)
import bass_investigation as B, bass_prototype as BP, kick_presence as K, stem_analysis as S
FS = 48000
d = Path('artifacts/cacp/bass_prototype_v1')
st = {k: BP.wav(d / f'now_v0_{k}.wav') for k in ('pulso', 'corpo', 'trama', 'vettore', 'mix')}
n = min(len(x) for x in st.values()); st = {k: v[:n] for k, v in st.items()}
rows = [r for r in csv.DictReader(open('artifacts/cacp/plan_export_v1/fixture_intents_seed1337.csv')) if not r['event_id'].startswith('#')]
onk = np.array(sorted(int(r['sample_frame']) for r in rows if r['role'] == '0'))
b = [int(x * FS) for x in (*BP.START, BP.START[2] + 64.0)]
oth = st['corpo'] + st['trama'] + st['vettore']
bp, bo = K.band(st['pulso'], 40, 160), K.band(oth, 40, 160)
cp, co = K.band(st['pulso'], 2000, 5000), K.band(oth, 2000, 5000)
out = {'mix_lufs': S.integrated_lufs(st['mix'], FS), 'mix_peak_dbfs': float(20*np.log10(np.abs(st['mix']).max()))}
for s in range(3):
    i, j = b[s], min(b[s+1], n)
    o = onk[(onk >= i) & (onk < j - int(0.2 * FS))]
    out['ABC'[s]] = {'P_body_db': float(np.median(K.db(K.win_energy(bp, o, .020, .120)) - K.db(K.win_energy(bo, o, .020, .120)))),
                    'P_click_db': float(np.median(K.db(K.win_energy(cp, o, 0, .015)) - K.db(K.win_energy(co, o, 0, .015)))),
                    'Q100': float(K.q100(st['pulso'], o))}
print(json.dumps(out, indent=1))
json.dump(out, open('docs/research/experiments/m25_cp3_bass_integration/kick_with_t3.json', 'w'), indent=2)
