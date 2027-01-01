# M3 — Proposta d'ingresso: sotto-fasi, ruoli, dipendenze e lavoro parallelo

- **Data:** 2026-12-09. **Stato:** ingresso **autorizzato** dal titolare il 2026-12-09 (§8.1); le decisioni sono in [ADR-0011](adr/0011-m3-entry-decisions.md), che vale su questo documento. Testo originale: Non autorizza M3 e non prende decisioni: elenca quelle da prendere all'ingresso (AGENTS §1.1) e propone come organizzare il lavoro. Ogni decisione si registra in un ADR d'ingresso (ADR-0011) dopo l'approvazione del titolare.
- **Autore:** Claude. Integra il parere di Gemini del 2026-12-09 (§7). Per la regola di AGENTS §5.4, «ciascuno rivede l'altro», il documento va rivisto da Gemini prima dell'approvazione.
- **Fonti:**
  - specifica §32, Milestone 3, e gate trasversali; §16.13; §31.5 e §31.6 (D-AO-03, AC-AO-03); open questions 5 e 7;
  - DESIGN §6.2.1, §13.0, §13.3 e il gate «tavola delle invarianti prima di M3»;
  - [`PlayerProfile_v1`](player_contract_m1.md);
  - ADR-0007 §8.2 (le voci destinate a M3);
  - [analisi CACP](agent_control_observability.md), riga D-AO-03.

## 1. Cosa chiede M3

**Obiettivo (specifica §32):** produrre livelli da Music Intent, senza adattamento.

**Deliverable:**
- pattern schema e registry nativo;
- almeno cinque pattern family;
- transform chain;
- candidate generator;
- plan/event scheduler;
- bullet/barrier pools;
- telegraph primitives;
- debug view;
- tavola delle invarianti visive, applicata anche ai placeholder.

**Accettazione:**
- catalogo validato al caricamento;
- pattern deterministici per key;
- nessun hazard privo di telegraph;
- budget delle entità rispettato;
- **livello di 60–90 s giocabile con policy fissa.**

**Gate trasversale:** movimento, collisione e dash minimo headless già in M3 (M5 li completa, non li introduce).

**Estensione agentica, AC-AO-03:**
- il dispatcher comune si estende a movimento e dash, con scheduling per tick e ordine multi-source;
- `VisualProbe` produce sequenze timestampate dei frame del giocatore e di debug, insieme all'audio;
- vanno verificati press e release e i confini di tick, il ciclo telegraph → attivazione va documentato nella sequenza, e gap, skew e interpolazione vanno dichiarati;
- D-AO-03 va decisa prima dell'implementazione.

**Voci ereditate da M2.5** (ADR-0007 §8.2, dossier di qualità):
- AG-MM-15, catena di fusione in `pickOnsetFrames`: prima un test di caratterizzazione, poi la correzione e una nuova misura sui seed di E3;
- un vettore f_s/4 più stretto nel test del limiter;
- i campi `endpoint` in `device_probe_v1` e `build_id` in `acao02_threshold_check_v1`, con un test;
- DIF-M256-08 (`uint64_t` in `voice_allocator.cpp`).

