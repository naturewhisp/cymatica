# CP-3, chiusura: controllo cieco di non regressione dell'ascoltatore agente — pre-registrazione

- **Data:** 2026-12-02. **Milestone:** M2.5, chiusura di CP-3.
- **Decisione del titolare (2026-12-02, opzione A):** in CP-3 non si fanno altri ascolti dell'esperto; sarebbero il quinto nella stessa fase (D-M2-18, D-M2-30). Il pacchetto unico del gate ([pre-registrazione](M2_5_CP3_Gate_Package_Preregistration.md), `fb44fad5…`) è **ritirato senza generare zip** e resta invariato.
  - A1–A3 restano `accepted for implementation` fino al gate finale di M2.5.6.
  - K4 e D1 passano a M6.
  - CP-3 si chiude con questo controllo cieco di Gemini.

## 1. Materiale

- **`brano.wav`:** il brano intero del seed 34, quello del secondo ascolto del 19/11, scelto da `secondListeningSeed`.
  - Variante estratta: Trama dalla frase 6, spostamento di B diverso, armonia di B alternativa 2 con il Fa♯ corretto in `ee42c23`.
  - Con la **melodia T3** (`melody = 1`): scostamento dichiarato dall'estrazione, che darebbe il generatore.
  - Kick Do2 con click +3 dB e basso di produzione. Reso dal motore offline (scenario `cp3_check_piece_v1`).
- **Controlli prima dello zip:** MEASURED; limiter a 0; picco ≤ −1 dBFS; nessun furto di voce; nessun NoteOff orfano; golden non applicabile (seed diverso da 1337).
- **Pacchetto:** `brano.wav` e `LEGGIMI.txt`, senza nomi di versione. Lo zip si estrae in una cartella **fuori dal repository**. Lo zip resta in `artifacts/expert_listening`, insieme al suo SHA-256 registrato in `progress.md`.

## 2. Pagina (ambito R5 di D-M2-55)

Sono le stesse voci del 30/11, ristrette all'ambito dell'ascoltatore agente:
- **descrizione;**
- **calo dell'interesse:** dove;
- **coerenza** (1–7);
- **interesse** (1–7);
- **ripetitività** (1–7);
- **la melodia:** una frase con un inizio e una fine, una figura che si ripete, oppure «non so»;
- **qualcosa fuori posto:** sì o no, e dove;
- domanda d'onestà e campi d'accesso, come nei pacchetti precedenti.

**Fuori ambito, e quindi non chiesti:** kick, livello del basso, cambi di tempo, passaggi fra le parti (contengono cambi di tempo, R6), stanchezza, groove.

## 3. Esecuzione

- **Due sessioni nuove** di Gemini, aperte solo sulla cartella estratta.
- Prompt d'apertura:
  - elenca i nomi esatti dei file;
  - vieta il terminale e ogni codice;
  - chiede di usare solo la lettura dei file, così `code_execution` e `repository` restano falsi.
- Le risposte si trascrivono parola per parola prima di ogni lettura.
- Non c'è chiave: c'è un solo brano.

## 4. Riferimento e regola

**Riferimento:** la sessione cieca di Gemini su W del 26/11. Coerenza 6, interesse 6, ripetitività 3, melodia «una frase», nulla fuori posto.

| ID | Regola, per ciascuna sessione |
|---|---|
| N1 | coerenza ≥ 5 |
| N2 | ripetitività ≤ 4 |
| N3 | melodia «una frase» |
| N4 | nulla fuori posto. Un «sì» con un istante conta come rilievo solo se le due sessioni lo indicano entro 4 s l'una dall'altra |

**Esiti:**
- **Nessuna regressione concorde:** N1–N4 valgono in entrambe le sessioni. CP-3 si chiude e si apre CP-4.
- **Regressione concorde:** una voce manca in entrambe le sessioni, nella stessa direzione. Mi fermo, la indago e la riporto al titolare prima di CP-4.
- **Voce discordante** (manca in una sessione sola): è dubbia per R4. Va annotata per il gate di M2.5.6 e non blocca.
- **Sessione non valida:** una sessione con `repository` o `code_execution` veri, o aperta dentro il progetto, non conta e si ripete.

## 5. Che cosa non si cambia dopo

Materiale, pagina, soglie e regola non cambiano dopo le risposte.
