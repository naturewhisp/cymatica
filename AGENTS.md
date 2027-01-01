# AGENTS.md — CYMATICA

Operational rules for agents working in this repository. Updated 2027-01-01. Current milestone status, restart point and work order: `docs/progress.md`, section «Punto di ripartenza».

`CYMATICA_Specifica_Agentica_Sviluppo.md` is authoritative for architecture, contracts, roadmap and technical decisions. `DESIGN.md` is authoritative for gameplay, audio-visual language, UX and accessibility. Do not duplicate either document here. If requirements conflict, resolve the conflict in both documents; examples are not executable schemas, benchmark results or approved tuning values.

## 1. Start here

Before changing files:

1. read the main specification;
2. read `DESIGN.md` when the task affects player-facing behavior;
3. inspect current code, tests, CI and recorded evidence; do not invent results or assume that historical test reports validate the current commit;
4. identify the active milestone and its acceptance criteria;
5. read the «Punto di ripartenza» in `docs/progress.md`: it lists the next steps in order and the open findings.

The project began at **Milestone 0**; the current milestone is recorded in `docs/progress.md` (at this revision M3 is complete, closed on 2027-01-01, with the decisions D-M3-01..11 recorded in ADR-0011; M4 entry was approved on 2027-01-01, with D-M4-01..18 in ADR-0012, and M4.1 starts only once M4.0 is on `main`). Documentation changes do not advance implementation status. The minimal player contract `PlayerProfile_v1` was frozen in M1 (`docs/player_contract_m1.md`) for the dependent M3/M4 work; its empirical tuning and player-feel validation remain for M5/M7. An unresolved choice blocks only the work depending on it. Do not implement later-milestone work unless the user changes scope or the repository records that decision.

Prefer the smallest reversible change. Report unresolved ambiguity instead of inventing a permanent decision.

### 1.1 Milestone entry and open decisions

At the start of each milestone, and before a task that depends on an unresolved choice:

1. Review its deliverables, acceptance criteria, prerequisites and relevant open questions in both normative documents.
2. Identify which decisions are required now, which tasks depend on them and which decisions belong to later milestones. Do not resolve future choices merely for completeness.
3. Resolve required decisions before implementing dependent behavior. An authorized, bounded spike may investigate alternatives before choosing; label its assumptions as experimental and do not treat its results as an accepted contract automatically.
4. Record each resolved decision in the relevant normative document or an ADR referenced from it: decision ID, milestone, chosen option, rationale, alternatives considered, affected contracts, initial parameters with units, verification criteria and status. Keep one authoritative record instead of copying competing versions across documents.
5. Update affected task acceptance criteria and tests in the same change. When player-facing behavior changes, keep specification and design consistent.

Make routine, reversible implementation choices autonomously within the approved scope and document consequential ones. Ask the user only when a decision materially changes scope, established design, architecture or an explicit approval requirement, or when missing information prevents a justified choice. Pause only dependent work and continue independent authorized tasks. Do not repeatedly request approval already granted for the same scope.

Distinguish **deferred**, **proposed**, **accepted for implementation** and **validated** decisions. A proposed option is not an accepted requirement; an accepted initial value is not an experimentally validated value. Tuning may remain open, but implementation must use an explicit, versioned initial profile, not hidden defaults. Define how and when that profile will be evaluated.

M0 established the pinned toolchain, dependencies, test framework, documented setup and a single audio owner. `PlayerProfile_v1` is already `accepted for implementation` in `docs/player_contract_m1.md`; M3 must implement the relevant player primitives and M4 must validate against that profile. Changes during M5 require corresponding M4 validator regression checks.

### 1.2 Semplificazioni da riaprire (titolare, 2026-12-09)

Quando si semplifica o si scarta una meccanica per tenere piccola la milestone in corso, nella stessa modifica si aggiunge una voce in [`docs/deferred_decisions.md`](docs/deferred_decisions.md): cosa si fa oggi, cosa riaprire, in quale milestone. All'ingresso di ogni milestone (§1.1) si riesaminano le voci destinate a lei e si registra l'esito di ciascuna: confermata, cambiata o rinviata con motivo. Nessuna voce si cancella.

