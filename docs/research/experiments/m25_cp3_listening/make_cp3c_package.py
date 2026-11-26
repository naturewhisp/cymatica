"""Third CP-3 expert listening package (docs/research/M2_5_CP3_Expert_Listening_3_Hypotheses.md).

Usage: python -I make_cp3c_package.py --date <date> --commit <sha> --checks cp3c_package_checks.json
Needs artifacts/cacp/tempo_ramp_v1 (I9 septies: k3_T3, bass_line) and tempo_ramp_v1_i9f (I9 sexies: k3_R1, k3_T1).
Piece W is built with the formula of the I9 bis pieces (mix + bass at -3 LU, clipped to int16): I9 septies wrote no piece file.
"""
import argparse
import hashlib
import json
import random
import re
import secrets
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_cp3b_package as PB  # noqa: E402

MP, NM, C, T, S, BP, FS = PB.MP, PB.NM, PB.C, PB.T, PB.S, PB.BP, 48000
ORDER = 'VID'


def material(c):
    new, old = c / 'tempo_ramp_v1', c / 'tempo_ramp_v1_i9f'
    t3, r1, t1 = T.wav(new / 'k3_T3.wav'), T.wav(old / 'k3_R1.wav'), T.wav(old / 'k3_T1.wav')
    n = min(len(t3), len(r1), len(t1))
    bass = np.column_stack([PB.CM3.mono(T.wav(new / 'bass_line.wav'), n)] * 2) * PB.gains(NM.GAIN_DB)(n)
    bass_old = np.column_stack([PB.CM3.mono(T.wav(old / 'bass_line.wav'), n)] * 2) * PB.gains(NM.GAIN_DB)(n)
    w, m1, mt1 = t3[:n] + bass, r1[:n] + bass_old, t1[:n] + bass_old
    ap = BP.START[2]
    return w, float(np.abs(bass - bass_old).max()), {
        'V': ((MP.cut(m1, 12, 20), 'R1, V di oggi'), (MP.cut(mt1, 12, 20), 'T1, V riscritta')),
        'I': ((MP.cut(w, ap + 32, 16), 'W'), (MP.cut(w, ap + 32, 16), 'W'))}


