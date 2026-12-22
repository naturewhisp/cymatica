# Jukebox, primo tempo: appunti

- **Branch:** `m3/jukebox`, base `e00fef8`. **Autore:** Claude. **Revisore:** Gemini, sessione nuova.
- **Decisioni:** D-M3-11 e P-03 (ADR-0011). Nessun valore qui è `validated`.
- **Stato:** revisione chiusa con **OK** al giro 2 (commit `09c2828`), zero difetti aperti. Mancano PR, CI e unione su `main`: si preparano nella chat di coordinamento.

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
| Ogni nota del piano è suonata una volta, al suo frame, e nessuna in più (`notes_off_plan` = 0) | 537 su 537 nel seed 100 | manifest e test «a lost note is not a silent role» |
| NT-29: la cattura fallisce se manca un'immagine, anche con `complete` vero | sì | test «does not pass with a lost image» |
| Stesso seed, stesse minacce, anche con passi diversi della finestra | sì | test «same seed, same threats» |
| Seed 100–139: 20 slot su 20 pieni, ogni pattern due volte, nessuna minaccia senza posto, piastra a riposo alla fine | sì | test «on many seeds» |
| Quattro pause (sezione A, a ridosso di A→B, sezione B, a ridosso della fine), con blocchi da 480, 2048 e 4096 frame: stesse note, stessi frame, nessuna scartata | sì | test «pauses stop the time» |
| `jukebox_v1` su altri 12 seed e altre finestre | tutti PASS | test «on several seeds and windows» |
| Release e Debug headless, avvisi come errori | 500 su 500 in entrambe | `ctest --preset x64-release-headless` e `x64-debug-headless` |
| Test `device` e `perf` | 9 su 9 in entrambe | `ctest -L '^(device\|perf)$'` |
| Test della scheda grafica | 18 su 18 | `ctest -L '^gpu$'` |

**I test sanno fallire.** Quattro guasti messi apposta in `jukebox.cpp` e poi tolti: tempo di B in ritardo di un tick, ondate spostate di un sedicesimo, pausa che non aspetta la risposta, note inviate in ritardo. Ognuno fa fallire almeno un test. Al giro 1 se ne aggiungono due: il silenzio del ruolo guida non confrontato con il piano, e una nota mai inviata al motore (qui fallisce anche `jukebox_v1`).

**Immagini guardate da me** (seed 100 e 101). Si vede: il preavviso tratteggiato che si riempie, il pieno chiaro nel tick dell'attivazione, i frammenti alla fine; nel cambio A→B (tick 2619) la vista `debug` segna 14 minacce attive e 5 preavvisi; con `nodal.lattice` i grani disegnano la figura e le barre stanno fra le sue linee. Nessun difetto visto. Il WAV non l'ho ascoltato io; l'ascoltatore agente lo ha trovato intero, senza buchi né distorsioni evidenti (giro 1, punto 10).

**Dal vivo**, commit `2e946b7`, comando di §4, brano intero su questo PC:

`frames=4498 seconds=75.00 avg_fps=60.0 worst_frame_ms=17.1 suspensions=0 max_ticks_per_frame=2 audio_frames=3323344 ticks=8328 finished=yes dropped_notes=0 device_period_frames=480`

Pausa, ripresa ed uscita provate mandando P ed Esc alla finestra. L'apertura della finestra costa un'immagine di 60–100 ms: per questo FPS e fotogramma peggiore si misurano dopo il primo secondo, mentre le sospensioni si contano dalla seconda immagine.

## 4. Confronto con e senza OBS (NT-32)

