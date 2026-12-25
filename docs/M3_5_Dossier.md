# M3.5 — Dossier dei criteri

- **Stato, 2026-12-25:** dopo il passo 1 del [piano](M3_5_Gate_Plan.md). **M3 non è chiusa:** mancano le prove segnate «non eseguito».
- **Codice provato:** `f8a7ceb`, base di `m3/gate`. Il branch aggiunge solo documenti e un programma di misura fuori dalla build del gioco.
- **Regola:** «Claude, M3.5» è ciò che ho eseguito io adesso. I risultati di altri, o di fasi precedenti, hanno la loro fonte e non contano come nuova verifica.

## 1. Comandi eseguiti in M3.5

| | Comando | Esito | Dove |
|---|---|---|---|
| E1 | Release da zero, headless, avvisi come errori | **534 test su 534**, nessun avviso | `build/gate_release_headless.log` in `m3-core`, non versionato |
| E2 | test `[gpu]`, Release | **20 su 20** | eseguiti in questa sessione, uscita non salvata |
| E3 | `play_v1` seed 100; `jukebox_v1` seed 100, 102, 103 | PASS, `complete` vero, `missing_ticks` vuoto, 0 eventi persi o rinviati | pacchetto, [gate.md](m3/gate.md) §2 |
| E4 | `escape_routes` seed 100–109, prove e rifiuti | [gate.md](m3/gate.md) §1 | `artifacts/escape_routes/`, non versionato |
| E5 | misure sui WAV, immagini guardate | [gate.md](m3/gate.md) §3 e §4 | pacchetto |

## 2. Criteri di accettazione

| Criterio | Prova, `f8a7ceb` | Esito |
|---|---|---|
| Catalogo validato al caricamento | E1: `test_pattern_catalog.cpp`, 9 casi: catalogo vero, una regola rotta alla volta, tutto o niente, impronta | **passato** |
| Pattern deterministici per chiave | E1: `test_pattern_families.cpp` (1000 seed per famiglia), `test_candidate_generator.cpp` (100 livelli, chiavi distinte), `test_level_session.cpp` (pianificato in corsa uguale a pianificato intero, 100 seed) | **passato** |
| Nessun pericolo senza preavviso | E1: `test_m3_contracts.cpp` (non si può costruire), `test_plan_scheduler.cpp` (NT-04, NT-19). E3: 169 minacce, tutte con almeno 0,6 s di preavviso e immagine nei due tick | **passato** nei test e nelle immagini; lettura di Gemini **non eseguita** |
| Budget delle entità rispettato | E1: `test_plan_scheduler.cpp`, `test_hazard_pool.cpp`, `test_pattern_families.cpp` (D-M3-06), `test_candidate_generator.cpp` (NT-26, 256 e 64) | **passato** |
| Livello di 60–90 s giocabile con policy fissa | Durata: 69,24–80,53 s sui seed 100–109 (E4). Percorso a piedi senza colpi: dieci su dieci (E4). Prova del titolare, soglie di D-M3-10: **non eseguita** | **aperto** |
| AC-AO-03 | §4 | **passato** nei test e nelle immagini; controllo di Gemini **non eseguito** |
| Tavola delle invarianti visive anche sui segnaposto | E1: `test_visual_scene.cpp` (NT-08). E2: `test_arena_renderer.cpp` (NT-07, 08, 09, 10). E5: segni distinti; tre osservazioni, nessuna blocca | **passato** nei test e nelle immagini; lettura di Gemini **non eseguita** |
| Deliverable della specifica | §3 | **presenti tutti** |
| Quattro configurazioni di AGENTS §5.1.1 e `[gpu]` | §5 | **aperto** |

## 3. Deliverable della specifica (§32, Milestone 3)

I test girano in E1; quelli `[gpu]` in E2.

| Deliverable | File | Test |
|---|---|---|
| Pattern schema | `engine/generation/pattern_definition.h`, `pattern_catalog.*`; `data/patterns/`, 10 file | `test_pattern_catalog.cpp` |
| Registry nativo | `engine/generation/pattern_registry.h` | «Every generator name is registered, and no other» |
| Almeno cinque famiglie | `engine/generation/pattern_families.cpp`: cinque, due pattern ciascuna | `test_pattern_families.cpp`; tutte e cinque nelle immagini |
| Transform chain | `engine/generation/pattern_emitter.*` | rotazione, specchio, scala e spostamento in `test_pattern_families.cpp` |
| Candidate generator | `engine/generation/candidate_generator.*`, `level_validator.*` | `test_candidate_generator.cpp` |
| Plan/event scheduler | `engine/gameplay/plan_scheduler.*` | `test_plan_scheduler.cpp` |
| Bullet/barrier pools | `engine/gameplay/hazard_pool.*` | `test_hazard_pool.cpp` |
| Telegraph primitives | `engine/graphics/scene.*`, `arena_renderer.*` | `test_visual_scene.cpp`, `test_arena_renderer.cpp` |
| Debug view | `engine/graphics/arena_renderer.*` | «Debug colours appear in the debug view and never in the player view»; quattro immagini guardate |
| Tavola delle invarianti visive | `engine/graphics/visual_invariants.h`, `visual_palette.*` | NT-07..10 |

