# Livello giocabile (M3.4): appunti

- **Branch:** `m3/game`, base `5fd76a0`. **Autore:** Claude. **Revisore:** da indicare, a M3.4 finita.
- **Decisioni:** D-M3-02, 05, 07, 10, 11; ADR-0011 P-03, P-04, P-10. Nessun valore qui è `validated`.
- **Stato:** fatti i passi 1 (coordinatore) e 2 (jukebox col generatore vero), visti e ascoltati dal titolare: risultato buono (S-M3-01). Fatto il passo 3 (gioco). Manca il passo 4 (catture del gioco e prova di giocabilità).

## 1. Cosa è cambiato

| File | Cosa fa |
|---|---|
| `engine/session/level_coordinator.*` | `LevelCoordinator`: il livello mentre si gioca. Brano, generatore, coda delle minacce, comandi al motore audio, ritardi, cambi di tempo, `RunRecord` |
| `engine/session/level_rehearsal.*` | La prova generale prima di partire e il controllo alla fine (D-M3-10) |
| `engine/session/presentation_follower.*` | Spostato dal jukebox, uguale |
| `engine/session/level_play.*` | `LevelPlay`: il livello con qualcuno dentro. Comandi, Seme, collisioni, colpi, registrazione e rilettura |
| `engine/replay/play_record.*` | `play_record_v1` e `input_trace_v1` in JSON, con lettura severa |
| `apps/cymatica_game/level_window.*` | L'unico ciclo dal vivo: lo usano gioco, jukebox e partita riletta |
| `apps/cymatica_game/game_app.*` | Il gioco: `--play`, `--replay`, `--check-replay` |
| `apps/cymatica_game/main.cpp` | Via la piastra di M1 e il tono di prova (NT-10). Restano gli scenari `--cacp-run`; tutto il resto è il gioco |
| `engine/cacp/jukebox.h`, `jukebox_scenario.cpp` | Lo scenario usa il coordinatore. Manifest `jukebox_v1` alla versione 2: `slots`, `mapping_mode`, `level_check` |
| `engine/cacp/scartato_jukebox_run.cpp` | Il vecchio `JukeboxRun` con le minacce di prova. Non si compila |
| `apps/cymatica_game/jukebox_app.cpp`, `data_path.*` | `--mapping`, prova generale, controllo finale; ricerca di `data/patterns` (NT-25). Dal passo 3 la finestra è quella comune |
| `engine/core/player_command_stream.cpp` | Traccia iniziale da 4096 a 16384 posti (approvato) |
| `CMakeLists.txt` | La riga di `engine/session` (approvata) |

Gioco, jukebox dal vivo, scenario `jukebox_v1` e test usano lo stesso coordinatore; lo useranno anche le catture del gioco. Pool, coda, giocatore, comandi, generatore, pianificatore musicale e disegno sono usati come erano. Nessuna interfaccia di M3.1 è cambiata.

## 2. Come funziona

- **Un lavoro per tick, al massimo:** una frase musicale oppure uno slot di minacce. Decide il numero del tick, non l'orologio: la prova generale e la partita pianificano sugli stessi tick, quindi con la stessa `occupancy()`.
- **Orizzonte (D-M3-07):** la regola si valuta 9 600 frame più avanti del tick. È il margine operativo: copre l'anticipo del cursore audio sul tick, che in una prova senza audio non c'è.
- **Prova generale:** lo stesso coordinatore percorre tutto il livello senza audio, prima che esistano finestra e `AudioEngine`. Se il livello non è valido il programma si ferma e dice perché; non prova altri seed.
- **Controllo alla fine:** minacce e note della partita devono essere quelle della prova generale. Una differenza senza causa registrata è un errore. Con un ritardo o un cambio di tempo registrato non si confronta.
- **Muri (NT-33):** il controllo conta quelli della configurazione del livello, non uno zero scritto a mano.
- **Ritardo (NT-18):** tempo e audio non si fermano. La musica in ritardo passa per la scala di riserva del pianificatore; lo slot in ritardo diventa `RecoveryWindow`, senza minacce, e la proposta si butta senza consumare identificativi. `planner_deadline_miss` va nel `RunRecord`, che toglie `pureSeedEligible` prima della riserva.
- **Cambio di tempo non previsto:** arriva solo dai test. Vale dalla prima frase ancora raggiungibile; i pattern fissati restano ai loro frame, segnati `committedBeforeTempoChange` se superano il confine; il resto si rifà sulla nuova griglia. Tempi fuori da 40–300 BPM e altri metri sono rifiutati senza cambiare nulla.
- **Seed 1, 2 e 3:** il coordinatore rifiuta ogni seed sotto 100. L'apertura per `--playtest` arriva al passo 4.

