# Prompt di revisione incrociata — M3.3 (`m3/generator`)

## Giro 1

Stai facendo la revisione incrociata indipendente (sola lettura: **non modificare alcun file**) di **CYMATICA, milestone M3, sotto-fase M3.3** (generatore dei livelli `CandidateGenerator`, modalità di mapping come configurazione e validatore di livello D-M3-10).

### Coordinate Git e perimetro

- **Worktree da leggere:** `c:\Users\dendo\Documents\GitHub\cymatica-wt\m3-music`
- **Branch:** `m3/generator`
- **Commit base su `main`:** `40940e2` (usa `git diff 40940e2...m3/generator` oppure `git diff main...m3/generator` dopo aver verificato `git merge-base main m3/generator`)
- **Commit implementazione + test + appunti:** `21f4819` (il commit successivo aggiunge solo questo prompt)
- **File introdotti / modificati dalla pista:**
  - `engine/generation/candidate_generator.cpp` *(nuovo)*
  - `engine/generation/level_validator.h` *(nuovo)*
  - `engine/generation/level_validator.cpp` *(nuovo)*
  - `engine/generation/CMakeLists.txt` *(+3 righe)*
  - `tests/unit/test_candidate_generator.cpp` *(nuovo, etichetta `[generator]`)*
  - `tests/CMakeLists.txt` *(+1 riga)*
  - `docs/m3/generator.md` *(nuovo, con tabella completa dei 100 seed `100..199`)*

*(Nota: la riga `docs/M3_Entry_Proposal.md | 1 -` che compare in `git diff main...HEAD` apparteneva già al commit base `40940e2`.)*

### Cosa NON aprire e cosa NON fare

- **Non aprire mai** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.
- **Non usare i seed `1`, `2`, `3`** in eventuali verifiche: si usano solo seed da `100` in su.
- **Non modificare file** e non eseguire commit/push.

### Fonti normative di riferimento

1. `docs/adr/0011-m3-entry-decisions.md` (§1, §2 `P-01`, `P-02`, `P-04`, `P-08`, `P-10`, §3 `A-01`).
2. `docs/M3_0_Music_Decisions_Proposal.md` (§1.3, §1.5, §1.6).
3. `docs/M3_0_Decisions_Proposal.md` (§2, §3, §5).
4. `docs/M3_Entry_Proposal.md` (§3, §3.2 per le note `NT-14`, `NT-15`, `NT-20`, `NT-21`, `NT-26`).
5. `engine/generation/candidate_generator.h`, `pattern_definition.h`, `pattern_family.h`, `pattern_emitter.h`, `pattern_buffer.h`, `pattern_catalog.h`, `engine/core/phrase_music_context.h`, `engine/core/hazard.h`, `engine/gameplay/plan_scheduler.cpp`.
6. `docs/m3/core.md` e `docs/m3/music.md`.

### Checklist di verifica

1. **Confini e dipendenze (`P-01`):**
   - Nessuna modifica a `CMakeLists.txt` radice, `apps/cymatica_game/main.cpp`, `docs/progress.md`, header congelati di M3.1 (incluso `candidate_generator.h`), `data/patterns/*`, `pattern_catalog.*`, `pattern_family.h`, `pattern_families.cpp`, `pattern_emitter.*`, `chladni.*`, `engine/cacp/*`, `engine/audio/*`, `engine/gameplay/*`, `engine/graphics/*`, `engine/core/*`.
   - `cymatica_generation` dipende solo da `cymatica_core` (+ `nlohmann_json`, `cymatica_compile_options`), zero dipendenze da audio, gameplay o grafica.