**Tutte e quattro sono chiuse in M3.0a** (2026-12-09, con l'autorizzazione del titolare): esiti in ADR-0007 §8.2. Non restano lavoro di M3.

**Fuori da M3:**
- il fairness validator e la reachability (M4);
- risorse, score e game feel (M5);
- adattamento e CIE (M6);
- timbri e vertical slice (M7).

M3 non valida la sicurezza dei pattern: verifica solo «nessun hazard senza telegraph» e il budget. La validazione è di M4.

## 2. Decisioni d'ingresso (AGENTS §1.1)

Vanno prese all'ingresso solo quelle che bloccano lavoro di M3; le altre restano alla loro milestone.

| ID proposto | Decisione | Quando | Chi prepara | Note |
|---|---|---|---|---|
| D-M3-01 | **Tavola delle invarianti visive** (Seme, danger, telegraph, struttura, nodo sicuro, opportunità) e sua applicazione ai placeholder | M3.0, gate esplicito di DESIGN | **Claude** (grafica) | Ne dipendono telegraph, debug view e `VisualProbe` |
| D-M3-02 | **D-AO-03:** movimento e dash nel dispatcher, scheduling per tick, ordine multi-source; contratto di cattura di `VisualProbe` (bundle, budget di readback, FPS, risoluzione, skew) | M3.0 | intercambiabile; la parte di cattura **Claude** | Valutare il Diagnostic Observation Bundle (§31.6) senza congelare formati non necessari |
| D-M3-03 | **Pattern schema e formato del catalogo** (dati, versione, validazione al caricamento, key deterministica) | M3.0 | intercambiabile | Usa `nlohmann/json`, già una dipendenza; nessuna nuova. Coordinate normalizzate `[0,1]²` con conversione nelle world units `800×800`, indipendente dall'aspect ratio; modi `m ≠ n` e niente combinazioni degeneri (spec §17.3) |
| D-M3-04 | **Mapping musica → pattern** (§32 «ricerca» M3 e §16.13): beat-only, per ruolo o strutturale; piano semantico condiviso o sidecar interno | M3.0, prima dei pattern basati su motivi e frasi | **Gemini** (musica) | Il trace resta deterministico; ownership del dato definita |
| D-M3-05 | **Modello di collisione headless e voci del giocatore non ancora congelate** (cerchio contro forme, sweep alle transizioni, dash e invulnerabilità da `PlayerProfile_v1`) | M3.0 | intercambiabile; le scelte che il giocatore percepisce le approva il titolare | `PlayerProfile_v1` fissa raggi, velocità, dash, durate, cooldown, confini ed esecuzione immediata. Restano da decidere, per DESIGN §6.2.1 e la open question 7: (a) diagonale normalizzata e direzione del dash senza input di movimento; (b) attivazione press o release, buffering, annullamento e latenza massima, nessun press reinterpretato come hold, preview su comando separato; (c) categorie attraversabili durante l'invulnerabilità (proiettili, barriere solide, bordo); (d) landing assist; (e) se i pattern a policy fissa di M3 possono richiedere il dash: proposta «no», finché la regola per preset non è decisa |
| D-M3-06 | **Budget delle entità e dei pool** (bullet, barrier, telegraph), con le unità | M3.0 | intercambiabile | Preallocati, nessuna allocazione nel loop |
| D-M3-07 | **Commit horizon** per BPM estremi (open question 5, M3/M4) | prima dello scheduler | **Gemini** (orologio musicale) | Valore iniziale in M3, verifica in M4 |
| D-M3-08 | **Organizzazione del lavoro parallelo:** branch, worktree, file condivisi, ordine di merge (§5) | M3.0 | Claude | Decisione di processo |
| D-M3-09 | **Preset Linux headless opzionale** per lo sviluppo remoto (§6) | facoltativa | Claude | Cambia l'infrastruttura di build: serve l'approvazione esplicita del titolare |
| D-M3-10 | **Piano di prova della giocabilità** del livello di 60–90 s: chi gioca, quante sessioni, cosa si registra | prima di M3.5 | intercambiabile | AGENTS §5.1: l'evidenza umana non si sostituisce con test automatici |
| D-M3-11 | **Modalità «jukebox» diagnostica** (§3.1): brano e grafica insieme, senza interazione | M3.0, prima di M3.2d | Claude (grafica); Gemini per la musica | Strumento di sviluppo, non modalità di gioco; la modalità di gioco è una decisione di DESIGN per più avanti |

## 3. Sotto-fasi e ripartizione

**Nomi delle cartelle:** valgono quelli di [ADR-0011](adr/0011-m3-entry-decisions.md) §2, P-01 (`engine/generation`, `engine/graphics`), non quelli della tabella.

**Regola di AGENTS §5.4 da M3:**
- **musica a Gemini**, grafica a Claude, il resto intercambiabile;
- **ciascuno rivede l'altro**, anche per la review di §5.1.1;
- chi scrive un modulo non lo approva da solo.

| Fase | Contenuto | Owner | Revisore | Dipende da | Cartelle (proposte) |
|---|---|---|---|---|---|
| **M3.0** | Ingresso: questo documento, D-M3-01..11 in ADR-0011, approvazione del titolare | Claude (stesura); D-M3-04 e D-M3-07 Gemini | Gemini; titolare | — | `docs/` |
| **M3.1** | **Contratti in codice:** header congelati (tipi del pattern schema, interfacce dei pool, stato e API del giocatore, interfaccia del ponte musica → piano, schema del manifest di `VisualProbe`); scheletro CMake dei nuovi target; test di compilazione | Claude, unico per evitare conflitti | Gemini | M3.0 | `engine/gameplay/`, `engine/patterns/`, `engine/render/` (nuovi), `CMakeLists.txt` |
| **M3.2a** | **Giocatore headless:** movimento a 120 Hz, collisione, dash, invulnerabilità e cooldown di `PlayerProfile_v1`; estensione di `InputAction` e del dispatcher (D-AO-03, parte input) | intercambiabile | l'altro | M3.1 | `engine/gameplay/`, `engine/core/input_*` |
| **M3.2b** | **Pool e scheduler:** bullet e barrier pool preallocati; plan/event scheduler per tick, con l'ordine multi-source | intercambiabile | l'altro | M3.1 | `engine/gameplay/` (file distinti da M3.2a) |
| **M3.2c** | **Pattern:** schema, registry e validazione al caricamento; cinque family; transform chain; determinismo per key | intercambiabile | l'altro | M3.1 | `engine/patterns/`, `data/patterns/` |
| **M3.2d** | **Visivo:** invarianti sui placeholder, telegraph primitives disegnate, debug view, `VisualProbe` con sequenze PNG timestampate e manifest | **Claude** | Gemini | M3.1 e D-M3-01 | `engine/render/`, `engine/cacp/visual_*` |
| **M3.2e** | **Musica:** ponte da Music Intent ai segnali per il generatore (D-M3-04), commit horizon (D-M3-07) | **Gemini** | Claude | M3.1 | `engine/audio/` solo in lettura o interfacce nuove; `engine/cacp/`, `tests/` |
| **M3.3** | **Candidate generator:** livello da Music Intent senza adattamento; budget; ogni hazard con il suo telegraph; key deterministiche | intercambiabile; la parte musicale con Gemini | l'altro | M3.2b, M3.2c, M3.2e | `engine/patterns/`, `engine/gameplay/` |
| **M3.4** | **Integrazione:** livello di 60–90 s giocabile in `cymatica_game`; scenari CACP di AC-AO-03 (sequenze video più audio) | Claude, unico owner di `apps/cymatica_game/main.cpp` | Gemini (sincronismo con la musica) | M3.2a, M3.2d, M3.3 | `apps/`, `engine/cacp/` |
| **M3.5** | **Gate:** build da zero nelle quattro configurazioni, ispezione multimodale incrociata (WAV a Gemini e PNG a Claude durante lo sviluppo, §5.1.2; al gate ciascuno ispeziona anche il materiale dell'altro, e la correlazione fra manifest, audio e frame la verificano entrambi), prova di giocabilità del titolare (D-M3-10), dossier, review §5.1.1 incrociata e iterativa | entrambi | incrociato | M3.4 | `docs/` |

### 3.1 Modalità «jukebox» (richiesta del titolare, 2026-12-09)

**Che cos'è:** il gioco esegue un brano (seed e contenuto della fixture) e disegna insieme la piastra, i telegraph e le minacce pianificate dal generatore, senza giocatore, collisione né input. È una modalità di osservazione deterministica.

**Perché conviene in M3, come strumento di sviluppo:**
- **Anticipa la verifica di grafica e suono insieme.** Servono solo il piano, lo scheduler e il render: non il giocatore (M3.2a) né il livello completo (M3.4). La sinergia fra grafica e suono si giudica già alla fine di M3.2d, invece che a M3.4. Questo toglie rischio dal percorso critico.
- **È la sorgente naturale delle sequenze di AC-AO-03:** `VisualProbe` più l'audio dello stesso render, con tick, epoch e skew dichiarati. In più è ripetibile: stesso seed, stessi frame.
- **Permette di confrontare le opzioni di D-M3-04** (mapping beat-only, per ruolo o strutturale) guardando e ascoltando lo stesso brano con mapping diversi, prima di decidere. Gemini giudica il lato musicale, Claude quello visivo; ciascuno rivede l'altro.
- **Mette alla prova «il campo non mente»** (DESIGN §13.0): ciò che si vede deriva dagli stessi dati pianificati delle minacce, mai da effetti scollegati.

**Vincoli:**
- usa lo **stesso percorso** del gioco (piano, scheduler, render, pool), senza una grafica fatta apposta per la demo: niente varietà fittizia;
- nessuna autorità di collisione e nessuna prova di sicurezza dei pattern (M4);
- seed, policy e versione del contenuto sono visibili e registrati;
- l'audio resta quello del motore, con un unico owner audio.

**Collocazione:**
- uno scenario CACP (`--cacp-run jukebox_v1`, offline, con PNG e WAV correlati);
- un avvio interattivo (`--jukebox <seed>`), alla fine di M3.2d;
- la versione completa, con i pattern veri, dopo M3.3.

**Come modalità di gioco, più avanti:**
- DESIGN §11 oggi elenca Infinite Resonance, Generated Track, Custom Track e Training. Una modalità «da guardare» è un cambiamento di DESIGN, da decidere con il titolare dopo M7, quando grafica e timbri sono maturi;
- possibili forme: modalità osservazione, attract mode del menu, oppure visualizzatore della Custom Track (la musica dell'utente);
- DESIGN avverte del rischio di una modalità «passiva o priva di tensione» (§12): come modalità di gioco va pensata con un suo scopo, per esempio l'esplorazione dei seed, non come semplice screensaver.

### 3.2 Note tecniche a piano (richiesta del titolare, 2026-12-09)

Le osservazioni delle revisioni che si possono verificare solo sul codice. **Una sotto-fase non si integra finché le sue righe non hanno un esito**, con la prova: fatta, cambiata o rinviata con motivo e nuova destinazione. Chi ne trova altre le aggiunge qui. Le semplificazioni per M4 e oltre stanno invece in [`deferred_decisions.md`](deferred_decisions.md).

| ID | Sotto-fase | Cosa verificare | Origine | Esito |
|---|---|---|---|---|
| NT-01 | M3.1 | Il sedicesimo è giusto nei metri con denominatore 2, 4, 8 e 16 | Gemini, giro 2 | **fatta** il 2026-12-10: due test «NT-01» in `tests/unit/test_m3_contracts.cpp` |
| NT-02 | M3.2a | Rifare la partita dalla registrazione dà lo stesso stato, anche con una pausa in mezzo; una sospensione tecnica è segnalata | Gemini, giro 2 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §3.1): partita su file e rilettura identica; parte M3.2a il 2026-12-21 ([appunti](m3/player.md) §4) |
| NT-03 | M3.2a, M3.4 | La coda dei tasti si legge in un solo punto per frame: pausa e dash premuti nello stesso frame arrivano entrambi | Gemini, giro 1 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §2 e §3.1); parte M3.2a il 2026-12-21 ([appunti](m3/player.md) §4) |
| NT-04 | M3.2b | Pool pieno: una minaccia finisce e un'altra comincia nello stesso passo, con frame audio diversi. Nessun annuncio resta senza posto | Gemini, giro 2 | **fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b) |
| NT-05 | M3.2b | Una minaccia che attraversa il Seme per più tick conta un colpo solo; il segno si azzera quando il posto si riusa | Gemini, giro 1 | **fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b) |
| NT-06 | M3.2c | Nessuna minaccia nasce sotto la cornice, in tutte le famiglie e dopo le trasformazioni | Gemini, giro 2 | **fatta** il 2026-12-10: tutti i parametri e tutte le catene di trasformazioni dei dieci pattern, 0 nascite sotto la cornice ([appunti](m3/core.md)); integrata su `main` il 2026-12-14 |
| NT-07 | M3.2d | Preavvisi vicino al bordo visibili per intero nelle immagini catturate | Gemini, giro 2 | **fatta** il 2026-12-16 ([appunti](m3/visual.md) §3) |
| NT-08 | M3.2d | Le luci ausiliarie (bordo del pericolo, anello del Seme, riempimento del preavviso) hanno soglie proprie nel test sui pixel | Gemini, giro 1 | **fatta** il 2026-12-16 ([appunti](m3/visual.md) §3) |
| NT-09 | M3.2d | Preavvisi piccoli e Seme leggibili a 720p; raggi del preavviso non confusi con i grani sulle linee nodali | D-M3-01; Gemini, giro 1 | **fatta** il 2026-12-16 ([appunti](m3/visual.md) §3); da riguardare in M7 (SEM-25) |
| NT-10 | M3.2d, M3.4 | La piastra di M1, che oggi viola la tavola (linee troppo chiare, nessun bordo), è corretta: M3.2d scrive quella nuova, M3.4 la sostituisce in `main.cpp` | D-M3-01 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §8): la piastra di M1 è tolta; parte M3.2d il 2026-12-16 ([appunti](m3/visual.md) §3) |
| NT-11 | M3.4 | Lampi di più minacce insieme misurati sul gioco; il giudizio finale resta a M7 | D-M3-01 | **misurata** il 2026-12-22 ([appunti](m3/game.md) §3.2): al massimo 0,37 % dell'immagine, contro 2,1 %. Lampi rossi non misurati; giudizio finale a M7 |
| NT-12 | M3.5 | I test `gpu`, che la CI non può eseguire, sono passati in locale sul commit finale | Gemini, giro 1 | **fatta** il 2027-01-01: 22 su 22 su `main`, `e659a9b` ([dossier](M3_5_Dossier.md) §5) |
| NT-13 | M3.2e | `LevelFormM3_v1` (10 frasi, 40 battute): tutti i `1 536` profili producono `1 536` impronte musicali distinte, zero furti Regola 2 su Corpo ai confini di sezione e nota massima del Vettore `<= MIDI 86`; su 100 seed (`100..199`, mai `1..3`) durata in `[60,0, 90,0] s`, `Applied` sui due `SetTempoMap`, `>= 90` impronte musicali distinte, golden di M2 invariati e ascolto cieco CACP WAV (AGENTS §5.4) registrato | D-M3-04 | **fatta** il 2026-12-16: test in `test_m3_level_form.cpp` e due ascolti ciechi ([primo](research/M3_2e_Listening_Results.md), [secondo](research/M3_2e_Listening2_Results.md)); dal primo è nata la chiusura sulla tonica (ADR-0011, P-12) |
| NT-14 | M3.2e, M3.3 | Isolamento stream, `AuthoredT3`, cambi d'accordo e `--mapping`: consumare `Vfx`/`Cosmetic`/`AudioHumanization` non cambia contesto né minacce; `slotChordChanges` ignora i soli cambi di `HarmonicFunction` a parità di classi d'altezza della triade; con `AuthoredT3` attiva tutte e 4 le frasi di B espongono `ContourInversion` e alterare la ricetta scartata del generatore non cambia `PhraseMusicContext`; sul seed `100` `beat`, `roles` e `structural` danno audio identico e tre piani di minacce diversi | D-M3-04, D-M3-11 | **parte M3.2e fatta** il 2026-12-16 ([appunti](m3/music.md) §4); **parte M3.3 fatta** il 2026-12-22 ([appunti](m3/generator.md) §4) |
| NT-15 | M3.3 | Su 100 seed (`100..199`), `100/100` piani di minacce distinti, tutti validi per D-M3-10 (`>= 3` famiglie, copertura unione tick `>= 60 %`; un livello sotto soglia fa fallire il controllo), slot `0` (`Intro`) con sole definizioni che attivano in `[16, 32)` (zero attivazioni `< frame 28 800`), apertura di B sempre diversa dall'apertura di A in `Structural`, pause in `{7, 17, 19}` o `{7, 15, 19}` (non contate in `PatternHistoryWindow`), zero famiglie il cui ruolo guida tace nello slot e ripartizione round-robin fra famiglie dei fino a `16` candidati/slot con chiavi distinte | D-M3-04 | **fatta** il 2026-12-22 ([appunti](m3/generator.md) §4): 100 su 100 |
| NT-16 | M3.2b, M3.2e | A tempo costante su `40..300 BPM` in `4/4`, `3/4`, `3/8` (e metro minimo `1/16`, `K = 12`) e, in `4/4` (e metri con `>= 6` sed./batt.), sui cambi lento → veloce `112 → 150 BPM` e `60 → 121 BPM`, finché restano frasi non ancora pianificate il coordinatore mantiene sempre `>= 48 000` frame di coda revocabile oltre $H_{\text{commit, act}}$ e zero consegne tardive; `BPM < 40` o `> 300` rifiutati | D-M3-07 | **parte M3.2e fatta** il 2026-12-16 ([appunti](m3/music.md) §4); **parte M3.2b fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b), con un coordinatore simulato; **parte M3.4 fatta** il 2026-12-22 con quello vero ([appunti](m3/game.md) §3) |
| NT-17 | M3.2b, M3.2e | Partizione esatta `F_expose < F_now + 9 600` (fissato) contro `>=` (revocabile): un `SetTempoMap` sopravvenuto lascia invariati al frame i pattern fissati (`committedBeforeTempoChange`) e revoca/riallinea sulla nuova griglia tutti quelli revocabili | D-M3-07 | **parte M3.2e fatta** il 2026-12-16 ([appunti](m3/music.md) §4); **parte M3.2b fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b); **parte M3.4 fatta** il 2026-12-22, con `committedBeforeTempoChange` ([appunti](m3/game.md) §2 e §3) |
| NT-18 | M3.2b, M3.4 | Con consegna del piano ritardata oltre la scadenza, scatta `RecoveryWindow` + fallback musicale senza bloccare audio o tick, registrando `planner_deadline_miss` e impostando `pureSeedEligible = false` in Pure Seed | D-M3-07 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §2 e §3); parte M3.2b lo stesso giorno ([appunti](m3/core.md), M3.2b) |
| NT-19 | M3.2b | Un pattern in cui preavviso, attivazione e fine di una minaccia non cadono in tre tick crescenti è scartato | ADR-0011, P-10 | **fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b) |
| NT-20 | M3.3 | Nessun muro nei livelli dei seed `100..199` | ADR-0011, A-01 | **parte M3.3 fatta** il 2026-12-22 ([appunti](m3/generator.md) §4): il generatore non emette muri; il conteggio sul livello assemblato è NT-33, **fatta** in M3.4 |
| NT-21 | M3.3 | `CandidateGenerator::rewindTo` torna indietro di almeno 24 slot (12 frasi in orizzonte nel caso limite), pause comprese | Gemini, M3.1 giro 1 | **fatta** il 2026-12-22 ([appunti](m3/generator.md) §4) |
| NT-22 | M3.2a, M3.2d, M3.4 | Il segno del dash dura gli stessi 6 tick dell'invulnerabilità: `PlayerState::invulnerable()` letto prima del passo è falso nel primo tick del dash, letto dopo è falso nell'ultimo. Il segno legge `SimulationView::invulnerable`, che M3.4 riempie anche per `VisualProbe` | Gemini, M3.1 giro 2 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §3.1 e §3.2); parti M3.2d ([appunti](m3/visual.md) §3) e M3.2a ([appunti](m3/player.md) §4) fatte prima |
| NT-23 | M3.2a | Archi e anelli con varco: la collisione ha le estremità tagliate lungo il raggio, come il disegno di M3.2d | M3.2d | **fatta** il 2026-12-21 ([appunti](m3/player.md) §4) |
| NT-24 | M3.2b | Il pool vero sta in `engine/gameplay/hazard_pool.cpp`; quello finto di M3.2d (`tests/unit/hazard_pool_fake.cpp`) e le sue righe in `tests/CMakeLists.txt` sono tolti | M3.2d | **fatta** il 2026-12-22 ([appunti](m3/core.md), M3.2b) |
| NT-25 | M3.4 | Da dove il gioco installato legge `data/patterns`: lo decide l'owner di `main.cpp` e del `CMakeLists.txt` della radice | M3.2c | **fatta** il 2026-12-22 ([appunti](m3/game.md) §8): si cerca accanto all'eseguibile, poi salendo di cartella |
| NT-26 | M3.3 | Due ondate a cavallo di un cambio di tempo possono annunciarsi nello stesso tick: il limite di 64 annunci per tick vale per il pattern da solo, quello complessivo lo controlla la coda | M3.2c | **fatta** il 2026-12-22 ([appunti](m3/generator.md) §4) |
| NT-27 | M3.5 | Con la melodia del generatore l'ultima nota può cambiare di un'ottava (15 seed su 55 fra `100` e `199`, per esempio `102`): ascoltare se suona naturale. Nell'ascolto cieco una sessione dice «naturale», l'altra «non so» | M3.2e, secondo ascolto | **chiusa**, 2026-12-25: per il titolare l'ultima nota del `102` suona naturale |
| NT-28 | M3.4 | `LevelFormM3ProbeResult::schedulerBackpressureDrops` ripete `backpressureDrops`: tenerne uno solo | Claude, M3.2e giro 2 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §8) |
| NT-29 | M3.4 | Chi legge il manifest di `VisualProbe` controlla sia `complete` sia `missingTicks` vuoto: se la simulazione si ferma prima, `complete` da solo non basta | Gemini, M3.2d giro 1 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §3.2), per `jukebox_v1` e `play_v1` |
| NT-30 | M3.4 | Collegare il giocatore al gioco: scrivere e rileggere `input_trace_v1` in JSON (`engine/replay/`); leggere la coda dei tasti di raylib in un solo punto per frame dentro `PlayerCommandStream`; tenere uguale la sorgente attiva di `InputDispatcher` e `PlayerCommandStream`; riempire `SimulationView::invulnerable` e `nextPlayerX/Y` dal passo | M3.2a ([appunti](m3/player.md) §6) | **fatta** il 2026-12-22 ([appunti](m3/game.md) §3.1). `InputDispatcher` resta solo agli scenari diagnostici: nel gioco la sorgente è una sola |
| NT-31 | M3.4 | Il coordinatore vero rispetta l'orizzonte di NT-16; su un `SetTempoMap` revoca dal taglio, ripianifica e registra `committedBeforeTempoChange`; su `AlreadyExposed` apre la `RecoveryWindow` e registra il ritardo (NT-18). Il tick completo del gioco, con l'accoglienza di un pattern a coda piena, resta sotto 1 ms (p95, Release) | M3.2b ([appunti](m3/core.md)) | **fatta** il 2026-12-22 ([appunti](m3/game.md) §3 e §3.1): tick completo 0,0016 ms al p95 |
| NT-32 | M3.4, M3.5 | **OBS Studio, facoltativo:** video del jukebox e delle partite, per rivedere fluidità, leggibilità e momenti confusi. Strumento esterno: nessuna dipendenza del progetto, video fuori dal repository, 60 immagini al secondo, solo finestra e audio del gioco, senza microfono; per ogni video seed e commit. Prima di usarlo nella prova di D-M3-10 se ne misura il peso sul jukebox, stesso seed con e senza OBS: se gli FPS calano o compaiono sospensioni tecniche, la prova si fa senza. Non sostituisce `VisualProbe` e non misura i ritardi reali di schermo, cuffie e comandi (M5, SEM-20) | Titolare, 2026-12-22 | **fatta** il 2026-12-22: OBS non pesa né sul jukebox ([appunti](m3/jukebox.md) §4) né sul gioco ([appunti](m3/game.md) §7); in M3.5 si può usare. La ripresa ripete qualche fotogramma che il gioco non ripete |
| NT-33 | M3.4 | Il gioco passa a `validateGeneratedLevel` il numero vero dei muri del livello assemblato, mai uno zero scritto a mano, e un livello non valido si ferma con il motivo, senza provare un altro seed | M3.3 ([appunti](m3/generator.md) §4) | **fatta** il 2026-12-22 ([appunti](m3/game.md) §2 e §3) |
| NT-34 | M3.4 | Guardare nel jukebox, con il generatore vero, i ritorni del tema: 7 seed su 1 500 lo ripetono identico a vista (`377, 475, 501, 851, 942, 1123, 1408`; nessuno fra `100` e `199`), e spesso torna anche lo stesso pattern. Dire se il ritorno si riconosce e se sembra una copia | M3.3, giri 2 e 3 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §5): il ritorno si riconosce; nessuna modifica |
| NT-35 | M3.4 | Al prossimo ritocco di `test_candidate_generator.cpp`: un test per il ramo `rotate_90` del ritorno (`candidate_generator.cpp:531-540`) e il titolo del test NT-14, che cita ancora «stream isolation» | M3.3, giro 3 | **fatta** il 2026-12-22 ([appunti](m3/game.md) §8) |
| NT-36 | M3.5, M4 | Il programma delle vie d'uscita (`artifacts/m3_4_vie_di_uscita/` del checkout principale, non versionato, da conservare) si adatta prima della prova: accetta i seed `1`, `2` e `3` solo con la prova aperta, e i percorsi in `defs.h` e `b2.ps1`, che oggi puntano a `cymatica-wt/m3-core`, vanno cambiati; il calcolo si ferma al tick `8400` (70 s) e deve arrivare alla fine del livello. Serve se un momento «senza uscita» è dubbio; in M4 si confronta col validatore | M3.4 ([appunti](m3/game.md) §3.5) | parte di M3.5 **fatta** il 2026-12-25 ([dossier](M3_5_Dossier.md) §7); **aperta** la parte di M4, il confronto col validatore |
| NT-37 | M3.5 | La revisione finale (AGENTS §5.1.1) legge anche il chiarimento su «senza uscita» della prova D-M3-10 (`1e62687`), scritto dopo l'OK della revisione di M3.4 | M3.4 | **fatta** il 2026-12-25: letto da entrambi i revisori ([esiti](M3_5_Closure_Review_Prompt.md)) |