**La partita** (passo 3):

- **Ordine in un tick**, quello di M3_0_Decisions_Proposal §1.1: comando, eventi del piano, moto del Seme, minacce, collisioni. Dopo il passo `k` la vista è la foto del confine `k`: porta già l'invulnerabilità del passo `k` (NT-22) e non ancora i suoi colpi.
- **Colpi:** ogni minaccia conta una volta sola. Durante il dash non colpisce e non consuma il suo colpo. Il numero si vede solo alla fine.
- **Tasti:** la coda di raylib si svuota in un punto solo, `WindowInput::read`. Un tasto premuto e rilasciato dentro una sola immagine arriva lo stesso.
- **Pausa:** comandi e audio cambiano insieme. Se il motore non può ancora accettare la richiesta, non la accetta neanche il gioco. Il Seme si ferma subito; il tempo si ferma al massimo 12 tick dopo, nel test.
- **Focus perso:** rilascia tutto, e ciò che si preme altrove non conta al ritorno. Il livello va avanti (SEM-53).
- **Una sola sorgente:** il gioco usa solo `PlayerCommandStream`. La finestra non usa più `InputDispatcher`, quindi non ci sono due sorgenti da tenere uguali; resta per gli scenari diagnostici, con i suoi test.
- **Sospensione tecnica:** nessun tick si salta. I comandi si rilasciano, la partita è segnata come disturbata e non si confronta (SEM-52).
- **File:** `artifacts/plays/play_seed_<seed>_<mapping>_<data UTC>.json`, uno per partita, anche se interrotta; mai sovrascritto. Contiene comandi, colpi con tick e minaccia, dash, decisioni, versioni, immagini al secondo e un'impronta dello stato di ogni tick. Se regole, catalogo o profilo sono cambiati, la rilettura si rifiuta e dice perché.

## 3. Prove

Test in `tests/unit/test_level_session.cpp` e `test_jukebox.cpp`, Release, macchina locale.

| Controllo | Esito |
|---|---|
| Il livello pianificato in corsa è quello pianificato tutto insieme: note, contesti, decisioni e minacce, seed 100–199, le tre modalità a rotazione | uguale, 100 su 100 |
| Prova generale e partita con audio: stessi tick di pianificazione e stessa `occupancy()`; seed 100, 117, 142, blocchi da 480 e 4096 frame | uguali |
| Orizzonte su ogni tick, seed 100–129: nessun pattern in ritardo e almeno 48 000 frame oltre l'ultima attivazione fissata | sì |
| Ritardi provocati: 3 seed, 3 momenti, 2 durate. Nessuna nota persa o mandata tardi, nessuna minaccia doppia, livello che arriva in fondo | sì |
| Cambi di tempo non previsti: 4 seed, 4 momenti, 96 e 160 BPM | sì |
| Un muro, una sola famiglia o un catalogo vuoto rendono il livello non valido, con il motivo | sì |
| Livelli validi, seed 100–199 nelle tre modalità (programma usa e getta) | 300 su 300 |
| WAV del seed 100 identico a quello di M3.2e, nelle tre modalità | sì |

**Suite completa** al passo 2 (avvisi come errori, nessun avviso): Release headless 519 su 519, Debug headless 519 su 519, scheda grafica 18 su 18, `device` e `perf` 10 su 10 (Release).

**Tempi** (100 seed, 895 649 tick, senza giocatore né disegno):

| | mediana | p95 | massimo | oltre 1 ms |
|---|---|---|---|---|
| Tutti i tick | 0,0004 ms | 0,0006 ms | 1,07 ms | 3 |
| Tick con una frase (800) | 0,07 ms | 0,11 ms | 0,21 ms | 0 |
| Tick con uno slot (1 600) | 0,47 ms | 0,73 ms | 1,07 ms | 3 |
| Prova generale (100) | 12,8 ms | 14,0 ms | 14,5 ms | — |

**Memoria** (seed 100–119, callback e invio delle note compresi):

- tick ordinari: 0 allocazioni;
- tick con uno slot: 0;
- tick con una frase: al massimo 19. È l'eccezione approvata, da riaprire con SEM-49.

**Dal vivo** (seed 100, `structural`, livello intero, 80 s, finestra e cuffie vere): 60,0 immagini al secondo, immagine più lenta 17,0 ms, 0 sospensioni, al massimo 2 tick per immagine, 0 note perse, 0 piani in ritardo, `level=OK`. Durante la prova il computer compilava altro: è un caso sfavorevole, non uno pulito.

