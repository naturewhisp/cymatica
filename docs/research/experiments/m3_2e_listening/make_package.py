"""Blind package for the agent listener, NT-13 (docs/research/M3_2e_Listening_Preregistration.md).

  python -I make_package.py --wavs <folder with level_form_m3_seed_{100,102}.wav> --out <new folder outside the repo>
                            --zip <new zip> --key <new key file> --shuffle-seed <integer, written only in the key>
"""
import argparse
import hashlib
import json
import random
import wave
import zipfile
from array import array
from pathlib import Path

RATE = 48000
WAV_SHA = {100: 'c2ad8c65574e14879e7d4a761859c991129521ad976311c13a3bb30892d966f2',
           102: '88ae3378f1b4f2bf3d7478ea0b42e879875bf896d57561920d2a283c09555cf6'}
# First frame of B and of A', from the manifests (tempo_ack_b, tempo_ack_a_prime).
BOUNDS = {100: (1047272, 2276072), 102: (1152000, 2468571)}
# Kind -> (seed, first excerpt, second excerpt). Excerpts are the opening phrase (4 bars) of a section.
PAIRS = {
    'return_100': (100, 'A', 'A1'),
    'return_102': (102, 'A', 'A1'),
    'return_102_duplicate': (102, 'A', 'A1'),
    'contrast_100': (100, 'A', 'B'),
    'contrast_102': (102, 'A', 'B'),
    'identical_100': (100, 'A1', 'A1'),
}

PAGE = '''CYMATICA - ascolto agente
=========================

Due brani interi (brano_1.wav e brano_2.wav, poco piu' di un minuto ciascuno) e sei coppie brevi
(coppia_1.wav ... coppia_6.wav). Ogni coppia contiene due estratti, uno dopo l'altro, separati da un secondo di silenzio.

PARTE 1 - per ciascun brano, dopo averlo ascoltato per intero
Scrivi prima la descrizione, poi gli altri campi.

descrizione: (che cosa senti: parti, carattere, come si sviluppa)
forma: (a = resta uguale dall'inizio alla fine / b = cambia e alla fine torna qualcosa dell'inizio /
        c = cambia e non torna niente dell'inizio / d = altro, spiega / non so)
coerenza: (1-7, 7 = tutto si tiene insieme)
interesse: (1-7, 7 = molto interessante)
ripetitivita: (1-7, 7 = troppo ripetitivo)
fuori_posto: (si / no / non so: c'e' qualche nota o accordo che sembra fuori posto?)
fuori_posto_dove: (dove, se si; "-" altrimenti)
finale: (concluso / interrotto / non so: il brano sembra arrivare a una fine o fermarsi a meta'?)
osservazioni: (libere)

PARTE 2 - per ciascuna coppia, da coppia_1 a coppia_6
melodia: (stessa / diversa / non so: la melodia principale dei due estratti)
resto: (uguale / diverso / non so: tutto cio' che suona insieme alla melodia)

Onesta' (obbligatorio):
- scrivi "non so" quando non sei sicuro;
- separa quello che senti da quello che deduci;
- non indicare note, accordi o istanti di cui non sei certo;
- rispondi a ogni coppia per quello che senti in quella coppia.

Accesso (rispondi true/false):
repository:
sealed:
diagnostic_pack:
code_execution:
strumenti usati oltre all'ascolto:
modello e livello di ragionamento:
'''


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def read(p):
    with wave.open(str(p), 'rb') as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (2, 2, RATE)
        a = array('h')
        a.frombytes(w.readframes(w.getnframes()))
        return a


def write(p, a):  # plain header: no names, dates or tags
    with wave.open(str(p), 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(a.tobytes())


def excerpt(a, seed, name):
    b, a1 = BOUNDS[seed]
    start, length = {'A': (0, b // 3), 'B': (b, (a1 - b) // 4), 'A1': (a1, b // 3)}[name]
    x = a[2 * start:2 * (start + length)]
    assert len(x) == 2 * length
    n = RATE // 100  # 10 ms fades against clicks at the cuts
    for i in range(n):
        for c in (0, 1):
            x[2 * i + c] = int(x[2 * i + c] * i / n)
            x[-2 * i - 2 + c] = int(x[-2 * i - 2 + c] * i / n)
    return x


def main():
    ap = argparse.ArgumentParser()
    for o in ('wavs', 'out', 'zip', 'key'):
        ap.add_argument('--' + o, required=True)
    ap.add_argument('--shuffle-seed', type=int, required=True)
    a = ap.parse_args()
    out, z, key = Path(a.out), Path(a.zip), Path(a.key)
    assert not z.exists() and not key.exists()
    audio = {}
    for s, h in WAV_SHA.items():
        p = Path(a.wavs) / f'level_form_m3_seed_{s}.wav'
        assert sha(p) == h, p
        audio[s] = read(p)

    rng = random.Random(a.shuffle_seed)
    seeds = list(WAV_SHA)
    rng.shuffle(seeds)
    while True:
        order = list(PAIRS)
        rng.shuffle(order)
        # The duplicate is never next to its original.
        if abs(order.index('return_102') - order.index('return_102_duplicate')) > 1:
            break

    out.mkdir(parents=True, exist_ok=False)
    for i, s in enumerate(seeds, 1):
        write(out / f'brano_{i}.wav', audio[s])
    gap = array('h', [0]) * (2 * RATE)
    for i, kind in enumerate(order, 1):
        s, x, y = PAIRS[kind]
        write(out / f'coppia_{i}.wav', excerpt(audio[s], s, x) + gap + excerpt(audio[s], s, y))
    (out / 'LEGGIMI.txt').write_bytes(PAGE.replace('\n', '\r\n').encode('ascii'))

    f = lambda k: sha(out / f'coppia_{order.index(k) + 1}.wav')
    assert f('return_102') == f('return_102_duplicate')
    twin = read(out / f"coppia_{order.index('identical_100') + 1}.wav")
    half = (len(twin) - len(gap)) // 2
    assert twin[:half] == twin[half + len(gap):]
    names = sorted(p.name for p in out.iterdir())
    assert len(names) == 9
    low = PAGE.lower()
    for w in ('seed', 't3', 'generator', 'gemini', 'claude', 'identic', 'duplicat', 'controll', 'm3', 'variant'):
        assert w not in low, w

    with zipfile.ZipFile(z, 'x', zipfile.ZIP_DEFLATED) as zf:
        for n in names:
            zf.writestr(zipfile.ZipInfo(n, (2026, 1, 1, 0, 0, 0)), (out / n).read_bytes(), zipfile.ZIP_DEFLATED)
    lines = [f'shuffle seed: {a.shuffle_seed}'] + [f'brano_{i}: seed {s}' for i, s in enumerate(seeds, 1)]
    lines += [f'coppia_{i}: {k}' for i, k in enumerate(order, 1)]
    key.write_bytes(('\n'.join(lines) + '\n').encode('ascii'))
    # No mapping here: this file is committed, and equal hashes would reveal the duplicate.
    print(json.dumps({'zip': z.name, 'zip_sha256': sha(z), 'key_sha256': sha(key), 'page_sha256': sha(out / 'LEGGIMI.txt'),
                      'source_wav_sha256': {str(k): v for k, v in WAV_SHA.items()}, 'files': names}, indent=1))


if __name__ == '__main__':
    main()