## 2. Scope and dependencies

Keep runtime, offline tools, AI lab and shared formats decoupled as defined in the specification.

Do not add a dependency silently. Update `docs/dependencies.md`, build configuration and setup instructions in the same change. Pin fetched or vendored dependencies and record license and provenance.

Without explicit approval, do not introduce:

- ONNX Runtime, FFmpeg or stem-separation tooling;
- Android build infrastructure;
- a GUI editor or browser runtime;
- an external physics engine;
- Strudel as a distributable dependency;
- a replacement game engine/framework.

## 3. Build, realtime and generation

Use C++20 and CMake with out-of-source builds. Keep a clean checkout reproducible from documented commands.

Prefer small modules, explicit ownership, RAII, deterministic fixed-step updates and bounded work. Avoid hidden globals, unnecessary inheritance, broad rewrites and allocations in hot loops.

The miniaudio callback is a realtime path: no allocation, blocking locks, file I/O, logging, UI access, inference, planning or unbounded work. Keep audio telemetry and game-to-audio control as separate preallocated channels.

Use the canonical musical transport and its documented presentation mapping, fixed timestep for authoritative gameplay, and variable rendering with interpolation. Do not equate callback-generated frames with already-heard audio or discard authoritative ticks to hide overload.

Use explicit slot ownership for cross-thread snapshots. A trivially-copyable payload is not an atomic snapshot; do not use a naive seqlock over concurrently accessed non-atomic data. The game coordinator accepts plan revision/epoch and director state atomically. The audio event SPSC has exactly one producer.

Pure Seed uses fixed logical work budgets and stable ordering. Wall-clock deadline misses invalidate comparison eligibility; exact replay consumes accepted decisions. Never claim seed alone reproduces an adaptive run.

Validate the composed space-time hazard state, including swept transitions and dash resources. Unknown validation results never pass. Safety fallback is contextual; prevalidated in isolation is not enough.

Candidate retrieval (System 1, spec §11.7) only selects what System 2 examines; it never decides safety and never replaces the validator.

Procedural decisions must be reproducible from seed, policy version and decision trace. Keep random streams isolated. Apply hard fairness constraints before utility or novelty scoring, and never bypass the runtime safety guard.

Keep gameplay bullets, visual particles and shader effects separate. The shader is not the authoritative collision model.

## 4. Safety

Do not run destructive commands outside the repository, alter unrelated user files, install global software or download unpinned binaries/models without explicit approval.

Do not commit generated build output, caches, large binaries, credentials, private telemetry or ML models.

## 5. Verification

Run relevant builds and tests after implementation changes. For documentation-only changes, check links, examples, internal consistency and baseline provenance; report build/tests as not applicable when no build exists. Add focused tests for deterministic math, state transitions, data formats, pools, thread exchange, seed isolation and procedural constraints when applicable.

**Giro completo solo quando serve** (titolare, 2026-12-25). Il giro completo è Release e Debug da zero, headless, `gpu`, `device`, `perf` e avvio con finestra:

- **per una correzione** bastano la build incrementale e i test che la riguardano, con quelli che dimostrano che il resto non cambia (per esempio `--check-replay`);
- **il giro completo** si fa una volta alla chiusura della milestone, su `main` (§5.1.1), oppure quando cambia codice con effetti ampi. Restano le regole d'integrazione di §6.3;
- **la chiusura si fa sul PC, senza aspettare la CI completa di GitHub** (titolare, 2027-01-01). Quella gira di notte e aggiunge solo i test lunghi in Debug, già eseguiti sul PC. Se fallisce è un difetto da correggere, anche a milestone chiusa;
- **i revisori** non ripetono i test già eseguiti sullo stesso commit. Il prompt dice cosa è stato eseguito, da chi e su quale commit; il revisore scrive «non eseguito» e non riporta quei numeri come suoi. Può sempre lanciare un test per dimostrare o escludere un sospetto.

### 5.1 Milestone completion

Do not declare a milestone complete merely because its files exist or its implementation compiles. Check every mandatory acceptance criterion against recorded evidence:

