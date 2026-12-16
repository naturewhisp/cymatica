# Revisione: M3.2e, musica, forma del livello e orizzonte di pianificazione

Prompt per il revisore indipendente, Claude (`AGENTS.md` §5.4, §6.2), 2026-12-10. Branch `m3/music`, base `main` (`9cc36ca`): `git diff main...m3/music`.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Non usare i seed `1`, `2` e `3` (salvo verificare che `runLevelFormM3Offline` li rifiuti).
- Non modificare file. Riporta i difetti come `DIF-M32E-NN`, con gravità (`HIGH` / `MED` / `LOW`), `file:riga`, prova e correzione proposta.
- Cita `file:riga` per ogni affermazione — **anche per ciò che va bene**, dopo aver riletto il file.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.
- Le scelte approvate in [ADR-0011](../adr/0011-m3-entry-decisions.md) e [M3_0_Music_Decisions_Proposal.md](../M3_0_Music_Decisions_Proposal.md) non sono in discussione; segnala solo divergenze, bug o contraddizioni.

## Perimetro

Pista M3.2e (`m3/music`), implementazione dietro ai contratti M3.1 di `D-M3-04` e `D-M3-07`:

| Dove | Cosa |
|---|---|
| `engine/audio/music_pattern_bridge.cpp` | `buildPhraseMusicContext`: griglia `145` sedicesimi con `leadSixteenthCount`, `sixteenthOnsetMask`, conteggio basso in `Corpo`, `slotChordChanges`, `AuthoredT3`, `nextPhraseHasMusicalRest` |
| `engine/audio/level_form_m3.h`, `level_form_m3.cpp` | `LevelFormM3_v1`: 10 frasi / 40 battute A–B–A′, biiezione `1 536` profili, `planLevelFormM3` |
| `engine/audio/planning_horizon.h`, `planning_horizon.cpp` | `validateGameplayTempoMap/Clock`, `frameSixteenthsBefore`, `computePhraseSlotMetrics`, `shouldPlanPhrase`, `is*Committed/Revocable`, `commitHorizonActivationEnd`, `tempoMapDispatchLeadFrames` |
| `engine/cacp/level_form_m3_probe.h`, `level_form_m3_probe.cpp` | Scenario CACP offline `runLevelFormM3Offline`, export WAV + manifest JSON RFC 8259 |
| `engine/audio/CMakeLists.txt`, `engine/cacp/CMakeLists.txt`, `tests/CMakeLists.txt` | Registrazione dei soli file di M3.2e |
| `tests/unit/test_m3_music_bridge.cpp`, `test_m3_level_form.cpp`, `test_m3_planning_horizon.cpp` | Test unitari e `[slow]` per `NT-13`, `NT-14` (parte M3.2e), `NT-16` (parte M3.2e), `NT-17` (parte M3.2e) |
| `docs/m3/music.md` | Diario ed evidenze della pista |

## Cosa verificare

1. **Integrità confini M3.1 e file condivisi:**
   - Nessuna modifica a `CMakeLists.txt` radice, `apps/cymatica_game/main.cpp`, `docs/progress.md`, `engine/core/*`, `engine/audio/music_pattern_bridge.h`, `makeFixtureM24V1*` o golden M2.
   - `engine/audio` non dipende da `engine/gameplay`, `engine/generation` o `nlohmann/json`.
   - `planning_horizon.*` usa le costanti/funzioni di `engine/core/sim_time.h` senza duplicare numeri magici.
2. **Fedeltà a `D-M3-04` (`music_pattern_bridge.cpp`, `level_form_m3.*`):**
   - `sixteenthOnsetMask`: bit `k = 1u << k`, bit `0` = downbeat, intervallo semiaperto `[startFrame, endFrame)`, bit `>= sixteenthsPerBar[bar]` sempre `0`, basso contato sia in `Corpo` sia in `slotBassOnsetCount`.
   - `gridSixteenthFrames`: indice `16 == startFrame`, validi `[16 - leadSixteenthCount .. 16 + phraseSixteenthCount]`, zeri fuori intervallo, gestione dei cambi di tempo e ritorno `std::nullopt` su `barCount != 4`, fuori griglia, rate `!= 48000`, `< 40` / `> 300` BPM o `> 32` sedicesimi/battuta.
   - `slotChordChanges`: confronto delle 3 classi d'altezza mod 12 (incluso `thirdChromaticOffset`), ignorando cambi di sola `HarmonicFunction`, e confronto battuta `0` con battuta `3` di `previousPhrase`.
   - `AuthoredT3`: in tutta la sezione B (`sectionIndex == 1`) espone `ContourInversion` e non legge mai `trace.winningTransformKind`, `winningTransformParam`, `winningCandidateId`, `winningMotif`, `baseMotifId`, `lineageReset`.
   - `LevelFormM3_v1`: biiezione `1 536` profili, 4 coppie tempi, 4 tonalità `<= Re4`, `delayCorpoOnsetByOneBeat` su B e A′, `bassCopyPairFrom = 1` alla frase `8`, `0` furti Regola 2 su Corpo ai confini di sezione e `Vettore <= MIDI 86`.
