"""Second blind package of NT-13: the endings (docs/research/M3_2e_Listening2_Preregistration.md).

  python -I make_package_2.py --old <folder of the first render> --new <folder of render_endings> --out <new folder outside the repo>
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
# name -> (folder, seed, SHA-256, frames of one A' phrase = first frame of B / 3)
SRC = {
    'before_102': ('old', 102, '88ae3378f1b4f2bf3d7478ea0b42e879875bf896d57561920d2a283c09555cf6', 1152000 // 3),
    'after_102': ('new', 102, 'd183dcfe8a39698ee551c444f5ff41bb17bd2b3509e760d3e5aece5193aebb4f', 1152000 // 3),
    'after_104': ('new', 104, 'bc475d3ade9d30331f88c78950de88213a16440f466ee7d573f64a8871128a29', 1097142 // 3),
    'authored_100': ('new', 100, 'c2ad8c65574e14879e7d4a761859c991129521ad976311c13a3bb30892d966f2', 1047272 // 3),
}
STOP = {100: 3323344, 102: 3620571, 104: 3474284}
ENDINGS = {'after_102': 'after_102', 'after_102_duplicate': 'after_102', 'after_104': 'after_104',
           'authored_100': 'authored_100', 'before_102': 'before_102'}

PAGE = '''CYMATICA - ascolto agente
=========================

Un brano intero (brano.wav, poco piu' di un minuto), cinque finali (finale_1.wav ... finale_5.wav) e due coppie
(coppia_1.wav e coppia_2.wav). Ogni finale contiene gli ultimi 15-16 secondi di un brano, fino alla sua fine.
Ogni coppia contiene due chiusure brevi, una dopo l'altra, separate da un secondo di silenzio.

PARTE 1 - brano.wav, dopo averlo ascoltato per intero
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

PARTE 2 - per ciascun finale, da finale_1 a finale_5
finale: (concluso / interrotto / non so)
ultima_nota: (naturale / fuori posto / non so: come arriva l'ultima nota della melodia rispetto a cio' che la precede)
perche: (una frase)

PARTE 3 - per ciascuna coppia
chiusure: (uguali / diverse / non so)
piu_conclusa: (la prima / la seconda / pari / non so)

Onesta' (obbligatorio):
- scrivi "non so" quando non sei sicuro;
- separa quello che senti da quello che deduci;
- non indicare note, accordi o istanti di cui non sei certo;
- rispondi a ogni file per quello che senti in quel file: i finali possono essere tutti simili o tutti diversi.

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


def tail(a, name, phrases):  # the last phrases and the recorded tail; fade only at the cut, the real ending is untouched
    _, seed, _, phrase = SRC[name]
    x = a[2 * (STOP[seed] - phrases * phrase):]
    n = RATE // 100
    for i in range(n):
        for c in (0, 1):
            x[2 * i + c] = int(x[2 * i + c] * i / n)
    return x


def main():
    ap = argparse.ArgumentParser()
    for o in ('old', 'new', 'out', 'zip', 'key'):
        ap.add_argument('--' + o, required=True)
    ap.add_argument('--shuffle-seed', type=int, required=True)
    a = ap.parse_args()
    out, z, key = Path(a.out), Path(a.zip), Path(a.key)
    assert not z.exists() and not key.exists()
    audio = {}
    for name, (folder, seed, h, _) in SRC.items():
        p = Path(getattr(a, folder)) / f'level_form_m3_seed_{seed}.wav'
        assert sha(p) == h, p
        audio[name] = read(p)
    # Before and after differ only in the last bar.
    b, n = audio['before_102'], audio['after_102']
    first = next(i for i in range(min(len(b), len(n))) if b[i] != n[i]) // 2
    assert len(b) == len(n) and first >= STOP[102] - SRC['after_102'][3] // 4 - 1, first

    rng = random.Random(a.shuffle_seed)
    while True:
        order = list(ENDINGS)
        rng.shuffle(order)
        if abs(order.index('after_102') - order.index('after_102_duplicate')) > 1:
            break
    pairs = [('identical_104', 'after_104', 'after_104')]
    pairs.append(('changed_102', *rng.sample(['before_102', 'after_102'], 2)))
    rng.shuffle(pairs)

    out.mkdir(parents=True, exist_ok=False)
    write(out / 'brano.wav', audio['after_102'])
    for i, k in enumerate(order, 1):
        write(out / f'finale_{i}.wav', tail(audio[ENDINGS[k]], ENDINGS[k], 2))
    gap = array('h', [0]) * (2 * RATE)
    for i, (_, x, y) in enumerate(pairs, 1):
        write(out / f'coppia_{i}.wav', tail(audio[x], x, 1) + gap + tail(audio[y], y, 1))
    (out / 'LEGGIMI.txt').write_bytes(PAGE.replace('\n', '\r\n').encode('ascii'))

    f = lambda k: sha(out / f'finale_{order.index(k) + 1}.wav')
    assert f('after_102') == f('after_102_duplicate') != f('before_102')
    names = sorted(p.name for p in out.iterdir())
    assert len(names) == 9
    low = PAGE.lower()
    for w in ('seed', 't3', 'generator', 'gemini', 'claude', 'identic', 'duplicat', 'controll', 'm3', 'variant', 'prima versione'):
        assert w not in low, w

    with zipfile.ZipFile(z, 'x', zipfile.ZIP_DEFLATED) as zf:
        for nme in names:
            zf.writestr(zipfile.ZipInfo(nme, (2026, 1, 1, 0, 0, 0)), (out / nme).read_bytes(), zipfile.ZIP_DEFLATED)
    lines = [f'shuffle seed: {a.shuffle_seed}', 'brano: after_102']
    lines += [f'finale_{i}: {k}' for i, k in enumerate(order, 1)]
    lines += [f'coppia_{i}: {k}: {x}, {y}' for i, (k, x, y) in enumerate(pairs, 1)]
    key.write_bytes(('\n'.join(lines) + '\n').encode('ascii'))
    # No mapping here: this file is committed.
    print(json.dumps({'zip': z.name, 'zip_sha256': sha(z), 'key_sha256': sha(key), 'page_sha256': sha(out / 'LEGGIMI.txt'),
                      'source_wav_sha256': {k: v[2] for k, v in SRC.items()}, 'first_changed_frame_102': first,
                      'files': names}, indent=1))


if __name__ == '__main__':
    main()