- identify the criterion and the implementation/build or commit evaluated;
- record the relevant command or manual procedure, environment/profile, result and evidence location;
- distinguish passed, failed, not run and blocked checks; use not applicable only with a documented justification consistent with scope;
- include required runtime, hardware, audio, accessibility or human-playtest evidence when the criterion calls for it; automated tests cannot substitute for those checks;
- verify that decisions required by the milestone are resolved and reflected in code, tests and normative documents.

A missing or failed mandatory check leaves the milestone incomplete. Report the exact gap and next action; do not silently weaken acceptance criteria, change golden outputs to hide a regression or infer completion from a future milestone's plans. A change to agreed scope or acceptance criteria must be explicitly recorded with its rationale and any required user decision.

Maintain `docs/progress.md` as the current milestone status record: active milestone/subphase, entry decisions, acceptance evidence, build/commit provenance and remaining blockers. This record tracks execution; the specification remains authoritative for the roadmap. Update status only when supported by evidence, and do not advance to later work outside the authorized scope.

### 5.1.1 Independent review loop at milestone completion

Before declaring any milestone complete, committing its final closure, or advancing to the next milestone, the agent must execute an iterative independent review loop:

1. **Independent Review Execution:** Delegate a rigorous, critical audit of all milestone deliverables to an independent reviewer role/subagent. The review must independently examine five dimensions:
   - *Normative compliance:* Strict alignment with `CYMATICA_Specifica_Agentica_Sviluppo.md`, `DESIGN.md`, `AGENTS.md`, and relevant ADRs.
   - *Mathematical & algorithmic accuracy:* Analytical correctness of sample boundaries, rational timing, zero drift over extended runs, invariant golden vectors, and absence of tautological tests.
   - *Realtime thread safety & concurrency:* Lock-free/wait-free invariants, bounded loops (no unbounded spinning in realtime callbacks), cache-line isolation, explicit memory ordering, and zero dynamic heap allocations or blocking locks in the audio callback.
   - *Robustness & edge cases:* Signed/unsigned arithmetic safety, bounds checking, defensive input sanitization, error reporting, and zero compiler warnings (`/W4`).
   - *Clean verification:* Successful execution across all required build configurations (Clean Release, Debug, Headless, and interactive Smoke run).
2. **Defect Remediation:** If the review verdict is **NON OK** or identifies any defects, gaps, or normative divergences (`DIF-*`), all findings must be prioritized and resolved in code, contracts, and tests.
3. **Iterative Re-Review:** Repeat the independent review loop against the updated code.
4. **Completion Gate:** The milestone may be declared complete only when an independent review formally concludes with an **OK** verdict, zero remaining defects, zero compiler warnings, and 100% test pass rate across all target configurations.

### 5.1.2 Validazione in prima persona tramite CACP e capacità multimodali

Per ogni deliverable o modifica che influisca su audio, grafica, controlli o comportamento percettivo del giocatore, l'agente non deve affidarsi unicamente a unit test formali o asserzioni booleane isolate. L'agente deve sfruttare attivamente il CACP (**Cymatica Agent Control & Observation Plane**) per verificare in prima persona l'esperienza di gioco tramite le proprie capacità multimodali:

1. **Esecuzione scenari diagnostici:** eseguire il runner locale (`cymatica_game --cacp-run <scenario>`) o il collaudo dal vivo (`scripts/build.ps1 -Run -SmokeSeconds <N>`).
2. **Convalida quantitativa:** verificare la coerenza del manifest JSON generato (`artifacts/cacp/*_manifest.json`), inclusi tick, epoch, tolleranze di pitch/energia, e assenza di frame persi o sospensioni.
3. **Ispezione percettiva multimodale diretta:** acquisire ed esaminare direttamente i file binari audio (`.wav` via `AudioProbe`) e i frame grafici (`.png` via `VisualProbe` da M3) tramite gli strumenti multimodali a disposizione (`view_file`), formulando un giudizio qualitativo esplicito (purezza del timbro, assenza di click o distorsione, correttezza delle transizioni e del feedback visivo). Per i file audio e video vale §5.4, punto 8.
4. **Skill di riferimento:** seguire la procedura operativa codificata nella skill di progetto locale [`.agents/skills/cacp-testing/SKILL.md`](.agents/skills/cacp-testing/SKILL.md), aggiornandola ed estendendola progressivamente al rilascio di nuovi profili diagnostici.