3. **Fedeltà a `D-M3-07` (`planning_horizon.*`):**
   - Rifiuto `< 40` / `> 300` BPM e `> 32` sedicesimi/battuta; nessuna aritmetica con overflow o underflow unsigned (`saturatingAdd` / controlli espliciti).
   - Partizione complementare senza zona grigia (`<` fissato, `>=` revocabile) per audio (`F_now + 16 800`) e pattern (`F_now + 9 600`).
   - Avanzamento su `MusicClock` (`shouldPlanPhrase`) con coda revocabile `>= 48 000` frame oltre gli slot impegnati a tempo costante (`40..300` BPM, `4/4`, `3/4`, `3/8`, `1/16`) e nei salti lento→veloce (`112->150`, `60->121` BPM).
4. **CACP (`level_form_m3_probe.*`) e qualità dei test:**
   - Rifiuto esplicito dei seed `1..3`, comando `SetTempoMap` iniziale a frame `0` per la sezione A coerente con le epoch nello scheduler, zero clip/drop, manifest JSON valido secondo RFC 8259.
   - I test in `test_m3_*.cpp` verificano proprietà falsificabili (non tautologiche), usano `[music_planner]` (e `[slow]` sui lunghi) e non usano i seed `1..3` per test di contenuto.

## Comandi di verifica (per chi esegue su questo worktree)

```powershell
$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
.\build\x64-release\tests\cymatica_tests.exe "[music_planner]" -d yes
```

Atteso: build con 0 warning `/W4 /WX`, CTest `403/403`, `[music_planner]` `56/56`, WAV + manifest seed `100` validi in `artifacts/cacp/`.

## Giro 2 (2026-12-14)

Il giro 1 è terminato **NON OK**; tutti e 5 i difetti (`DIF-M32E-01..05`) sono stati confermati e risolti, le osservazioni `Obs 1..4` sono state accolte e implementate su `m3/music`, e `Obs 5` è stata rinviata al momento dell'integrazione su `main` secondo `AGENTS §6.3` (vedi [`docs/m3/music.md`](music.md) §2, §3, §4, §5).

Cosa ricontrollare su `git diff 3337f2d..m3/music` (e sullo stato finale `git diff main...m3/music`):

