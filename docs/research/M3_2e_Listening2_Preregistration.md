# NT-13, secondo ascolto cieco: i finali — pre-registrazione

- **Data:** 2026-12-16. **Codice:** `30d981c`, revisione di Claude **OK al giro 5** (riferita dal titolare).
- **Perché:** nel [primo ascolto](M3_2e_Listening_Results.md) il finale del seed `102` non era concluso in nessuna delle due sessioni. Il titolare ha scelto l'opzione 1: con la melodia del generatore, nell'ultima battuta una nota lunga sulla tonica (ADR-0011, P-12).
- **Domanda:** ora il finale suona concluso, senza che l'ultima nota sembri fuori posto?
- **Chi prepara:** la chat di coordinamento (Claude). Ascoltano **due sessioni nuove** di Gemini, perché la musica è cambiata (AGENTS §5.4, regola 4).

## 1. Materiale

| File | Contenuto |
|---|---|
| un brano intero | seed `102` dopo la correzione |
| cinque finali, ultime due frasi (circa 16 s) | seed `102` dopo; lo stesso, come duplicato nascosto (B0); seed `104` dopo; seed `100`, melodia scritta T3, invariato; seed `102` **prima** della correzione, come controllo negativo |
| due coppie, ultima frase | seed `102` prima e dopo, in ordine estratto a sorte; seed `104` due volte, coppia identica (B0) |

- **Scelta dei seed:** nei 55 seed con melodia del generatore fra `100` e `199` l'ultima nota resta ferma in 16 casi, si muove di 2 semitoni in 24, sale o scende di un'ottava in 15. Il seed `102` è del terzo gruppo. Il `104` è il primo senza salto (la nota resta ferma) con tempo e tonalità diversi dal `102`. Risponde a `Obs-G4 1`.
- **Fatto controllato:** prima e dopo, i due WAV del seed `102` sono identici fino all'inizio dell'ultima battuta.
- **Provenienza:** [`render_endings.cpp`](experiments/m3_2e_listening/render_endings.cpp) sulle librerie della pista, build Release. Il WAV del seed `100` ha lo stesso SHA-256 di prima.
- **Pacchetto:** [`make_package_2.py`](experiments/m3_2e_listening/make_package_2.py), impronte in [`package_2.json`](experiments/m3_2e_listening/package_2.json). La chiave sta in `artifacts/expert_listening`, fuori dal versionamento, SHA-256 `b03d8a0e…f528`.

## 2. Esecuzione

- Due sessioni nuove, ragionamento **medio**, aperte solo sulla cartella `ascolto_agente_2026-12-16`, con il [prompt d'apertura](experiments/m3_2e_listening/prompt_apertura_2.txt).
- Le risposte si trascrivono parola per parola. La chiave si apre **dopo la seconda** sessione.
- Con `repository`, `sealed`, `diagnostic_pack` o `code_execution` veri la sessione non vale e si ripete.

## 3. Regole

| ID | Voce | Atteso |
|---|---|---|
| F1 | brano: finale | concluso |
| F2 | finali dopo la correzione, duplicato compreso | concluso |
| F3 | gli stessi: ultima nota | naturale |
| F4 | finale T3 | concluso |
| F5 | brano: forma `b`, coerenza ≥ 5, ripetitività ≤ 5, fuori posto «no» | come nel primo ascolto |
| C1 | controllo negativo, finale prima della correzione | **non** «concluso» |
| B0-1 | coppia identica | uguali |
| B0-2 | duplicato | stessi `finale` e `ultima_nota` dell'originale |

La coppia prima/dopo, le descrizioni, l'interesse e i «perché» si riportano, ma non decidono.

**Esiti:**
- **F1–F5 come attesi in entrambe le sessioni:** il finale è accettato (`accepted for implementation`) e NT-13 si chiude. Se C1 manca in entrambe, l'esito si registra come debole: la domanda non distingue i due finali.
- **Una voce F manca in entrambe le sessioni:** mi fermo e la riporto al titolare. Se F3 manca solo sul seed `102`, il problema è il salto d'ottava, non la nota lunga.
- **Una voce F manca in una sola:** è dubbia. Si annota per l'ascolto di M3.5 e non blocca.
- **Un controllo B0 fallito:** la sessione è un'indicazione debole; una terza sessione nuova la sostituisce.

## 4. Fuori ambito e limiti

- Non si chiede di cambi di tempo, registro, timbro, groove, stanchezza o click (AGENTS §5.4, regola 5).
- Il brano intero contiene lo stesso finale di due estratti: la sessione può riconoscerlo.
- Il giudizio umano resta a M3.5 e al gate dell'esperto in M6.

Materiale, pagina e regole non cambiano dopo le risposte.
