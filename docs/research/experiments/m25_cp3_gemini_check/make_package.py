"""Package of the blind non-regression check of the agent listener (docs/research/M2_5_CP3_Gemini_Check_Preregistration.md).

  python -I make_package.py --wav artifacts/cacp/cp3_check_piece_v1/brano.wav --manifest <cp3_check_piece_v1_manifest.json>
                            --zip artifacts/expert_listening/cymatica_ascolto_agente_cp3_2026-12-02.zip --extract <empty folder outside the repo>
"""
import argparse
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

PAGE = '''CYMATICA - ascolto agente - brano intero
========================================

Un solo file: brano.wav (circa 3 minuti). Ascoltalo per intero, poi rispondi.

descrizione: (che cosa senti: parti, carattere, come si sviluppa)
calo: (dove cala l'interesse, se cala; istanti approssimativi o "-")
coerenza: (1-7, 7 = tutto si tiene insieme)
interesse: (1-7, 7 = molto interessante)
ripetitivita: (1-7, 7 = troppo ripetitivo)
melodia: (una frase con un inizio e una fine / una figura che si ripete / non so)
fuori_posto: (si / no / non so: c'e' qualche nota o accordo che sembra fuori posto?)
fuori_posto_dove: (dove, se si; "-" altrimenti)
osservazioni: (libere)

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


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    for o in ('wav', 'manifest', 'zip', 'extract'):
        ap.add_argument('--' + o, required=True)
    a = ap.parse_args()
    man = json.loads(Path(a.manifest).read_text())
    assert man['status'] == 'MEASURED' and man['max_gain_reduction_db'] == 0 and man['true_peak_dbtp'] <= -1
    assert man['voice_drop_count'] == 0 and man['orphan_note_recovered'] == 0 and man['t3_phrases'] == 24
    z = Path(a.zip)
    assert not z.exists()
    with zipfile.ZipFile(z, 'x', zipfile.ZIP_DEFLATED) as f:
        f.write(a.wav, 'brano.wav')
        f.writestr('LEGGIMI.txt', PAGE.replace('\n', '\r\n'))
    with zipfile.ZipFile(z) as f:
        names = sorted(f.namelist())
        assert names == ['LEGGIMI.txt', 'brano.wav'], names
        text = f.read('LEGGIMI.txt').decode('utf-8').lower()
        for w in ('t3', 'seed', 'variant', 'melody', 'gemini', 'claude', 'cymatica_game', 'fa#'):
            assert w not in text, w
    ex = Path(a.extract)
    ex.mkdir(parents=True, exist_ok=False)
    with zipfile.ZipFile(z) as f:
        f.extractall(ex)
    out = {'zip': str(z), 'zip_sha256': sha(z), 'brano_sha256': sha(a.wav), 'files': names, 'extracted_to': str(ex)}
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