### 3.1 Il gioco

Test in `tests/unit/test_level_play.cpp`, Release.

| Controllo | Esito |
|---|---|
| Tastiera simulata, agente e file: stesso stato **a ogni tick** e stessi colpi, livelli interi, 5 seed. La tastiera ha una pausa e una perdita di focus | uguali |
| Lo stesso, tastiera e agente, con un cambio di tempo non previsto oltre ai due del brano | uguali |
| Colpi contro un conto indipendente fatto sul piano, senza il pool, 12 seed | uguali |
| Segno del dash: 6 tick esatti. Anello spezzato: dal tick dopo il colpo, per 30 tick | sì |
| Pausa e dash insieme, doppia pausa, dash in pausa, ritorno dal focus con un pulsante giù | sì |
| Registrazione alterata in 13 modi, file rovinato in 14 | tutte rifiutate |
| Tick ordinari con Seme, collisioni e lettura dei comandi, 6 seed: allocazioni | 0 |

**Tick completo** (NT-31; 100 seed, 895 649 tick, piani compresi):

| | mediana | p95 | massimo | oltre 1 ms |
|---|---|---|---|---|
| Tutti i tick | 0,0007 ms | 0,0016 ms | 1,14 ms | 7 |
| Tick senza pianificazione | 0,0007 ms | 0,0016 ms | 0,19 ms | 0 |

I 7 tick lenti sono tutti di pianificazione. Il limite è 1 ms al p95.

**Dal vivo**, seed 100, `structural`, finestra, audio e tasti mandati alla coda di Windows:

- **Livello intero** (finestra aperta 88 s): 60,0 immagini al secondo, la più lenta 17,7 ms, 0 sospensioni, 0 note perse, 0 piani in ritardo, 18 colpi, 26 dash, `level=OK`. Riletta dal file: identica.
- **Pausa con P:** funziona sia col tocco normale (60–90 ms) sia con quello istantaneo. La lettura di prima (`IsKeyPressed`) confronta due stati per immagine e può perdere un tocco così breve: è la spiegazione probabile del tentativo di Gemini, non verificata. Il dash premuto in pausa non parte. **Una persona con la tastiera vera non l'ha ancora provata.**
- **Jukebox** (seed 146, `roles`): 60,0 immagini al secondo. Scenario `jukebox_v1` del seed 100: PASS, WAV identico a prima.

**Suite completa** al passo 3 (avvisi come errori, nessun avviso): Release headless 526 su 526, Debug headless 526 su 526, scheda grafica 18 su 18, `device` e `perf` 11 su 11 (Release).

Foto della finestra guardate: Seme, minacce, preavvisi, pausa e fine si leggono; le scritte stanno nel margine, fuori dalla piastra.

## 4. Sincronia fra immagini e musica