def page(pkg, pairs):
    h = PB.page(pkg, pairs)
    for old, new in (('Circa 18 minuti.', 'Circa 15 minuti.'), ('2 · Cinque coppie<span class="t">6 min', '2 · Tre coppie<span class="t">3 min'),
                     ('Ascolto <span>due</span>', 'Ascolto <span>tre</span>'),
                     ("Rispetto all'ultima volta sono cambiati alcuni strumenti, la melodia, il ritmo e dei passaggi.", "Rispetto all'ultima volta è cambiata la melodia.")):
        assert old in h, old
        h = h.replace(old, new)
    focus = ("<p><b>Su che cosa concentrarti.</b> In questa fase lavoriamo su melodia e struttura. "
                      "Suoni, batteria ed effetti sono gli stessi dell'ultima volta: abbiamo registrato i tuoi suggerimenti, e li affronteremo in una fase successiva, "
                      "quindi in questo pacchetto non troverai una batteria più ricca né synth nuovi. Non serve ripeterli; se però qualcosa ti disturba, scrivilo pure.</p>")
    anchor = 'quale versione sia più recente.</p>'
    assert h.count(anchor) == 1
    return h.replace(anchor, anchor + focus)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cacp', default='artifacts/cacp')
    ap.add_argument('--out', default='artifacts/expert_listening')
    for o in ('checks', 'date', 'commit'):
        ap.add_argument('--' + o, required=True)
    a = ap.parse_args()
    c, out = Path(a.cacp), Path(a.out)
    seed = secrets.randbits(32)
    rng = random.Random(seed)
    pkg = f'cymatica_ascolto_tre_{a.date}'
    folder = out / pkg
    if folder.exists():
        sys.exit(f'{folder} exists')
    (folder / 'audio').mkdir(parents=True)
    w, bass_diff, mat = material(c)
    first = rng.random() < 0.5
    html, key, chk = [], [], {}
    for n, k in enumerate(ORDER, 1):
        x, y = mat['V' if k == 'D' else k]
        if k != 'I' and first:
            x, y = y, x
        if k == 'D':
            x, y = y, x
        lu = [S.integrated_lufs(v[0], FS) for v in (x, y)]
        arrs, files = [], []
        for side, (arr, name), l in (('prima', x, lu[0]), ('seconda', y, lu[1])):
            z = MP.finish(arr.copy(), 10 ** ((min(lu) - l) / 20))
            wavfile.write(folder / 'audio' / f'coppia_{n}_{side}.wav', FS, z)
            arrs.append(z)
            files.append(f'audio/coppia_{n}_{side}.wav')
        pre = int(round(8.0 * FS))  # V's third bar enters 8 s into the excerpt; before the phrase V (bar 8, 4 s) nothing differs
        chk[k] = {'gap': abs(S.integrated_lufs(arrs[0] / 32768.0, FS) - S.integrated_lufs(arrs[1] / 32768.0, FS)),
                  'peak': int(max(np.abs(z.astype(int)).max() for z in arrs)), 'identical': bool(len(arrs[0]) == len(arrs[1]) and (arrs[0] == arrs[1]).all()),
                  'raw_equal_before_V': bool(np.array_equal(x[0][:int(round(4.0 * FS))], y[0][:int(round(4.0 * FS))])),
                  'raw_differs_after_V': bool(not np.array_equal(x[0][int(round(4.0 * FS)):pre + FS], y[0][int(round(4.0 * FS)):pre + FS]))}
        html.append(MP.pair_html(n, files))
        key.append(f'coppia {n} ({k}): prima = {x[1]}, seconda = {y[1]}' + (' [duplicato nascosto di V]' if k == 'D' else '') + (' [coppia identica]' if k == 'I' else ''))
    piece = (np.clip(w, -1, 1) * 32767).astype(np.int16)
    wavfile.write(folder / 'audio/brano.wav', FS, piece)
    (folder / 'ascolto.html').write_text(page(pkg, ''.join(html)), encoding='utf-8')
    (folder / 'LEGGIMI.txt').write_text(C.LEGGIMI.replace('ascolto cumulativo\n============================', 'ascolto tre\n====================='), encoding='utf-8', newline='\r\n')
    text = (folder / 'ascolto.html').read_text(encoding='utf-8')
    refs = sorted(set(re.findall(r'src="(audio/[^"]+)"', text)))
    vis = re.sub(r'<(script|style).*?</\1>', '', text, flags=re.S)
    labels = [x for x in ('V2m', 'Do2', 'N2', 'B2', 'LU', 'R1', 'T1', 'T2', 'T3', 'riscritta', 'duplicato', 'identica', 'candidat', 'oggi')
              if re.search(r'\b' + re.escape(x) + r'\b', vis)]
    pk = float(20 * np.log10(np.abs(T.wav(folder / 'audio/brano.wav')).max()))
    res = {'V1': bass_diff == 0.0 and pk <= -1, 'bass_difference_between_folders': bass_diff, 'piece_peak_dbfs': pk,
           'V2': all(v['gap'] <= 0.1 and v['peak'] < 32767 for v in chk.values()) and chk['I']['identical'] and not any(chk[k]['identical'] for k in 'VD')
           and all(chk[k]['raw_equal_before_V'] and chk[k]['raw_differs_after_V'] for k in 'VD'),
           'pairs': {k: {x: y for x, y in v.items()} for k, v in chk.items()},
           'V3': all((folder / f).exists() for f in refs) and len(refs) == 7 and not labels, 'labels_found': labels,
           'V4': 'id="miss"' in text and 'function missing' in text, 'files': len(refs)}
    Path(a.checks).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8', newline='\n')
    print({k: v for k, v in res.items() if k != 'pairs'})
    z = C.make_zip(folder)
    hyp = Path('docs/research/M2_5_CP3_Expert_Listening_3_Hypotheses.md')
    hh = hashlib.sha256(hyp.read_bytes().replace(b'\r\n', b'\n')).hexdigest()
    lines = [f'CHIAVE - terzo ascolto CP-3 {a.date} - NON INVIARE', '=' * 48, '', f'Pacchetto: {pkg}', f'Commit: {a.commit}', f'Ipotesi SHA-256 (LF): {hh}', f'Seed: {seed}', '', 'brano = W (T3)', *key, '', 'SHA-256:']
    lines += [f'  {C.sha(p)}  {p.relative_to(folder).as_posix()}' for p in sorted(folder.rglob('*')) if p.is_file()] + ['', f'zip {C.sha(z)}']
    (out / f'CHIAVE_tre_{a.date}_NON_INVIARE.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8', newline='\r\n')
    print(z, round(z.stat().st_size / 1e6, 1), 'MB', C.sha(z))


if __name__ == '__main__':
    main()