### 5.2 Task handoff

Do not claim success if commands failed or were skipped. Report:

```text
Summary
Files changed
Build/test commands and results
Milestone impact
Decisions resolved or still open
Risks or follow-up
```

### 5.3 Suggerimenti degli esperti

Non perdere i consigli degli ascoltatori esperti nella documentazione. Ogni suggerimento entra subito come voce nominata nell'ADR della milestone attiva (da M4 ADR-0012 §6; le voci precedenti restano in ADR-0011 §6 e ADR-0007 §8.1), con una destinazione verificabile. Ogni checkpoint riesamina le voci con quella scadenza e registra l'esito: adottata, rinviata con nuova destinazione, o scartata con motivo. Un suggerimento non è una decisione finché non viene verificato.

### 5.4 Ascoltatore agente (D-M2-55)

Gemini è l'**ascoltatore agente**: decide le scelte musicali che può sentire; l'esperto resta il gate a ogni checkpoint. Regole complete nella [proposta approvata](docs/M2_5_D-M2-55_Proposal.md):

1. **Cieco per costruzione:** sessione nuova aperta solo sulla cartella dove lo zip è estratto, fuori dal repository, con il solo pacchetto, senza repository, chiavi, ipotesi o registro; accesso dichiarato con i campi del verificatore. Chi ha scritto il materiale non lo ascolta.
2. **Stesso protocollo degli umani:** pre-registrazione, controlli B0, risposte trascritte prima della chiave, lettura secondo D-M2-52.
3. **Onestà:** «non so» sempre ammesso; separare ciò che si sente da ciò che si deduce; nessuna nota, istante o causa inventati; strumenti e limiti dichiarati.
4. **Due esecuzioni** in sessioni nuove, **allo stesso livello di ragionamento (medio, dal 2026-12-02)**, registrato; le voci che non coincidono sono dubbie. **Una risposta vince su un «non so»** (titolare, 2026-12-16): se una sessione risponde e l'altra dice «non so», vale la risposta, favorevole o contraria, anche sui controlli; due «non so» restano un dubbio. **Ne basta una** (titolare, 2026-12-10) per un controllo che non sceglie fra versioni e che sarà seguito da un ascolto umano già previsto; la seconda si fa se la prima segnala un problema o risponde «non so» su una voce pre-registrata. Se l'ascolto decide o può cambiare la musica, sono sempre due.
5. **Ambito:** forma, frasi, melodia, altezze, armonia, ripetitività, passaggi, come decisioni intermedie e reversibili (`accepted for implementation`, mai `validated`). **Fuori ambito**, all'esperto: stanchezza, groove e interplay ritmico, registro e timbro, cambi di tempo, istanti sotto 1 s, click e transitori, ogni voce dubbia.
6. **Gate e taratura:** a ogni checkpoint l'esperto ascolta; una sua indicazione contraria riapre la decisione. Sotto l'80 % di concordanza sulle voci chiuse (scale: stesso lato della soglia pre-registrata o, senza soglia, entro 1 punto; voci categoriche: uguali), l'ambito si riduce alle voci concordanti fino al gate successivo.
7. **Nessuno giudica da solo il proprio lavoro;** mai inviare produzione dell'esperto, chiavi o nomi; dove si chiede evidenza umana, l'ascolto agente non la sostituisce.
8. **Audio e video sempre a Gemini Carbon** (titolare, 2026-12-25): qualsiasi analisi di un file audio o video, cioè ciò che si sente, ciò che si vede in movimento e l'insieme dei due, la fa **Gemini Carbon a ragionamento medio**. Il modo dipende dal caso:
   - **Ascolto o visione alla cieca:** una sessione a parte, aperta dal titolare solo sulla cartella del pacchetto, secondo il punto 1.
   - **Analisi durante un altro lavoro**, per esempio una revisione nella cartella del progetto: un subagente, senza che l'agente primario debba essere Gemini Carbon. Riceve i file e le domande, senza la risposta attesa. Non è un ascolto alla cieca e non lo sostituisce.
   - **Quale scegliere** (titolare, 2026-12-25):
     - prima alla cieca, poi con il contesto, quando conta ciò che percepisce il giocatore: chi ha già letto il progetto non può più guardare da fuori. Il secondo giro riguarda solo i punti rimasti dubbi: perché succede, se è voluto, quanto conta;
     - solo alla cieca quando si sceglie fra versioni;
     - solo con il contesto per le cause di un difetto già trovato e per la verifica di una correzione. Codice e documenti si rivedono sempre con il contesto (§6.2).
   - In entrambi i casi dichiara modello, livello di ragionamento, se ha ascoltato l'audio e, per i video, quanti fotogrammi al secondo ha guardato.
   - Chi ha chiesto l'analisi ricontrolla ogni punto su fotogrammi, misure o codice prima che diventi un difetto. Durate brevi e ritardi si misurano, non si stimano a occhio.
   - Le misure fatte con programmi (livelli, confronto fra campioni, conteggio dei fotogrammi) restano a chi lavora, ma non valgono come ascolto o visione.
   - Il giudizio di chi gioca resta al titolare; valgono anche qui le esecuzioni del punto 4 e i limiti del punto 5.

