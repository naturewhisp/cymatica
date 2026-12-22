# Jukebox, primo tempo: appunti

- **Branch:** `m3/jukebox`, base `e00fef8`. **Autore:** Claude. **Revisore:** Gemini, sessione nuova.
- **Decisioni:** D-M3-11 e P-03 (ADR-0011). Nessun valore qui è `validated`.
- **Stato:** pronto per la revisione.

## 1. Cosa fa

Il brano `LevelFormM3_v1` e delle minacce di prova, visti e sentiti insieme. Niente giocatore, niente collisioni.

| File | Cosa fa |
|---|---|
| `engine/cacp/jukebox.h`, `jukebox.cpp` | `JukeboxRun`: brano, comandi al motore, `PlanScheduler` e `HazardPool`, vista da disegnare. Non conosce raylib. Lo usano sia il dal vivo sia la cattura |
| `engine/cacp/jukebox_scenario.cpp` | `runJukeboxV1`: immagini, WAV, due manifest e controlli |
| `apps/cymatica_game/jukebox_app.*` | Opzioni, finestra, scheda grafica, riga finale |
| `apps/cymatica_game/main.cpp` | Un include, una riga in testa a `main` e il nome nell'elenco degli scenari |

Nessuna dipendenza nuova, nessuna interfaccia di M3.1 cambiata, `engine/generation/` non toccato. `cymatica_cacp` ora collega `cymatica_gameplay` e `cymatica_generation`; l'app collega `cymatica_graphics`.

**Comandi** (dalla radice del repository, seed da 100 in su):

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100
```

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 100
```

Dal vivo gli unici tasti sono P (pausa) ed Esc. `--jukebox-from-tick <tick>` sposta la finestra di 10 s delle immagini.

## 2. Scelte

- **Minacce di prova.** I dieci pattern del catalogo in ordine fisso, prima i corti e poi i lunghi, due giri su 20 slot. Parametri di base, nessuna trasformazione, nessun sorteggio. La musica dà gli istanti delle ondate, non sceglie il pattern. I corti sono primi perché nel primo slot la prima battuta è senza attivazioni e i lunghi non ci stanno.
- **Un solo punto per M3.4.** `JukeboxRun` riceve le minacce da un `ThreatSource`, con gli stessi ingressi di `CandidateGenerator::generateSlot`. Si cambia la riga `threats_ = testThreats(...)` in `jukebox.cpp`.
- **Slot rifiutato:** resta vuoto, con il motivo nel manifest, e il brano continua.
- **Figura della piastra:** è quella del pattern esposto per ultimo fra quelli che ne hanno una, finché durano le sue minacce; poi nessuna.
- **Due orologi dal vivo.** Le note seguono `renderCursor`; il disegno segue `presentationCursor`, che è una stima e avanza a blocchi. `PresentationFollower` la segue con l'orologio della finestra, corregge poco per volta, non torna indietro e non supera l'audio reso. I tick si eseguono uno alla volta, senza saltarne.
- **Avvio.** Tempo, `Start` e prime note sono in coda prima che il dispositivo chieda il primo blocco. Il tono diagnostico è a volume 0.
- **Pausa.** P è ignorato finché il motore non ha risposto alla richiesta precedente, e a brano finito.
- **Titolo della finestra:** «MINACCE DI PROVA», seed, brano, versioni e build. Niente scritte sull'immagine.
- **Manifest:** `mapping_mode` = `test_cycle`, che non è un `MappingMode`.
- **Sincronia controllata sulle note suonate**, non sul piano: ogni ondata o cade su una nota del ruolo guida, oppure quel ruolo tace nella prima metà della finestra e l'ondata parte all'inizio. Le note vengono dal registro degli eventi applicati dal motore.

## 3. Prove

