# M2.5.5, E6: evidenza dell'adapter di AC-AO-02 — risultati

- **Pre-registrazione:** [documento](M2_5_5_E6_Adapter_Evidence_Preregistration.md), SHA-256 (LF) `4c94580f…60fd`.
- **Esecuzione:** `cymatica_game --cacp-run adapter_evidence_v1 --handoff-dir <cartella consegnata a Gemini>`, build `a8aa6aa` più il codice di E6 non committato.
- **Ingressi:**
  - sigillato e parte pubblica cieca di `evaluation_pack_v4`;
  - la cartella estratta sul Desktop e consegnata a Gemini;
  - le due risposte reali di E5.
- **Esito: `PASS`.** [Manifest](experiments/m25_5_e6/adapter_evidence_v1_manifest.json). Nessuna sessione nuova di Gemini.
- **Verifica:** Release e Debug `/W4 /WX`, 353 test, tutti superati; due test nuovi dello scenario su una verità costruita a mano.

## A. Percorso dei dati

| # | Controllo | Esito |
|---|---|---|
| A1 | Verità sigillata uguale a `SHA256SUMS` e leggibile | superato |
| A2 | Parte pubblica cieca: 146 file, impronte come nella verità | superato |
| A3 | Cartella consegnata a Gemini: gli stessi 146 file, più `LEGGIMI` e `PROMPT` | superato (dopo la correzione sotto) |
| A4 | Le due risposte hanno le impronte registrate prima del checker | superato |
| A5 | Impronte dichiarate (144 e 145) tutte della parte pubblica | superato |
| A6 | Checker sulle risposte com'erano: come E5 (176 e 173 confermate) | superato |

**Correzione dichiarata (§4 della pre-registrazione).**
- **Il problema.** La prima esecuzione ha dato `FAIL` su A3. Il difetto era dello scenario: pre-registrazione e codice trattavano `SHA256SUMS` come un file aggiunto alla consegna, ma è uno dei 146 file del pacchetto pubblico.
- **La correzione.** Fra i file in più ammessi restano solo `LEGGIMI.txt` e `PROMPT.txt`. Il controllo è ora più stretto: verifica anche l'impronta di `SHA256SUMS`.
- **Che cosa non cambia.** Nessun'altra attesa è cambiata, e nella prima esecuzione tutti gli altri controlli erano superati.

## B. Capacità e limiti dichiarati

| Voce | Sessione 1 | Sessione 2 |
|---|---|---|
| Valutatore | agente, Gemini 4 Carbon, «Medium (2026-12-03)» | agente, Gemini 4 Carbon, «2026-12-03» (medio, confermato dal titolare) |
| Canale | 1 canale audio, non a token | 1 canale audio, non a token |
| Accessi | nessuno; nessun codice | nessuno; nessun codice |
| Riferimenti degli spettrogrammi | usati | usati |
| Metodi | 145 ascolto, 31 spettrogramma | 141 ascolto, 35 spettrogramma |

**Limiti dell'adapter, riportati nel manifest:**
- solo offline: pacchetti renderizzati, nessuno streaming dal vivo;
- un WAV per finestra; vale il numero di canali dichiarato dal client, qui uno;
- spettrogrammi mid e side per finestra, con riferimenti etichettati per ruolo;
- in modalità cieca, il codice sui file pubblici rende la risposta non cieca;
- un ingresso dichiarato deve appartenere al pacchetto della modalità; sigillato, diagnostico o sconosciuto rendono la risposta inammissibile;
- un'affermazione vale solo se l'ingresso del suo metodo è fra le impronte dichiarate.

## C. Rifiuti sulla verità vera (copia della sessione 1)

| # | Modifica | Esito osservato | Atteso |
|---|---|---|---|
| C1 | Nessuna | ammissibile, cieca, 176 confermate | sì |
| C2 | Tolto il canale | inammissibile | sì |
| C3 | Modello vuoto | inammissibile | sì |
| C4 | Accesso al sigillato | inammissibile | sì |
| C5 | Impronta di un file sigillato | inammissibile | sì |
| C6 | Impronta sconosciuta | inammissibile | sì |
| C7 | Impronta di un file diagnostico | inammissibile | sì |
| C8 | Accesso al repository | ammissibile, non cieca | sì |
| C9 | Esecuzione di codice | ammissibile, non cieca | sì |
| C10 | Riferimenti non usati | 31 da spettrogramma inammissibili, 145 confermate | sì |
| C11 | Tolto il WAV di `w05112e54` | le sue 3 da ascolto inammissibili, le altre invariate | sì |

## D. Sensibilità e specificità

`MEASURED` per entrambe le risposte, sensibilità e specificità.

## Predizioni

| ID | Esito |
|---|---|
| R1 A1–A6 superati | **confermata**, con la correzione di A3 dichiarata sopra |
| R2 C1–C11 come atteso | **confermata** |
| R3 sensibilità e specificità `MEASURED` | **confermata** |

## Lettura

L'elemento di AC-AO-02 «l'adapter dichiara capacità e limiti» passa da «contratto e checker disponibili, nessuna sessione reale» a **esercitato offline con un client vero**.
- I dati arrivano al verificatore integri, dal sigillato alla cartella consegnata.
- Le capacità dichiarate dal client vengono lette.
- Ogni dichiarazione sbagliata provata viene rifiutata o declassata, come previsto.

Resta per il gate di M2.5.6, come da D-M2-63, solo la decisione se serva anche una sessione dal vivo; qui non è stata fatta.