## 4. Gantt, parallelismi e dipendenze

Le durate sono **unità relative di lavoro**, non una stima di calendario: servono a leggere l'ordine e le sovrapposizioni.

```mermaid
gantt
    title M3 — sotto-fasi (unità relative, non calendario)
    dateFormat X
    axisFormat %s
    section Comune
    M3.0 Ingresso e ADR-0011 (Claude; D-M3-04/07 Gemini)   :m30, 0, 3s
    M3.1 Contratti in codice (Claude)                     :m31, after m30, 3s
    section Claude (grafica)
    M3.2d Invarianti, telegraph, debug view, VisualProbe  :m32d, after m31, 8s
    Jukebox diagnostico (brano e grafica, senza input)   :juke, after m32b m32d, 2s
    section Intercambiabile
    M3.2a Giocatore headless e D-AO-03 input              :m32a, after m31, 5s
    M3.2b Pool e scheduler per tick                       :m32b, after m31, 5s
    M3.2c Schema, registry, 5 family, transform chain     :m32c, after m31, 8s
    M3.3 Candidate generator                              :m33, after m32b m32c m32e, 5s
    section Gemini (musica)
    M3.2e Ponte musica-pattern e commit horizon           :m32e, after m31, 6s
    section Integrazione e gate
    M3.4 Livello 60-90 s e AC-AO-03 (Claude)              :m34, after m33 m32a m32d, 5s
    M3.5 Gate, playtest, review incrociata                :m35, after m34, 4s
```

