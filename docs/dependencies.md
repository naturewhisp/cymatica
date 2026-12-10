# CYMATICA — Inventario dipendenze

Documento normativo richiesto da `CYMATICA_Specifica_Agentica_Sviluppo.md` §28.5 e `AGENTS.md` §2.
Ultimo aggiornamento: 2026-12-10 (M3.1: nlohmann/json anche in `cymatica_generation`, raylib anche in `cymatica_graphics`; nessuna nuova dipendenza). Precedente: 2026-11-10 (CONS-01: cattura loopback spostata nel target diagnostico `cymatica_audio_diag`, eccezione registrata nella scheda di miniaudio; nessuna nuova dipendenza). Precedente: 2026-11-09 (censiti gli strumenti offline di ricerca; nessuna nuova dipendenza del prodotto). Precedente: 2026-10-19 (Milestone 2 — M2.4 Inc-1 completato e Gate pre-Inc-2 chiuso: zero nuove dipendenze esterne).

## Riepilogo dipendenze attive

| Nome | Versione | Commit / Tag | Acquisizione | Licenza | Target | Owner interno |
|---|---|---|---|---|---|---|
| **miniaudio** | 0.11.25 | `9634bedb5b5a2ca38c1ee7108a9358a4e233f14d` | Vendored in `third_party/miniaudio/` | Public Domain / MIT No Attribution | `cymatica_audio` | `engine/audio` |
| **raylib** | 6.0 | `dbc56a87da87d973a9c5baa4e7438a9d20121d28` | CMake `FetchContent` (pinned SHA) | Zlib | `cymatica_game`, `cymatica_graphics` | `apps/cymatica_game`, `engine/graphics` |
| **Catch2** | v3.16.0 | `317ac1ed4c0bb6e6b91eafc817e05c488feffcb3` | CMake `FetchContent` (pinned SHA) | BSL-1.0 (Boost) | `cymatica_tests` | Test suite |
| **nlohmann/json** | v3.11.3 | `9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03` | CMake `FetchContent` (pinned SHA) | MIT | `cymatica_replay`, `cymatica_cacp`, `cymatica_generation` | `engine/replay`, `engine/cacp`, `engine/generation` |

---

## Schede dettagliate

### 1. miniaudio
- **Scopo:** Audio device management, mixing a basso livello e playback stream PCM.
- **Repository ufficiale:** `https://github.com/mackron/miniaudio`
- **Provenienza snapshot:** Tag `0.11.25` (commit `9634bedb5b5a2ca38c1ee7108a9358a4e233f14d`).
- **File inclusi nel repository:** `third_party/miniaudio/miniaudio.h`, `third_party/miniaudio/LICENSE`.
- **Integrità SHA-256:**
  - `miniaudio.h`: `AC7AF4DE748B7E26B777F37E01CEE313A308A7296A3EB080E2906B320CC55C89`
  - `LICENSE`: `457F1B500E0ADF6BC059EDDDFA78A2F62012E7C3BB43476C20E0BD23B25BA0EB`
- **Licenza:** Scelta alternativa tra Public Domain (Unlicense) e MIT No Attribution (permissiva, compatibile commerciale e open source).
- **Piattaforme:** Windows (WASAPI), Android (AAudio/OpenSL in futuro).
- **Vincoli architetturali:** Solo il modulo `engine/audio/audio_engine.cpp` include `MINIAUDIO_IMPLEMENTATION`. Nessun altro file o libreria nel binario può aprire il device o includere l'implementazione (spec §28.2).
  - **Unica eccezione, diagnostica (decisione del titolare, 2026-11-10, CONS-01):** `engine/audio_diag/loopback_capture.cpp`, nel target separato `cymatica_audio_diag`, apre un device di sola cattura loopback. Usa le sole dichiarazioni di miniaudio, non l'implementazione. Lo costruisce soltanto `cymatica_game` quando riceve `--device-loopback` dentro `device_probe_v1`; `cymatica_audio` conosce solo l'interfaccia `DeviceLoopbackTap` e non contiene il device. Il test CTest `single_audio_owner` fallisce se un altro file include miniaudio o apre un device: controlla sorgenti e dichiarazioni, non il numero di device aperti durante l'esecuzione. Riconciliata in spec 0.8.4 §28.2 e §32 M0 e in ADR-0001 D-M0-03 (DIF-CONS-R1-01).
