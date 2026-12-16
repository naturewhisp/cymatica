# Pista M3.2e — Musica e orizzonte di pianificazione (`m3/music`)

- **Data:** 2026-12-16 (inizio 2026-12-10)
- **Branch / base:** `m3/music` su `main` (`9cc36ca`)
- **Riferimenti normativi:** [ADR-0011](../adr/0011-m3-entry-decisions.md) (`D-M3-04`, `D-M3-07`, `D-M3-08`), [M3_0_Music_Decisions_Proposal.md](../M3_0_Music_Decisions_Proposal.md) (§1.2, §1.4, §1.5, §2.1–§2.4, §3), [M3_Entry_Proposal.md](../M3_Entry_Proposal.md) (§3.2, §5.2).
- **Stato (2026-12-16):** revisione **OK al giro 5**, NT-13 chiusa dopo il secondo ascolto cieco, branch riallineato su `main` (`6ce8c11`) con build e test completi verdi (§11). Pronta per la PR.

## 1. Perimetro e file toccati

- **Nuovi sorgenti audio (`engine/audio/`):**
  - `music_pattern_bridge.cpp`: implementazione di `buildPhraseMusicContext` (`D-M3-04`).
  - `level_form_m3.h`, `level_form_m3.cpp`: parametrizzazione chiusa a `1 536` profili di `LevelFormM3_v1` (10 frasi, 40 battute `4/4`, `3 + 4 + 3` A–B–A′, `planLevelFormM3`, `totalRule2Steals`, `resolveFinalBarToTonic` sulla frase `9` quando `!useAuthoredT3`).
  - `music_planner.h`, `music_planner.cpp` (Opzione 1 post-ascolto cieco): campo opt-in `PhrasePlan::resolveFinalBarToTonic{false}` e helper `MusicPlanner::applyFinalBarTonicResolution` (`P-12` in ADR-0011).
  - `planning_horizon.h`, `planning_horizon.cpp`: validazione clock/metri gameplay (`[40, 300]` BPM, `<= 32` sedicesimi/battuta), orizzonti `shouldPlanPhrase` / `commitHorizonActivationEnd` / `tempoMapDispatchLeadFrames` e partizioni complementari commit/revoke (`D-M3-07`), usando esclusivamente le costanti/funzioni di `engine/core/sim_time.h`.
- **Nuovo scenario CACP offline (`engine/cacp/`):**
  - `level_form_m3_probe.h`, `level_form_m3_probe.cpp`: `runLevelFormM3Offline` (rifiuto esplicito dei seed `1..3`, comando `SetTempoMap` iniziale della sezione A a frame `0` prima di `Start` con `initialTransportEpoch = 2ULL` passato a `planLevelFormM3`, export WAV stereo 16-bit, `tempo_ack_a`, contatori scheduler e manifest JSON RFC 8259 tramite `nlohmann::json`).
- **Build di modulo e test:**
  - `engine/audio/CMakeLists.txt`, `engine/cacp/CMakeLists.txt`, `tests/CMakeLists.txt`.
  - `tests/unit/test_m3_music_bridge.cpp` (`[music_planner]`).
  - `tests/unit/test_m3_level_form.cpp` (`[music_planner]` e `[music_planner][slow]`).
  - `tests/unit/test_m3_planning_horizon.cpp` (`[music_planner]`).
- **Documentazione pista:**
  - `docs/m3/music.md`, `docs/m3/m3_2e_Review_Prompt.md`.
- **File intatti:** `CMakeLists.txt` radice, `apps/cymatica_game/main.cpp`, `docs/progress.md`, tutti gli header congelati in M3.1 (`engine/core/*`, `engine/audio/music_pattern_bridge.h`), `makeFixtureM24V1*` e i golden di M2.

## 2. Scelte implementative e difetti risolti in sviluppo