Il titolare trova che all'inizio le ondate coincidono con parti riconoscibili della musica, e che nel finale questo un po' si perde. Misura sul piano, seed 100–199, `structural` (programma usa e getta; un'ondata «cade» su una nota se sono nello stesso tick):

| | A | B | A′, prima degli ultimi 12 s | ultimi 12 s |
|---|---|---|---|---|
| Ondate al secondo | 0,75 | 0,83 | 0,64 | 0,41 |
| Ondate su una nota qualsiasi | 94 % | 91 % | 98 % | 94 % |
| Ondate su una nota del ruolo guida | 85 % | 66 % | 95 % | 81 % |
| Colpi di cassa con un'ondata | 20 % | 16 % | 21 % | 16 % |
| Note della melodia con un'ondata | 26 % | 22 % | 25 % | 17 % |
| Tempo senza minacce attive | 12 % | 15 % | 19 % | 27 % |

- **La precisione non cala nel finale: calano gli eventi.** Le ondate si dimezzano e l'arena resta vuota più a lungo.
- **Causa:** l'ultimo slot è sempre una pausa, e in A′ ce n'è spesso un'altra. L'ultima ondata parte circa 6,2 s prima della fine (mediana). La coda vuota dura 2,3 s di mediana e 4,8 s al massimo.
- **Con `beat`** le ondate sul ruolo guida sono circa un terzo: conferma che il mapping serve.
- **Cosa resta fuori:** quasi ogni ondata ha la sua nota, ma la maggior parte delle note non ha un segno visivo. Sono SEM-50 e SEM-51, per M5; in M3.5 se ne fa una domanda della prova.

**Riscontri di Gemini** sui video OBS (misure sue, non rifatte): nessuna deriva fra immagini e audio da A ad A′ (circa 3 ms) e immagine in anticipo di 70–80 ms, costanti. Da qui non si distingue quanto venga dal dispositivo e quanto dalla cattura: SEM-20. Riscontrato sul piano: nel seed 100 l'ultima ondata è a 6,37 s dalla fine, non a 5,66; gli altri istanti finali dei seed 100 e 146 `structural` tornano entro mezzo secondo circa.

## 5. Ritorni del tema (NT-34)

Ho guardato affiancate l'apertura di A e il suo ritorno in A′ per nove seed.

- **Si riconosce:** nei seed 100 e 107 torna la stessa famiglia, ad anelli. Nel 100 la figura è girata di mezzo giro; nel 107 cambia il pattern e il centro si sposta, e il richiamo è più debole.
- **Sembra una copia:** nei sette seed segnalati (`377, 475, 501, 851, 942, 1123, 1408`) varchi e angoli sono uguali a vista. Cambiano solo la velocità, con il tempo, e nel 501 la grandezza.
- **Quanto pesa:** 7 livelli su 1 500 e nessuno fra 100 e 199, secondo il conteggio di M3.3. Non ho cambiato il generatore. Gemini ha rivisto i seed 100 e 377 in movimento: nel 377 le figure divergono dopo circa 2,5 s e il ritorno funziona come citazione. Il titolare non ha segnalato fastidio. **Nessuna modifica.**

## 6. Le tre modalità

La musica è la stessa, cambiano le minacce. Su 100 seed `roles` e `structural` scelgono pattern diversi in media in 2,5 slot su 20, e **in 42 seed scelgono gli stessi**, seed 100 compreso: lì cambiano solo parametri e rotazioni. Per vedere la differenza conviene il **seed 146** (10 slot diversi).

## 7. Confronto con e senza OBS (NT-32, facoltativo)

OBS registra la finestra da fuori: nel progetto non c'è codice, opzione o dipendenza per OBS. L'eseguibile resta `cymatica_game.exe`, la finestra 1280x720, F9 libero.

Stesso livello due volte, prima con OBS chiuso e poi mentre registra la finestra, dalla radice del repository:

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100 --mapping structural --smoke-seconds 75
```

Si confrontano nella riga finale `avg_fps`, `worst_frame_ms`, `suspensions` e `dropped_notes`. Il gioco stampa la stessa riga:

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --play 100 --mapping structural --smoke-seconds 75
```

**Jukebox, misura di Gemini** su `72a8210`, seed 100, `structural`, due corse per caso:

| | `avg_fps` | `worst_frame_ms` | `suspensions` | `dropped_notes` | `late_plans` |
|---|---|---|---|---|---|
| Senza OBS | 60,0 e 60,0 | 17,0 e 17,7 | 0 | 0 | 0 |
| Con OBS | 60,0 e 60,0 | 17,2 e 17,3 | 0 | 0 | 0 |

OBS non pesa sul jukebox. Col giocatore si ripete prima della prova di M3.5.

## 8. Note tecniche

| Nota | Esito |
|---|---|
| NT-18 | **fatta** nel coordinatore vero |
| NT-25 | **fatta**: `data/patterns` si cerca accanto all'eseguibile e poi salendo di cartella. Provato da un'altra cartella |
| NT-28 | **fatta**: tolto il campo doppio |
| NT-31 | **fatta**: tick completo misurato, §3.1 |
| NT-33 | **fatta** |
| NT-34 | **fatta**, §5: nessuna modifica |
| NT-35 | **fatta**: titolo corretto e test del giro del ritorno. Con la regola spenta il test fallisce |
| NT-02 | **fatta**: partita su file e rilettura identica |
| NT-03 | **fatta**: coda dei tasti letta in un punto solo, provata anche dal vivo |
| NT-10 | **fatta**: la piastra di M1 non c'è più |
| NT-22 | gioco **fatto**; `VisualProbe` legge la stessa vista al passo 4 |
| NT-30 | **fatta** |
| NT-11, NT-29 | aperte: passo 4. NT-29 vale già per `jukebox_v1` |
| NT-32 | **fatta** per il jukebox, §7; da ripetere col gioco |

**Non misurato:** ritardo fra schermo e altoparlanti; confronto con OBS durante una partita; gamepad vero (la levetta è provata solo nei test); tastiera fisica usata da una persona.

**File fuori dal versionamento da conservare:** nessuno. Le partite in `artifacts/plays/` sono di collaudo; quelle della prova di M3.5 andranno conservate.