- **Rischi:** Gestione device loss/cambio periferica durante la riproduzione; allocazioni nulle nel realtime callback verificate per contratto.

### 2. raylib
- **Scopo:** Creazione finestra, input management, contesto OpenGL 3.3 e compilazione shader GLSL.
- **Repository ufficiale:** `https://github.com/raysan5/raylib`
- **Provenienza snapshot:** Tag `6.0` (commit `dbc56a87da87d973a9c5baa4e7438a9d20121d28`).
- **Modalità acquisizione:** `FetchContent` di CMake con SHA di commit congelato.
- **Licenza:** Zlib (permissiva).
- **Piattaforme:** Desktop (Windows GLFW), Web (futuro), Android (futuro).
- **Configurazione obbligatoria (ADR-0001):**
  - `CUSTOMIZE_BUILD=ON`
  - `SUPPORT_MODULE_RAUDIO=OFF` (disabilita il backend audio interno di raylib per evitare duplicazioni del device audio)
  - `BUILD_EXAMPLES=OFF`
  - `BUILD_SHARED_LIBS=OFF`
- **Rischi:** Dipendenza da CMake ≥ 3.25 imposta da raylib 6.0; VSync non garantito su ogni display/driver, gestire loop con delta time.

### 3. Catch2
- **Scopo:** Framework per unit test, property-like test e micro-benchmark.
- **Repository ufficiale:** `https://github.com/catchorg/Catch2`
- **Provenienza snapshot:** Tag `v3.16.0` (commit `317ac1ed4c0bb6e6b91eafc817e05c488feffcb3`).
- **Modalità acquisizione:** `FetchContent` di CMake con SHA di commit congelato.
- **Licenza:** Boost Software License 1.0 (BSL-1.0, altamente permissiva).
- **Piattaforme:** Tutte.
- **Integrazione:** Registrazione automatica dei test tramite `catch_discover_tests` e runner CTest.
- **Rischi:** Tempo di compilazione iniziale leggermente maggiore rispetto a doctest header-only; mitigato dall'uso di Ninja e caching.

### 4. nlohmann/json
- **Scopo:** Serializzazione e deserializzazione JSON di `RunRecord`, configurazioni e trace di replay.
- **Repository ufficiale:** `https://github.com/nlohmann/json`
- **Provenienza snapshot:** Tag `v3.11.3` (commit `9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03`).
- **Modalità acquisizione:** `FetchContent` di CMake con SHA di commit congelato e `GIT_SHALLOW FALSE`.
- **Licenza:** MIT (permissiva, compatibile commerciale e open source).
- **Piattaforme:** Tutte (C++ standard).
- **Target CMake:** `nlohmann_json::nlohmann_json`.
- **Vincoli architetturali:** Confinata ai target `cymatica_replay`, `cymatica_generation` (catalogo dei pattern, D-M3-03) e `cymatica_cacp` (dal 2026-10-29, Inc-5 fase 5d: verità sigillata, pacchetto di valutazione e checker di `evaluation_result_v0`, ADR-0006 D-M2-15) e ai relativi test. Stessa versione e stesso SHA, nessuna nuova dipendenza. `engine/core` e `engine/audio` restano indipendenti da JSON (ADR-0002).
- **Configurazione CMake:** `JSON_BuildTests=OFF`, `JSON_Install=OFF`.

---

## Strumenti offline di ricerca (fuori dalla build)