**Lettura:**
- **Collo di bottiglia iniziale:** M3.0 e M3.1 sono sequenziali. Dopo M3.1 le interfacce sono congelate e cinque piste possono partire insieme.
- **Parallelo vero:** M3.2a, M3.2b, M3.2c, M3.2d e M3.2e toccano cartelle diverse.
- **Dipendenze di M3.3:** il candidate generator aspetta M3.2b (scheduler), M3.2c (pattern) e M3.2e (segnali musicali). È il percorso critico: M3.0 → M3.1 → M3.2c → M3.3 → M3.4 → M3.5.
- **Dipendenze di M3.4:** l'integrazione aspetta anche M3.2a (il giocatore) e M3.2d (la grafica).
- **Con due agenti e il titolare:** al massimo **tre piste attive insieme** su questa macchina, per CPU e attenzione. Un ordine ragionevole:
  - Claude su M3.2d;
  - Gemini su M3.2e;
  - una pista intercambiabile alla volta, prima M3.2c (percorso critico), poi M3.2b e M3.2a.

  Così le tre piste intercambiabili vanno in serie: M3.2b finisce dopo M3.2c, e M3.3 parte più tardi di quanto mostra il Gantt. Il percorso critico diventa M3.2c → M3.2b → M3.3. Anche il jukebox, che aspetta M3.2b, slitta.

  **Dal 2026-12-16** M3.2b (Claude) e M3.2a (Gemini) vanno insieme: usano file diversi e Gemini ha finito M3.2e.