2. **Correttezza algoritmica di `CandidateGenerator` (`MU §1.3, §1.5, §1.6`):**
   - Pause: Regola 1 (`MusicalRest`: `SilentRecovery`, `ModalResolution` finale, `isPulsoMasked`), Regola 2 (`PressureLimit`: dopo 6 slot attivi a fine frase, soppressa entro 3 slot da pausa musicale, max 1 pausa pre-finale in A′), Regola 3 (`NoCandidate`). Le pause non entrano in `PatternHistoryWindow`.
   - Slot `0` (`Intro`): ancora spostata a battuta 1, battito 0 (`16` in `4/4`), nessuna attivazione `< frame 28 800`.
   - Round-robin fino a `16` candidati in ordine canonico di famiglia (`RadialPulse`, `CartesianCrossfire`, `ExpandingRing`, `RotatingArc`, `NodalCorridor`), zero famiglie con ruolo guida muto (salvo in `BeatOnly`).
   - Chiavi `RandomKey` su `StreamId::Pattern` (`candidateDecisionSlot`) e `StreamId::Director` (`tieBreakDecisionSlot`), isolamento rispetto a `Vfx`, `Cosmetic`, `AudioHumanization`.
   - Passi 2a/2b (anti-ripetizione + contrasto apertura B in `Structural`, rilassamento tracciato `antiRepeatRelaxed`), Passo 3 (ritorno tematico `RecallSectionOpening` con trasformazione distinta e preservazione `(n, m)` su `NodalCorridor`, `themeRecalled` / `recallSkipped`), Passo 4 (formule intere `0..500`, `+250` novità sezione, `-450`/`-200` penalità ripetizione, clamp `[0, 1000]`, spareggio deterministico).
   - Le tre modalità di `MappingMode` (`BeatOnly`, `RoleIntent`, `Structural`) agiscono correttamente dentro l'unico `CandidateGenerator`, inclusa `sixteenthOnsetMask` azzerata in `BeatOnly`.
   - Sweep-line budget (`D-M3-06`, `NT-26`): allineato a `PlanScheduler::Impl::checkLimits` (chiusure `-1` prima di aperture `+1`, `<= 1024`, `<= 256` dischi, `<= 64` estesi, `<= 64` preavvisi/tick).
   - `rewindTo` (`NT-21`): snapshot pre-decisione (capacità `>= 24` slot, qui `64`), pause comprese; ritorno `false` senza corrompere lo stato su coordinate assenti; identità bit-esatta alla rigenerazione.
   - Assenza di bug aritmetici (overflow signed/unsigned), undefined behavior, input non sanificati o warning `/W4 /WX`.
3. **Validatore D-M3-10 (`level_validator.h/.cpp`):**
   - Calcolo esatto dell'unione degli intervalli `[telegraphTick, endTick)` clampati a `[0, totalTicks)`.
   - Controllo intero senza overflow per `>= 60 %` e `>= 3` famiglie distinte.
   - `wallCount > 0` rifiutato esplicitamente (`A-01`, `NT-20`).
   - Errori espliciti con prefisso `"InvalidGeneratedLevel: "` e nessun retry nascosto su altri seed.
4. **Qualità e falsificabilità dei test (`tests/unit/test_candidate_generator.cpp`):**
   - Assenza di test tautologici.
   - Verifica reale di `NT-15` sui 100 seed `100..199` con `planLevelFormM3`, `PlanScheduler` reale e catalogo reale `data/patterns`.
   - Verifica reale di `NT-14` (parte M3.3), `NT-20`, `NT-21`, `NT-26`, round-robin `> 16` pattern, pause escluse da `PatternHistoryWindow` e casi negativi di `validateGeneratedLevel`.
   - Verifica dei due punti segnalati in verifica interna: (a) `candidate_generator.cpp:433` (`maxStep + 1U`), (b) `test_candidate_generator.cpp:824-833` (test isolamento stream).
   - Solo seed `>= 100` (mai `1, 2, 3`).
5. **Appunti `docs/m3/generator.md`:**
   - Completezza e coerenza della tabella dei 100 seed `100..199`, totali aggregati (`AntiRepeatRelaxed`, `RecallSkipped`, `NoCandidate`, `themeRecalled`), esito di `NT-14`, `NT-15`, `NT-20`, `NT-21`, `NT-26`, semplificazioni da riaprire (`AGENTS §1.2`).
6. **Build e test (facoltativo se vuoi rieseguirli; se li esegui usa solo questa cartella che è ferma):**
   ```powershell
   $env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
   .\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
   ```

### Formato obbligatorio della risposta

- **Verdetto:** `OK` oppure `NON OK` (`OK` solo con **zero** difetti aperti).
- **Difetti** (se presenti), ciascuno con:
  - sigla `DIF-M33-NN`;
  - gravità (`HIGH`, `MED`, `LOW`);
  - `file:riga`;
  - prova concreta;
  - correzione proposta.