Non sono dipendenze del prodotto: nessun target CMake li usa, la CI non li esegue e il gioco non li richiede.

| Strumento | Uso | Dove | Stato |
|---|---|---|---|
| Python 3 (libreria standard) | Script di misura, riassunto delle serie su device e loro controlli negativi | `docs/research/experiments/` | Versione non fissata; l'ultima esecuzione registrata è con Python 3.14 (2026-11-09) |
| numpy | Analisi del loopback, simulazioni e `expert_analysis.py` | `docs/research/experiments/` | Versione non fissata (2.4 il 2026-11-09); licenza BSD-3-Clause; installazione a cura di chi esegue lo script |
| Ambiente oracolo `tools/pyenv` (Python 3.12.10; numpy 2.2.6, scipy 1.15.3, mir_eval 0.8.2, decorator 5.3.1; MoSQITo 1.2.1, pyuff 2.5.8, matplotlib 3.10.3 con contourpy, cycler, fonttools, kiwisolver, packaging, pillow, pyparsing, python-dateutil, tzdata) | Oracoli e strumenti offline dei pacchetti di misura: mir_eval (pacchetto 1), gammatone di scipy (3), loudness ISO 532-1 di MoSQITo (4), oracolo numpy (5). Licenze dai metadati dei pacchetti installati (2026-11-17): MoSQITo Apache-2.0, pyuff MIT, matplotlib licenza matplotlib (tipo PSF), contourpy BSD-3-Clause, cycler BSD, fonttools MIT, kiwisolver BSD, packaging Apache-2.0 o BSD-2-Clause, pillow MIT-CMU, pyparsing MIT, python-dateutil BSD-3-Clause, tzdata Apache-2.0 | `tools/pyenv/` (venv e wheel ignorati da git) | **Versioni fissate con hash** in `tools/pyenv/requirements-oracle.txt`; wheel scaricati da PyPI il 2026-11-17 in una cartella isolata, installati senza rete con `--require-hashes`. Licenze: numpy BSD-3-Clause, scipy BSD-3-Clause, mir_eval MIT, decorator BSD-2-Clause. Approvato dal titolare il 2026-11-17 (dossier delle lacune di misura) |
| `glitchcal.cpp` | Programma di prova in WASAPI puro (R-M25-8) | `docs/research/experiments/m25_glitch_calibration/` | Non compilato dal progetto; usa solo API di Windows |
| FFmpeg di sistema (`C:\Program Files\ffmpeg`, build `2026-02-09-git-9bfa1635ae-essentials_build`) | Solo decodifica una tantum degli MP3 ricevuti dall'esperto in WAV, fuori dal repository, per l'[analisi della sua produzione](research/M2_5_Expert_Production_Analysis_Results.md) | Nessuna: non è chiamato da build, test o script versionati | **Non è una dipendenza di CYMATICA** e resta vietato nel progetto (AGENTS §2). Uso approvato dal titolare il 2026-11-20 solo per questo scopo («per questo scopo è consentito»). Installato dal titolare, non dall'agente; licenza LGPL/GPL della build essentials |

Un risultato di questi strumenti che diventi un gate richiede prima versioni fissate e una decisione registrata (AGENTS §2).

---

## Dipendenze future esplicitamente escluse in M1 e M2.4
Come da `AGENTS.md` §2, Spec §19.4 e `ADR-0004` (`AUD-D-01`, `AUD-D-04`):
- Nessun runtime ONNX, FFmpeg o modelli ML.
- Nessun motore fisico esterno.
- Nessun parser JSON artigianale (scelta deliberata in M1: `nlohmann/json`).
- Nessun host plugin audio obbligatorio (CLAP/VST3/Surge XT) e nessuna libreria DSP esterna (DaisySP/Airwindows) per Inc-1 e Inc-2: la sintesi dei 4 ruoli e il `MasterLimiter` zero-latency in Inc-2 utilizzano C++20 nativo puro autocontenuto in `engine/audio/`.
