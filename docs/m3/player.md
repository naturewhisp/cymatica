# M3.2a, giocatore senza grafica e comandi: appunti della pista

- **Branch:** `m3/player`, base `11e6b7a` (`main`). **Autore:** Gemini.
- **Fonti:** [player_contract_m1.md](../player_contract_m1.md) §2–§6; [M3_0_Decisions_Proposal.md](../M3_0_Decisions_Proposal.md) §1.1, §1.3; [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 (`P-04..P-09`); [M3_Entry_Proposal.md](../M3_Entry_Proposal.md) §3.2 (`NT-02`, `NT-03`, `NT-22`, `NT-23`).
- **Stato:** revisione chiusa con **OK** al **Giro 3** (`400a2a1`), più chiusura delle due osservazioni non bloccanti (`Obs 1` e `Obs 2`) su richiesta del titolare e verifica completa su Release e Debug (`473/473`). Pronto per PR e unione su `main` dalla chat di coordinamento. Nessun valore qui è `validated`.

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
- **Partenza già a contatto e sfioramenti:** se una superficie è a distanza $\le 10^{-6}\text{ u}$, viene considerata a $t = 0$ solo se il moto residuo entra nella superficie oltre la tolleranza di sfioramento ($\vec{v}\cdot\vec{n} < -10^{-4}\cdot\|\vec{v}\|$, oppure $< -10^{-12}$ in caso di penetrazione $> 5\cdot 10^{-5}\text{ u}$); se il moto è parallelo o uscente, la superficie viene ignorata in quel passo così il Seme non resta mai incollato e non penetra. Sugli spigoli dei muri si ignorano gli sfioramenti puramente tangenziali entro `kGrazingEps = 5e-5 u` e `kTangencyCos = 1e-4`, così un dash parallelo che sfiora un muro o muri affiancati percorre sempre `96 u` (`DIF-M32a-02`) senza mai entrare nello spigolo su comandi quasi paralleli (`Obs 1` Giro 3).
- **Dash:** distanza `96 u` in `6` tick (`16 u/tick`); direzione dal comando al tick di partenza oppure `facing` (iniziale `(0, -1)`). Nei tick successivi del dash gli assi aggiornano `facing` ma non deviano il dash; il contatto con muro o bordo non cambia `facing` (`ADR-0011 P-06`). Contro muro o bordo il dash si ferma al contatto (senza scivolare), ma consuma tutti i `6` tick e mantiene `PlayerStep::invulnerable = true` per tutti e soli i `6` tick. Ricarica di `60` tick dalla partenza; pressione in anticipo rifiutata e non memorizzata.

## 3. Collisioni (`touchesPlayer`)

- **Finestra e pose:** `false` fuori da `[activationTick, endTick)` (ultimo passo che colpisce: `endTick - 1`); usa `hazard.poseAt(tick)` e `hazard.poseAt(tick + 1)` e ignora `step.invulnerable` (`ADR-0011 P-07`).
- **Casi esatti in $O(1)$:**
  - `Disc`: quadratica analitica esatta sul sotto-intervallo dove `radius(s) > 0`.
  - `Bar` con angolo costante (`|Δangle| <= 1e-12`): intersezione esatta segmento contro somma di Minkowski dell'AABB (4 rettangoli + 4 cerchi ai vertici).
- **Casi non lineari (`Bar` rotante, `Ring`, `Arc`) — Branch-and-bound Lipschitz conservativo:**
  - **Distanza istantanea (`distancePointToShape`):** allineata alla SDF di `engine/graphics/arena_renderer.cpp:101-161` (`NT-23`). Per `Arc` e `Ring` con varco le estremità sono tagliate lungo il raggio (proiezione ortogonale sul segmento radiale $\pm\text{halfAngle}$, $r \in [r_{\text{in}}, r_{\text{out}}]$); quando `radius <= halfThickness` il foro interno si chiude; quando `radius + halfThickness <= 0` la forma è vuota.
  - **Metodo di sweep:** ricerca best-first in `double` sull'intervallo $[s_{\text{lo}}, s_{\text{hi}}] \subseteq [0, 1]$ in cui la minaccia esiste:
    - per anelli chiusi (`halfSpan <= 0` su `Ring`, o `halfSpan >= pi` su `Arc`) la geometria è invariante per rotazione e quindi $d\theta = 0$;
    - **potatura angolo-indipendente** (`distancePointToAngularBound`): prima della ricerca completa e su ogni sotto-intervallo, si verifica la distanza dall'anello chiuso $[r_{\text{in}}, r_{\text{out}}]$ (o dal disco circoscritto di raggio $R_{\max}$ per `Bar`) con la costante $L_{\text{bound}} = v_p + v_h + v_r + 10^{-9}$, indipendente da `angularVelocity`: ciò che sta fuori dalla fascia radiale è escluso senza risentire della velocità di rotazione;
    - all'interno della fascia radiale / disco circoscritto si usa la costante di Lipschitz completa per $f(s) = \text{dist}(P(s), S(s)) - R_{\text{hit}}$:
      $$L = L_{\text{bound}} + |\Delta\theta|\,R_{\max}$$
      con fast-path di esclusione in 1 sola valutazione quando $f(\text{mid}_0) - L \cdot hw_0 > 0$.
  - **Errore massimo in `u` e direzione:** la tolleranza di arresto sui rami risolti è `kSweepToleranceU = 1e-3 u` ($0{,}001\text{ u}$). Tuttavia, il budget fisso è limitato a `kMaxSweepEvaluations = 128` valutazioni (coda statica `kMaxSweepQueue = 64`, zero allocazioni): quando una rotazione normale o alta esaurisce il budget in tratti vicini al taglio angolare (con circa `64` intervalli residui, $hw \approx 1/128$), il margine non risolto arriva all'ordine di **$L / 64$** (dopo l'aggiunta della potatura radiale e di `dTheta = 0` sugli anelli chiusi: fino a $\sim 0{,}042\text{ u}$ sugli archi del catalogo attuale — prima era $\sim 0{,}094\text{ u}$ — e fino a $\sim 0{,}14\text{ u}$ a $0{,}5\text{ giri/s}$ senza potatura radiale). Ogni foglia sotto soglia e ogni intervallo non escluso all'esaurimento del budget restituisce **`true`**: l'errore va **sempre in senso conservativo verso il contatto** (zero falsi negativi), mai silenziosamente verso «non tocca» (`DIF-M32a-06`).