1. **Epoch iniziale su `SetTempoMap` in `level_form_m3_probe.cpp`:** `AudioEngine` si inizializza a `120 BPM` (`transportEpoch = 1`). Per i profili di `LevelFormM3_v1` con sezione A diversa da `120 BPM` (come il seed `100`, `profileIndex = 1436`, coppia `(132, 150)` BPM), inviare solo `SetTempoMap` al confine B faceva fallire il controllo di allineamento beat del clock a `120 BPM`. È stato quindi inviato `SetTempoMap` per la sezione A a `targetSampleFrame = 0` prima di `Start` (portando A su `epoch = 2`, B su `epoch = 3`, A′ su `epoch = 4`, `Stop` su `epoch = 5`), mantenendo invariato `audio_engine.*`.
2. **Confronto bit-esatto di `PhraseMusicContext` nei test:** `PhraseMusicContext` contiene byte di padding non garantiti identici attraverso ritorni per valore di `std::optional`; nel test falsificabile `AuthoredT3` (`tests/unit/test_m3_music_bridge.cpp`) il confronto usa `operator==` su tutti i campi della struct anziché `std::memcmp`.
3. **Correzioni di Giro 2 (2026-12-14):**
   - `DIF-M32E-05` (`planning_horizon.h`/`.cpp` + `test_m3_planning_horizon.cpp`): aggiunti `saturatingAudioCutFrame(nowFrame)` e `saturatingPatternCutFrame(nowFrame)` usando esclusivamente `core::audioCutFrame(0)` / `core::patternCutFrame(0)` e `core::saturatingAdd` (con branch `std::is_constant_evaluated()` per `constexpr`), applicati in `isAudioEventCommitted`, `isPatternCommitted`, `shouldPlanPhrase` e `commitHorizonActivationEnd`, eliminando l'helper duplicato in `planning_horizon.cpp` e coprendo i bordi presso `UINT64_MAX`.
   - `Obs 4` (`planning_horizon.h`/`.cpp` + `music_pattern_bridge.cpp`): estratti `kTwoBarSlotMinSixteenthsPerBar`, `barsPerSlotForSixteenths`, `BarBeatAnchor` e `barBeatAnchor` in `planning_horizon.h`/`.cpp` ed eliminato il `beatAtBar` duplicato da `music_pattern_bridge.cpp`.
   - `Obs 1 / Obs 2 / Obs 3` (`level_form_m3.*`, `level_form_m3_probe.*` + `test_m3_level_form.cpp`): aggiunto `initialTransportEpoch = 1ULL` a `planLevelFormM3` (`2ULL` da `runLevelFormM3Offline`, così `contexts`, `intents`, `noteOffs` e motore usano uniformemente `{2, 3, 4}`); aggiunto `fallbackPhraseCount` a `LevelFormM3PlanResult` con verifica `!tr.fallbackTriggered` per `valid`; aggiunti `tempoAckA`, `backpressureDrops`, `deferredScheduledEvents`, `droppedScheduledEvents` al manifest JSON.
   - `DIF-M32E-01 / DIF-M32E-02 / DIF-M32E-03` (`tests/unit/`): oracolo indipendente sulle chiavi `MusicForm` (`100..106`) / `Harmony` di §1.5 su 5 seed e 2 policy; tabella completa delle 10 frasi di `LevelFormM3_v1`, `bHarmony ∈ {0, 1, 2}` e motivi AURA/base; copertura esplicita di tutti gli 11 gruppi di campi segnalati in `PhraseMusicContext` (inclusi soglia 8, `AuthoredT3` su tutti gli indici A/A′ e `FallbackKind::PadSustainOnly` → `isFallbackPhrase == false`).
4. **Correzione di Giro 3 (2026-12-14):**
   - `DIF-M32E-06` (`tests/unit/test_m3_music_bridge.cpp`): aggiunti due controlli falsificabili distinti sui rami di `targetTensionMilli` (`engine/audio/music_pattern_bridge.cpp:381-386`): traccia vuota (`0`) con `ph.targetTension = 0.45f` → `450` (fallback su `phrase.targetTension`) e valori discordi (`trDiff.targetTensionMilli = 300`, `ph.targetTension = 0.70f`) → `300` (precedenza della traccia).
