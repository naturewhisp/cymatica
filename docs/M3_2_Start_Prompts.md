# M3.2: messaggi d'avvio delle piste

Una chat nuova per lavoro, aperta **dentro la cartella di chi lo scrive** (D-M3-08, AGENTS §6.3). Si incolla il blocco comune e, sotto, quello del lavoro. Se l'app propone di creare un worktree, va lasciato disattivato.

| Lavoro | Cartella | Branch | Chi | Revisore | Stato, 2026-12-16 |
|---|---|---|---|---|---|
| Grafica, M3.2d | `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-visual` | `m3/visual` | Claude | Gemini | revisione OK, in integrazione |
| Musica, M3.2e | `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-music` | `m3/music` | Gemini | Claude | su `main` |
| Nucleo, M3.2c | `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core` | `m3/core` | Claude | Gemini | su `main` |
| Nucleo, M3.2b | `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core` | `m3/core` | Claude | Gemini | da avviare |
| Nucleo, M3.2a | `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-music` | `m3/player` | Gemini | Claude | da avviare |

M3.2b e M3.2a vanno insieme. I nomi delle cartelle ricordano le piste di prima: `m3-core` è la cartella di Claude, `m3-music` quella di Gemini, `m3-visual` quella in più, libera dopo l'unione della grafica. Si rinominano all'ingresso di M4.

## Torre di controllo

La chat aperta su `cymatica` (`main`) coordina: prepara le PR, unisce le piste una alla volta, aggiorna `progress.md`, riscrive i messaggi e propone la roadmap al titolare. Valgono le regole di AGENTS §6.3: revisione OK, CI verde e via libera del titolare prima di ogni unione; il push è del titolare, salvo richiesta esplicita.

Il rebase di una pista lo fa la torre di controllo, solo quando la chat di quella pista è ferma e la sua cartella non ha modifiche in sospeso.

## Blocco comune

```text
Lavori a CYMATICA, milestone M3. Rispondi sempre in italiano, con parole semplici.
Leggi AGENTS.md, soprattutto §6: i commit sul branch di questa cartella sono liberi; il push, mai; su main non si lavora.

Prima di tutto controlla di essere nella cartella e sul branch della tua pista (git status). Se non è così, fermati e dillo. Il nome della cartella può ricordare un lavoro precedente: fa fede il branch.

Poi leggi:
- docs/adr/0011-m3-entry-decisions.md, che indica quale documento fa fede per ogni decisione;
- docs/M3_Entry_Proposal.md §3 e §3.2 (le note NT della tua sotto-fase: non si chiude senza il loro esito);
- gli header di M3.1 della tua pista.

Confini:
- Gli header di M3.1 sono contratti. Puoi aggiungere membri privati; per cambiare un'interfaccia fermati e spiegami perché.
- Non toccare CMakeLists.txt della radice, apps/cymatica_game/main.cpp e docs/progress.md. Nei CMakeLists del tuo modulo e dei test aggiungi solo i tuoi file.
- Gli appunti vanno nel file indicato dal blocco del tuo lavoro, in docs/m3/: cosa è cambiato, con quali prove, cosa resta aperto. Chi semplifica una meccanica la segna lì (AGENTS §1.2).
- Non aprire CHIAVE_*, NON_APRIRE, artifacts/sealed. Non usare i seed 1, 2 e 3: si usano quelli da 100 in su.
- I file fuori dal versionamento che vanno conservati si segnalano: spariscono con la cartella.

Build e test, sempre puliti da avvisi:
  $env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
  .\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
Python: C:\Users\dendo\Documents\GitHub\cymatica\tools\pyenv\.venv\Scripts\python.exe -I -B
Preferenze mie, solo da leggere (per Claude): C:\Users\dendo\.claude\projects\C--Users-dendo-Documents-GitHub-cymatica\memory\MEMORY.md

Comincia con un piano breve e aspetta il mio via.

Revisione, una sola per sotto-fase e a lavoro finito, non a ogni commit (AGENTS §6.2):
- Committa tutto sul branch, scrivi il prompt in docs/m3/<sotto-fase>_Review_Prompt.md e fermati: mentre il revisore lavora non modificare e non compilare in questa cartella.
- Il prompt dice cosa leggere (git diff main...<branch>), cosa verificare, cosa non aprire e il formato della risposta. Chiede file e riga per ogni affermazione, anche per ciò che va bene, dopo aver riletto il file.
- Verifica ogni difetto prima di accettarlo, correggi, committa e aggiungi al prompt il giro seguente. Il giro seguente va alla stessa chat del revisore.
- Dopo l'OK fermati e avvisami: PR e unione su main si preparano nella chat di coordinamento.

La tua pista:
```

## Revisore

Una chat nuova per ogni sotto-fase, aperta nella cartella della pista da rivedere; i giri seguenti restano nella stessa chat. Chi ha scritto la pista non la rivede: per il lavoro di Claude serve una sessione nuova di Gemini, per quello di Gemini una chat nuova di Claude. Sotto il blocco si incolla il prompt scritto dall'autore.

