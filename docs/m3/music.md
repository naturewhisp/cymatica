# Pista M3.2e — Musica e orizzonte di pianificazione (`m3/music`)

- **Data:** 2026-12-10
- **Branch / base:** `m3/music` su `main` (`9cc36ca`)
- **Riferimenti normativi:** [ADR-0011](../adr/0011-m3-entry-decisions.md) (`D-M3-04`, `D-M3-07`, `D-M3-08`), [M3_0_Music_Decisions_Proposal.md](../M3_0_Music_Decisions_Proposal.md) (§1.2, §1.4, §1.5, §2.1–§2.4, §3), [M3_Entry_Proposal.md](../M3_Entry_Proposal.md) (§3.2, §5.2).
- **Stato:** implementazione e verifica locale completate (`400/400` CTest Release headless, `53/53` `[music_planner]`, 0 warning `/W4 /WX`); pronta per revisione incrociata (Claude) prima della PR verso `main`.

## 1. Perimetro e file toccati

- **Nuovi sorgenti audio (`engine/audio/`):**
  - `music_pattern_bridge.cpp`: implementazione di `buildPhraseMusicContext` (`D-M3-04`).
  - `level_form_m3.h`, `level_form_m3.cpp`: parametrizzazione chiusa a `1 536` profili di `LevelFormM3_v1` (10 frasi, 40 battute `4/4`, `3 + 4 + 3` A–B–A′, `planLevelFormM3`).
  - `planning_horizon.h`, `planning_horizon.cpp`: validazione clock/metri gameplay (`[40, 300]` BPM, `<= 32` sedicesimi/battuta), orizzonti `shouldPlanPhrase` / `commitHorizonActivationEnd` / `tempoMapDispatchLeadFrames` e partizioni complementari commit/revoke (`D-M3-07`), usando esclusivamente le costanti/funzioni di `engine/core/sim_time.h`.
- **Nuovo scenario CACP offline (`engine/cacp/`):**
  - `level_form_m3_probe.h`, `level_form_m3_probe.cpp`: `runLevelFormM3Offline` (rifiuto esplicito dei seed `1..3`, comando `SetTempoMap` iniziale della sezione A a frame `0` prima di `Start` con epoch nello scheduler `intent.transportEpoch + 1ULL`, export WAV stereo 16-bit e manifest JSON RFC 8259 tramite `nlohmann::json`).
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

## 3. Evidenze di build, test e CACP (verificate da `verifier`, 2026-12-10)

- **Build pulita & suite completa:**
  - Comando: `.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors`
  - Esito: `0` warning (`/W4 /WX`), exit code `0`.
  - CTest (`x64-release-headless`): **`400/400`** test passati (`0` falliti, `72.54 s`). Golden M2 invariati (`fixture-m2-4-v1` `0.009 s`, `A->B probe` `0.000 s`, `fixture_probe_v1` `2.199 s`, `planner_probe_v1` `0.140 s`).
- **Suite mirata `[music_planner]`:**
  - Comando: `.\build\x64-release\tests\cymatica_tests.exe "[music_planner]" -d yes`
  - Esito: **`53/53`** test case passati (`1,724,432` asserzioni).
  - Tempi M3.2e misurati:
    - `NT-13` 100 seed (`100..199`, `[slow]`): `118.964 s`
    - `NT-13` 1 536 profili (`0..1535`, `[slow]`): `1.382 s` (`1536/1536` impronte distinte, `0` furti Corpo ai confini, `maxVettoreMidi <= 86`)
    - `NT-13` seed 100 WAV+manifest (`[slow]`): `0.693 s`
    - `NT-16` slow→fast (`112->150`, `60->121` su metri `>= 6` sed./batt.): `0.736 s`
    - `NT-16` constant-tempo (`40..300` BPM su `4/4`, `3/4`, `3/8`, `1/16`, `K_0 == 12` a `300 BPM 1/16`): `0.575 s`
    - `LevelFormM3_v1` structure & bijection: `0.013 s`
    - `NT-14` (isolamento stream, `slotChordChanges`, `AuthoredT3` falsificabile, `nextPhraseHasMusicalRest`): `0.005 s`
    - `LevelFormM3_v1` determinism (seed 100): `0.002 s`
    - `NT-16` validation, `NT-17` boundaries, `NT-17` rollback & realignment, reserved seeds `1..3` + JSON, `sixteenthOnsetMask`, grid/nullopt: `0.000 s` ciascuno.
- **Artefatto CACP seed `100`:**
  - WAV: `artifacts/cacp/level_form_m3_seed_100.wav` (SHA-256 `c2ad8c65574e14879e7d4a761859c991129521ad976311c13a3bb30892d966f2`)
  - Manifest: `artifacts/cacp/level_form_m3_seed_100_manifest.json` (`verdict: "PASS"`, `profile.index = 1436`, `duration_seconds = 69.23633333333333`, `max_vettore_midi = 81`, `boundary_corpo_steals = 0`, `dropped_frames = 0`, `clipped_samples = 0`, `peak_dbfs = -4.3672285079956055`, `tempo_ack_b = Applied @ 1047272 epoch 3`, `tempo_ack_a_prime = Applied @ 2276072 epoch 4`, `stop_ack = Applied @ 3323344 epoch 5`).
  - Ispezione multimodale (`verifier` su `audio/wav` via `read_file`): forma A–B–A′ nitida, transizioni e chiusura pulite senza click né clipping udibile.

## 4. Stato delle Note Tecniche (M3.2e)

| ID | Parte di M3.2e | Esito in M3.2e | Residuo per altre piste |
|---|---|---|---|
| **NT-13** | Struttura 10 frasi/40 battute, `1536/1536` impronte distinte, `0` furti Corpo ai confini, `Vettore <= 86`, 100 seed (`100..199`) in `[60, 90] s` con `SetTempoMap` `Applied`, golden M2 invariati, WAV+manifest CACP seed 100 | **verificata** (`tests/unit/test_m3_level_form.cpp`) | Ascolto cieco agente secondo `D-M2-55` / `AGENTS §5.4` fuori dal repository (aperto per sessione cieca dedicata) |
| **NT-14** | Isolamento stream (`Vfx`, `Cosmetic`, `AudioHumanization`), `slotChordChanges`, test falsificabile `AuthoredT3` (`ContourInversion` su tutta B, ricetta scartata ignorata), `nextPhraseHasMusicalRest` | **verificata** (`tests/unit/test_m3_music_bridge.cpp`) | Verifica `--mapping` (`beat`/`roles`/`structural`) sul generatore in **M3.3 / M3.4** |
| **NT-16** | Validazione `[40, 300]` BPM e `<= 32` sed./batt., orizzonte a tempo costante (`4/4`, `3/4`, `3/8`, `1/16` con `K_0 = 12` a `300 BPM 1/16`) e lento→veloce (`112->150`, `60->121` BPM) con coda `>= 48 000` frame e zero consegne tardive | **verificata** (`tests/unit/test_m3_planning_horizon.cpp`) | Integrazione nel loop con `PlanScheduler` in **M3.2b / M3.4** |
| **NT-17** | Partizione complementare esatta (`F_now + 9 600` e `F_now + 16 800`), rollback `AudioScheduler::revokeFromFrame` + checkpoint `MusicPlanner` + riallineamento `PhraseMusicContext` su `SetTempoMap` sopravvenuto | **verificata** (`tests/unit/test_m3_planning_horizon.cpp`) | Flag `committedBeforeTempoChange` sui pattern fissati di `PlanScheduler` in **M3.2b / M3.4** |