- **Osservazioni non bloccanti** (se presenti), numerate, con `file:riga`.
- **Verifica per voce della checklist:** cita **sempre `file:riga`** dopo aver riletto il file, anche per ogni affermazione positiva.
- Dichiara esplicitamente se hai compilato/eseguito i test o se hai svolto sola lettura statica.

---

## Giro 2

Continui la revisione incrociata indipendente (sola lettura: **non modificare alcun file**) di **M3.3 (`m3/generator`)** dopo il verdetto **NON OK** del Giro 1.

### Coordinate Git

- **Worktree da leggere:** `c:\Users\dendo\Documents\GitHub\cymatica-wt\m3-music`
- **Branch:** `m3/generator`
- **Diff del solo Giro 2:** `git diff 21f4819...1d9acb8` (oppure `git diff 21f4819...m3/generator` per includere anche questo aggiornamento del prompt)
- **Diff completo rispetto alla base `main`:** `git diff 40940e2...m3/generator`
- **Commit delle correzioni del Giro 2:** `1d9acb8` (`M3.3 Giro 2: close DIF-M33-01..06 and review observations 1-3 (Release/Debug 501/501, 0 warnings)`)
- **File modificati nel Giro 2:**
  - `engine/generation/candidate_generator.cpp`
  - `engine/generation/level_validator.h`
  - `tests/unit/test_candidate_generator.cpp`
  - `docs/m3/generator.md`

### Esito di ogni difetto e osservazione del Giro 1

| ID | Gravità | Esito autore | Cosa abbiamo cambiato e cosa ricontrollare |
|---|---|---|---|
| **DIF-M33-01** | MED | **confermato e corretto** | In `NT-15` controllato esplicitamente `activationFrame` in `[bar1Start, bar2Start)` (`gridSixteenthFrames[32]`..`[48]`). Aggiunto test dedicato sulle 16 chiavi distinte (`candidateDecisionSlot`) con verifica contro l'oracolo indipendente `StreamId::Pattern` e `StreamId::Director` (`sawDiffFromCand0` richiesto). |
| **DIF-M33-02** | MED | **confermato e corretto** | In `NT-15` asserzioni dirette su slot `14` (frase `7`, slot `0`): attivo, `themeRecalled == true`, `recallSkipped == false`, stessa famiglia di apertura A (`totalThemeRecalled == 100`, `totalRecallSkipped == 0`). Aggiunto `TEST_CASE` falsificabile per tutte e 9 le regole musicali (recall batte punteggio, trasformazione distinta a/b, `(n, m)` `NodalCorridor` preservati su seed `100..119`, tensione `followsTension`, shift del `Pulso` in `Structural`, specchio del contorno su `RotatingArc`, maschera azzerata in `BeatOnly`, punteggi esatti `+250 / -450 / -200 / reset sezione`). |
| **DIF-M33-03** | MED | **confermato e corretto** | Coperto insieme a `DIF-M33-01` con oracolo diretto su `StreamId::Director` (`candidateIndex`) e `StreamId::Pattern` (`motion.x`, tolleranza `1e-2f`) su seed `100..109`. |
| **DIF-M33-04** | LOW | **confermato e corretto** | Rimosso il default `= 0` da `wallCount` in `engine/generation/level_validator.h` (parametro obbligatorio). In `NT-15` verificato che ogni `PlannedHazard` usi solo `Disc`, `Bar`, `Ring` o `Arc`. Esito `NT-20` in `docs/m3/generator.md` aggiornato a `Passata (parte M3.3)` con nota che il conteggio reale dei muri del livello assemblato spetta a M3.4. |
| **DIF-M33-05** | LOW | **confermato e corretto** | In `engine/generation/candidate_generator.cpp` separato `isRecallRequested` da `recallAnchor`; propagato `pause.recallSkipped = isRecallRequested` su tutte e 5 le uscite `PauseReason::NoCandidate` dopo Regola 1/2 e gestito `recallAnchor == nullptr || antiRepeatRelaxed` nel Passo 3. Aggiunti test per tutti e 3 i casi (frase `0` in fallback, esaurimento Passo 1 con `occupied` saturo, esaurimento Passo 2b con `exactRepeat`). |
| **DIF-M33-06** | LOW | **confermato e corretto** | Aggiunto test sui limiti simultanei in `CandidateGenerator` isolati dallo spawn limit: dischi `252 + 4 = 256` accettato / `253 + 4 = 257` rifiutato; forme estese `62 + 2 = 64` accettato / `63 + 2 = 65` rifiutato. |