## 4. AC-AO-03

| Parte | Prova | Esito |
|---|---|---|
| Press/release e confini di tick | E1: `test_player_commands.cpp` (tastiera e agente, stesso stato a ogni tick; ordine e rifiuti dei lotti), `test_level_play.cpp` (tastiera, agente e file, livello intero) | passato |
| Ciclo preavviso/accensione nella sequenza | E3: immagini nei tick esatti di preavviso, accensione e fine; otto fogli guardati | passato |
| Buchi, scarto e interpolazione dichiarati | E3: `missing_ticks` vuoto, `logical_skew_frames` 0, `interpolation` per ogni immagine. `screen_to_speaker_delay` è dichiarato **`not_measured`** | passato, col ritardo reale non misurato |
| Immagini, suono e manifest insieme | E5: energia degli acuti alle ondate +5,7 e +5,1 dB, 0 dB in momenti a caso. Ascolto: **non eseguito** | misurato, non ascoltato |

## 5. Configurazioni

Le verifiche che chiudono M3 si fanno al passo 6, su `main`, sul commit definitivo.

| Configurazione | Claude, M3.5, `f8a7ceb` | Finale su `main` | Risultati precedenti, di altri o di altre fasi |
|---|---|---|---|
| Release da zero, headless | 534 su 534 | non eseguito | [game.md](m3/game.md) §3 |
| Debug da zero, headless | **non eseguito** | non eseguito | [game.md](m3/game.md) §3 |
| `[gpu]` (NT-12) | 20 su 20 | non eseguito | [game.md](m3/game.md) §3 |
| `device` | **non eseguito** | non eseguito | [game.md](m3/game.md) §3: `device` e `perf` insieme, 11 su 11 |
| `perf` | **non eseguito** come gruppo | non eseguito | come sopra |
| Avvio con finestra, `-SmokeSeconds 4` | **non eseguito** | non eseguito | |
| CI Windows | su `f8a7ceb` è verde (corsa 51775180680): l'ha eseguita GitHub | non eseguito | |
| CI completa, avviata a mano | **non eseguito** | non eseguito | l'ultima automatica riguarda `bc9c14e` |

## 6. Prova D-M3-10

**Non eseguita.** Il file dice `"open": false` e i seed 1, 2 e 3 sono rifiutati da gioco, catture e `escape_routes`.

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| Soglie di D-M3-10 | non eseguito | non eseguito | non eseguito |
| Percorso intero senza dash e senza colpi (G-5) | non eseguito | non eseguito | non eseguito |
| Momenti segnalati, ricontrollati col dash pronto | non eseguito | non eseguito | non eseguito |
| Tempi di reazione, solo informativi | non eseguito | non eseguito | non eseguito |

## 7. Note e osservazioni

| | Stato dopo il passo 1 |
|---|---|
| NT-12, `[gpu]` sul commit finale | aperta: 20 su 20 su `f8a7ceb`, da rifare alla fine |
| NT-27, ultima nota del seed 102 | aperta: il WAV è nel pacchetto; decide l'ascolto del titolare |
| NT-36, programma delle vie d'uscita | pronto e versionato. Manca la prova a seed aperti, passo 4 |
| NT-37, chiarimento su «senza uscita» | aperta: revisione finale |
| SEM-48, aperture spesso uguali | domanda informativa al titolare |
| Nota dubbia del seed 100 (L4) | nel pacchetto c'è il brano; nessuna domanda la nomina |
| Chiusura del seed 102 anche col dash pronto | vera, minuscola, caso di prova per M4: [game.md](m3/game.md) §3.5, SEM-02. Dice che una chiusura simile può esistere anche nei livelli della prova: si controlla al passo 4 |
| Scala di difficoltà e tempo di reazione | proposta per M4: [nota](research/M3_5_Reaction_Time.md), S-M3-08, SEM-57 |

## 8. Non eseguito, in breve

1. Prova del titolare: finale del seed 102, tre livelli, scheda.
2. Ascolto e lettura delle immagini di Gemini sul pacchetto.
3. Vie d'uscita sui livelli 1, 2 e 3; che il programma li accetti a prova aperta.
4. Debug, `device`, `perf` e avvio con finestra; CI completa a mano.
5. Le due revisioni finali, e tutte le verifiche finali su `main`.
6. Ritardo reale fra schermo e altoparlanti, e fra comando e schermo.
7. Un vero tempo di reazione del titolare: dalle partite non si ricava.
