# M3.2a, giocatore senza grafica e comandi: appunti della pista

- **Branch:** `m3/player`, base `11e6b7a` (`main`). **Autore:** Gemini.
- **Fonti:** [player_contract_m1.md](../player_contract_m1.md) §2–§6; [M3_0_Decisions_Proposal.md](../M3_0_Decisions_Proposal.md) §1.1, §1.3; [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 (`P-04..P-09`); [M3_Entry_Proposal.md](../M3_Entry_Proposal.md) §3.2 (`NT-02`, `NT-03`, `NT-22`, `NT-23`).
- **Stato:** implementazione, test e benchmark completi; pronto per la revisione incrociata (`M3.2a_Review_Prompt.md`). Nessun valore qui è `validated`.

## 1. Perimetro e file toccati

| File | Stato | Cosa fa |
|---|---|---|
| `engine/gameplay/player.cpp` | nuovo | Implementa `stepPlayer` e `touchesPlayer` (`player.h`), zero allocazioni |
| `engine/gameplay/CMakeLists.txt` | modificato | Aggiunge `player.cpp` a `cymatica_gameplay` |
| `engine/core/input_dispatcher.h`, `.cpp` | modificato | Aggiunge soli membri privati per `MoveX`, `MoveY`, `Dash`, lasciando intatti `ToneShift` e tutte le firme pubbliche |
| `engine/core/input_frame.h`, `.cpp` | nuovo | Campionamento fisico per frame: tastiera, zona morta radiale levetta (`0,20..0,95`), coda tasti letta in un solo punto |
| `engine/core/player_command_stream.h`, `.cpp` | nuovo | Sessioni di input, ordine `sessione → comando`, batch agente tutto-o-niente (`BatchRejection`), `InputTrace` (`input_trace_v1`) |
| `engine/core/CMakeLists.txt` | modificato | Aggiunge `input_frame.*` e `player_command_stream.*` a `cymatica_core` |
| `tests/unit/test_player.cpp` | nuovo | Test `[gameplay]` e benchmark `[gameplay][perf]` (minacce costruite a mano, seed da 100 in su) |
| `tests/unit/test_player_commands.cpp` | nuovo | Test `[gameplay][input]` (coda unica, pausa+dash, batch, parità `AC-AO-03`, `input_trace_v1`) |
| `tests/CMakeLists.txt` | modificato | Aggiunge `unit/test_player.cpp` e `unit/test_player_commands.cpp` |

**Contratti e file condivisi:** nessun header di M3.1 ha cambiato interfaccia (`player.h`, `player_profile.h`, `wall.h`, `player_command.h`, `input_action.h` intatti; `input_dispatcher.h` ha soli nuovi membri privati). Non sono stati toccati `CMakeLists.txt` della radice, `apps/cymatica_game/main.cpp`, `docs/progress.md`, `hazard_pool*`, `plan_scheduler*`, `hazard_pool_fake.cpp`.

## 2. Scivolamento (`stepPlayer`)

- **Camminata:** velocità massima `2,0 u/tick` normalizzando `(moveX, moveY)` per `max(127, hypot(moveX, moveY))`, nessuna inerzia.
- **Scivolamento a iterazioni fisse:** `kMaxSlideIterations = 4` contro i 4 semipiani del bordo (`±380 u`) e i rettangoli arrotondati (somma di Minkowski con raggio `hitRadius = 3 u`) dei muri. A ogni impatto lo spostamento residuo viene proiettato lungo la tangente alla superficie; se la tangente punta dentro una superficie già toccata nello stesso passo (angolo/cuneo), il moto si ferma pulito.
- **Partenza già a contatto:** se una superficie è a distanza $\le 10^{-6}\text{ u}$, viene considerata a $t = 0$ solo se il moto residuo punta verso l'interno ($\vec{v}\cdot\vec{n} < -10^{-12}$); se il moto è parallelo o uscente ($\vec{v}\cdot\vec{n} \ge -10^{-12}$), viene ignorata in quel passo così il Seme non resta mai incollato e non penetra.
- **Dash:** distanza `96 u` in `6` tick (`16 u/tick`); direzione dal comando al tick di partenza oppure `facing` (iniziale `(0, -1)`). Nei tick successivi del dash gli assi aggiornano `facing` ma non deviano il dash; il contatto con muro o bordo non cambia `facing` (`ADR-0011 P-06`). Contro muro o bordo il dash si ferma al contatto (senza scivolare), ma consuma tutti i `6` tick e mantiene `PlayerStep::invulnerable = true` per tutti e soli i `6` tick. Ricarica di `60` tick dalla partenza; pressione in anticipo rifiutata e non memorizzata.

## 3. Collisioni (`touchesPlayer`)

- **Finestra e pose:** `false` fuori da `[activationTick, endTick)` (ultimo passo che colpisce: `endTick - 1`); usa `hazard.poseAt(tick)` e `hazard.poseAt(tick + 1)` e ignora `step.invulnerable` (`ADR-0011 P-07`).
- **Casi esatti in $O(1)$:**
  - `Disc`: quadratica analitica esatta sul sotto-intervallo dove `radius(s) > 0`.
  - `Bar` con angolo costante (`|Δangle| <= 1e-12`): intersezione esatta segmento contro somma di Minkowski dell'AABB (4 rettangoli + 4 cerchi ai vertici).
- **Casi non lineari (`Bar` rotante, `Ring`, `Arc`) — Branch-and-bound Lipschitz conservativo:**
  - **Distanza istantanea (`distancePointToShape`):** allineata alla SDF di `engine/graphics/arena_renderer.cpp:101-161` (`NT-23`). Per `Arc` e `Ring` con varco le estremità sono tagliate lungo il raggio (proiezione ortogonale sul segmento radiale $\pm\text{halfAngle}$, $r \in [r_{\text{in}}, r_{\text{out}}]$); quando `radius <= halfThickness` il foro interno si chiude; quando `radius + halfThickness <= 0` la forma è vuota.
  - **Metodo di sweep:** ricerca best-first in `double` sull'intervallo $[s_{\text{lo}}, s_{\text{hi}}] \subseteq [0, 1]$ in cui la minaccia esiste, usando la costante di Lipschitz esatta per $f(s) = \text{dist}(P(s), S(s)) - R_{\text{hit}}$:
    $$L = v_p + v_h + v_r + |\Delta\theta|\,R_{\max} + 10^{-9}$$
    con fast-path di esclusione in **1 sola valutazione** quando $f(\text{mid}_0) - L \cdot hw_0 > 0$.
  - **Errore massimo in `u` e direzione:** tolleranza di arresto `kSweepToleranceU = 1e-3 u` ($0{,}001\text{ u}$, pari a $1/3000$ di `hitRadius`). Ogni foglia o intervallo non escluso matematicamente ($f(\text{mid}) - L \cdot hw \le 0$) sotto la tolleranza restituisce **`true`**: l'errore è **sempre conservativo verso il contatto** (zero falsi negativi).
  - **Budget fisso e velocità angolare estrema:** massimo `kMaxSweepEvaluations = 128` valutazioni e coda statica sullo stack `kMaxSweepQueue = 64` (zero allocazioni). I contratti non pongono un tetto a `angularVelocity`: se una rotazione molto alta fa esaurire le `128` valutazioni o la coda `64` con almeno un intervallo ancora non escluso ($lb \le 0$), `touchesPlayer` restituisce **`true`** (mai silenziosamente «non tocca»).

## 4. Note tecniche (`M3_Entry_Proposal.md` §3.2)

| NT | Esito proposto (parte M3.2a) | Prova |
|---|---|---|
| **NT-02** | **fatta** (parte in memoria M3.2a; serializzazione JSON resta a M3.4, §6) | `InputTrace` registra versione, voci, chiusura e sospensione tecnica. Test «NT-02» in `test_player_commands.cpp`: partita con pausa e perdita focus rigiocata da `InputTrace` con stato `PlayerState` identico al bit a ogni tick; sospensione tecnica imposta `technicalSuspensionOccurred` e `reproducible() == false` |
| **NT-03** | **fatta per M3.2a** (lettura raylib resta a M3.4, §6) | `PhysicalInputSampler` legge `keyPressQueue` in un solo punto. Test in `test_player_commands.cpp`: (1) pausa + dash nello stesso frame visti entrambi da `SampledFrameInput`, poi la pausa apre nuova sessione e il dash non parte né in pausa né alla ripresa; (2) dash in attesa da frame a 0 tick annullato dalla pausa; (3) direzione tenuta riprende dopo la pausa; (4) dash tenuto sul gamepad non riparte alla ripresa senza nuova pressione |
| **NT-22** | **fatta per M3.2a** (collegamento `SimulationView::invulnerable` resta a M3.4, §6) | Test in `test_player.cpp`: prima del dash `PlayerState::invulnerable() == false`; in tutti e soli i 6 tick del dash `PlayerStep::invulnerable == true` (incluso l'ultimo); subito dopo l'ultimo tick `PlayerState::invulnerable() == false` |
| **NT-23** | **fatta** | Test «NT-23» in `test_player.cpp`: punte attorno agli spigoli radiali di arco e anello con varco (`2,9 u` tocca, `3,1 u` manca, angolo esterno a `sqrt(2,2²+2,2²) = 3,111 u` manca), chiusura foro a `radius <= halfThickness` e sparizione a `radius + halfThickness <= 0` |

## 5. Prove e benchmark

Comandi lanciati dalla radice del worktree (`m3-music`), con `$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'`:

```powershell
.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
.\build\x64-release\tests\cymatica_tests.exe "[gameplay]" -d yes
.\scripts\build.ps1 -Config Debug -Test -Headless -WarningsAsErrors
```

| Controllo | Esito |
|---|---|
| Release headless (`/W4 /WX`, 0 warning) | **473/473** passati (`52,78 s`) |
| Debug headless (`/W4 /WX`, 0 warning) | **473/473** passati (`480,79 s`) |
| Suite mirata `[gameplay]` (Release) | **25/25** test case passati (**2 251** asserzioni) |
| Oracolo indipendente `touchesPlayer` (2 001 campioni, 480 casi random su seed `100..103`, incluso dash) | **0** falsi negativi; **0** falsi positivi oltre `0,01 u` |
| Zero allocazioni heap (`AllocationScope` su `stepPlayer` e `touchesPlayer`) | **0** allocazioni |
| Benchmark `[gameplay][perf]` (Release): `stepPlayer` + `640` `touchesPlayer` (`512` dischi + `128` forme estese, `16` muri, seed `110`, `200` tick misurati dopo warmup) | **mediana `0,0122 ms`**, **p95 `0,0165 ms`**, **max `0,0210 ms`** (`hits=474`). Nota: il limite contrattuale di `1,0 ms` p95 vale per l'intero tick di simulazione, non solo per le collisioni |

## 6. Cosa resta da collegare in M3.4

1. **JSON `input_trace_v1` (`cymatica_replay`):** `core::InputTrace` contiene già in memoria `schemaVersion`, `entries`, `closed`, `closedAtTick`, `technicalSuspensionOccurred`, `technicalSuspensionTick`; in M3.4 va aggiunta la serializzazione/deserializzazione JSON in `engine/replay/` usando `nlohmann::json`.
2. **Loop di `apps/cymatica_game/main.cpp`:** svuotare in un solo punto per frame la coda `GetKeyPressed()` di raylib (`KEY_SPACE` -> `PhysicalKeyEvent::Dash`, `KEY_P` -> `PhysicalKeyEvent::Pause`) dentro `PhysicalFrameInput::keyPressQueue`, chiamare `PlayerCommandStream::beginPhysicalFrame` una volta per frame e `consumeTickCommand` a ogni tick, notificando `onFocusLost()` / `onTechnicalSuspension()` / `onStop()`.
3. **Vista grafica (`SimulationView`):** valorizzare `SimulationView::invulnerable = step.invulnerable` (e `nextPlayerX/Y` dopo `stepPlayer`) per completare `NT-22`.

## 7. Semplificazioni (`AGENTS.md` §1.2)

Nessuna nuova semplificazione di meccanica introdotta in M3.2a rispetto alle voci già registrate in [`deferred_decisions.md`](../deferred_decisions.md) (`SEM-01..07`, `SEM-30`).
