# M3.3 — Generatore di candidati e validatore di livello (`m3/generator`)

Stato: revisione di Claude chiusa con **OK al Giro 3** (2026-12-22), zero difetti aperti. Branch `m3/generator` riallineato su `main` `6e87a26` dalla chat di coordinamento; copia di prima in `scartato_m3-generator-prima-del-rebase` (`d45f0ac`).  
Riferimenti normativi: `ADR-0011` (`D-M3-04`, `D-M3-06`, `D-M3-10`, `P-01`), `docs/M3_0_Music_Decisions_Proposal.md` (§1.3, §1.5, §1.6), `docs/M3_0_Decisions_Proposal.md` (§3, §5).  
Tutti i test e i dati sotto usano **solo seed `>= 100`** (mai `1, 2, 3`).

## 1. Perimetro e file toccati

**Libreria `cymatica_generation`** (nessuna dipendenza aggiunta da `cymatica_audio`, `cymatica_gameplay` o `cymatica_graphics`):
- `engine/generation/candidate_generator.cpp` (nuovo): implementazione di `CandidateGenerator` (`candidate_generator.h` invariato).
- `engine/generation/level_validator.h` (nuovo): interfaccia del controllo pre-partita D-M3-10 (`validateGeneratedLevel`, `LevelValidityReport`, `LevelValidityError`).
- `engine/generation/level_validator.cpp` (nuovo): calcolo esatto dell'unione degli intervalli `[telegraphTick, endTick)` senza overflow e verifica delle soglie (`>= 3` famiglie, copertura `>= 60%`, `wallCount == 0`).
- `engine/generation/CMakeLists.txt`: aggiunti solo i 3 file sopra.

**Test e documentazione:**
- `tests/unit/test_candidate_generator.cpp` (nuovo, etichetta `[generator]`).
- `tests/CMakeLists.txt`: aggiunta solo la riga `unit/test_candidate_generator.cpp`.
- `docs/m3/generator.md` (questo file).

Nessun file vietato modificato (`candidate_generator.h`, header congelati M3.1, `data/patterns/*`, `engine/audio/*`, `engine/gameplay/*`, `engine/graphics/*`, `engine/core/*`, `CMakeLists.txt` radice, `apps/cymatica_game/main.cpp`, `docs/progress.md`).

## 2. Scelte implementative e limiti

- **Candidati e round-robin (`<= 16`):** il catalogo è indicizzato per famiglia in ordine lessicografico di `id`, scartando eventuali definizioni con `requiresDash == true`. A ogni slot attivo si selezionano fino a `kMaxPatternCandidatesPerSlot = 16` candidati a round-robin sulle famiglie ammissibili in ordine canonico (`RadialPulse`, `CartesianCrossfire`, `ExpandingRing`, `RotatingArc`, `NodalCorridor`). In `RoleIntent` e `Structural` una famiglia è ammissibile solo se il suo ruolo guida ha `slotRoleOnsetCount[slot][kLeadRole[f]] > 0`; in `BeatOnly` tutte le famiglie del catalogo sono ammissibili e `sixteenthOnsetMask` viene azzerata per l'emettitore.
- **Budget D-M3-06 / NT-26:** `CandidateGenerator` integra uno sweep-line preallocato a `2 * (kPlanQueueCapacity + PatternBuffer::kCapacity)` allineato a `PlanScheduler::Impl::checkLimits` (chiusure `-1` elaborate prima delle aperture `+1` su intervalli semiaperti `[telegraphTick, endTick)`), rifiutando candidati che superano `kMaxSpawnsPerTick = 64`, `kMaxPlannedDiscs = 256` o `kMaxPlannedExtended = 64`.
- **Pause e finestra storica (`PatternHistoryWindow`):**
  - Regola 1 (`MusicalRest`): frase di fallback (`SilentRecovery`), ultimo slot con `ModalResolution`, oppure ultimo slot con `isPulsoMasked`.
  - Regola 2 (`PressureLimit`): dopo 6 slot attivi consecutivi a fine frase, salvo che una pausa musicale cada entro i prossimi 3 slot o che `A'` abbia già avuto 1 pausa pre-finale.
  - Le pause non entrano nella finestra storica di 4 slot attivi: la regola di non avere 3 slot attivi consecutivi della stessa famiglia persiste oltre una pausa.