Osservazioni non bloccanti del Giro 1:
- **Obs 1 (`SectionAnchor::patternId` mai letto):** rimosso il campo morto in `candidate_generator.cpp`; resta la nota per il jukebox di M3.4.
- **Obs 2 (`NT-26` dipendente dal seed):** accolta in `tests/unit/test_candidate_generator.cpp` usando `RadialPulse` fisso (`arms = 8`, `waves = 1`, `spawnsOnTarget == 8` indipendente dal seed).
- **Obs 3 (`maxStep + 1U`):** aggiunto commento che richiama `kMaxSteps = 1000` (`pattern_catalog.cpp:35, 323`) e clamp difensivo `safeMaxStep = std::min<std::uint32_t>(maxStep, 1'000'000U)`.
- **Obs 4 (`deferred_decisions.md`):** da portare all'integrazione su `main` (file fuori perimetro di questo branch).

### Evidenze prodotte dopo il Giro 2

- **Release headless (`-WarningsAsErrors`):** `501/501` test passati (100 %), **0 warning**, `62.13 s` (`[generator]`: 11 test case, `43 315` asserzioni, `2.44 sec*proc`).
- **Debug headless (`-WarningsAsErrors`):** `501/501` test passati (100 %), **0 warning**, `432.18 s` (`[generator]`: 11 test case, `5.64 sec*proc`).
- **Tabella `100..199` in `docs/m3/generator.md`:** `0` discrepanze su `100` righe × `13` colonne rispetto al CSV rigenerato in Release.

### Cosa NON aprire e cosa NON fare

- **Non aprire mai** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.
- **Non usare i seed `1`, `2`, `3`** (solo seed da `100` in su).
- **Non modificare file del repository** e non eseguire commit/push.

### Cosa ricontrollare nel Giro 2

1. Che ciascuno dei 6 difetti `DIF-M33-01..06` sia realmente chiuso (incluse le stesse mutazioni del Giro 1 e la verifica che nessuna mutazione sopravviva più).
2. Che `Obs 1..3` siano applicate correttamente senza regressioni.
3. Che gli esiti in `docs/m3/generator.md` (§3, §4, §6, §8) coincidano con codice, test e numeri di build.
4. Che nessun file vietato sia stato toccato (`git diff --stat 40940e2...m3/generator`).

### Formato della risposta

Stesso formato del Giro 1: verdetto (`OK` o `NON OK`), eventuali difetti residui o nuovi (`DIF-M33-NN`, gravità, `file:riga`, prova, correzione proposta), eventuali osservazioni non bloccanti, e riferimento **`file:riga`** dopo rilettura per ogni affermazione anche positiva. Dichiara esplicitamente cosa hai eseguito (build, test, mutazioni o sola lettura).

---

## Giro 3

Continui la revisione incrociata indipendente (sola lettura: **non modificare alcun file**) di **M3.3 (`m3/generator`)** dopo il verdetto **NON OK** del Giro 2.

### Coordinate Git

- **Worktree da leggere:** `c:\Users\dendo\Documents\GitHub\cymatica-wt\m3-music`
- **Branch:** `m3/generator`
- **Diff del solo Giro 3:** `git diff 1d9acb8...cf1a3a4` (oppure `git diff 747d31b...cf1a3a4` per i soli test e appunti, `git diff 1d9acb8...m3/generator` includendo questo prompt)
- **Diff completo rispetto alla base `main`:** `git diff 40940e2...m3/generator`
- **Commit delle correzioni del Giro 3:** `cf1a3a4` (`M3.3 Giro 3: close DIF-M33-02 residual, DIF-M33-07, and review obs 1/3 (Release/Debug 503/503, 0 warnings)`)
- **File modificati nel Giro 3:** **solo** `tests/unit/test_candidate_generator.cpp` e `docs/m3/generator.md`. **Nessuna modifica a `engine/`** rispetto a `1d9acb8`.

### Esito di ogni difetto e osservazione del Giro 2