**Da M3:** musica a Gemini, grafica a Claude, il resto intercambiabile; ciascuno rivede l'altro (anche per §5.1.1).

## 6. Flusso di lavoro (approvato dal titolare il 2026-12-09)

Vale per tutti gli agenti. Il titolare decide; gli agenti preparano, verificano e registrano.

### 6.1 Ciclo di una fase

1. **Piano:** breve, con i passi e le verifiche previste.
2. **Lavoro**, nel perimetro autorizzato.
3. **Verifica:** build e test pertinenti (§5). Non dichiarare un risultato non prodotto.
4. **Registrazione** in `docs/progress.md`, oppure nel file della pista se si lavora su un branch (§6.3): cosa è cambiato, con quale evidenza e cosa resta aperto. Le decisioni normative vanno nel loro documento o ADR (§1.1).
5. **Revisione incrociata** (§6.2): obbligatoria a fine milestone (§5.1.1) e prima di integrare su `main` il codice di una pista; per i soli documenti quando lo chiede il titolare.
6. **Via libera del titolare**, poi il commit.

Regole di commit e push:
- **Fermarsi prima di ogni commit su `main`** e chiedere. Un'approvazione vale solo per la modifica presentata.
- **Il push lo fa sempre il titolare**, su `main` e sui branch.
- Il messaggio di commit dice cosa cambia e con quali verifiche, senza proprietà non misurate.

### 6.2 Revisione incrociata fra agenti

1. **Prompt:** l'autore scrive un prompt in `docs/` (per esempio `docs/<fase>_Review_Prompt.md`). Il prompt contiene il perimetro, il branch o worktree da leggere con il commit base (per esempio `git diff main...<branch>`), cosa verificare, cosa non aprire (chiavi, `artifacts/sealed`, parti sigillate) e il formato della risposta.
2. **Consegna:** il titolare passa il prompt all'altro agente e incolla qui il verdetto.
3. **Verdetto e difetti:** il verdetto è **OK** solo con zero difetti aperti. Ogni difetto ha:
   - una sigla `DIF-<fase>-NN`;
   - una gravità (HIGH, MED, LOW);
   - `file:riga`, la prova e la correzione proposta.
4. **Lettura dei difetti:** l'autore verifica ogni difetto prima di accettarlo. L'esito è: confermato, confermato in parte o respinto, sempre con la prova.
5. **Nuovo giro:** l'autore corregge e registra il giro in `progress.md`. Poi aggiunge al prompt il giro successivo, che dice cosa ricontrollare.
6. **Fine:** il ciclo finisce con un OK. Le osservazioni non bloccanti si registrano con il loro esito: accolta, rinviata o scartata. Quelle che si possono decidere subito si chiudono subito; le altre entrano nel piano della milestone con la sotto-fase che le verifica, e quella sotto-fase non si chiude senza il loro esito.