```text
Sei il revisore indipendente di una pista di CYMATICA. Rispondi in italiano.
Leggi AGENTS.md §5.1.1 e §6.2. Non modificare file, non committare, non fare push. Puoi compilare e lanciare i test.

Prima di tutto controlla di essere nella cartella e sul branch indicati dal prompt (git status). Se non è così, fermati e dillo.

- Per ogni affermazione, anche per gli OK, indica file e riga dopo aver riletto il file. Non citare nomi a memoria.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Non aprire CHIAVE_*, NON_APRIRE, artifacts/sealed. Non usare i seed 1, 2 e 3.
- Il verdetto è OK solo con zero difetti aperti.

Build e test:
  $env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
  .\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors

Il prompt della revisione:
```

## Grafica (M3.2d)

```text
M3.2d, grafica. Cartella m3-visual, branch m3/visual, appunti in docs/m3/visual.md.
Fai: le firme visive sui segnaposto, i preavvisi, la vista debug, VisualProbe con immagini e manifest.
Fonti: docs/M3_D-M3-01_Proposal.md, docs/M3_0_Decisions_Proposal.md §1.2, DESIGN §13.
Header: engine/graphics, engine/cacp/visual_probe_manifest.h, engine/gameplay/simulation_view.h.
File tuoi: engine/graphics/, engine/cacp/visual_*, i test relativi (etichetta [render]; [gpu] se serve la scheda grafica).
Note: NT-07, NT-08, NT-09, NT-10 e la tua parte di NT-22.
I pool delle minacce li scrive un'altra pista: se ti servono prima, usa dati di prova nei test e dillo.
```

## Musica (M3.2e)

```text
M3.2e, musica. Cartella m3-music, branch m3/music, appunti in docs/m3/music.md.
Fai: il ponte dalla musica ai pattern, il brano LevelFormM3_v1, gli orizzonti di pianificazione e il filtro 40-300 BPM.
Fonti: docs/M3_0_Music_Decisions_Proposal.md; ADR-0011 §2 e §3 vale su di esso.
Header: engine/core/phrase_music_context.h, engine/audio/music_pattern_bridge.h, engine/core/sim_time.h.
File tuoi: file nuovi in engine/audio/ ed engine/cacp/, i test relativi (etichetta [music_planner]). I golden di M2 non cambiano.
Note: NT-13 e la tua parte di NT-14, NT-16 e NT-17.
L'ascolto cieco di NT-13 lo prepara chi scrive, ma lo fa una sessione nuova (AGENTS §5.4).
```

## Nucleo, 1 di 3: pattern (M3.2c)

```text
M3.2c, pattern. Cartella m3-core, branch m3/core, appunti in docs/m3/core.md.
Fai: caricamento e controllo del catalogo, registro, le cinque famiglie, le trasformazioni.
Fonti: docs/M3_0_Decisions_Proposal.md §2; docs/M3_0_Music_Decisions_Proposal.md §1.3 per la copertura degli slot.
Header: engine/generation (non candidate_generator.h, che è di M3.3), engine/core/hazard.h.
File tuoi: engine/generation/, data/patterns/, i test relativi (etichetta [patterns]).
Note: NT-06.
```

## Nucleo, 2 di 3: pool e coda (M3.2b, Claude)

```text
M3.2b, pool delle minacce e coda del piano. Cartella m3-core, branch m3/core, appunti in docs/m3/core.md.
Fonti: docs/M3_0_Decisions_Proposal.md §1.1 e §3; docs/M3_0_Music_Decisions_Proposal.md §2; ADR-0011 §2, P-10.
Header: engine/gameplay/hazard_pool.h e plan_scheduler.h.
File tuoi: engine/gameplay/hazard_pool* e plan_scheduler*, i test relativi (etichetta [gameplay]; [perf] per i tempi).
In parallelo Gemini scrive M3.2a su m3/player (player.*, input_*): non toccarli. touchesPlayer è suo; se ti serve nei test, usa un valore di prova e dillo.
Note: NT-04, NT-05, NT-19, NT-24 e la tua parte di NT-16, NT-17 e NT-18.
```

## Nucleo, 3 di 3: giocatore (M3.2a, Gemini)

```text
M3.2a, giocatore senza grafica e comandi. Cartella m3-music, branch m3/player, appunti in docs/m3/player.md.
Fonti: docs/player_contract_m1.md; docs/M3_0_Decisions_Proposal.md §1.1 e §1.3; ADR-0011 §2, P-04..P-09.
Header: engine/gameplay/player.h, engine/core/player_command.h e input_*.
File tuoi: engine/gameplay/player*, engine/core/input_* e player_command*, i test relativi (etichetta [gameplay]).
In parallelo Claude scrive M3.2b su m3/core (hazard_pool*, plan_scheduler*): non toccarli. Per provare la collisione costruisci le minacce a mano nei test.
Note: NT-02, NT-03, NT-23 e la tua parte di NT-22.
```