## 4. Note tecniche (`M3_Entry_Proposal.md` §3.2)

| NT | Esito proposto (parte M3.2a) | Prova |
|---|---|---|
| **NT-02** | **fatta** (parte in memoria M3.2a; serializzazione JSON resta a M3.4, §6) | `InputTrace` registra versione, voci (anche eventuali passi eseguiti in pausa, `DIF-M32a-05`), chiusura su stop/reset e sospensione tecnica. Test «NT-02» in `test_player_commands.cpp`: partita con pausa e perdita focus rigiocata da `InputTrace` con stato `PlayerState` identico al bit a ogni tick (e `dashPressed` mai ripetuto al tick seguente); sospensione tecnica imposta `technicalSuspensionOccurred` e `reproducible() == false` |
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
| Release headless (`/W4 /WX`, 0 warning) | **473/473** passati (`54,54 s`) |
| Debug headless (`/W4 /WX`, 0 warning) | **473/473** passati (`495,55 s`) |
| Suite mirata `[gameplay]` (Release) | **25/25** test case passati (**4 500** asserzioni) |
| Oracolo indipendente `touchesPlayer` (2 001 campioni, 480 casi random su seed `100..103`, incluso dash; più oracolo bidirezionale SDF dello shader con `hitRadius = 0` su `NT-23`) | **0** falsi negativi; **0** falsi positivi oltre `0,01 u`; accordo bidirezionale sulla forma del disegno |
| Zero allocazioni heap (`AllocationScope` su `stepPlayer` e `touchesPlayer`) | **0** allocazioni |
| Benchmark `[gameplay][perf]` (Release): `stepPlayer` + `640` `touchesPlayer` (`512` dischi + `128` forme estese, `16` muri, seed `110`, `200` tick misurati dopo warmup) | **mediana `0,0122 ms`**, **p95 `0,0177 ms`**, **max `0,0207 ms`** (`hits=474`). Caso `128` archi rotanti a `0,01 u` dal taglio angolare risolti prima dell'esaurimento del budget: **mediana `0,0418 ms`**, **p95 `0,0454 ms`**, **max `0,0469 ms`**. Nota: il limite contrattuale di `1,0 ms` p95 vale per l'intero tick di simulazione, non solo per le collisioni |

## 6. Cosa resta da collegare in M3.4