- **Jukebox:** dopo M3.2b (pool e scheduler) e M3.2d (render), su un flusso di prova della fixture. La versione con i pattern generati arriva dopo M3.3 (§3.1).

## 5. Lavoro parallelo su questa macchina: branch e worktree

### 5.1 Cosa c'è oggi fuori dal versionamento

Un worktree nuovo contiene solo i file versionati. Ecco cosa non avrebbe:

| Materiale (ignorato) | Dimensione | Si rigenera? | Serve in M3? |
|---|---|---|---|
| `build/` (cache di CMake e sorgenti FetchContent di raylib, Catch2, nlohmann/json) | 3,2 GB | sì: configure e build da zero, con rete per i sorgenti fissati | sì, ma **una per worktree** |
| `tools/pyenv/.venv/` e `tools/pyenv/wheels/` | ~290 MB | sì, dalle wheel e da `requirements-oracle.txt`; le wheel stesse non sono versionate | solo per gli script di analisi |
| `artifacts/cacp/` (manifest, WAV, PNG degli scenari) | 9,5 GB | sì, rieseguendo gli scenari | solo gli output nuovi |
| `artifacts/expert_listening/`, `artifacts/sealed/`, `CHIAVE_*`, `artifacts/expert/` (produzione dell'esperto) | ~2 GB | **no:** pacchetti firmati, chiavi, materiale non nostro | **no**, e non devono circolare (R10 di D-M2-55) |
| `.claude/launch.json`, `.claude/settings.local.json` | piccoli | no (impostazioni locali) | sì, se si usano i preview o i permessi |
| Cartelle fuori dal repository (per esempio le consegne cieche sul Desktop) | — | no | no |

I due worktree **vecchi** di M2.4 in `.claude/worktrees/` (`agent-a778…` e `agent-a871…`, fermi a `e88a898`) sono stati **archiviati e rimossi in M3.0a**, con l'autorizzazione del titolare. Le loro modifiche sono salvate come patch in `artifacts/scartato_worktree_*.patch`; i branch restano (`docs/progress.md`, voce M3.0a).

### 5.2 Regole proposte (D-M3-08)

> **Cambiata dal titolare il 2026-12-16:** un branch per lavoro e una cartella per sviluppatore (AGENTS §6.3). Dei punti qui sotto è superato il 2; gli altri valgono.

1. **Il checkout principale** (`cymatica`, su `main`) resta l'**unica casa del materiale non rigenerabile**: artifacts storici, chiavi, pacchetti sigillati, venv. Lì si fanno i merge, le prove sul device, gli ascolti e le verifiche integrate. Nessun agente sviluppa direttamente su `main` mentre ci sono piste aperte.
2. **Un worktree per pista**, fratelli del repository e fuori da esso:
   - `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-visual`, branch `m3/visual` (Claude);
   - `...\m3-music`, branch `m3/music` (Gemini);
   - `...\m3-core`, branch `m3/core` (pista intercambiabile del momento).

   L'app di Claude può crearli anche da sé, in `.claude/worktrees/`: stessa regola, una pista per worktree.
3. **Build:** ogni worktree ha **la sua cartella `build/`**. Due build che condividono gli oggetti si corrompono a vicenda. Per non riscaricare raylib, Catch2 e nlohmann/json:
   - un'unica copia in sola lettura dei sorgenti fissati;
   - `scripts/build.ps1` passa a CMake `FETCHCONTENT_SOURCE_DIR_RAYLIB`, `…_CATCH2`, `…_NLOHMANN_JSON` e `FETCHCONTENT_FULLY_DISCONNECTED=ON` solo se è impostata una variabile d'ambiente (per esempio `CYMATICA_DEPS_SRC`) che punta a quella copia;
   - senza la variabile, la build resta quella di oggi.

   `CMakePresets.json` non cambia. Un `CMakeUserPresets.json` non basterebbe: non può ridefinire `x64-release` o `x64-debug`, e un preset con un altro nome sarebbe ignorato da `scripts/build.ps1`.

   Non si condivide `FETCHCONTENT_BASE_DIR` per intero: contiene anche le build delle dipendenze. miniaudio è già nel repository (`third_party/`). Lo script che prepara tutto (`scripts/new_worktree.ps1`) è uno strumento nuovo, da approvare con D-M3-08.
4. **Python:** nessuna copia del venv. Gli script si lanciano con il percorso assoluto dell'interprete del checkout principale, `…\cymatica\tools\pyenv\.venv\Scripts\python.exe -I -B`. È più semplice di una junction e non crea collegamenti nascosti.
5. **`artifacts/` resta separata e vuota in ogni worktree.** Gli output dei test non si sovrascrivono fra piste. Un dato storico si legge per percorso assoluto, in sola lettura; `sealed/` e le chiavi mai.
6. **Niente si perde alla rimozione del worktree:**
   - si committa spesso sul branch della pista;
   - un output che va conservato si archivia in `docs/research/experiments/…`, come oggi, o si copia nell'`artifacts/` del checkout principale prima di chiudere la pista;
   - un worktree si rimuove solo dopo il merge e dopo un `git status` pulito.
7. **File condivisi.** `CMakeLists.txt` di primo livello, `apps/cymatica_game/main.cpp`, `docs/progress.md` e gli ADR li modifica **un solo owner alla volta**:
   - M3.1 per CMake;
   - M3.4 per `main.cpp`;
   - per `progress.md`, chi fa il merge.

   Ogni pista tiene i propri appunti in `docs/m3/<pista>.md`, e il loro contenuto entra in `progress.md` al merge (AGENTS §6.3).
8. **Merge:**
   - una PR verso `main` per ogni incremento verde, con il push del branch fatto dal titolare (AGENTS §6.3). La CI Windows parte da sola sulle PR verso `main` (`windows-ci.yml`) e il repository è pubblico, quindi i runner non hanno costo;
   - la CI completa si lancia sul branch con `workflow_dispatch`;
   - dopo ogni merge, l'altra pista fa rebase su `main`;
   - la review dell'altro agente arriva prima del merge.
9. **Gemini e l'ascolto cieco:** invariati. Le sessioni cieche si aprono su una cartella fuori dal repository con il solo pacchetto (D-M2-55), mai su un worktree.

### 5.3 CI (richiesta del titolare, 2026-12-09)

**Oggi:**
- la CI ordinaria gira su ogni push e PR verso `main`: Release completa e Debug senza `[slow]`, circa 7 minuti;
- la CI completa gira ogni notte, anche senza cambiamenti (circa 30 minuti), e a richiesta.

In Debug il tempo va quasi tutto in `[slow]`, cioè nei pacchetti di valutazione v1–v4 e nei loro test di compatibilità.

**Proposta, da approvare:**
- **La notturna gira solo se `main` è cambiato** dall'ultima esecuzione riuscita; resta lanciabile a richiesta, ed è obbligatoria prima della chiusura di una fase.
- **Nessun test di M2 si cancella.** I test dei pacchetti v1–v3 e del checker proteggono la rigenerazione delle evidenze firmate (D-M2-69, sessioni cieche archiviate).
  - Prendono un'etichetta `[m2_archive]`: restano nella Release ordinaria, perché lì costano poco, e nella completa.
  - Escono dalla Debug ordinaria, come oggi `[slow]`.
- **I test nuovi di M3 hanno etichette proprie** (`[gameplay]`, `[patterns]`, `[render]`), così ogni pista può lanciare in locale solo i suoi.
- **Dettagli per l'implementazione** (osservazioni della review di M3.0a): `[m2_archive]` va solo sulle generazioni pesanti dei pacchetti, mentre i test rapidi del checker restano nella Debug ordinaria; la notturna confronta `github.sha` con l'`head_sha` dell'ultima esecuzione riuscita di `windows-ci-full.yml`, non con una finestra di 24 ore.
- **CI sui branch delle piste:** basta la PR verso `main`; per un controllo prima della PR, `workflow_dispatch` sul branch.

## 6. Sviluppo in remoto

| Ambiente | Cosa offre (documentazione letta il 2026-12-09) | Cosa non può fare per CYMATICA |
|---|---|---|
| **Sessioni cloud di Claude Code** ([ambienti cloud](https://code.claude.com/docs/en/cloud-environments.md)) | VM Ubuntu 24.04 x86_64 con GCC, Clang, CMake, Ninja e Python. Script di setup fino a 5 minuti, con snapshot riusato. Rete «limited» di default (registri dei pacchetti, GitHub). Circa 4 vCPU, 16 GB e 30 GB. Clone fresco del repository; push solo di branch; `gh pr` bloccato (GraphQL), REST ammesso | La build è MSVC `/W4 /WX` e i preset hanno `condition: Windows`, quindi oggi il configure fallisce. Mancano WASAPI e il device audio. Niente GPU documentata, quindi niente render OpenGL né `VisualProbe` reale. **Nessun file ignorato:** niente venv, wheel, artifacts |
| **Jules di Google** ([ambiente](https://jules.google/docs/environment/)) | VM Ubuntu temporanea, con gcc 13, clang 18, CMake 3.28, Ninja e Python 3.12. Setup «Run and Snapshot» riusato per i task successivi | Gli stessi limiti: niente Windows documentato. La pagina non dice nulla su rete né su come tornano i risultati |
| **GitHub Actions Windows** (già in uso) | `windows-2025`, MSVC, build e test headless su ogni PR verso `main` e su richiesta | Non fa sviluppo interattivo, non ha audio né GPU utili; serve solo a verificare |
| **Controllo remoto di questa macchina** (sessioni di Claude seguite da un altro dispositivo; per Gemini, l'IDE locale) | Il lavoro gira qui: MSVC, GPU, audio, artifacts e venv. Cambia solo il posto da cui lo si segue | Dipende dalla macchina accesa; non aggiunge capacità di calcolo |

**Lettura:**
- Il remoto Linux ha senso **solo** per il lavoro che non ha bisogno di Windows:
  - documenti, ADR e ricerca;
  - script Python, con le dipendenze installate dal registro;
  - **la logica C++ pura** di M3.2a, M3.2b, M3.2c e M3.3 (schema, registry, pool, scheduler, generatore, fisica a 120 Hz). Questa però richiede D-M3-09.
- **D-M3-09, preset Linux headless opzionale:**
  - **Cosa prevede:** un preset Clang o GCC senza la condizione Windows, che compila solo le librerie e i test senza device. I test con golden legati alla toolchain MSVC (ADR-0001: PCM e hash) si marcano ed escludono su Linux.
  - **Vantaggi:** lavoro remoto per le piste pure, e un primo controllo di portabilità, utile al target Android da preservare.
  - **Costi:** un preset in più da mantenere, warning di un secondo compilatore, e forse una CI Linux. È un cambiamento d'infrastruttura, quindi serve l'approvazione esplicita del titolare (AGENTS §2).
  - **Raccomandazione:** non introdurlo all'ingresso. Con i worktree locali, le PR e la CI Windows il parallelismo c'è già. Va riconsiderato se le piste pure finiscono ad aspettare la macchina locale.
- **Restano sempre locali:** la build MSVC che fa fede, render e `VisualProbe`, l'audio, lo smoke run, il playtest del livello e gli ascolti.

## 7. Parere di Gemini (2026-12-09) e come è integrato

- **Accolti:**
  - il collo di bottiglia iniziale sugli header (M3.1);
  - le piste disgiunte per cartella;
  - un solo owner per i file condivisi;
  - `build/` separata per worktree e `artifacts/` isolata;
  - le voci ereditate da M2.5 in M3;
  - la valutazione realistica del remoto Linux, e la CI Windows come braccio remoto di verifica.
- **Corretti dopo una verifica nel repository:**
  - miniaudio non arriva da FetchContent, è in `third_party/`;
  - condividere l'intero `FETCHCONTENT_BASE_DIR` fra build concorrenti non è sicuro, perché contiene anche le build delle dipendenze: si condividono solo i sorgenti (§5.2, punto 3);
  - per il venv si preferisce il percorso assoluto alla junction;
  - CL-MM-07 resta a M6 (ADR-0007 §8.2), non a M3.
- **Aggiunti:**
  - D-M3-07 (commit horizon);
  - D-M3-10 (piano del playtest);
  - i worktree vecchi in `.claude/worktrees/`, poi archiviati e rimossi in M3.0a;
  - il limite di tre piste attive insieme.

## 8. Cosa serve dal titolare

1. Autorizzare l'ingresso di M3 e questa organizzazione, o correggerla.
2. Confermare la ripartizione: musica a Gemini (M3.2e, D-M3-04, D-M3-07), grafica a Claude (M3.2d, D-M3-01, M3.4), il resto intercambiabile.
3. Decidere D-M3-08 (worktree, script di preparazione, variabile d'ambiente in `scripts/build.ps1`) e, se lo vuole, D-M3-09 (preset Linux).
4. Approvare le voci del giocatore elencate in D-M3-05 e la proposta sulla CI (§5.3).

Dopo l'approvazione: ADR-0011 con D-M3-01..11, poi M3.1.

### 8.1 Decisione del titolare (2026-12-09)

«Sul paragrafo 8 approvo le tue proposte. Per D-M3-05 in particolare decidiamo insieme. […] La parte di Gemini di M3.0 la possiamo fare anche sequenziale, il vero parallelismo è in M3.2.»

1. **Ingresso di M3 e organizzazione:** approvati.
2. **Ripartizione:** confermata.
3. **D-M3-08:** approvata.
4. **D-M3-09:** non ora, come raccomandato.
5. **CI (§5.3):** approvata.
6. **D-M3-05:** da decidere insieme al titolare, partendo dalle opzioni preparate da Claude.
7. **M3.0 in sequenza:** la parte di Gemini (D-M3-04, D-M3-07) segue quella di Claude. Il parallelismo vero comincia con M3.2.

### 8.2 D-M3-05: voci del giocatore decise con il titolare (2026-12-09)

Claude ha proposto un'opzione raccomandata per ogni voce; il titolare ha scelto. Criterio: in M3 la regola più semplice da validare in M4; la sensazione di gioco va a M5.

| Voce | Decisione | Alternativa scartata |
|---|---|---|
| Muri durante il dash | **Solidi:** il dash si ferma al contatto, con lo sweep. Il formato dei pattern potrà marcare un muro come attraversabile, ma in M3 nessun pattern lo usa | Muri attraversabili: ogni muro diventerebbe superabile, con un level design e un validatore più complessi |
| Proiettili e altri danger durante il dash | Attraversabili per i 6 tick di invulnerabilità (`PlayerProfile_v1`) | — |
| Dash senza direzione | **Ultima direzione di movimento;** all'inizio della partita, verso l'alto | Nessun dash: la pressione d'istinto andrebbe sprecata |
| Dash obbligatorio | **Mai in M3:** ogni pattern a policy fissa è superabile anche solo con il movimento. La regola per preset si decide in M4 (open question 7) | A volte obbligatorio: il livello andrebbe validato a mano prima di M4 |
| Diagonale e levetta | Stessa velocità in ogni direzione; con la levetta, velocità proporzionale all'inclinazione con una zona morta; nessuna inerzia | — |
| Attivazione | Alla pressione, al tick successivo; nessun annullamento | — |
| Dash durante il recupero | Rifiutato e non memorizzato; il Seme mostra che il dash non è pronto | Memoria breve: rinviata a M5 |
| Pressione lunga, anteprima, destinazione col mouse | Non in M3: solo la pressione breve a distanza fissa. Anteprima su comando separato e destinazione variabile in M5, con revisione di `PlayerProfile_v1` e regressioni di M4 | — |
| Bordo della piastra | Il dash non lo supera mai: si ferma al bordo | — |
| Aiuto all'atterraggio | Nessuno in M3; in M5 | — |
| Comandi | Tastiera (WASD o frecce più un tasto dash) e gamepad, con la stessa fisica; il mouse col puntatore in M5 | — |

**Stato:** decise dal titolare; regole e valori ora in [`PlayerProfile_v1`](player_contract_m1.md) §6. Testo originale: in ADR-0011 diventano `accepted for implementation`, con i valori iniziali in unità e i criteri di verifica (per esempio la zona morta e il tasto dash), insieme all'allineamento di DESIGN §6.2.1 e a un'aggiunta a `PlayerProfile_v1`.

#### Da riesaminare all'ingresso di M4 (richiesta del titolare, 2026-12-09)

Le semplificazioni di D-M3-05 valgono per M3. All'ingresso di M4, prima di congelare le regole su cui il validatore certifica i pattern, si riesamina ogni voce. Per ciascuna si registra l'esito: confermata, cambiata in M4 (con le regressioni del validatore), oppure rinviata a M5 con il motivo. ADR-0011 riporta questo elenco, e l'ingresso di M4 lo legge. **Dal 2026-12-09 l'elenco che fa fede è [`deferred_decisions.md`](deferred_decisions.md)**, che comprende queste voci (SEM-01..07) e quelle delle altre decisioni.

| Voce semplificata in M3 | Domanda per M4 |
|---|---|
| Muri sempre solidi | Introdurre muri attraversabili con il dash («cambiare fase», DESIGN §6.2)? Con quale segnale visivo e con quale regola per il validatore? |
| Dash mai obbligatorio | Per quali preset il dash diventa obbligatorio (open question 7)? Come lo certifica il validatore? |
| Dash da fermo nell'ultima direzione | La regola regge nei test di leggibilità? Serve un indicatore della direzione sul Seme? |
| Dash durante il recupero rifiutato, senza memoria | Serve una memoria breve della pressione? Con quale finestra in ms, e con che effetto sulla raggiungibilità? |
| Solo pressione breve a distanza fissa | Anteprima su comando separato e destinazione variabile, per esempio col mouse: in M4, oppure in M5 con la revisione di `PlayerProfile_v1`? |
| Nessun aiuto all'atterraggio | Raggio di correzione e fallback (DESIGN §6.2.1): in M4 nel modello del validatore, oppure in M5? |
| Nessuna inerzia | Modificatori di movimento per archetipo (DESIGN §6.1): esclusi dal validatore di M4, oppure da modellare? |