| Controllo | Esito | Dove |
|---|---|---|
| Il WAV del seed 100 è identico, campione per campione, a quello di M3.2e | SHA-256 `c2ad8c65…66f2`, uguale | test «images, WAV and manifest of one plan» e cattura |
| Attivazioni e note sugli stessi tick | seed 100: 60 ondate, tutte spiegate; quelle su una nota hanno scarto di 0 tick (`max_lead_note_tick_offset`) | `jukebox_v1_manifest.json` |
| NT-29: la cattura fallisce se manca un'immagine, anche con `complete` vero | sì | test «does not pass with a lost image» |
| Stesso seed, stesse minacce, anche con passi diversi della finestra | sì | test «same seed, same threats» |
| Seed 100–139: 20 slot su 20 pieni, ogni pattern due volte, nessuna minaccia senza posto, piastra a riposo alla fine | sì | test «on many seeds» |
| Tre pause (sezione A, a ridosso di A→B, sezione B): stesse note, stessi frame, nessuna scartata | sì | test «pauses stop the time» |
| `jukebox_v1` su altri 12 seed e altre finestre | tutti PASS | test «on several seeds and windows» |
| Release e Debug headless, avvisi come errori | 507 su 507 in entrambe | `scripts/build.ps1`, `ctest` |
| Test della scheda grafica | 18 su 18 | `ctest -L '^gpu$'` |

**I test sanno fallire.** Quattro guasti messi apposta in `jukebox.cpp` e poi tolti: tempo di B in ritardo di un tick, ondate spostate di un sedicesimo, pausa che non aspetta la risposta, note inviate in ritardo. Ognuno fa fallire almeno un test.

**Immagini guardate da me** (seed 100 e 101). Si vede: il preavviso tratteggiato che si riempie, il pieno chiaro nel tick dell'attivazione, i frammenti alla fine; nel cambio A→B (tick 2619) la vista `debug` segna 14 minacce attive e 5 preavvisi; con `nodal.lattice` i grani disegnano la figura e le barre stanno fra le sue linee. Nessun difetto visto. Il WAV non l'ho ascoltato: tocca al revisore.

**Dal vivo**, commit `2e946b7`, comando di §4, brano intero su questo PC:

`frames=4498 seconds=75.00 avg_fps=60.0 worst_frame_ms=17.1 suspensions=0 max_ticks_per_frame=2 audio_frames=3323344 ticks=8328 finished=yes dropped_notes=0 device_period_frames=480`

Pausa, ripresa ed uscita provate mandando P ed Esc alla finestra. L'apertura della finestra costa un'immagine di 60–100 ms: per questo FPS e fotogramma peggiore si misurano dopo il primo secondo, mentre le sospensioni si contano dalla seconda immagine.

## 4. Confronto con e senza OBS (NT-32)

Da fare quando il titolare vuole; **non ancora fatto**. Il codice non sa nulla di OBS: l'eseguibile è `cymatica_game.exe`, la finestra 1280x720, F9 è libero. Il comando è lo stesso nelle due prove, e finisce da solo dopo l'intero brano del seed 100 (69 s):

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100 --smoke-seconds 75
```

1. Senza OBS: lanciare e copiare la riga `[jukebox]`.
2. Con OBS aperto: lanciare, premere F9 appena compare la finestra e di nuovo alla fine; copiare la riga.
3. Confrontare `avg_fps`, `worst_frame_ms`, `suspensions`, `max_ticks_per_frame` e `dropped_notes`. Conviene ripetere ogni caso due o tre volte.

`suspensions` conta le immagini in cui i tick da recuperare raggiungono la soglia del gioco (16). Gli altri valori delle immagini si misurano dopo il primo secondo. La riga senza OBS in §3 fa già da primo riferimento.

## 5. Cosa resta aperto

- **Ritardo fra schermo e cuffie: non misurato.** `presentationCursor` è una stima.
- **Semplificazione (AGENTS §1.2):** le minacce di prova stanno al posto del generatore. Si riapre in M3.4 con il livello vero e `--mapping`, come dice già P-03.
- **NT-11, NT-30:** non toccate.
- **NT-25:** il jukebox legge `data/patterns` dalla cartella da cui parte. Manca ancora un percorso indipendente dalla cartella.
- **NT-31:** la musica è pianificata tutta all'inizio, non a tratti. Manca la pianificazione in corsa.
- **Brano:** `LevelFormM3_v1` finora è stato sentito solo dall'ascoltatore agente.
- **Prova sul dispositivo:** il brano intero è girato qui; quella che fa fede si ripete nel checkout principale dopo l'unione (AGENTS §6.3).
- **File fuori dal versionamento:** `artifacts/cacp/jukebox_v1_seed_100/` e `_101/`. Si rigenerano con il comando di §1; non serve conservarli.
