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

@RESULTS@

## 4. Confronto con e senza OBS (NT-32)

Da fare quando il titolare vuole; **non ancora fatto**. Il codice non sa nulla di OBS: l'eseguibile è `cymatica_game.exe`, la finestra 1280x720, F9 è libero. Il comando è lo stesso nelle due prove, e finisce da solo dopo l'intero brano del seed 100 (69 s):

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100 --smoke-seconds 75
```

1. Senza OBS: lanciare e copiare la riga `[jukebox]`.
2. Con OBS aperto: lanciare, premere F9 appena compare la finestra e di nuovo alla fine; copiare la riga.
3. Confrontare `avg_fps`, `worst_frame_ms`, `suspensions`, `max_ticks_per_frame` e `dropped_notes`. Conviene ripetere ogni caso due o tre volte.

`suspensions` conta le immagini in cui i tick da recuperare raggiungono la soglia del gioco (16). `avg_fps` esclude la prima immagine, che paga l'apertura di finestra e dispositivo.

## 5. Cosa resta aperto

- **Ritardo fra schermo e cuffie: non misurato.** `presentationCursor` è una stima.
- **Semplificazione (AGENTS §1.2):** le minacce di prova stanno al posto del generatore. Si riapre in M3.4 con il livello vero e `--mapping`, come dice già P-03.
- **NT-11, NT-30:** non toccate.
- **NT-25:** il jukebox legge `data/patterns` dalla cartella da cui parte. Manca ancora un percorso indipendente dalla cartella.
- **NT-31:** la musica è pianificata tutta all'inizio, non a tratti. Manca la pianificazione in corsa.
- **Brano:** `LevelFormM3_v1` finora è stato sentito solo dall'ascoltatore agente.
- **Prova completa sul dispositivo:** si fa nel checkout principale dopo l'unione (AGENTS §6.3).
- **File fuori dal versionamento:** `artifacts/cacp/jukebox_v1_seed_100/`. Si rigenera con il comando di §1; non serve conservarlo.