- **Intro, ancore e richiamo tematico:** nello slot `0` dell'Intro `anchorSixteenth = slotStartSixteenth + sixteenthsPerBar[0]` con vincolo esplicito `activationFrame >= kMinTelegraphFrames` (`28'800` frame = `0.6 s`). Le aperture di sezione (`phraseIndex == 0 && slot == 0`) salvano la propria ancora (`family`, `patternId`, `transformSig`, `ChladniFigure`). In `Structural`, sui `RecallSectionOpening` si tenta il richiamo della stessa famiglia con trasformazione distinta (preservando `(n, m)` su `NodalCorridor` quando esistono gli step esatti). L'apertura di B (`sectionIndex == 1, phraseIndex == 0, slot == 0`) esclude la famiglia dell'apertura di A.
- **Punteggio e spareggio:** punteggio intero `[0, 1000]` (`roleFit + sectionBonus - repeatPenalty`), con spareggio deterministico su `core::StreamId::Director`. Le estrazioni dei parametri e delle trasformazioni avvengono su `core::StreamId::Pattern`.
- **Riavvolgimento (`rewindTo`, NT-21):** coda di snapshot pre-decisione con capacità `64` (copre oltre 24 slot, pause comprese). Un `rewindTo` su `(globalPhraseIndex, slot)` inesistente restituisce `false` senza corrompere lo stato. Un input di contesto non valido restituisce `PauseReason::NoCandidate` senza registrare snapshot né alterare lo stato.
- **Limiti attuali:** `validateGeneratedLevel` controlla solo diversità famiglie, copertura temporale e assenza di muri (`wallCount == 0`); non verifica ancora la navigabilità spazio-temporale del giocatore (M4). La capacità della coda snapshot è limitata a `64` slot recenti.

## 3. Verifica eseguita

Comando di build e test (Release headless con `-WarningsAsErrors`, 0 warning):
```powershell
$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
.\scripts\build.ps1 -Config Release -Headless -WarningsAsErrors
$env:CYMATICA_DUMP_NT15 = '1'
$env:CYMATICA_NT15_CSV = 'build\nt15_seeds.csv'
.\build\x64-release\tests\cymatica_tests.exe "[generator]"
```
Esito (Giro 3): **13 / 13 test case passati, 43 805 asserzioni passate** (exit code `0`). Codice `engine/` invariato rispetto al Giro 2; la tabella §6 sui 100 seed `100..199` è confermata (**0 discrepanze su 100 righe** dal controllo del Giro 2).

Suite complete headless con `-WarningsAsErrors` (verifica finale `verifier`, Giro 3):
- **Release:** `.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors` — **`503/503` test passati (100%), 0 warning**, `54.96 s` (`[generator]`: 13 test case, `43 805` asserzioni, `2.18 sec*proc`).
- **Debug:** `.\scripts\build.ps1 -Config Debug -Test -Headless -WarningsAsErrors` — **`503/503` test passati (100%), 0 warning**, `524.12 s` (`[generator]`: 13 test case, `6.61 sec*proc`).
- Verifica incrociata Python indipendente sulla tabella di tutti i 100 seed (`100..199`) in §6 contro il CSV rigenerato dal binario Release (Giro 2, codice `engine/` invariato nel Giro 3): **0 discrepanze su 100 righe × 13 colonne**.

## 4. Stato delle note tecniche

| Nota | Verifica eseguita | Esito |
| --- | --- | --- |
| **NT-15** | 100 seed (`100..199`) con `planLevelFormM3`, `CandidateGenerator` (`Structural`, `totalSlots = 20`), `PlanScheduler` reale e catalogo reale `data/patterns` (10 file): `StageResult::Staged` su ogni slot attivo, 100/100 impronte hash distinte, 100/100 validi per D-M3-10, slot `0` con attivazione in `[bar1Start, bar2Start)` (`[16, 32)`), `>= 28'800` frame e preavviso `>= 28'800`, apertura B sempre diversa da apertura A, pause esatte (`{7, 17, 19}` se `aPrimePulsoRest == true`, `{7, 15, 19}` se `false`), zero famiglie con ruolo guida muto, slot `14` (frase `7`, slot `0`) attivo con `themeRecalled == true`, `recallSkipped == false` e stessa famiglia dell'apertura A (`totalThemeRecalled == 100`, `totalRecallSkipped == 0`). | **Passata** (`100/100`) |
| **NT-20** | Sui 100 seed `100..199`, ogni `PlannedHazard` emesso usa esclusivamente una delle 4 forme ammesse (`Disc`, `Bar`, `Ring`, `Arc`), nessun muro generato; test negativo `validateGeneratedLevel(..., 1U)` restituisce `valid == false`, `WallsNotAllowedInM3`, prefisso `"InvalidGeneratedLevel: "`. Il conteggio reale dei muri nel livello assemblato (parametro `wallCount` ora obbligatorio in `level_validator.h`) spetta a M3.4. | **Passata (parte M3.3)** |
| **NT-21** | Sequenza sintetica di 28 slot (14 frasi × 2 slot, 3 sezioni, pause `MusicalRest` e `PressureLimit`, ancora di sezione e recall): `rewindTo` indietro di 25 slot (fino a frase 1 slot 1), `rewindTo` diretto sulla pausa `MusicalRest` (frase 4 slot 1) e `rewindTo` su coordinata inesistente (`false`, stato integro). Rigenerazione bit-esatta su tutte le `SlotDecision` e tutti i `PlannedHazard`. | **Passata** |
| **NT-26** | Confine cambio tempo A → B (`planLevelFormM3(100)`, frase 3 slot 0, telegraphs nella sezione A) con `RadialPulse` fisso (`arms = 8`, `waves = 1`, `spawnsOnTarget == 8` indipendente dal seed): frontiera esatta `64` annunci/tick accettata e `65` rifiutata (`NoCandidate` / `candidatesValid == 0` in `CandidateGenerator`, `StageResult::OverSpawnLimit` in `PlanScheduler::stagePattern`). | **Passata** |
| **NT-14 (parte M3.3)** | Seed `100` sullo stesso piano audio (`contentFingerprint` e `intentsPerPhrase` identici): `BeatOnly`, `RoleIntent` e `Structural` producono 3 piani di minacce distinti fra loro; `RoleIntent` ha `themeRecalled == 0` e `recallSkipped == 0`; `BeatOnly` emette famiglie con ruolo guida muto (test mirato su solo `CartesianCrossfire` con `Trama` muta); determinismo bit-esatto su ripetizione; oracolo diretto su `StreamId::Director` e `StreamId::Pattern` con 16 chiavi distinte (`DIF-M33-01` / `DIF-M33-03`). | **Passata** |

Test negativi aggiuntivi inclusi in `[generator]`:
- **D-M3-10 (`validateGeneratedLevel`):** `< 3` famiglie (`TooFewFamilies`), `< 60%` copertura (`CoverageBelowThreshold`) più frontiera esatta `599/1000` vs `600/1000`, `wallCount > 0` (`WallsNotAllowedInM3`), `totalTicks == 0` (`EmptyLevel`). Tutti con `summary` che inizia con `"InvalidGeneratedLevel: "`.
- **Round-robin (> 16 pattern):** catalogo sintetico con 18 `RadialPulse` lessicograficamente primi (`a00.radial`..`a17.radial`) + 1 definizione per ciascuna delle altre 4 famiglie (`z.arc`, `z.cross`, `z.nodal`, `z.ring`): `candidatesBuilt == 16`, ciascuna famiglia diversa da `RadialPulse` vince quando il suo `roleFitScore` è più alto con `candidateIndex % 5 == static_cast<size_t>(family)`.
- **Pause escluse da `PatternHistoryWindow`:** due slot attivi consecutivi di `RotatingArc`, pausa `MusicalRest`, poi slot successivo: con solo `RotatingArc` ammissibile scatta `antiRepeatRelaxed == true` (con `candidatesValid >= 2`); con `RotatingArc` (punteggio più alto) e `RadialPulse` ammissibili vince `RadialPulse` con `antiRepeatRelaxed == false`.

## 5. Totali aggregati NT-15 (seed `100..199`)

| Metrica | Valore |
| --- | --- |
| Livelli generati / validi D-M3-10 | `100 / 100` |
| Piani distinti (hash di `SlotDecision` + `PlannedHazard`) | `100 / 100` |
| Slot totali / attivi / pausa | `2000 / 1700 / 300` |
| Durata livello (s): min / media / max | `69.24 / 74.63 / 80.52` |
| Famiglie distinte per livello: min / max | `5 / 5` |
| Copertura temporale (%): min / media / max | `85.16 / 89.24 / 94.55` |
| Pause `{7, 17, 19}` (`aPrimePulsoRest == true`) | `41` |
| Pause `{7, 15, 19}` (`aPrimePulsoRest == false`) | `59` |
| `AntiRepeatRelaxed` totali | `0` (`0.00%` degli slot attivi) |
| `RecallSkipped` totali | `0` (`0.00%` degli slot di recall) |
| `NoCandidate` totali | `0` (`0.00%` degli slot attivi) |
| `themeRecalled` totali | `100` (`100 / 100` slot di recall) |
| Apertura A == Apertura B | `0` |
| Distribuzione Apertura A | `ExpandingRing`: 75, `RotatingArc`: 25 |
| Distribuzione Apertura B | `NodalCorridor`: 59, `RadialPulse`: 18, `RotatingArc`: 13, `ExpandingRing`: 10 |

## 6. Tabella completa dei 100 seed NT-15 (`100..199`)

| Seed | profileIndex | Durata (s) | Famiglie | Copertura % | Pause | AntiRepeatRelaxed | RecallSkipped | NoCandidate | themeRecalled | Apertura A | Apertura B | D-M3-10 |
| ---: | ---: | ---: | ---: | ---: | :---: | ---: | ---: | ---: | ---: | --- | --- | :---: |
| 100 | 1436 | 69.24 | 5 | 86.21 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 101 | 1196 | 69.24 | 5 | 87.93 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 102 | 713 | 75.43 | 5 | 91.78 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 103 | 835 | 72.38 | 5 | 87.95 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 104 | 778 | 72.38 | 5 | 88.64 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 105 | 400 | 75.43 | 5 | 86.98 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | RadialPulse | OK |
| 106 | 1387 | 69.24 | 5 | 88.10 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 107 | 1458 | 69.24 | 5 | 91.26 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 108 | 363 | 80.52 | 5 | 88.15 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 109 | 1524 | 69.24 | 5 | 90.29 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 110 | 330 | 80.52 | 5 | 90.02 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 111 | 1496 | 69.24 | 5 | 88.05 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 112 | 904 | 72.38 | 5 | 92.90 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 113 | 160 | 80.52 | 5 | 89.94 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 114 | 1008 | 72.38 | 5 | 89.24 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 115 | 1115 | 72.38 | 5 | 92.38 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 116 | 1004 | 72.38 | 5 | 87.29 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 117 | 1365 | 69.24 | 5 | 91.15 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 118 | 475 | 75.43 | 5 | 92.40 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 119 | 995 | 72.38 | 5 | 90.19 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 120 | 1021 | 72.38 | 5 | 87.27 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 121 | 97 | 80.52 | 5 | 90.08 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 122 | 868 | 72.38 | 5 | 88.57 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 123 | 735 | 75.43 | 5 | 92.41 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 124 | 1222 | 69.24 | 5 | 87.59 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 125 | 1090 | 72.38 | 5 | 91.60 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 126 | 423 | 75.43 | 5 | 90.64 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 127 | 244 | 80.52 | 5 | 87.00 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 128 | 1461 | 69.24 | 5 | 92.12 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 129 | 1164 | 69.24 | 5 | 90.47 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 130 | 1313 | 69.24 | 5 | 87.66 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 131 | 634 | 75.43 | 5 | 89.33 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 132 | 1044 | 72.38 | 5 | 91.61 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 133 | 1225 | 69.24 | 5 | 92.21 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 134 | 806 | 72.38 | 5 | 88.11 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 135 | 1181 | 69.24 | 5 | 86.93 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 136 | 416 | 75.43 | 5 | 90.30 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 137 | 363 | 80.52 | 5 | 88.78 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 138 | 1487 | 69.24 | 5 | 91.80 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 139 | 126 | 80.52 | 5 | 85.50 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 140 | 440 | 75.43 | 5 | 85.48 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 141 | 855 | 72.38 | 5 | 91.96 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 142 | 445 | 75.43 | 5 | 88.48 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 143 | 773 | 72.38 | 5 | 90.73 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 144 | 373 | 80.52 | 5 | 89.97 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 145 | 450 | 75.43 | 5 | 88.14 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 146 | 1161 | 69.24 | 5 | 91.76 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 147 | 327 | 80.52 | 5 | 90.97 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 148 | 119 | 80.52 | 5 | 92.04 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 149 | 1299 | 69.24 | 5 | 89.14 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 150 | 1113 | 72.38 | 5 | 89.56 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 151 | 424 | 75.43 | 5 | 92.03 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 152 | 1422 | 69.24 | 5 | 88.61 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 153 | 116 | 80.52 | 5 | 88.34 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 154 | 244 | 80.52 | 5 | 86.46 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 155 | 874 | 72.38 | 5 | 91.35 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 156 | 148 | 80.52 | 5 | 86.00 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 157 | 365 | 80.52 | 5 | 87.50 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 158 | 120 | 80.52 | 5 | 87.41 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | RadialPulse | OK |
| 159 | 335 | 80.52 | 5 | 86.11 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 160 | 220 | 80.52 | 5 | 89.87 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 161 | 196 | 80.52 | 5 | 89.93 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 162 | 1336 | 69.24 | 5 | 88.96 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 163 | 154 | 80.52 | 5 | 89.67 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 164 | 26 | 80.52 | 5 | 87.33 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 165 | 728 | 75.43 | 5 | 88.56 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 166 | 344 | 80.52 | 5 | 87.41 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 167 | 450 | 75.43 | 5 | 88.56 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 168 | 122 | 80.52 | 5 | 89.51 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 169 | 289 | 80.52 | 5 | 89.33 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 170 | 430 | 75.43 | 5 | 90.48 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 171 | 1169 | 69.24 | 5 | 91.64 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 172 | 1458 | 69.24 | 5 | 88.16 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 173 | 414 | 75.43 | 5 | 87.34 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 174 | 657 | 75.43 | 5 | 90.99 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 175 | 440 | 75.43 | 5 | 88.09 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 176 | 624 | 75.43 | 5 | 89.20 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | RadialPulse | OK |
| 177 | 638 | 75.43 | 5 | 87.81 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 178 | 1443 | 69.24 | 5 | 92.43 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 179 | 49 | 80.52 | 5 | 88.32 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 180 | 712 | 75.43 | 5 | 87.06 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 181 | 340 | 80.52 | 5 | 85.16 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 182 | 760 | 75.43 | 5 | 85.33 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 183 | 852 | 72.38 | 5 | 85.52 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 184 | 228 | 80.52 | 5 | 90.21 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 185 | 1134 | 72.38 | 5 | 85.93 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 186 | 1345 | 69.24 | 5 | 91.76 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 187 | 1015 | 72.38 | 5 | 94.55 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 188 | 896 | 72.38 | 5 | 89.33 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 189 | 293 | 80.52 | 5 | 87.30 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 190 | 1479 | 69.24 | 5 | 91.37 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 191 | 810 | 72.38 | 5 | 91.43 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 192 | 1155 | 69.24 | 5 | 91.83 | {7, 17, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 193 | 418 | 75.43 | 5 | 85.52 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | NodalCorridor | OK |
| 194 | 10 | 80.52 | 5 | 87.38 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 195 | 1314 | 69.24 | 5 | 89.07 | {7, 15, 19} | 0 | 0 | 0 | 1 | RotatingArc | ExpandingRing | OK |
| 196 | 868 | 72.38 | 5 | 90.11 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RotatingArc | OK |
| 197 | 1470 | 69.24 | 5 | 90.62 | {7, 15, 19} | 0 | 0 | 0 | 1 | ExpandingRing | RadialPulse | OK |
| 198 | 389 | 75.43 | 5 | 88.05 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |
| 199 | 75 | 80.52 | 5 | 90.39 | {7, 17, 19} | 0 | 0 | 0 | 1 | ExpandingRing | NodalCorridor | OK |

## 7. Semplificazioni da riaprire (AGENTS §1.2)

- **Esclusione dei muri in M3 (`wallCount == 0`):** oggi `validateGeneratedLevel` rifiuta livelli con muri; eventuale riapertura in M4/M5 solo se il gameplay introdurrà ostacoli statici con dash/corridoi validati.
- **Validazione solo strutturale/temporale in M3.3:** la verificabilità geometrica del percorso sicuro e delle risorse di dash resta fuori da `validateGeneratedLevel` e appartiene al validatore spazio-temporale di M4.
- **Concentrazione delle aperture (`ExpandingRing` 75/100 in A, `NodalCorridor` 59/100 in B):** effetto atteso del profilo di punteggio iniziale `accepted for implementation` (bonus di ingresso +100 su `ExpandingRing`, alta presenza di cambi accordo/pad/basso e `Trama` assente o bassa in apertura B). Valutare durante la prova di varietà percettiva/playtest (M3.5 / M5) se tarare i pesi di punteggio; nessun cambiamento richiesto prima di evidenza giocabile.
- Note di tracciabilità: `docs/deferred_decisions.md` non è stato modificato in questo branch perché fuori dal perimetro file di M3.3; l'integrazione in `main` potrà allinearlo se ritenuto opportuno.

## 8. Registro revisione Giro 1

Tutti i 6 difetti segnalati al Giro 1 sono stati **confermati e corretti** nel Giro 2:

| ID | Esito | Correzione e verifica |
| --- | --- | --- |
| **DIF-M33-01** | Confermato e corretto | Intro verificata sull'intervallo esatto `[bar1Start, bar2Start)` (`[16, 32)`) in `NT-15`; aggiunto test dedicato con 16 chiavi distinte sui candidati (`candidateDecisionSlot`) e oracolo su `StreamId::Director` / `StreamId::Pattern`. |
| **DIF-M33-02** | Confermato (parziale al Giro 2, chiuso al Giro 3) | Verificato ritorno del tema sullo slot `14` (frase `7`, slot `0`) per tutti e 100 i seed `100..199` (`totalThemeRecalled == 100`, `totalRecallSkipped == 0`); aggiunto `TEST_CASE` falsificabile per tutte le 9 regole musicali. Al Giro 2 la sezione sulla trasformazione distinta è risultata parziale (assenza di uno slot intermedio di altra famiglia e mancata verifica della collisione grezza di `mirror`); completata al Giro 3 (vedi §9). |
| **DIF-M33-03** | Confermato e corretto | Coperto insieme a `DIF-M33-01` con verifica esatta di `candidateIndex` (`Director`) e `motion.x` (`Pattern`) su seed `100..109` (incluso caso con `expectedCandIdx != 0` e step diverso da candidato `0`). |
| **DIF-M33-04** | Confermato e corretto | Rimosso il default `= 0` da `wallCount` in `engine/generation/level_validator.h` (parametro obbligatorio); in `NT-15` verificato esplicitamente che ogni `PlannedHazard` usi solo forme ammesse (`Disc`, `Bar`, `Ring`, `Arc`). Il conteggio reale dei muri del livello assemblato spetta a M3.4. |
| **DIF-M33-05** | Confermato e corretto | Separato `isRecallRequested` da `recallAnchor` in `candidate_generator.cpp`; `recallSkipped = isRecallRequested` propagato su tutte e 5 le uscite `NoCandidate` dopo Regola 1/2 e nel Passo 3 quando `recallAnchor == nullptr || antiRepeatRelaxed`. Aggiunti test per ancora mancante (frase `0` in fallback), esaurimento Passo 1 (`occupied` saturo) ed esaurimento Passo 2b (`exactRepeat`). |
| **DIF-M33-06** | Confermato e corretto | Aggiunto test dedicato ai limiti di pool simultanei in `CandidateGenerator`: dischi `252 + 4 = 256` accettato / `253 + 4 = 257` rifiutato; forme estese `62 + 2 = 64` accettato / `63 + 2 = 65` rifiutato. |

Osservazioni non bloccanti del Giro 1:
- **Obs 1 (campo morto `SectionAnchor::patternId`):** rimosso da `candidate_generator.cpp`; nota per il jukebox M3.4 se servirà identificare il pattern ancora.
- **Obs 2 (`NT-26` dipendente dal seed):** accolta in `test_candidate_generator.cpp` usando `RadialPulse` fisso (`arms = 8`, `waves = 1`, `spawnsOnTarget == 8` indipendente dal seed).
- **Obs 3 (overflow teorico su `maxStep + 1U`):** accolta in `candidate_generator.cpp` con commento di riferimento a `kMaxSteps = 1000` (`pattern_catalog.cpp:35, 323`) e clamp difensivo `safeMaxStep = min(maxStep, 1'000'000U)`.
- **Obs 4 (riapertura semplificazioni):** da registrare in `docs/deferred_decisions.md` al momento dell'integrazione su `main` (file fuori perimetro del branch M3.3).

## 9. Registro revisione Giro 2

Al Giro 2 sono emersi 2 difetti LOW solo nei test (codice `engine/` invariato) e 3 osservazioni non bloccanti, gestiti nel Giro 3:

| ID | Esito | Correzione e verifica |
| --- | --- | --- |
| **DIF-M33-02 (residuo)** | Confermato e corretto | Inserito uno slot intermedio di `CartesianCrossfire` (sezione `1`, solo `Trama` attiva) fra apertura A e slot di ritorno in entrambi i casi (a) e (b) così l'anti-ripetizione non maschera il recall. Caso (a) (`rad_noxf`, `transforms: []`): ritorno attivo con `themeRecalled == false` e `recallSkipped == true`. Caso (b) (`rad_mir` asimmetrico `cx = 0.25, cy = 0.35, arms = 3`, solo `mirror`) su 40 seed (`100..139`): oracolo `expectedCandIdx` su `StreamId::Director`, geometria distinta fra apertura e ritorno, e `REQUIRE(sawRawCollision)` sul draw grezzo di `mirror` che esercita la garanzia `candidate_generator.cpp:530-548`. |
| **DIF-M33-07** | Confermato e corretto | Aggiunto `TEST_CASE` dedicato alla rotazione `round % M_f` (`candidate_generator.cpp:401`) con 2 definizioni `RadialPulse` (`"a.rad"`, `"b.rad"`, parametri fissi, `transforms: []`) su 20 seed (`100..119`): `candidatesBuilt == 16`, `patternId` corrispondente alla parità di `candidateIndex`, verificati sia `sawA` sia `sawB`. |

Osservazioni non bloccanti del Giro 2:
- **Obs 1 (4 mutazioni sopravvissute nei test):** accolta con un `TEST_CASE` dedicato che verifica: (1) bonus `Spostato` di `RadialPulse` (`+120`: punteggio `490` ancorato vs `610` spostato); (2) `recallSkipped == true` su slot di recall con tutti i ruoli muti (`{0, 0, 0, 0}`, `NoCandidate`); (3) `recallSkipped == true` e `themeRecalled == false` quando l'anti-ripetizione è rilassata su uno slot di recall (catalogo a 1 `RadialPulse` con `rotate_90`/`mirror`, due slot consecutivi prima del recall); (4) limite di 1 pausa pre-finale in sezione A′ (dopo 1 `MusicalRest` pre-finale e 7 slot attivi consecutivi con `totalSlots = 40`, `PressureLimit` non scatta a fine frase `11`).
- **Obs 2 (collisioni visive su trasformazione registrata diversa):** registrata per il jukebox M3.4: 7 casi su 1 500 livelli esaminati (seed `377, 475, 501, 851, 942, 1123, 1408`; `0` casi su `100..199`) presentano posizioni, angoli e varchi uguali a vista pur con trasformazione registrata distinta. Nessuna modifica a `engine/` in M3.3.
- **Obs 3 (blocco tautologico `volatile sink` in NT-14):** accolta rimuovendo il blocco `volatile std::uint64_t sink` in `tests/unit/test_candidate_generator.cpp` e aggiornando la riga `NT-14 (parte M3.3)` in §4 per citare solo il test di determinismo bit-esatto e l'oracolo diretto su `StreamId::Director` / `StreamId::Pattern`.

## 10. Registro revisione Giro 3 (OK)

Verdetto **OK**, `DIF-M33-01..07` chiusi, nessun difetto nuovo. Il codice in `engine/` è quello del Giro 2. Mutazioni provate dal revisore: `35/38` fermate; le 3 residue non sono bloccanti.

| Osservazione | Esito |
| --- | --- |
| 1. Ramo `rotate_90` di `candidate_generator.cpp:531-540` non coperto da un test | Rinviata al prossimo ritocco dei test. Il controllo a `:653` impedisce comunque un ritorno con la stessa trasformazione |
| 2. Due uscite difensive (`candidate_generator.cpp:374` e `:723`) senza test | Scartata: il revisore conferma che non serve |
| 3. Il titolo del test NT-14 (`test_candidate_generator.cpp:794`) cita ancora «stream isolation», ora coperta dall'oracolo a `:1073` | Rinviata al prossimo ritocco del file |

Da riportare su `main` all'integrazione: le semplificazioni di §7 in `docs/deferred_decisions.md`; per M3.4, il conteggio dei muri del livello assemblato (NT-20) e lo sguardo dal jukebox ai ritorni identici a vista e al richiamo dello stesso pattern.

**Riallineamento:** unico conflitto in `tests/CMakeLists.txt`, risolto tenendo le righe di entrambi i lavori; il resto delle modifiche è identico (`git range-diff`). Gli hash citati sopra e nel prompt sono quelli di prima del riallineamento.

**Dopo il riallineamento**, Release da zero con `-WarningsAsErrors`: `513/513`, 0 warning; `[gpu]` `18/18`. Il Debug sul codice unito lo prova la CI della PR.
