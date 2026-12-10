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

Atteso: build con 0 warning `/W4 /WX`, CTest `400/400`, `[music_planner]` `53/53`, WAV + manifest seed `100` validi in `artifacts/cacp/`.

## Formato della risposta

Cita `file:riga` per ogni affermazione — **anche per ciò che va bene**, dopo aver riletto il file.

```text
VERDETTO: OK | NON OK
Difetti: DIF-M32E-NN | gravità | file:riga | prova | correzione
Verificato (con `file:riga`): ...
Osservazioni non bloccanti
Non verificato
```