| ID | Gravità | Esito autore | Cosa abbiamo cambiato e cosa ricontrollare |
|---|---|---|---|
| **DIF-M33-02 (residuo)** | LOW | **confermato e corretto** | Inserito uno slot intermedio `CartesianCrossfire` (sezione `1`, solo `Trama` attiva) fra apertura A e ritorno in entrambi i casi (a) e (b): (a) `rad_noxf` (`transforms: []`) + `cross` -> ritorno `PauseReason::None`, `!themeRecalled`, `recallSkipped` (uccide rimozione di `candidate_generator.cpp:653`); (b) `rad_mir` asimmetrico (`cx=0.25, cy=0.35, arms=3`, solo `mirror`) + `cross` su `40` seed (`100..139`) -> verifica `dRecall.candidateIndex == expectedCandIdx`, geometria distinta e `REQUIRE(sawRawCollision)` sul draw grezzo di `mirror` (uccide rimozione di `candidate_generator.cpp:530-548`). |
| **DIF-M33-07** | LOW | **confermato e corretto** | Aggiunto test dedicato con 2 definizioni distinguibili della stessa famiglia (`"a.rad"` e `"b.rad"`, parametri fissi, `transforms: []`) su `20` seed (`100..119`): verifica `candidatesBuilt == 16`, `patternId == ((candidateIndex % 2 == 0) ? "a.rad" : "b.rad")`, `sawA` e `sawB` (uccide sostituzione `list[round % list.size()]` -> `list[0]` a `candidate_generator.cpp:401`). |

Osservazioni non bloccanti del Giro 2:
- **Obs 1 (4 mutazioni sopravvissute):** aggiunti test mirati per tutte e 4: (1) bonus `Spostato` su `RadialPulse` (`490` vs `610`); (2) `recallSkipped` quando tutti i ruoli tacciono (`{0,0,0,0}`, `NoCandidate`); (3) `recallSkipped` quando l'anti-ripetizione è rilassata su slot di recall; (4) limite di `1` pausa pre-finale in A′ (dopo `MusicalRest` a frase `7` slot `1` e `7` slot attivi consecutivi con `totalSlots = 40`, frase `11` slot `1` resta `PauseReason::None`).
- **Obs 2 (7 seed su 1 500 con ritorno identico a vista: `377, 475, 501, 851, 942, 1123, 1408`, 0 su `100..199`):** registrata in `docs/m3/generator.md` §9 per osservarla nel jukebox di M3.4.
- **Obs 3 (blocco tautologico `volatile sink`):** rimosso da `tests/unit/test_candidate_generator.cpp` e aggiornata la riga `NT-14` in `docs/m3/generator.md` §4 (restano il determinismo bit-esatto e l'oracolo diretto `Director`/`Pattern`).

### Evidenze prodotte dopo il Giro 3

- **Release headless (`-WarningsAsErrors`):** `503/503` test passati (100 %), **0 warning**, `54.96 s` (`[generator]`: **13** test case, **`43 805`** asserzioni, `2.18 sec*proc`).
- **Debug headless (`-WarningsAsErrors`):** `503/503` test passati (100 %), **0 warning**, `524.12 s` (`[generator]`: **13** test case, `6.61 sec*proc`).
- **Tabella `100..199` in `docs/m3/generator.md`:** codice `engine/` invariato rispetto a `1d9acb8` (`0` discrepanze su `100` righe × `13` colonne).

### Cosa NON aprire e cosa NON fare

- **Non aprire mai** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.
- **Non usare i seed `1`, `2`, `3`** (solo seed da `100` in su).
- **Non modificare file del repository** e non eseguire commit/push.

### Cosa ricontrollare nel Giro 3

1. Rilanciare le mutazioni sopravvissute al Giro 2 (`candidate_generator.cpp:530-548`, `:653`, `:401`, `:145`, `:391`, `:646`, `:340-342`) e verificare che siano tutte fermate.
2. Confermare che `engine/` non ha modifiche rispetto a `1d9acb8` e che nessun file vietato è stato toccato (`git diff --stat 40940e2...m3/generator`).
3. Confermare la coerenza di `docs/m3/generator.md` (§3, §4, §8, §9).

### Formato della risposta

Stesso formato dei giri precedenti: verdetto (`OK` o `NON OK`), eventuali difetti residui o nuovi (`DIF-M33-NN`, gravità, `file:riga`, prova, correzione proposta), eventuali osservazioni non bloccanti, e riferimento **`file:riga`** dopo rilettura per ogni affermazione anche positiva. Dichiara esplicitamente cosa hai eseguito (build, test, mutazioni o sola lettura).
