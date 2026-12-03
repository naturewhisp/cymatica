"""Package of the expert listening at the M2.5.6 gate (docs/research/M2_5_6_Expert_Gate_Listening_Preregistration.md).

  python -I -B make_package.py --loopback <run1 loopback .f32> --export-dir <dir of corpo_release_export_v1>
                               --reference <run1 reference .f32> --melody <cp3_check_piece_v1 brano.wav>
                               --zip <out .zip> --key <out key .txt> --report <out .json>

All inputs are interleaved stereo at 48 kHz. Outputs are 24-bit WAV. Needs numpy.
"""
import argparse
import hashlib
import json
import random
import wave
import zipfile
from pathlib import Path

import numpy as np

RATE = 48000
SEED = 20261203          # assignment of the pairs and of X/Y, declared in progress.md
FADE = RATE // 100       # 10 ms
CORPO = (92 * RATE, 105 * RATE)
MELODY = (48 * RATE, int(round(118.9 * RATE)))
FULL = 8388607           # 2^23 - 1

PAGE = '''Ascolto - circa 15 minuti
=========================

Ascolta in cuffia, a un volume comodo, nell'ordine.

1) brano.wav (circa 3 minuti), per intero.
2) Le due coppie: coppia_1_X e coppia_1_Y, poi coppia_2_X e coppia_2_Y
   (13 secondi ciascuno; puoi riascoltarli).
3) melodia.wav (circa 1 minuto).

Domande. "Non so" va sempre bene.

BRANO
1. Hai sentito click, piccoli buchi, gracchii o distorsioni?
   Se si', a che minuto, piu' o meno.
   risposta:
2. Il colpo di cassa (il suono piu' basso e ritmato) si sente pieno e distinto,
   o si confonde con gli altri suoni?
   Da 1 = "si perde" a 7 = "pieno e chiaro" (oppure "non so").
   risposta:
3. C'e' un suono che ti sembra sbagliato o che stanca (per esempio il basso,
   la melodia o la cassa)? Quale? Secondo te e' un vero problema da correggere
   o una tua preferenza di gusto?
   risposta:

COPPIE
4. Per ciascuna coppia: X e Y sono uguali o diversi?
   Se diversi, quale preferisci e perche', in una riga.
   coppia 1:
   coppia 2:

MELODIA
5. La melodia ti sembra piu' una figura breve che si ripete,
   o una frase che va da qualche parte? (oppure "non so")
   risposta:

Altre osservazioni (facoltative):
'''


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def load_f32(p):
    return np.fromfile(p, dtype='<f4').reshape(-1, 2).astype(np.float64)


def load_wav(p):
    with wave.open(str(p), 'rb') as w:
        assert w.getframerate() == RATE and w.getnchannels() == 2
        width, n = w.getsampwidth(), w.getnframes()
        raw = np.frombuffer(w.readframes(n), dtype=np.uint8)
    if width == 2:
        return np.frombuffer(raw.tobytes(), dtype='<i2').reshape(-1, 2) / 32768.0
    if width == 3:
        b = raw.reshape(-1, 3).astype(np.int32)
        v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        return v.reshape(-1, 2) / 8388608.0
    raise ValueError(f'unsupported width {width}')


def faded(x):
    y = x.copy()
    r = 0.5 - 0.5 * np.cos(np.pi * (np.arange(FADE) + 0.5) / FADE)
    y[:FADE] *= r[:, None]
    y[-FADE:] *= r[::-1][:, None]
    return y


def to24(x):
    """Quantise to 24 bit; returns (int array, clipped samples, max abs error in LSB)."""
    q = np.round(x * FULL)
    clipped = int(np.count_nonzero(np.abs(q) > FULL))
    q = np.clip(q, -FULL, FULL).astype(np.int32)
    err = float(np.max(np.abs(q / FULL - x)) * FULL) if x.size else 0.0
    return q, clipped, err


def write24(path, q):
    b = q.astype('<i4').view(np.uint8).reshape(-1, 4)[:, :3].tobytes()
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(3)
        w.setframerate(RATE)
        w.writeframes(b)


