# Revisione complessiva: M3.0a e proposta d'ingresso di M3

Prompt per il revisore indipendente (AGENTS §5.1.1, §5.4), 2026-12-09. Base `9c0aacf`, più le modifiche di M3.0a **non ancora committate**: il titolare ha chiesto la revisione prima del commit. Leggi la copia di lavoro del repository.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed` né le parti sigillate o diagnostiche di `evaluation_pack_v4`.
- Non modificare file: riporta i difetti come `DIF-M30A-NN`, con gravità (HIGH/MED/LOW), file:riga, prova e correzione proposta.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.

## A. Codice di M3.0a

Diff: `git diff 9c0aacf -- engine tests`. I file nuovi non tracciati sono `docs/M3_Entry_Proposal.md`, `docs/M3_0a_Review_Prompt.md` e `docs/research/experiments/m3_0a/`.

1. **AG-MM-15** (`engine/cacp/onset.cpp`, `pickOnsetFrames`):
   - l'accorpamento procede dal picco più alto, con pareggio al primo;
   - nessuna coppia di rilevazioni finali è più vicina di `minSeparation`;
   - l'uscita è ordinata;
   - controlla il test in `tests/unit/test_cacp_analysis.cpp`. Non deve essere tautologico: con la regola vecchia, il caso a catena dava `{40}`.
   - Costo: per ogni picco una ricerca binaria più un inserimento in un vettore. È codice offline, non sul percorso realtime.
2. **Coerenza delle misure** (`docs/research/experiments/m3_0a/ag_mm_15_comparison.txt`):
   - E3 (64 seed) e la misura finale su S_f identiche;
   - cambia solo la griglia esplorativa di Corpo in `acao02_v1` (δ 0,02–0,20), non il profilo congelato `37fb44b6…` a δ 0,30.

   Valuta se questa lettura è corretta e se qualche documento firmato o risultato pubblicato usa quei valori di griglia come prova. Se sì, serve un'errata.
3. **DIF-M256-08** (`engine/audio/voice_allocator.cpp`): calcolo in 64 bit e test a 60 MHz.
4. **Test f_s/4** (`tests/unit/test_synth_dsp.cpp`): la finestra stabile esclude davvero gli effetti di bordo del misuratore di true peak? Le soglie sono giustificate?
5. **Manifest:**
   - `endpointName` (`audio_control.h`, `audio_engine.cpp`, `audio_probe.cpp`): terminazione, troncamento, escape JSON;
   - `build_id` in `acao02_thresholds.cpp`.
6. **Golden:** piano `0xcced6498e58e466c`, traccia `14195447651844631551` e PCM devono essere invariati (`progress.md`, voce M3.0a).

## B. Proposta d'ingresso di M3

Documento: `docs/M3_Entry_Proposal.md`. Controlla:

1. **Coerenza** con la specifica (roadmap M3, AC-AO-03), `DESIGN.md` (§6.2.1, §11, §13), `docs/player_contract_m1.md` e AGENTS §1.1 e §5.4.
2. **Decisioni D-M3-01..11:** sono quelle necessarie ora, senza anticipare M4 o oltre? Owner e revisori rispettano «musica a Gemini, grafica a Claude»?
3. **§3.1, modalità «jukebox»** (nuova):
   - è davvero solo uno strumento di sviluppo, senza autorità di collisione né prova di sicurezza?
   - riusa il percorso del gioco, senza grafica fatta apposta?
   - la sua collocazione dopo M3.2d è giusta?
4. **§5.3, CI** (nuova):
   - la notturna condizionata ai cambiamenti di `main`;
   - l'etichetta `[m2_archive]`;
   - nessun test di M2 cancellato.

   Ci sono rischi per la riproducibilità delle evidenze firmate di M2?
5. **Gantt** (§4): dipendenze e parallelismi coerenti con le sotto-fasi; il percorso critico è corretto?
6. **Worktree e remoto** (§5, §6): regole sicure per il materiale non versionato e la condivisione delle sorgenti FetchContent.

## C. Coerenza dei documenti

- Nessuna incoerenza su M3.0a e sullo stato di M2 fra `AGENTS.md`, `docs/progress.md` (stato attuale e «Punto di ripartenza»), ADR-0007 §8.1–§8.2, `docs/research/README.md` e la proposta.
- Nessun documento firmato modificato: `git diff 9c0aacf --stat` non deve toccare file pre-registrati.

## Formato della risposta

```text
Verdetto: OK | NON OK
Difetti: DIF-M30A-01 … (gravità, file:riga, prova, correzione)
Osservazioni non bloccanti
Cosa non ho verificato
```

## Giro 2 (2026-12-09)

Il giro 1 ha dato **NON OK**, con DIF-M30A-01..05. Le correzioni e gli esiti sono in `docs/progress.md`, voce «M3.0a: review indipendente, giro 1». Le modifiche restano non committate. Verifica:

1. che ogni correzione chiuda il suo difetto, senza introdurne di nuovi;
2. **DIF-M30A-04:** la tua spiegazione del −4,81 dBTP non è stata confermata. Sul vecchio segnale del test (coseno, partenza +C) il buffer intero dava −2,51 dBTP. Il test ora usa il segnale esatto della sonda (`limiter_probe.cpp`: seno, 48 000 frame) e misura −4,810 sul buffer intero e −5,10 dopo i primi 4800 frame. Controlla se le fasce scelte sono giustificate;
3. **DIF-M30A-05:** `endpointText` in `engine/audio/audio_probe.cpp`, confini e casi UTF-8;
4. la coerenza dei documenti dopo le correzioni (proposta, `progress.md`, `docs/research/README.md`, ADR-0007 §8.2);
5. se possibile, la build Debug.

Stesso formato di risposta; i difetti nuovi continuano la numerazione (DIF-M30A-06 …).