Il codice non sa nulla di OBS: l'eseguibile è `cymatica_game.exe`, la finestra 1280x720, F9 è libero. Il comando è lo stesso nelle due prove e finisce da solo dopo l'intero brano del seed 100 (69 s):

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100 --smoke-seconds 75
```

**Misurato dal revisore** il 2026-12-22 sul commit `bffbd8c`, due corse per caso, registrazione 1280x720 a 60 immagini/s:

| Prova | `avg_fps` | `worst_frame_ms` | `suspensions` | `max_ticks_per_frame` | `dropped_notes` |
|---|---:|---:|---:|---:|---:|
| Senza OBS, 1 | 60,0 | 17,2 | 0 | 2 | 0 |
| Senza OBS, 2 | 60,0 | 18,7 | 0 | 2 | 0 |
| Con OBS, 1 | 60,0 | 17,1 | 0 | 3 | 0 |
| Con OBS, 2 | 60,0 | 17,3 | 0 | 2 | 0 |

OBS dichiara un fotogramma saltato su circa 6 400 in ciascuna registrazione. Secondo il criterio di NT-32, qui OBS non pesa: gli FPS non calano e non compaiono sospensioni. **Vale per il jukebox, su questo PC.** L'esito di NT-32 lo registra chi coordina, in M3.4 o M3.5. I video sono in `C:\Users\dendo\Videos\CYMATICA`, fuori dal repository.

`suspensions` conta le immagini in cui i tick da recuperare raggiungono la soglia del gioco (16). Gli altri valori delle immagini si misurano dopo il primo secondo.

## 5. Cosa resta aperto

- **Ritardo fra schermo e cuffie: non misurato.** `presentationCursor` è una stima.
- **Semplificazione (AGENTS §1.2):** le minacce di prova stanno al posto del generatore. Si riapre in M3.4 con il livello vero e `--mapping`, come dice già P-03.
- **NT-11, NT-30:** non toccate.
- **NT-25:** il jukebox legge `data/patterns` dalla cartella da cui parte. Manca ancora un percorso indipendente dalla cartella.
- **NT-31:** la musica è pianificata tutta all'inizio, non a tratti. Manca la pianificazione in corsa.
- **Brano:** `LevelFormM3_v1` finora è stato sentito solo dall'ascoltatore agente.
- **Prova sul dispositivo:** il brano intero è girato qui; quella che fa fede si ripete nel checkout principale dopo l'unione (AGENTS §6.3).
- **File fuori dal versionamento:** `artifacts/cacp/jukebox_v1_seed_100/` e `_101/`. Si rigenerano con il comando di §1; non serve conservarli.

## 6. Revisione, giro 1 (NON OK)

Ogni voce è stata verificata sul codice prima di accettarla.

| Voce | Esito | Cosa è cambiato |
|---|---|---|
| **DIF-M3JB-01**, MED: una nota persa sembra un ruolo che tace | **Confermato.** Le note scartate dal motore facevano già fallire la cattura (`dropped_events`), ma non quelle rifiutate dalle voci (`Ignored`) né quelle mai inviate | `notesOffPlan` confronta tutte le note suonate con il piano: ruolo, evento, epoch e frame. `explainWaves` accetta il silenzio solo se c'è anche nel piano. La cattura fallisce anche senza ondate da controllare. Test nuovo |
| **DIF-M3JB-02**, LOW: sottrazione sotto zero in `max_lead_note_tick_offset` | **Confermato**, solo in un manifest già `FAIL` | Distanza assoluta. Nessun test dedicato: il caso richiede una nota in anticipo, che ora fa già fallire la cattura |
| **DIF-M3JB-03**, LOW: conteggio dei test | **Confermato in parte.** 507 era vero per il comando lanciato da me (`-LE '^gpu$'`, con `device` e `perf`), ma non per quello citato qui e nel prompt. Il 481 proposto per il Debug è del preset `x64-debug-fast`; `x64-debug-headless` ne aveva 499 | Numeri e comandi corretti in §3 e nel prompt. Con il test nuovo sono 500 |
| Osservazione 1: due ondate sullo stesso frame | **Scartata.** Le finestre delle ondate sono separate e mai vuote (`pattern_emitter.cpp:122-126`), quindi i frame sono sempre diversi. In M3.4, con ondate spostate dal generatore, `explainWaves` andrà rivisto | — |
| Osservazione 2: pause vicino alla fine e blocchi grandi | **Accolta** | Test delle pause esteso |
| Osservazione 3: `PASS` a schermo con un foglio non scritto | **Accolta** | La riga del verdetto dice `FAIL` e che il manifest parla solo della cattura |
| Osservazione 4: ordine di `feedAudio` e P, `delta`, `--smoke-seconds` | **Accolta** | Prima le risposte del motore, poi P; `delta` mai negativo; un numero non valido ferma il programma |
| Osservazione 5: interpolazione sempre sotto 1 | **Accolta** | Limite dentro `JukeboxRun::view` |

## 7. Revisione, giro 2 (OK)

Revisore Gemini, stessa chat, sul commit `09c2828`. **DIF-M3JB-01, 02 e 03 chiusi, nessun difetto nuovo.** Rifatti dal revisore: Release headless 500 su 500 con avvisi come errori, scheda grafica 18 su 18, `jukebox_v1` seed 100 `PASS` con lo stesso WAV. Dopo quel commit cambiano solo questi appunti.

| Voce | Esito |
|---|---|
| Osservazione 1: limite `k < 32` in `plannedOnset`, per metri oltre i 32 sedicesimi per battuta | **Scartata.** Quei metri sono già rifiutati prima di arrivare qui (`kMaxStepsPerBar` = 32 in `music_planner.h:187`, controllato in `music_pattern_bridge.cpp:30` e `planning_horizon.cpp:81`), quindi `k` non supera 31. Se un giorno il limite cresce, va allargata la maschera a 32 bit, non solo questo ciclo |
