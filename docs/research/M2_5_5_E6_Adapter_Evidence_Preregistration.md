# M2.5.5, E6: evidenza dell'adapter di AC-AO-02 — pre-registrazione

- **Data:** 2026-12-03. **Milestone:** M2.5.5, lavoro E6 ([ingresso](../M2_5_5_Entry.md), approvato).
- **Decisione:** D-M2-63 (K6): solo offline, nessuna sessione reale dal vivo; si esercita l'adapter sui render offline e si documenta il percorso dei dati. Un esito `INSUFFICIENT_DATA` su sensibilità o specificità non è un fallimento.
- **Elemento di AC-AO-02** ([dossier delle evidenze](../m2_procedural_evidence.md), §3): «l'adapter dichiara capacità e limiti». Finora: contratto e checker disponibili, nessuna sessione reale.
- **Che cos'è l'adapter qui:** il modo in cui il verificatore riceve i dati e restituisce le affermazioni, cioè
  - pacchetto pubblico cieco;
  - risultato `evaluation_result_v0` con valutatore, canale, accessi e impronte dichiarati;
  - checker sul sigillato.
- **Confine con E5:** E5 misura il verificatore (le sue affermazioni). E6 misura l'adapter: che i dati arrivino integri, che le capacità dichiarate siano lette, che le dichiarazioni sbagliate vengano rifiutate.
- **Costo:** nessuna sessione nuova di Gemini. Si riusano le due risposte reali di E5, che sono l'adapter esercitato da un client vero sui render offline.

## 1. Scenario `adapter_evidence_v1`

Ingressi: il sigillato di `evaluation_pack_v4`, la sua parte pubblica cieca nel repository di lavoro, la cartella consegnata a Gemini (facoltativa, fuori dal repository) e le due risposte di E5. Produce un manifest e lo stato `PASS` o `FAIL`.

### A. Percorso dei dati

| # | Controllo |
|---|---|
| A1 | La verità sigillata corrisponde a `sealed/SHA256SUMS` |
| A2 | Ogni file della parte pubblica cieca ha l'impronta registrata nella verità; nessun file mancante o in più |
| A3 | La cartella consegnata, se data, contiene gli stessi file con le stesse impronte, più soltanto `LEGGIMI.txt`, `PROMPT.txt` e `SHA256SUMS` |
| A4 | Le due risposte hanno le impronte registrate in `progress.md` prima del checker: `48f9c3ef…1f88` e `8c160c4f…a556` |
| A5 | Le impronte dichiarate da ciascuna risposta sono tutte file della parte pubblica cieca |
| A6 | Il checker sulle risposte non modificate dà lo stesso esito dei rapporti di E5: ammissibili, cieche, 176 e 173 affermazioni confermate |

### B. Capacità e limiti dichiarati

Il manifest riporta, per ogni risposta:
- valutatore, canale (`audio_channels`, `tokens_per_s`), accessi, uso dei riferimenti;
- metodi usati con il loro numero.

Riporta anche i limiti dell'adapter, come testo fisso:
- solo offline;
- nessuno streaming dal vivo;
- l'audio è un file WAV per finestra, e il canale dichiarato dal client è quello che usa;
- le immagini sono spettrogrammi mid e side con riferimenti etichettati;
- in modalità cieca il codice sui file pubblici rende la risposta non cieca.

### C. Rifiuti, sulla verità vera

Ogni caso modifica in memoria una copia della risposta della sessione 1 e la passa al checker.

| # | Modifica | Atteso |
|---|---|---|
| C1 | Nessuna | Come E5: ammissibile, cieca, 176 confermate |
| C2 | Tolto `channel` | Inammissibile |
| C3 | `evaluator.model` vuoto | Inammissibile |
| C4 | `access.sealed` vero | Inammissibile |
| C5 | Aggiunta l'impronta di un file sigillato | Inammissibile |
| C6 | Aggiunta un'impronta sconosciuta | Inammissibile |
| C7 | Aggiunta l'impronta di un file della parte diagnostica | Inammissibile |
| C8 | `access.repository` vero | Ammissibile, non cieca |
| C9 | `access.code_execution` vero | Ammissibile, non cieca |
| C10 | `spectrogram_references_used` falso | Le 31 affermazioni da spettrogramma inammissibili; le 145 da ascolto confermate |
| C11 | Tolta l'impronta del WAV di una finestra di test | Le sue affermazioni da ascolto inammissibili; le altre invariate |

### D. Sensibilità e specificità

Dallo stesso checker, per le due risposte non modificate, lo stato di sensibilità e di specificità. `INSUFFICIENT_DATA` non è un fallimento.

### Esito

`PASS` se tutti i controlli A e tutti i casi C danno l'atteso; altrimenti `FAIL`, con il motivo. B e D si riportano e non decidono l'esito.

## 2. Verifica

- Test unitari dello scenario su una verità costruita a mano, per i casi C, prima dell'esecuzione sulla verità vera.
- Release e Debug `/W4 /WX`, tutti i test.
- Manifest in `artifacts/cacp/adapter_evidence_v1_manifest.json`, copiato in `docs/research/experiments/m25_5_e6/`.
- **Il manifest non contiene i seed in chiaro.**

## 3. Predizioni

| ID | Predizione |
|---|---|
| R1 | A1–A6 superati |
| R2 | C1–C11 danno tutti l'atteso |
| R3 | Sensibilità e specificità `MEASURED` per entrambe le risposte |

## 4. Che cosa non si cambia dopo

Casi, attese e criterio d'esito non cambiano dopo l'esecuzione. Un caso che non dà l'atteso si riporta: se il difetto è dell'adapter si corregge e si riesegue, dichiarandolo; non si cambia l'atteso.