1. **`DIF-M32E-04` e `Obs 5` (stato NT-13 e registro revisione in `docs/m3/music.md`):**
   - In `docs/m3/music.md` §4 la riga `NT-13` è segnata **`parziale (aperta)`**, esplicitando la direttiva della Torre di controllo per cui l'ascolto cieco agente (`1` sessione nuova fuori dal repository a ragionamento medio secondo `AGENTS §5.4` aggiornato; seconda solo se problema o «non so»; pre-registrazione, controlli B0 e chiave mai nel repository) segue **dopo l'OK di Claude** su codice e test, sicché NT-13 e M3.2e restano aperte fino al suo esito.
   - In `docs/m3/music.md` §5 sono registrati gli esiti di `DIF-M32E-01..05` e `Obs 1..5`, inclusa `Obs 5` (**rinviata al rebase d'integrazione** su `main` secondo `AGENTS §6.3` per non riscrivere la storia durante la revisione aperta).
2. **`DIF-M32E-05` (saturazione cut frame in `planning_horizon.*` e test):**
   - `engine/audio/planning_horizon.h` include `"unsigned_math.h"`, definisce `saturatingAudioCutFrame` e `saturatingPatternCutFrame` derivandoli solo da `core::audioCutFrame(0)` / `core::patternCutFrame(0)` (`sim_time.h`) senza duplicare costanti, e li usa in `isAudioEventCommitted`, `isPatternCommitted`, `shouldPlanPhrase` e `commitHorizonActivationEnd` (rimosso l'helper duplicato in `planning_horizon.cpp`).
   - `tests/unit/test_m3_planning_horizon.cpp` verifica le soglie di saturazione presso `UINT64_MAX`, la partizione complementare e l'assenza di overflow in `shouldPlanPhrase` / `commitHorizonActivationEnd`.
3. **`Obs 4` (rimozione duplicazione `beatAtBar` e soglia `8`):**
   - `engine/audio/planning_horizon.h`/`.cpp` espongono `kTwoBarSlotMinSixteenthsPerBar`, `barsPerSlotForSixteenths`, `BarBeatAnchor` e `barBeatAnchor(clock, bar)`.
   - `engine/audio/music_pattern_bridge.cpp` include `planning_horizon.h`, rimuove `beatAtBar` e riusa `barBeatAnchor` e `barsPerSlotForSixteenths`.
4. **`Obs 1`, `Obs 2`, `Obs 3` (`level_form_m3.*`, `level_form_m3_probe.*`):**
   - `planLevelFormM3(..., initialTransportEpoch = 1ULL)` propaga `initialTransportEpoch + sectionIndex` sia a `planner.planPhrase(...)` sia a `ctxInput.transportEpoch`; `runLevelFormM3Offline` chiama `planLevelFormM3(..., 2ULL)` e schedula direttamente `intent.transportEpoch` / `off.transportEpoch` (`{2, 3, 4}`).
   - `LevelFormM3PlanResult::fallbackPhraseCount` conta i fallback e `result.valid` richiede `!tr.fallbackTriggered`.
   - `LevelFormM3ProbeResult` e il manifest JSON includono `tempo_ack_a`, `backpressure_drops`, `deferred_scheduled_events`, `dropped_scheduled_events`.
5. **`DIF-M32E-01`, `DIF-M32E-02`, `DIF-M32E-03` (copertura test):**
   - `tests/unit/test_m3_music_bridge.cpp`: oracolo indipendente delle chiavi §1.5 (`MusicForm` `100..106` e `Harmony`) su `{100, 101, 123, 150, 199}` e due policy; asserzioni su tutti gli 11 punti di `PhraseMusicContext` (soglia 8 su `7/16`, `2/4`, `3/8`, `5/8`; `roleMeanVelocityMilli`; `bassMode`; `isFirstPhraseWithTrama`; `targetTensionMilli`; `displacementSixteenths`; `cadenceGoal` / `metricState`; `motifContourSign`; `isPulsoMasked`; tutti gli indici A/A′ di `AuthoredT3`; `FallbackKind::PadSustainOnly` vs `SilentRecovery`).
   - `tests/unit/test_m3_level_form.cpp`: tabella completa 10 frasi §1.4, accordi B per `bHarmony ∈ {0, 1, 2}`, motivi AURA/base, verifiche su `transportEpoch`, `fallbackPhraseCount == 0` sui 1 536 profili, `tempo_ack_a` e contatori scheduler nel manifest.
6. Eventuali nuovi difetti partono da `DIF-M32E-06`.

## Giro 3 (2026-12-14)

Il giro 2 è terminato **NON OK** per l'unico difetto aperto `DIF-M32E-06`, risolto in `tests/unit/test_m3_music_bridge.cpp`, con il registro di Giro 2 in [`docs/m3/music.md`](music.md) §2, §3 e §6.

Cosa ricontrollare su `git diff aa41938..m3/music` (e sullo stato finale `git diff main...m3/music`):

1. **`DIF-M32E-06` (`tests/unit/test_m3_music_bridge.cpp`, blocco `targetTensionMilli`):**
   - Coperti entrambi i rami di `engine/audio/music_pattern_bridge.cpp:381-386`:
     - traccia vuota (`trEmpty.targetTensionMilli == 0`) + `ph.targetTension = 0.45f` → `ctxFallback->targetTensionMilli == 450`;
     - valori discordi (`trDiff.targetTensionMilli = 300`, `ph.targetTension = 0.70f`) → `ctxTraceWins->targetTensionMilli == 300`.
2. **Osservazioni non bloccanti di Giro 2 (`Obs-G2 1..3`) registrate in `docs/m3/music.md` §6:**
   - `Obs-G2 1` (`|| tr.fallbackTriggered` in `valid`): **scartata con motivo** (nessun profilo cade mai in fallback, `fallbackPhraseCount == 0` su tutti i `1 536` profili verificato nei test; un fallback provocato ad hoc avrebbe costo sproporzionato).
   - `Obs-G2 2` (controllo `deferredScheduledEvents` nella sonda): **accettata così com'è** (campo già verificato direttamente dai test su `LevelFormM3ProbeResult` e manifest JSON).
   - `Obs-G2 3` (`schedulerBackpressureDrops` duplicato di `backpressureDrops`): **rinviata all'integrazione / M3.4** (per non toccare `engine/cacp/` durante la chiusura di un difetto solo sui test al Giro 3).
3. **Verifiche di Giro 3 (`docs/m3/music.md` §3):** CTest `403/403` (`53.82 s`), `[music_planner]` `56/56` (`1,729,288` asserzioni), `0` warning `/W4 /WX`, nessun file in `engine/*` modificato dopo `aa41938`.
4. Eventuali nuovi difetti partono da `DIF-M32E-07`.

## Giro 4 (2026-12-15) — Opzione 1 post-ascolto cieco NT-13

Dopo l'OK al Giro 3 (`bc78fcf`), il pacchetto cieco di NT-13 (`e14bcd8`) ha rilevato che la melodia del generatore nella frase `9` del seed `102` non chiudeva; il titolare ha approvato l'Opzione 1 (`resolveFinalBarToTonic`), documentata in [ADR-0011](../adr/0011-m3-entry-decisions.md) §1 e §2 (`P-12`) e in [`docs/m3/music.md`](music.md) §2, §3, §4, §8. Il riascolto cieco di verifica dell'Opzione 1 sarà preparato dalla chat di coordinamento.

Cosa ricontrollare su `git diff e14bcd8..m3/music` (e sullo stato finale `git diff main...m3/music`):

1. **`engine/audio/music_planner.h` e `engine/audio/music_planner.cpp` (`P-12`):**
   - `PhrasePlan::resolveFinalBarToTonic{false}` (riga 289) è opt-in, spento per difetto e indipendente da `CadenceGoal::ModalResolution` da solo (fixture e golden di M2 invariati).
   - `MusicPlanner::planPhrase` (righe 1885–1893) attiva `applyFinalBarTonicResolution` solo nel ramo `else if (phrase.resolveFinalBarToTonic)` dopo `if (phrase.melodySource == MelodySource::AuthoredT3)` (`AuthoredT3` intatto), ricalcolando `simulatedStealsCount` e `winnerTracker` sul candidato risolto.
   - `MusicPlanner::applyFinalBarTonicResolution` (righe 2196–2291) sostituisce `Vettore` nell'ultima battuta (`lastBar`) con una nota lunga `[barStart, endFrame - releaseLeadFrames)` sulla tonica di `chords[lastBar % 4]` all'ottava più vicina con spareggio verso il basso (`diff <= 6`), alzata sopra `corpoUpper` entro `127`, troncando eventuali `Vettore` precedenti oltre `barStart` e validando con `validateHardConstraints`.
2. **`engine/audio/level_form_m3.h` e `engine/audio/level_form_m3.cpp`:**
   - `makeLevelFormM3Phrases` (righe 302–304) imposta `resolveFinalBarToTonic = !norm.useAuthoredT3` sulla sola frase `9`.
   - `LevelFormM3PlanResult::totalRule2Steals` (`.h:103`, `.cpp:351`) registra `planner.voiceTracker().heldVoiceSteals()`.
3. **`tests/unit/test_m3_level_form.cpp` e `docs/adr/0011-m3-entry-decisions.md`:**
   - Verifica tabella su `resolveFinalBarToTonic`, test falsificabile sul seed `102` (`false` vs `true` con `ModalResolution`, + controprova `AuthoredT3` invariata), e controllo sui `1 536` profili (`totalRule2Steals == 0`, `boundaryCorpoRule2Steals == 0`, ultima nota `Vettore` in frase `9` `>= 3` battiti della triade / `rootDegree` per `!useAuthoredT3`).
   - `docs/adr/0011-m3-entry-decisions.md` §1 (`D-M3-04`) e §2 (`P-12`) coerenti con codice e [`docs/m3/music.md`](music.md).
4. **Verifiche di Giro 4 (`docs/m3/music.md` §3):** Release `404/404` (`48.72 s`), Debug `404/404` (`353.51 s`), `[music_planner]` `57/57` (`1,736,301` asserzioni), `0` warning `/W4 /WX` in entrambe.
5. Eventuali nuovi difetti partono da `DIF-M32E-07`.

## Giro 5 (2026-12-16) — `DIF-M32E-07`, `DIF-M32E-08` e `Obs-G4 1..3`

Il giro 4 è terminato **NON OK** con `DIF-M32E-07`, `DIF-M32E-08` e le osservazioni `Obs-G4 1..3`; tutte le correzioni e il registro di Giro 4 sono in [`docs/m3/music.md`](music.md) §2, §3 e §9. Il riascolto cieco di verifica dell'Opzione 1 sarà preparato dalla chat di coordinamento.

Cosa ricontrollare su `git diff b5ae187..m3/music` (e sullo stato finale `git diff main...m3/music`):

1. **`DIF-M32E-07` (tracciamento `finalBarTonicResolved` / `finalBarTonicRejected`):**
   - `engine/audio/music_planner.h:504-506`: `PhraseDecisionTrace::finalBarTonicResolved{false}` e `finalBarTonicRejected{false}`.
   - `engine/audio/music_planner.cpp:1885-1896`: nel ramo `else if (phrase.resolveFinalBarToTonic)`, successo → `trace.finalBarTonicResolved = true;`, rifiuto → `trace.finalBarTonicRejected = true;`.
   - `engine/audio/level_form_m3.cpp:358`: `allPlansOk` fallisce anche quando `tr.finalBarTonicRejected` è `true`.
   - `tests/unit/test_m3_level_form.cpp`: verifica i due flag su `traceOff`, `traceOn`, `traceT3On`, sui `1 536` profili (`i == 9 && !useAuthoredT3`, `!finalBarTonicRejected`), e sul caso di rifiuto a `committedHorizonFrame > barStart`.
2. **`DIF-M32E-08` (copertura di `applyFinalBarTonicResolution` in `tests/unit/test_m3_level_form.cpp`):**
   - Test seed `102`: ricalcolo indipendente di `expectedMidi`, verifica `velocity` e `timbreParam`.
   - Nuovo `TEST_CASE("DIF-M32E-07 & DIF-M32E-08: ...")` (4 sezioni con `vettoreReadsChord = false`, `candidateCount = 4`, `120 BPM 4/4` e `REQUIRE` sulle precondizioni):
     1. `diff >= 7` (`prevMidi == 83` → `lastMidi == 86`, `velocity == 0.63f`, `timbreParam == 0.60f`);
     2. spareggio esatto `diff == 6` (`prevMidi == 80` → `lastMidi == 74`);
     3. `targetMidi == corpoUpper == 69` → `lastMidi == 81` (`69 + 12`);
     4. rifiuto per `committedHorizonFrame = 1ULL > barStart = 0ULL` senza fallback e senza note `Vettore < committedHorizonFrame`.
   - Nota documentata sul motivo per cui la guardia di troncamento durata a `music_planner.cpp:2275-2277` (citata `:2272-2274` prima di `DIF-M32E-07`) non è raggiungibile da `planPhrase`: `generateCandidates` (`music_planner.cpp:1389-1391`) clampa `offStep <= steps`.
3. **`Obs-G4 1..3`:**
   - `Obs-G4 1` registrata in [`docs/m3/music.md`](music.md) §9 per il riascolto cieco del coordinamento (includere anche un finale senza salto d'ottava).
   - `Obs-G4 2`: test esplicito in `tests/unit/test_m3_level_form.cpp` sullo slot attivo di `planner.voiceTracker().slots()` dopo `planPhrase(p9On)`.
   - `Obs-G4 3`: [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 `P-12` chiarisce la deroga puntuale a `MU §1.4` (`docs/M3_0_Music_Decisions_Proposal.md:105`) e cita `finalBarTonicResolved` / `finalBarTonicRejected`.
4. **Verifiche di Giro 5 (`docs/m3/music.md` §3):** Release `405/405` (`51.98 s`), Debug `405/405` (`532.12 s`), `[music_planner]` `58/58` (`1,768,610` asserzioni), `0` warning `/W4 /WX` in entrambe, golden M2 invariati.
5. Eventuali nuovi difetti partono da `DIF-M32E-09`.

## Formato della risposta

Cita `file:riga` per ogni affermazione — **anche per ciò che va bene**, dopo aver riletto il file.

```text
VERDETTO: OK | NON OK
Difetti: DIF-M32E-NN | gravità | file:riga | prova | correzione
Verificato (con `file:riga`): ...
Osservazioni non bloccanti
Non verificato
```