1. **JSON `input_trace_v1` (`cymatica_replay`):** `core::InputTrace` contiene già in memoria `schemaVersion`, `entries`, `closed`, `closedAtTick`, `technicalSuspensionOccurred`, `technicalSuspensionTick`; in M3.4 va aggiunta la serializzazione/deserializzazione JSON in `engine/replay/` usando `nlohmann::json`.
2. **Loop di `apps/cymatica_game/main.cpp`:** svuotare in un solo punto per frame la coda `GetKeyPressed()` di raylib (`KEY_SPACE` -> `PhysicalKeyEvent::Dash`, `KEY_P` -> `PhysicalKeyEvent::Pause`) dentro `PhysicalFrameInput::keyPressQueue`, chiamare `PlayerCommandStream::beginPhysicalFrame` una volta per frame e `consumeTickCommand` a ogni tick, notificando `onFocusLost()` / `onTechnicalSuspension()` / `onStop()`. Inoltre tenere allineata la sorgente attiva (`ActionSource`) fra `InputDispatcher` (usato in M2 per `ToneShift` e sessioni diagnostiche) e `PlayerCommandStream` (`Obs 1`).
3. **Vista grafica (`SimulationView`):** valorizzare `SimulationView::invulnerable = step.invulnerable` (e `nextPlayerX/Y` dopo `stepPlayer`) per completare `NT-22`.

## 7. Semplificazioni (`AGENTS.md` §1.2)

Nessuna nuova semplificazione di meccanica introdotta in M3.2a rispetto alle voci già registrate in [`deferred_decisions.md`](../deferred_decisions.md) (`SEM-01..07`, `SEM-30`).

## 8. Registro revisione, Giro 1 (2026-12-17)

Verdetto di Claude su `a37ffed`: **NON OK**, 6 difetti e 5 osservazioni. Verificati e confermati tutti sul codice; i nuovi test aggiunti riproducono i casi prima della correzione.

| Voce | Esito | Cosa è cambiato |
|---|---|---|
| `DIF-M32a-01` (MED) | **Confermato** | `PlayerCommandStream::resetForNewRun` incrementa `inputSession_` invece di azzerarlo e non svuota `appliedBatchIds_` |
| `DIF-M32a-02` (MED) | **Confermato** | Tolleranze `kGrazingEps = 1e-4` e `kTangencyCos = 1e-4` su `sweepCornerCircle`, `sweepSegment`, `sweepWall`, `sweepBorderPlane`; aggiunti test su spigoli sfiorati e muri affiancati (96 u esatti) |
| `DIF-M32a-03` (MED) | **Confermato** | Aggiunte tutte e 10 le prove mancanti: budget esaurito su arco che non tocca, frame post-ripresa del gamepad, `onFocusLost` su assi e coda batch, `onReset` che chiude `InputTrace`, `replayTraceCommandAt` su `dashPressed` di tick consecutivi, spigolo convesso arrotondato, tutti i 4 bordi (`±380`), `vp` in `L`, sorgente errata nel batch |
| `DIF-M32a-04` (LOW) | **Confermato** | Rimosso `sampler_.reset()` da `setActiveSource` e `resetForNewRun`: il pulsante gamepad tenuto richiede rilascio e nuova pressione anche dopo cambio sorgente o nuova partita |
| `DIF-M32a-05` (LOW) | **Confermato** | `consumeTickCommand` in pausa non esce più prima della registrazione: emette e registra `(0, 0, false)` mantenendo il replay identico alla partita |
| `DIF-M32a-06` (LOW) | **Confermato** | Aggiunta potatura radiale / disco circoscritto indipendente da `angularVelocity` + `dTheta = 0` per anelli chiusi; corretto §3 con il limite reale `~L/64` all'esaurimento del budget |
| `Obs 1` | **Accolta** | Documentato in §6 l'allineamento di `ActionSource` fra `InputDispatcher` e `PlayerCommandStream` in M3.4 |
| `Obs 2` | **Accolta** | `isValidBatchEntry` rifiuta `Dash` con `ActionState::Held` (`InvalidEntry`) e test aggiunto |
| `Obs 3` | **Accolta** | Misurato in `[gameplay][perf]` il caso avversario di `128` archi rotanti a `0,01 u` dal taglio angolare (`p95 = 0,0485 ms`) |
| `Obs 4` | **Accolta** | Aggiunto in `test_player.cpp` controllo di `touchesPlayer` contro la formula SDF dello shader di `arena_renderer.cpp` su `NT-23` |
| `Obs 5` | **Accolta** | Preallocata capacità iniziale `4096` (oggi `16 384`, `player_command_stream.cpp:10`) su `InputTrace::entries` nel costruttore e in `resetForNewRun` |