def main():
    ap = argparse.ArgumentParser()
    for o in ('loopback', 'export-dir', 'reference', 'melody', 'zip', 'key', 'report'):
        ap.add_argument('--' + o, required=True)
    a = ap.parse_args()
    z, key, rep = Path(a.zip), Path(a.key), Path(a.report)
    assert not z.exists() and not key.exists()
    ed = Path(a.export_dir)
    man = json.loads((ed / 'corpo_release_export_v1_manifest.json').read_text(encoding='utf-8'))
    assert man['status'] == 'MEASURED', man['status']
    report = {'seed': SEED, 'export_manifest': man['status'], 'inputs': {}}
    for k in ('loopback', 'reference', 'melody'):
        report['inputs'][k] = sha(getattr(a, k))

    # 1. the whole loopback of run 1
    lb = load_f32(a.loopback)
    q, clipped, err = to24(lb)
    report['brano'] = {'frames': int(lb.shape[0]), 'seconds': lb.shape[0] / RATE, 'peak': float(np.max(np.abs(lb))),
                       'clipped': clipped, 'max_error_lsb': err}
    assert clipped == 0 and err <= 0.5 + 1e-9

    # 2. Corpo pair and the B0 control, from the bus mixes
    prod = load_f32(ed / 'corpo_release_export_v1_production.f32')
    b1 = load_f32(ed / 'corpo_release_export_v1_b1.f32')
    ref = load_f32(a.reference)
    s, e = CORPO
    ex_p, ex_b = prod[s:e], b1[s:e]
    # the production bus mix against the final output that the device played, in the excerpt
    report['corpo_excerpt_vs_output'] = {'max_abs_difference': float(np.max(np.abs(ex_p - ref[s:e])))}
    report['corpo_excerpt'] = {'start_s': s / RATE, 'end_s': e / RATE,
                               'rms_difference_db': float(20 * np.log10(np.sqrt(np.mean((ex_b - ex_p) ** 2)) /
                                                                       np.sqrt(np.mean(ex_p ** 2))))}
    rng = random.Random(SEED)
    corpo_is = rng.choice([1, 2])                  # which pair is the Corpo comparison
    b1_is = rng.choice(['X', 'Y'])                 # which side of that pair is B1
    files = {}
    for pair in (1, 2):
        for side in ('X', 'Y'):
            src = ex_b if (pair == corpo_is and side == b1_is) else ex_p
            files[f'coppia_{pair}_{side}.wav'] = faded(src)

    # 3. melody excerpt of the seed 34 piece
    mel = load_wav(a.melody)
    s, e = MELODY
    files['melodia.wav'] = faded(mel[s:e])

    stage = z.parent / (z.stem + '_files')
    stage.mkdir(parents=True, exist_ok=False)
    write24(stage / 'brano.wav', q)
    report['files'] = {}
    for name, x in files.items():
        qq, c, er = to24(x)
        assert c == 0, name
        write24(stage / name, qq)
    with zipfile.ZipFile(z, 'x', zipfile.ZIP_DEFLATED) as f:
        for p in sorted(stage.iterdir()):
            f.write(p, p.name)
            report['files'][p.name] = sha(p)
        f.writestr('LEGGIMI.txt', PAGE.replace('\n', '\r\n'))
    with zipfile.ZipFile(z) as f:
        names = sorted(f.namelist())
        text = f.read('LEGGIMI.txt').decode('utf-8').lower()
    for w in ('corpo', 'b1', 'b0', 'rilascio', 'release', 'seed', 't3', 'gemini', 'controllo', 'versione'):
        assert w not in text, w
    report['zip'] = {'path': str(z), 'sha256': sha(z), 'files': names}
    key.write_text(f'CHIAVE - NON INVIARE\r\nseed {SEED}\r\nconfronto di Corpo: coppia_{corpo_is}; B1 (30 ms, senza tagli) = {b1_is}\r\n'
                   f'controllo B0 (stesso file due volte): coppia_{3 - corpo_is}\r\n', encoding='utf-8')
    report['key_sha256'] = sha(key)
    rep.write_text(json.dumps(report, indent=1), encoding='utf-8')
    print(json.dumps({k: v for k, v in report.items() if k != 'files'}, indent=1))


if __name__ == '__main__':
    main()
