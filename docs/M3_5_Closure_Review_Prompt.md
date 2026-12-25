# Prompt della revisione finale di M3 (`m3/gate`)

Da AGENTS §5.1.1 e dal [piano di M3.5](M3_5_Gate_Plan.md) §5.3. Due revisori, in sola lettura, **uno dopo l'altro** perché entrambi compilano nella stessa cartella: prima Gemini, poi Claude in una chat nuova. L'autore, Claude, resta fermo mentre lavorano. Si incolla sotto il blocco «Revisore» di [M3_2_Start_Prompts.md](M3_2_Start_Prompts.md), con **un'eccezione**: i seed 1, 2 e 3 qui si possono usare, perché la prova è aperta e finita. I seed 4, 5 e 6 no.

## Giro 1

Sei un revisore indipendente della **chiusura di M3**. Sola lettura: **non modificare file, niente commit né push**.

### Cosa leggere

- **Cartella e branch:** `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, `m3/gate`. **Commit:** l'ultimo del branch, quello che contiene questo prompt. Annotalo con `git rev-parse HEAD`: i due OK devono valere per lo stesso commit.
- **Il codice è quello della prova, più una correzione.** `git diff --stat 352c5bf..HEAD -- . ':!docs'` deve mostrare solo i sei file di DIF-M35-02, elencati nel Giro 2. Se ne mostra altri, fermati e dillo.
- **Da dove partire:** [dossier](M3_5_Dossier.md). Poi specifica §32, Milestone 3; DESIGN §6.2.1 e §13; [ADR-0011](adr/0011-m3-entry-decisions.md); [M3_0_Decisions_Proposal.md](M3_0_Decisions_Proposal.md) §5; [note NT](M3_Entry_Proposal.md) §3.2; [semplificazioni](deferred_decisions.md); [appunti del gate](m3/gate.md); [prova D-M3-10](research/experiments/m3_5_playtest/README.md).
- **Non aprire** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.

### Perimetro

| Revisore | Cosa |
|---|---|
| Gemini | tutta M3: `git diff 9c0aacf...m3/gate`, dalla chiusura di M2 |
| Claude, chat nuova | il codice scritto da Gemini, sotto, più i punti 1, 6 e 7 |

Codice scritto da Gemini:

- **Ponte musicale e brano (M3.2e):** `engine/audio/level_form_m3.*`, `music_pattern_bridge.cpp`, `planning_horizon.*`, le modifiche a `music_planner.*`; `engine/cacp/level_form_m3_probe.*`; `test_m3_level_form.cpp`, `test_m3_music_bridge.cpp`, `test_m3_planning_horizon.cpp`.
- **Giocatore (M3.2a):** `engine/gameplay/player.cpp`; `engine/core/input_dispatcher.*`, `input_frame.*`, `player_command_stream.*`; `test_player.cpp`, `test_player_commands.cpp`.
- **Generatore e validatore (M3.3):** `engine/generation/candidate_generator.cpp`, `level_validator.*`; `test_candidate_generator.cpp`.

### Cosa verificare

1. **Norme.** Ogni criterio del dossier §2 ha una prova vera sul commit giusto; nessun criterio è indebolito. Leggi il chiarimento su «senza uscita» (`1e62687`, NT-37), arrivato dopo la revisione di M3.4. È coerente con «nessun pattern di M3 richiede il dash» (DESIGN §6.2.1)? È stato scritto prima di aprire la prova (`352c5bf`)?
2. **Calcoli.** Confini di tick e campione, nessuna deriva, chiavi deterministiche, nessun test che si dà ragione da solo.
3. **Tempo reale.** Nel callback audio nessuna allocazione, attesa, file o ciclo senza limite.
4. **Robustezza.** File rovinati, pool e coda pieni, cambi di tempo, ritardi, nessun avviso.
5. **Verifica.** Esegui tu i comandi qui sotto e riporta i numeri.
6. **Prova del titolare.**
   - Controlla le impronte (`SHA256SUMS`) e rileggi le otto partite con `--check-replay`.
   - Ricontrolla almeno un livello con `escape_routes --reaction --verify`, e almeno due colpi della tabella dei momenti segnalati.
   - Il verdetto segue le soglie scritte, una per una? Le risposte nella scheda sono quelle dell'originale?
   - I limiti sono dichiarati tutti? In particolare: la partita col pad è stata giocata dopo le altre, a livello conosciuto, e dopo le risposte; per quella partita c'è solo la domanda 3, chiesta a verdetto già scritto.
7. **La precisazione arrivata dopo la prova (S-M3-14).** A partite finite il titolare ha chiesto che il percorso sia raggiungibile da qualunque punto. È registrata come richiesta per il validatore di M4 e misurata solo a titolo informativo. **Controlla che non abbia cambiato le soglie né G-5:**
   - confronta il testo di D-M3-10 §5 e di G-1..G-5 con quello di prima della prova: `git diff 352c5bf..HEAD -- docs/M3_0_Decisions_Proposal.md docs/M3_5_Gate_Plan.md` dev'essere vuoto;
   - il verdetto non la usa, né a favore né contro;
   - dossier, README della prova, ADR-0011, SEM-02 e SEM-57 dicono tutti che è arrivata dopo.
8. **Semplificazioni e note.** Ogni NT, SEM e S-M3 ha un esito o una destinazione; i suggerimenti nuovi (S-M3-14..18, SEM-61) dicono quello che ha scritto il titolare; i limiti sono onesti.

### Comandi

```powershell
$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
```

```powershell
.\scripts\build.ps1 -Config Release -Clean -Test -Headless -WarningsAsErrors
```

```powershell
.\scripts\build.ps1 -Config Debug -Clean -Test -Headless -WarningsAsErrors
```

```powershell
ctest --test-dir build\x64-release -L "gpu|device|perf" -j 1 --output-on-failure
```

```powershell
.\scripts\build.ps1 -Config Release -Run -SmokeSeconds 4 -WarningsAsErrors
```

```powershell
Get-ChildItem docs\research\experiments\m3_5_playtest\level_*.json | ForEach-Object { build\x64-release\apps\cymatica_game\cymatica_game.exe --check-replay $_.FullName }
```

`escape_routes` si compila come dice il [suo README](../tools/escape_routes/README.md); ogni livello richiede circa un minuto e 12 thread, quindi uno alla volta. Le verifiche che chiudono M3 si rifanno comunque su `main` (piano §4).

### Formato della risposta

1. Commit letto, comandi eseguiti e numeri.
2. Un esito per ognuno degli otto punti, con `file:riga` riletto. Separa ciò che hai verificato da ciò che deduci.
3. Difetti: sigla `DIF-M35-NN` **a partire da 03**, gravità (HIGH, MED, LOW), `file:riga`, prova, correzione proposta.
4. Osservazioni non bloccanti, a parte.
5. Elenco di ciò che non hai verificato.
6. Verdetto: **OK** solo con zero difetti aperti, altrimenti **NON OK**.

## Esito del giro 1, Gemini

**OK**, zero difetti su `d0ef800`, 2026-12-25, riportato dal titolare; versione del modello e livello di ragionamento non indicati. Le quattro osservazioni sono state verificate e accolte:

| | Osservazione | Esito |
|---|---|---|
| 1 | NT-36 «aperta» nella tabella e «fatta» nel dossier | corretta in entrambi: parte di M3.5 fatta, parte di M4 aperta |
| 2 | 21 test `[gpu]` nel dossier, ora sono 22 | corretta; i numeri definitivi si scrivono su `main` |
| 3 | un test di troppo nei conteggi di `gate.md` §7.4 | corretta: 537 e 538 |
| 4 | commento superato in `test_arena_renderer.cpp` | corretta |

## Giro 2, Gemini: DIF-M35-02

Dopo il tuo OK il codice è cambiato: l'autore ha trovato un difetto che nel giro 1 non era emerso ([gate.md](m3/gate.md) §7.6). Rivedi **solo la differenza**, `git diff d0ef800..HEAD`, sull'ultimo commit del branch. Restano validi le regole e i divieti del giro 1.

File cambiati fuori da `docs`:

- `apps/cymatica_game/cymatica_game.manifest` (nuovo), `apps/cymatica_game/CMakeLists.txt`, `apps/cymatica_game/data_path.cpp` (solo un commento);
- `tests/check_game_folder_names.cmake` (nuovo), `tests/CMakeLists.txt`, `tests/unit/test_arena_renderer.cpp` (solo un commento).

Verifica:

1. La causa è quella descritta? Guarda `GetApplicationDirectory` di raylib (`rcore.c`) e `findPatternsDirectory`.
2. Il manifest arriva davvero dentro l'eseguibile, e non toglie quello che il linker mette da solo? Ci sono altri punti del gioco in cui un percorso passa da una codifica all'altra?
3. Il test può fallire per il motivo giusto? Per provarlo senza modificare file: lancia `check_game_folder_names.cmake` su un eseguibile compilato da `d0ef800`, se ne hai uno; altrimenti dillo.
4. Nient'altro è cambiato: partite, livelli e soglie. Le otto partite restano identiche.
5. Le quattro osservazioni sono state chiuse bene?

Comandi: quelli del giro 1, tranne `escape_routes`, il cui codice non è cambiato. Formato: commit letto, numeri, esito dei cinque punti, difetti da `DIF-M35-03`, ciò che non hai verificato, verdetto.

## Esito del giro 2, Gemini

**OK**, zero difetti su `dec177f`, 2026-12-25, riportato dal titolare; versione del modello e livello di ragionamento non indicati. Numeri suoi: Release e Debug da zero 539 su 539, `gpu`, `device` e `perf` 39 su 39, avvio con finestra, otto partite identiche, nessun avviso.

| | Osservazione | Esito |
|---|---|---|
| 1 | raylib tiene al massimo 260 caratteri per la cartella del programma: oltre, i dati possono non trovarsi | vera, c'era già prima: limite noto, scritto in [gate.md](m3/gate.md) §7.6 |
| 2 | il manifest vale solo per il gioco, non per i test né per `escape_routes` | voluto: non si distribuiscono |

La prova che non ha potuto fare, il test nuovo sul gioco di `d0ef800`, l'aveva fatta l'autore prima di correggere: falliva nelle due cartelle con accenti e altri alfabeti, passava in quella senza.

## Revisione di Claude, sessione separata

**OK**, zero difetti su `dec177f`, 2026-12-25, riportato dal titolare. Claude Opus 5.6; livello di ragionamento non indicato con certezza. Ha letto il codice scritto da Gemini, le norme e la prova. **Non ha rifatto i test completi**, per scelta del titolare: li aveva appena eseguiti Gemini sullo stesso commit. Ha rifatto il livello 3 e la partita senza dash di quel livello, con uscite identiche a quelle salvate.

Le sette osservazioni, ricontrollate dall'autore:

| | Osservazione | Verifica | Esito |
|---|---|---|---|
| 1 | se la melodia d'autore viene rifiutata nessuno se ne accorge: `level_form_m3.cpp:358` e `level_coordinator.cpp:183` non guardano `melodyTableRejected` | vero. Oggi non succede: 0 su 15 360 frasi, misura del revisore, non rifatta | SEM-62, prima di toccare il pianificatore |
| 2 | due controlli non possono fallire: `test_player_commands.cpp:218-221` e `test_m3_music_bridge.cpp:392` | vero il primo. Il secondo fallirebbe solo se i sorteggi avessero una memoria, che oggi non hanno | SEM-62 |
| 3 | la sonda musicale rifiuta i seed 1–3 ma non 4–6 | vero. La chiamano solo i test, mai con 4–6 | SEM-62 |
| 4 | frasi superate in `game.md` | vero | corretta, con la data |
| 5 | `player.md` cita la capacità 4096, oggi 16 384 | vero | corretta |
| 6 | AGENTS §1 dice ancora «M3.0» | vero | si aggiorna su `main`, alla chiusura di M3 |
| 7 | DESIGN §6.2.1 non dice che «nessun pattern richiede il dash» vale per il percorso intero, non da ogni punto | vero | all'ingresso di M4, insieme a S-M3-14, che riguarda la stessa frase |

**I due OK valgono per lo stesso commit, `dec177f`.** Dopo cambiano solo documenti.