5. **Opzione 1 post-ascolto cieco NT-13 (2026-12-15, [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 `P-12`):**
   - Dopo le due sessioni cieche di NT-13 (`e14bcd8`, finale del seed `102` non risolutivo con `MelodySource::Generator`), aggiunto il flag opt-in `PhrasePlan::resolveFinalBarToTonic{false}` (`music_planner.h:289`) e `MusicPlanner::applyFinalBarTonicResolution(...)` (`music_planner.cpp:2196-2291`): quando `true` e `melodySource == MelodySource::Generator`, nella battuta finale (`bar 3`) sostituisce `Vettore` con una nota lunga sulla tonica dell'accordo (`rootDegree`) all'ottava più vicina con spareggio verso il basso (`diff <= 6`) e alzata sopra la voce superiore di `Corpo` entro `MIDI 127` (restando `<= MIDI 86` su tutti i `1 536` profili), troncando eventuali `Vettore` precedenti oltre `barStart` e validando con `validateHardConstraints` + `simulateCandidate`.
   - `CadenceGoal::ModalResolution` da solo, `MelodySource::AuthoredT3` e tutte le fixture/golden di M2 restano invariati.
   - `makeLevelFormM3Phrases` attiva `resolveFinalBarToTonic = !norm.useAuthoredT3` solo sulla frase `9`; `LevelFormM3PlanResult` espone `totalRule2Steals{0}` (`0` su tutti i `1 536` profili).
6. **Correzioni di Giro 5 (2026-12-16, post-revisione Giro 4):**
   - `DIF-M32E-07` (`music_planner.h:504-506`, `music_planner.cpp:1885-1896`, `level_form_m3.cpp:358`, `test_m3_level_form.cpp`): aggiunti `finalBarTonicResolved` e `finalBarTonicRejected` in `PhraseDecisionTrace`, valorizzati da `planPhrase` sul ramo `resolveFinalBarToTonic` e verificati in `planLevelFormM3` (`allPlansOk` fallisce se `finalBarTonicRejected == true`), nei 1 536 profili e nel caso di rifiuto su orizzonte fissato (`committedHorizonFrame > barStart`).
   - `DIF-M32E-08` (`tests/unit/test_m3_level_form.cpp`): aggiunto `TEST_CASE("DIF-M32E-07 & DIF-M32E-08: ...")` su tutti i rami di `applyFinalBarTonicResolution` (arrotondamento verso l'alto con `diff >= 7` e copia `velocity`/`timbreParam`, spareggio verso il basso a `diff == 6`, alzata `+12` quando `targetMidi == corpoUpper`, rifiuto a `committedHorizonFrame > barStart`, e nota documentata sul motivo per cui il ramo difensivo `music_planner.cpp:2275-2277` — già `:2272-2274` prima dell'inserimento di `DIF-M32E-07` — non è raggiungibile da `planPhrase` perché `generateCandidates` clampa `offStep <= steps`).
   - `Obs-G4 2 / Obs-G4 3`: aggiunto check dello slot `Vettore` in `planner.voiceTracker().slots()` dopo `planPhrase(p9On)` (`test_m3_level_form.cpp`) e precisato in `ADR-0011` §2 `P-12` che il flag opt-in supera la dicitura «usando `MusicPlanner::planPhrase` invariato» di `MU §1.4` (`docs/M3_0_Music_Decisions_Proposal.md:105`) limitatamente a questo campo spento per difetto, citando `finalBarTonicResolved` / `finalBarTonicRejected`.

## 3. Evidenze di build, test e CACP (verificate da `verifier-2`, Giro 5, 2026-12-16)

- **Build pulita & suite completa Release:**
  - Comando: `.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors`
  - Esito: `0` warning (`/W4 /WX`), exit code `0`.
  - CTest (`x64-release-headless`): **`405/405`** test passati (`100%`, `51.98 s`), inclusi `#90 DIF-M32E-07 & DIF-M32E-08` (`0.03 s`), `#184 NT-13 100 seeds` (`51.95 s`), `#185 NT-13 1536 profili` (`1.28 s`), `#186 NT-13 seed 100 WAV+manifest` (`0.64 s`), `#129 Golden M2` (`0.03 s`).
- **Build pulita & suite completa Debug:**
  - Comando: `.\scripts\build.ps1 -Config Debug -Test -Headless -WarningsAsErrors`
  - Esito: `0` warning (`/W4 /WX`), exit code `0`.
  - CTest (`x64-debug-headless`): **`405/405`** test passati (`100%`, `532.12 s`), inclusi `#90` (`0.03 s`), `#184` (`525.12 s`), `#185` (`13.83 s`), `#186` (`7.19 s`).
- **Suite mirata Release `[music_planner]`:**
  - Comando: `.\build\x64-release\tests\cymatica_tests.exe "[music_planner]" -d yes`
  - Esito: **`58/58`** test case passati (**`1,768,610`** asserzioni).
  - Tempi M3.2e & golden M2 misurati in Release:
    - `NT-13` 100 seed (`100..199`, `[slow]`): `47.553 s`
    - `NT-13` 1 536 profili (`0..1535`, `[slow]`): `0.978 s` (`1536/1536` impronte distinte, `totalRule2Steals == 0`, `boundaryCorpoRule2Steals == 0`, `fallbackPhraseCount == 0`, `maxVettoreMidi <= 86`, ultima nota Vettore in battuta 3 della triade / `rootDegree` per `!useAuthoredT3` `>= 3` battiti, `finalBarTonicResolved == (i == 9 && !useAuthoredT3)`, `!finalBarTonicRejected`)
    - `NT-13` seed 100 WAV+manifest (`[slow]`): `0.499 s`
    - `Option 1` (seed `102`, `[music_planner]`): `0.002 s`
    - `DIF-M32E-07 & DIF-M32E-08` (4 sezioni, `[music_planner]`): `0.000 s`
    - Golden M2 invariati (`fixture-m2-4-v1` `0.005 s`).
- **Artefatto CACP seed `100`:**
  - WAV: `artifacts/cacp/level_form_m3_seed_100.wav` (SHA-256 `c2ad8c65574e14879e7d4a761859c991129521ad976311c13a3bb30892d966f2`, invariato perché il seed `100` usa `AuthoredT3`)
  - Manifest: `artifacts/cacp/level_form_m3_seed_100_manifest.json` (`verdict: "PASS"`, `profile.index = 1436`, `duration_seconds = 69.23633333333333`, `max_vettore_midi = 81`, `boundary_corpo_steals = 0`, `dropped_frames = 0`, `backpressure_drops = 0`, `deferred_scheduled_events = 0`, `dropped_scheduled_events = 0`, `clipped_samples = 0`, `peak_dbfs = -4.3672`, `tempo_ack_a = Applied @ 0 epoch 2`, `tempo_ack_b = Applied @ 1047272 epoch 3`, `tempo_ack_a_prime = Applied @ 2276072 epoch 4`, `stop_ack = Applied @ 3323344 epoch 5`).

## 4. Stato delle Note Tecniche (M3.2e)

| ID | Parte di M3.2e | Esito in M3.2e | Residuo per altre piste |
|---|---|---|---|
| **NT-13** | Struttura 10 frasi/40 battute, `1536/1536` impronte distinte, `0` furti Corpo ai confini e `totalRule2Steals == 0`, `Vettore <= 86`, chiusura sulla tonica nella battuta finale (frase `9`, `!useAuthoredT3`), 100 seed (`100..199`) in `[60, 90] s` con `SetTempoMap` `Applied`, golden M2 invariati, WAV+manifest CACP seed 100 | **fatta** (2026-12-16): `tests/unit/test_m3_level_form.cpp` e due ascolti ciechi ([primo](../research/M3_2e_Listening_Results.md), [secondo](../research/M3_2e_Listening2_Results.md)) | Riascoltare in M3.5 il salto d'ottava sull'ultima nota (seed `102`) |
| **NT-14** | Isolamento stream (`Vfx`, `Cosmetic`, `AudioHumanization`), `slotChordChanges`, test falsificabile `AuthoredT3` (`ContourInversion` su tutta B, ricetta scartata ignorata), `nextPhraseHasMusicalRest` | **verificata** (`tests/unit/test_m3_music_bridge.cpp`) | Verifica `--mapping` (`beat`/`roles`/`structural`) sul generatore in **M3.3 / M3.4** |
| **NT-16** | Validazione `[40, 300]` BPM e `<= 32` sed./batt., orizzonte a tempo costante (`4/4`, `3/4`, `3/8`, `1/16` con `K_0 = 12` a `300 BPM 1/16`) e lento→veloce (`112->150`, `60->121` BPM) con coda `>= 48 000` frame e zero consegne tardive | **verificata** (`tests/unit/test_m3_planning_horizon.cpp`) | Integrazione nel loop con `PlanScheduler` in **M3.2b / M3.4** |
| **NT-17** | Partizione complementare esatta (`F_now + 9 600` e `F_now + 16 800`), rollback `AudioScheduler::revokeFromFrame` + checkpoint `MusicPlanner` + riallineamento `PhraseMusicContext` su `SetTempoMap` sopravvenuto | **verificata** (`tests/unit/test_m3_planning_horizon.cpp`) | Flag `committedBeforeTempoChange` sui pattern fissati di `PlanScheduler` in **M3.2b / M3.4** |

## 5. Registro revisione Giro 1

- **Difetti (`DIF-M32E-01..05`):**
  - `DIF-M32E-01` (**confermato** e risolto): aggiunto oracolo indipendente delle chiavi §1.5 (`MusicForm` `100..106`, `Harmony`) in `tests/unit/test_m3_music_bridge.cpp`.
  - `DIF-M32E-02` (**confermato** e risolto): aggiunta tabella completa delle 10 frasi §1.4, accordi B (`bHarmony ∈ {0, 1, 2}`) e motivi AURA/base in `tests/unit/test_m3_level_form.cpp`.
  - `DIF-M32E-03` (**confermato** e risolto): aggiunte asserzioni esplicite su tutti gli 11 punti di `PhraseMusicContext` in `tests/unit/test_m3_music_bridge.cpp`.
  - `DIF-M32E-04` (**confermato** e risolto sul registro): `NT-13` aggiornata in §4 a **`parziale (aperta)`**; l'ascolto cieco agente secondo `AGENTS §5.4` aggiornato si esegue dopo l'OK di Claude su codice e test.
  - `DIF-M32E-05` (**confermato** e risolto): introdotti `saturatingAudioCutFrame` / `saturatingPatternCutFrame` in `engine/audio/planning_horizon.h` e test presso `UINT64_MAX` in `tests/unit/test_m3_planning_horizon.cpp`.
- **Osservazioni non bloccanti (`Obs 1..5`):**
  - `Obs 1` (**accolta** e implementata): `initialTransportEpoch` su `planLevelFormM3`, allineato a `2ULL` in `runLevelFormM3Offline` (`{2, 3, 4}` uniformi tra `contexts`, `intents`, `noteOffs` e motore).
  - `Obs 2` (**accolta** e implementata): `fallbackPhraseCount` in `LevelFormM3PlanResult` e vincolo `!tr.fallbackTriggered` per `valid`.
  - `Obs 3` (**accolta** e implementata): aggiunti `tempo_ack_a`, `backpressure_drops`, `deferred_scheduled_events`, `dropped_scheduled_events` in `LevelFormM3ProbeResult` e manifest JSON.
  - `Obs 4` (**accolta** e implementata): estratti `kTwoBarSlotMinSixteenthsPerBar`, `barsPerSlotForSixteenths`, `BarBeatAnchor`, `barBeatAnchor` in `engine/audio/planning_horizon.h`/`.cpp` e riusati in `engine/audio/music_pattern_bridge.cpp`.
  - `Obs 5` (**rinviata al momento dell'integrazione** su `main` secondo `AGENTS §6.3`): per non riscrivere la storia del branch `m3/music` durante la revisione aperta.

## 6. Registro revisione Giro 2

- **Difetti (`DIF-M32E-06`):**
  - `DIF-M32E-06` (**confermato** e risolto in `tests/unit/test_m3_music_bridge.cpp`): aggiunti i due controlli distinti sui rami di `targetTensionMilli` (`0 / 0.45f -> 450` e `300 / 0.70f -> 300`).
- **Osservazioni non bloccanti di Giro 2 (`Obs-G2 1..3`):**
  - `Obs-G2 1` (`|| tr.fallbackTriggered` in `valid`): **scartata con motivo** (nessun profilo cade mai in fallback, `fallbackPhraseCount == 0` su tutti i `1 536` profili verificato nei test; un fallback provocato ad hoc avrebbe costo sproporzionato).
  - `Obs-G2 2` (controllo `deferredScheduledEvents` nella sonda): **accettata così com'è** (il campo è già verificato direttamente dai test su `LevelFormM3ProbeResult` e manifest JSON).
  - `Obs-G2 3` (`schedulerBackpressureDrops` duplicato di `backpressureDrops`): **rinviata all'integrazione / M3.4** (per non toccare `engine/cacp/` durante la chiusura di un difetto solo sui test al Giro 3).

## 7. Registro revisione Giro 3

- **Verdetto:** **OK** (Claude, 2026-12-15, commit `bc78fcf`): `DIF-M32E-06` chiuso, zero difetti aperti su codice e test.
- **Osservazioni non bloccanti di Giro 3 (`Obs-G3 1..2`):**
  - `Obs-G3 1` (rebase su `main` `6ce8c11` con M3.2c integrata e build+test completi dopo il rebase): **rinviata alla chat di coordinamento** per l'unione su `main` (`AGENTS §6.3`).
  - `Obs-G3 2` (rettifica del revisore: gli errori inseriti che sfuggivano al giro 1 erano `22`, non `23`): **presa d'atto** (giudizio invariato).

## 8. NT-13, ascolto cieco: pacchetto pronto (2026-12-15)

- **Chi:** pacchetto preparato dalla chat di coordinamento (Claude), su richiesta del titolare. Chi ha scritto la musica non lo prepara e non lo ascolta.
- **Pre-registrazione:** [documento](../research/M3_2e_Listening_Preregistration.md), SHA-256 (LF) `03d631ea5eec02ea70a1553851e0266f4730e701eea6a413849a07932ac3c934`, scritta prima dell'ascolto.
- **Contenuto:** due brani interi (seed `100` e `102`) e sei coppie brevi, con una coppia identica e un duplicato nascosto. Zip `32923fcb…2985` e chiave in `artifacts/expert_listening` del checkout principale.
- **Sessione 1 (2026-12-15):** valida, controlli superati, forma e ritorni riconosciuti; due «non so» (nota fuori posto nel seed `100`, finale nel seed `102`). Serve la sessione 2. [Risultati](../research/M3_2e_Listening_Results.md).
- **Sessione 2 (2026-12-15):** valida, controlli superati. Il finale del seed `102` manca in entrambe le sessioni: la melodia del generatore non chiude. **NT-13 resta aperta** e l'integrazione è ferma fino alla decisione del titolare sulle opzioni nei risultati. La nota del seed `100` è dubbia (voluta, secondo il piano) e si annota per M3.5.
- **Decisione post-ascolto (Opzione 1, 2026-12-15):** il titolare ha scelto l'Opzione 1 (risoluzione alla tonica nella battuta finale della frase `9` con `MelodySource::Generator`, [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 `P-12`); implementata al Giro 4 e completata con i fix di Giro 5 (`58/58` `[music_planner]`, `405/405` Release e Debug); il riascolto cieco di verifica è preparato dalla chat di coordinamento.

## 9. Registro revisione Giro 4

- **Difetti (`DIF-M32E-07..08`):**
  - `DIF-M32E-07` (**confermato** e risolto): aggiunti `PhraseDecisionTrace::finalBarTonicResolved` e `finalBarTonicRejected` in `engine/audio/music_planner.h:504-506`, popolati in `MusicPlanner::planPhrase` (`engine/audio/music_planner.cpp:1885-1896`), controllati in `planLevelFormM3` (`engine/audio/level_form_m3.cpp:358`) e verificati in `tests/unit/test_m3_level_form.cpp` (seed `102`, `1 536` profili e caso di rifiuto).
  - `DIF-M32E-08` (**confermato** e risolto): aggiunto `TEST_CASE("DIF-M32E-07 & DIF-M32E-08: ...")` in `tests/unit/test_m3_level_form.cpp` a copertura dei rami di `applyFinalBarTonicResolution` (`diff >= 7` verso l'alto + `velocity`/`timbreParam`, `diff == 6` spareggio verso il basso, `targetMidi == corpoUpper` con salto `+12`, rifiuto per `committedHorizonFrame > barStart`). Il ramo difensivo di troncamento durata a `music_planner.cpp:2275-2277` (riferito come `:2272-2274` prima dell'aggiunta di `DIF-M32E-07`) non è raggiungibile tramite `planPhrase`, poiché `generateCandidates` (`music_planner.cpp:1389-1391`) clampa sempre `offStep <= steps` e ogni nota `Vettore` in `b < lastBar` termina quindi `<= barStart`.
- **Osservazioni non bloccanti di Giro 4 (`Obs-G4 1..3`):**
  - `Obs-G4 1` (includere nel pacchetto di riascolto cieco anche un finale senza salto d'ottava): **registrata per il riascolto cieco del coordinamento**.
  - `Obs-G4 2` (verifica su `planner.voiceTracker().slots()` dopo `planPhrase(p9On)`): **accolta** con test esplicito in `tests/unit/test_m3_level_form.cpp` (`Option 1`, seed `102`).
  - `Obs-G4 3` (rapporto tra `P-12` e «usando `MusicPlanner::planPhrase` invariato» di `MU §1.4`): **accolta** in [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 `P-12`.

## 10. NT-13, secondo ascolto: pacchetto dei finali pronto (2026-12-16)

- **Revisione:** giro 5 **OK** su `30d981c`, riferito dal titolare alla chat di coordinamento.
- **Pre-registrazione:** [documento](../research/M3_2e_Listening2_Preregistration.md), SHA-256 (LF) `f09f7b62f30389f427a1ce4bbcad325b0ad5c1ca57053c56d6c6db5cbdab831f`, scritta prima dell'ascolto.
- **Contenuto:** brano intero del seed `102`, cinque finali e due coppie, con duplicato, coppia identica e il finale vecchio come controllo negativo. `Obs-G4 1` **accolta**: il seed `104` chiude senza salto d'ottava.
- **Prossimo:** due sessioni nuove a ragionamento medio; la chiave si apre dopo la seconda. NT-13 resta aperta fino all'esito.
- **Esito (2026-12-16):** due sessioni valide, [risultati](../research/M3_2e_Listening2_Results.md). Il finale corretto è «concluso» in entrambe, quello vecchio «interrotto» in entrambe. Sull'ultima nota con il salto d'ottava e sulla coppia identica una sessione ha detto «non so»: per la regola del titolare del 2026-12-16 vale la risposta dell'altra. Il salto si riascolta comunque in M3.5. **Parte d'ascolto di NT-13 chiusa.**

## 11. Riallineamento su `main` (2026-12-16)

- **Rebase** su `6ce8c11` dalla chat di coordinamento; un solo conflitto, l'elenco dei test in `tests/CMakeLists.txt`: tenuti tutti. La modifica della pista è identica a prima. `Obs 5`, `Obs-G3 1`: **chiuse**.
- **Commit citati sopra:** il rebase li riscrive. `bc78fcf` è ora `a7d65b9`, `e14bcd8` è `badeb74`, `b5ae187` è `82538e8`, `30d981c` è `22da43a`. Gli originali restano in locale su `scartato_m3-music-prima-del-rebase`.
- **Prove dopo il rebase**, build da zero con `-WarningsAsErrors`: Release `434/434` (`55,53 s`), Debug `434/434` (`432,88 s`), zero warning. WAV del seed `100` invariato (`c2ad8c65…`).
- **Ancora da destinare all'integrazione:** `Obs-G2 3` (campo `schedulerBackpressureDrops` doppio, M3.4).