## 9. Registro revisione, Giro 2 (2026-12-17)

Verdetto di Claude su `2f9736a`: **NON OK**, 3 difetti (`DIF-M32a-02` residuo LOW, `DIF-M32a-03` residuo LOW, `DIF-M32a-07` MED) e 4 osservazioni (`Obs 2..5`). Chiusi `DIF-M32a-01`, `-04`, `-05`, `-06`. Tutti confermati e corretti sul codice e sui test.

| Voce | Esito | Cosa è cambiato |
|---|---|---|
| `DIF-M32a-02` (residuo LOW) | **Confermato** | In `sweepWall`, nel ramo `clearance <= kContactEps` su uno spigolo, applicato lo stesso controllo tangente `minDistToCorner >= radius - kGrazingEps` di `sweepCornerCircle`; aggiunto test esplicito sul caso giunzione `y = 28,3358f`, `x0 = 3,998f` (`96 u` esatti) |
| `DIF-M32a-03` (residuo LOW) | **Confermato** | Aggiunti dash obliqui a 45° contro tutti e 4 i bordi (`±380 u`), verificando lo stop sul piano di bordo (`30 u`) anziché lo scivolamento nascosto dal `clamp` |
| `DIF-M32a-07` (MED) | **Confermato** | Aggiunti in `test_player.cpp` i casi costruiti a mano che toccano solo in un istante intermedio (`s = 0,25`/`0,225`): barra che ruota, anello con varco nel varco (falso) e sulla fascia rotante (vero), arco che trasla veloce, più la barra velocissima del Giro 1 |
| `Obs 2` (Giro 2) | **Accolta** | Corretto il commento del benchmark `128` archi chiarendo che misura archi risolti prima dell'esaurimento del budget |
| `Obs 3` (Giro 2) | **Accolta** | Nel test SDF di `NT-23` usato `hitRadius = 0` per controllo bidirezionale (interno = tocca, esterno = manca) su arco e anello con varco |
| `Obs 4` (Giro 2) | **Accolta** | Aggiornato §3 con il valore post-potatura `~0,042 u` sugli archi del catalogo |
| `Obs 5` (Giro 2) | **Accolta** | Aggiunto in `test_player_commands.cpp` test esplicito di annullamento di `pendingDash` su `onFocusLost()` |

## 10. Registro revisione, Giro 3 (2026-12-17)

Verdetto di Claude su `400a2a1`: **OK**, zero difetti aperti (`DIF-M32a-02`, `DIF-M32a-03` e `DIF-M32a-07` chiusi). Su indicazione del titolare («entrambi») accolte e applicate anche entrambe le osservazioni non bloccanti del Giro 3, con nuova build e suite completa Release + Debug (`473/473` in entrambe, `0` warning).

| Voce | Esito | Cosa è cambiato |
|---|---|---|
| `Obs 1` (Giro 3) | **Accolta** | `kGrazingEps` ridotto da `1e-4` a `5e-5` (`engine/gameplay/player.cpp:18`); aggiunto test in `tests/unit/test_player.cpp` su comando quasi parallelo `(127, 1)` (dash e camminata, in avvicinamento e da contatto vicino allo spigolo) con verifica `dist >= hitRadius - 1e-4f` a ogni tick |
| `Obs 2` (Giro 3) | **Accolta** | Corretto il commento di `extremeBar` in `tests/unit/test_player.cpp` chiarendo che la barra colpisce davvero e il budget esaurito è provato da `fastArc` |

## 11. Controllo prima dell'integrazione (2026-12-21, chat di coordinamento)

- **Base:** il branch parte da `11e6b7a`, l'ultimo `main`: nessun riallineamento.
- **Cambio dopo l'OK** (`400a2a1` → `0be9672`): riletto da Claude, che non ha scritto il codice. Solo `kGrazingEps` da `1e-4` a `5e-5` (`engine/gameplay/player.cpp:18`) e un test che controlla a ogni tick che il Seme non entri nello spigolo con il comando `(127, 1)`. Resta il test dei `96 u` esatti lungo i muri affiancati. Nessun difetto.

| Controllo, build da zero su `0be9672`, avvisi come errori | Release | Debug |
|---|---|---|
| Senza scheda grafica | 473/473 | 473/473 |
| Test `[gpu]`, che la CI non esegue | 17/17 | 17/17 |