Il revisore non modifica file. Nessuno approva da solo il proprio lavoro (§5.4).

### 6.3 Lavoro parallelo: branch e worktree (D-M3-08)

- **Un branch per lavoro, una cartella per sviluppatore** (titolare, 2026-12-16; prima era una cartella per pista):
  - il branch si chiama `<milestone>/<lavoro>` (per esempio `m3/player`) e ha un solo autore;
  - due sviluppatori sulla stessa pista si dividono in lavori con file diversi, ciascuno con il suo branch e la sua PR. Mai in due sullo stesso branch;
  - ogni sviluppatore ha la sua cartella (worktree), sorella del repository, e a lavoro integrato vi apre il branch seguente da `main` aggiornato;
  - una cartella in più serve solo quando lo stesso sviluppatore ha davvero due lavori aperti insieme. Al massimo tre cartelle attive;
  - il revisore legge il commit indicato nel prompt; se compila, lo fa nella cartella dell'autore, che intanto è ferma;
  - ogni cartella ha la sua `build/` e la sua `artifacts/`. Il dettaglio è nella [proposta d'ingresso di M3](docs/M3_Entry_Proposal.md) §5.2.
- **Il checkout principale** su `main` è l'unica sede del materiale non rigenerabile: archivi, chiavi, pacchetti sigillati, venv. Lì si fanno le integrazioni, le prove sul device e gli ascolti.
- **Sul branch del suo lavoro** l'owner committa liberamente, senza chiedere a ogni commit.
- **Integrazione su `main`:**
  - una pista alla volta, nell'ordine delle dipendenze del piano della milestone;
  - prima la revisione incrociata della pista (§6.2);
  - poi il titolare fa push del branch e apre la PR verso `main`, così la CI Windows gira prima del merge;
  - il merge si fa solo con la CI verde e il via libera del titolare;
  - dopo il merge, le altre piste fanno rebase su `main`.

  Nessuno dà per girata la CI senza il push.

  Dopo ogni integrazione, su `main` e prima della pista successiva:
  - build Release da zero con tutti i test, compresi quelli `[gpu]` che la CI non esegue;
  - la build Debug locale si salta se la CI della PR ha provato lo stesso codice, cioè se l'albero del merge è uguale a quello provato dalla CI (titolare, 2026-12-21). Altrimenti si fa anche quella;
  - poi la registrazione in `progress.md`.

  A fine milestone valgono sempre tutte le configurazioni di §5.1.1, eseguite sul PC (§5).
- **File condivisi** (per esempio `CMakeLists.txt` della radice e `apps/cymatica_game/main.cpp`): un solo owner per ciascuno, dichiarato nel piano. Le altre piste chiedono le modifiche all'owner. **Eccezione:** `tests/CMakeLists.txt` e i `CMakeLists.txt` dei moduli non hanno un owner unico. Ognuno aggiunge solo i propri file e i conflitti li risolve la torre di controllo, cioè la sessione sul checkout principale che integra (ADR-0012, proposta di M4 §5.3).
- **`docs/progress.md`** si aggiorna solo sul checkout principale, all'integrazione. Sui branch, le note di lavoro stanno in un file del lavoro o della pista (`docs/<milestone>/<nome>.md`), uno per autore.

### 6.4 Regole pratiche

- **Con il titolare:** sempre in italiano, con parole semplici. Agli ascoltatori non si rivelano mai i nomi delle versioni.
- **Python del progetto:** `tools/pyenv/.venv/Scripts/python.exe -I -B`. I file scaricati o non fidati vanno in una cartella isolata.
- **Niente cancellazioni:** ciò che non serve più si rinomina `scartato_*`, o si archivia prima di rimuoverlo.
- **Documenti firmati** con SHA-256: non si modificano mai. Le correzioni vanno nei risultati o in un documento «bis».
- **Riservatezza:** valgono le regole di §5.4 su chiavi, nomi e produzione dell'esperto.
