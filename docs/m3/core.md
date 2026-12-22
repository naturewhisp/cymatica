# Pista nucleo: appunti

## M3.2b — Pool delle minacce e coda del piano

- **Data:** 2026-12-21. **Branch:** `m3/core`, dalla base `27024ee` (uguale a `main`). **Stato:** revisione chiusa con OK al giro 1 (2026-12-22), su `4c26f1d`; dopo l'OK, le osservazioni qui sotto.
- **Fonti:** [SD §1.1 e §3](../M3_0_Decisions_Proposal.md), [MU §2](../M3_0_Music_Decisions_Proposal.md), [ADR-0011](../adr/0011-m3-entry-decisions.md) §2 (D-M3-06, D-M3-07) e P-10. Nessun valore è `validated`.
- **Contratti:** `hazard_pool.h` e `plan_scheduler.h` invariati; solo membri privati dietro `Impl`.

### Cosa c'è

| Parte | File |
|---|---|
| Pool: 512 dischi, 128 altri, tutto allocato all'avvio; handle con indice e generazione; segno del colpo | `engine/gameplay/hazard_pool.cpp` |
| Coda del piano: fino a 1024 minacce, pattern accolti o rifiutati interi, eventi per tick, revoca dal taglio | `engine/gameplay/plan_scheduler.cpp` |
| Prove del pool | `tests/unit/test_hazard_pool.cpp` |
| Prove della coda | `tests/unit/test_plan_scheduler.cpp` |
| Pool finto di M3.2d tolto (NT-24): rinominato, non più compilato | `tests/unit/scartato_hazard_pool_fake.cpp`, righe tolte da `tests/CMakeLists.txt` |

### Come funziona

- **Pool.** Ogni posto ha la minaccia (vuota se libero), la generazione (mai 0) e il segno del colpo. I posti liberi stanno in una pila: dopo l'avvio o `clear()` esce prima l'indice più basso, poi l'ultimo liberato. L'ordine dipende solo dalle chiamate, quindi una ripetizione trova gli stessi posti. `release` e `clear` cambiano la generazione: un handle vecchio non trova più nulla.
- **Coda, accoglienza.** `stagePattern` controlla tutto prima di toccare la coda, nell'ordine: pattern vuoto, troppe minacce (`QueueFull`), id di evento ripetuti nel pattern o già in coda, pattern già in coda, primo preavviso in un tick già consegnato (`AlreadyExposed`), poi i limiti. Per i limiti uso una linea che scorre i tick: ogni minaccia apre al suo tick di preavviso e chiude al tick di fine (`[preavviso, fine)`, come `occupiesAt`); nello stesso tick le chiusure vengono prima. Se un tick supera i 64 preavvisi la risposta è `OverSpawnLimit`, che vince su `OverPlanLimit` (256 dischi o 64 altri insieme).
- **Coda, eventi.** `eventsForTick(t)` dà gli eventi del tick `t` nell'ordine di P-10 (`PlanEvent::before`: fine, attivazione, preavviso, poi frame, poi id). Se il chiamante salta dei tick, riceve anche i loro eventi, tick per tick in ordine: nessuno si perde. Un tick già consegnato dà una lista vuota. Le minacce finite escono dalla coda alla chiamata non-const successiva: i puntatori degli eventi restano validi fino ad allora, come dice il contratto.
- **Coda, revoca.** `revokeFromExposeFrame(f)` toglie interi i pattern con primo preavviso `>= f`; mai uno già mostrato, qualunque `f`. Restituisce quanti pattern ha tolto. Gli id tolti tornano liberi.
- **Memoria.** Tutto in array fissi nell'`Impl`, creato una volta. Niente `std::stable_partition` (può chiedere memoria): la compattazione è scritta a mano.

### Prove

| Nota | Esito | Prova |
|---|---|---|
| NT-04 | **fatta** | Pool vero, 512 e 128 pieni: un posto liberato è subito ripreso nello stesso passo, e un altro è rifiutato. Sulla coda: 40 ondate da 64 dischi e 16 anelli, quattro vive insieme (256 e 64, i limiti), ognuna finisce nel passo in cui ne viene annunciata un'altra, a frame diversi. Per oltre 3 000 tick pieni, zero preavvisi senza posto, e il pool conta sempre quanto dice `occupied`. |
| NT-05 | **fatta** | Con `touchesPlayer` vero di M3.2a (già su `main`, nessun valore di prova): un disco tocca il Seme per più di 10 tick e conta un colpo; al riuso del posto il segno riparte da zero. |
| NT-19 | **fatta** | `HazardTiming::create` rifiuta i tre momenti non in tre tick crescenti (fine nel tick dell'attivazione, fine prima, preavviso corto o dopo). Dal generatore: in tutti i pattern del catalogo, tagliare la fine del livello subito dopo la prima attivazione dà `InvalidTiming` e il pattern intero è scartato, quindi alla coda non arriva. |
| NT-24 | **fatta** | Pool finto rinominato `scartato_*` (AGENTS §6.4) e non compilato; i test grafici passano col pool vero (490/490). |
| NT-16, parte mia | **fatta** | La coda tiene il passo dell'orizzonte di pianificazione: simulo il coordinatore con `shouldPlanPhrase`, un pattern per slot col preavviso più anticipato (16 sedicesimi) e l'ultima attivazione a fine slot, su 9 casi: 40, 120, 300 BPM in 4/4; 120 in 3/4; 240 in 3/8; 300 in 1/16; 112 → 150 e 60 → 121 in 4/4; 60 → 121 in 3/8. Ogni pattern arriva revocabile e la coda lo accoglie; finché restano frasi, la fine dell'ultima frase pianificata supera di `>= 48 000` frame la fine dello slot di ogni pattern fissato; zero preavvisi senza posto. La formula di $H_{\text{commit, act}}$ la prova M3.2e. |
| NT-17, parte mia | **fatta** | Al taglio esatto: preavviso a `cut - 1` resta, a `cut` è revocato. Dopo la revoca e un nuovo pattern, i fissati escono a frame identici a prima. Un pattern già mostrato non si revoca mai. `committedBeforeTempoChange` è del coordinatore, M3.4. |
| NT-18, parte mia | **fatta** | Uno slot senza piano non ferma i tick; un pattern arrivato tardi è rifiutato (`AlreadyExposed`) senza toccare la coda, e i suoi id restano usabili. `RecoveryWindow`, fallback, `planner_deadline_miss` e `pureSeedEligible` restano a M3.4. |
| D-M3-06, memoria | **fatta** | Allocation tracker a zero dopo la costruzione: pool (tre giri di riempimento, colpi, rilasci, `clear`) e coda (30 ondate, 3 500 tick, revoca, `occupancy`, `clear`). |
| D-M3-06, tempo | **fatta per la mia parte** | `[gameplay][perf]`, Release, questa macchina: coda + pool + passo del giocatore + collisioni, 320 minacce vive e ondate da 80 che entrano ed escono: mediana 0,0070 ms, p95 0,0086 ms, massimo 0,26 ms (limite 1 ms p95). Il tick completo del gioco si misura in M3.4. |

Anche: ordine P-10 con fine, attivazioni e preavvisi nello stesso passo; tick saltati; ogni motivo di rifiuto con la coda invariata; capienza 1024 e pattern da 17 rifiutato intero con 16 posti; handle stantii, doppio rilascio, generazione, `clear`; stesse chiamate, stessi posti.

**Mutazioni** (Release, `[gameplay]` senza `[perf]`): tre su quattro prese. Chiusure dopo le aperture nello stesso tick: 2 test falliscono. Eventi ordinati senza il tick: 1. Revoca anche dei pattern già mostrati: 1. Non azzerare il segno in `claim`: sopravvive, perché lo azzera già `release`; l'azzeramento in `claim` è una seconda difesa.

**Build** (cartella `m3-core`): Release `-Test -Headless -WarningsAsErrors` 490/490; Debug `-WarningsAsErrors` e `ctest --preset x64-debug-headless -j 8` 490/490.

### Scelte

- **Tick saltati:** consegno i loro eventi invece di perderli. Il contratto non lo dice; perderli lascerebbe posti occupati per sempre.
- **`AlreadyExposed`** guarda il primo tick di preavviso contro il prossimo tick da consegnare, non il taglio dei 9 600 frame: la coda impedisce solo l'impossibile; rispettare il taglio è compito del coordinatore (lo prova il test NT-16).
- **Ricontrollo dei tre tick crescenti nella coda:** non c'è, perché un `HazardTiming` sbagliato non si può costruire (NT-19). Lo dico nel codice.

### Per le altre sotto-fasi

- **M3.4:** su un `SetTempoMap`, chiamare `revokeFromExposeFrame(patternCutFrame(now))` e ripianificare i pattern revocati; su `AlreadyExposed` aprire la `RecoveryWindow`. Le risposte `OverPlanLimit` e `OverSpawnLimit` vogliono dire «scarta il candidato».
- **M3.3:** il limite complessivo di 64 preavvisi per tick lo controlla la coda (nota di M3.2c).

### Semplificazioni

Nessuna.

### Limiti

- `stagePattern` riordina fino a 2 048 aperture e chiusure a ogni chiamata. Con la coda a 1024, accogliere e revocare un pattern da 16: mediana 0,023 ms, p95 0,040 ms, massimo 0,064 ms (Release). Nel tick vero lo misura M3.4.
- I tempi sono di questa macchina, in Release.

### Revisione, giro 1 (2026-12-22): OK

Zero difetti. Ha provato Release headless 490/490 e i test `[gameplay]`; le mutazioni le ha controllate leggendo, senza rilanciarle.

| Osservazione | Esito |
|---|---|
| 1, NT-16 misurata con l'attivazione a inizio slot | accolta: ogni pattern ha anche una minaccia che si attiva a fine slot, e la misura parte da lì. Rileggendo ho trovato un'altra larghezza: nei metri cortissimi la fine pianificata contava minacce oltre la frase; ora conta la fine della frase. I 9 casi passano |
| 2, `occupied()` conta le minacce già finite | accolta: una riga in `plan_scheduler.cpp`, con un test. Cambia solo la risposta sui tick passati, che nessuno chiede oggi |
| 3, tempo di `stagePattern` a coda piena | accolta in parte: misurato da solo (vedi «Limiti»); nel tick vero resta a M3.4 |
| 4, il prompt cita `4c26f1d` e non `HEAD` | nessuna modifica: un commit non può citare sé stesso, e il successivo aggiunge solo il prompt |

La riga dell'osservazione 2 è l'unica modifica al codice del gioco dopo l'OK e non è stata riletta dal revisore. Riprovato tutto dopo le modifiche: Release e Debug headless 490/490 con `-WarningsAsErrors`; i test `[perf]`, che headless non esegue, passati a parte in Release.

## M3.2c — Pattern

- **Data:** 2026-12-10. **Branch:** `m3/core`, dalla base `d62fa84`. **Stato:** revisione chiusa con OK al giro 2 (2026-12-14), su `f5f4baa`.
- **Fonti:** [SD §2](../M3_0_Decisions_Proposal.md), [MU §1.3](../M3_0_Music_Decisions_Proposal.md), [ADR-0011](../adr/0011-m3-entry-decisions.md). Nessun valore è `validated`.

### Cosa c'è

| Parte | File |
|---|---|
| Lettura e controllo dei JSON, impronta | `engine/generation/pattern_catalog.cpp` |
| Registro, cinque famiglie, limiti dei parametri | `engine/generation/pattern_family.h`, `pattern_families.cpp` |
| Griglia, preavviso, trasformazioni, controllo del bordo | `engine/generation/pattern_emitter.h`, `.cpp` |
| Ventri delle figure di Chladni | `engine/generation/chladni.h`, `.cpp` |
| Dieci pattern, due per famiglia | `data/patterns/` |
| Prove, etichetta `[patterns]` | `tests/unit/test_pattern_catalog.cpp`, `test_pattern_families.cpp` |

Gli header di M3.1 non sono cambiati. Di ogni famiglia un pattern è corto (attivazioni in 12 sedicesimi), perché stia anche nel primo slot del livello.

### Scelte

1. **`NodalCorridor`: pericolo sui ventri, linee nodali libere.** MU dice «lungo la figura»; DESIGN §13.0 vuole le linee come quiete e dice che il campo non mente. Presentata al titolare nel piano. Conseguenze:
   - rotazione e specchio solo se `n + m` è pari, altrimenti la figura disegnata sarebbe un'altra;
   - nessuna scala;
   - al massimo 16 barre per segno: le figure più fitte sono rifiutate.
2. **Ondate sulla musica.** La durata si divide in finestre, una per ondata. L'ondata parte sulla prima nota del ruolo guida nella prima metà della finestra; se il ruolo tace, all'inizio della finestra. Così uno strumento rado non svuota lo slot.
3. **Maschera delle note:** il bit k è il sedicesimo k della battuta (confermato dalla torre di controllo il 2026-12-10).
4. **Trasformazioni:** rotazione da 1 a 3 quarti; specchio 0 sinistra-destra, 1 alto-basso; spostamento da −16 a 16 sedicesimi; scala a passi di un ottavo (75, 87,5, 112,5, 125 %). Una che non cambia niente è rifiutata.
5. **Durata.** `duration` è lo spazio delle attivazioni. La fine è un'altra cosa: dischi e anelli finiscono quando sono usciti del tutto dal bordo, archi e barre dopo `life` sedicesimi. Oltre la fine della frase, dove la griglia non arriva, si prosegue con il passo del sedicesimo di attivazione.
6. **Bordo.** Vale la regola di SD §2: disco tutto dentro, le altre forme con l'origine dentro. I pattern spediti sono più severi: anche barre e archi nascono tutti dentro.

### Prove

Build pulita con `-WarningsAsErrors`; test headless **415/415** in Release, di cui 37 `[patterns]`. In Debug **414/415** al primo giro: è fallito un test di M2 (`test_m2_suite.cpp:44`), che rilanciato da solo è passato due volte: per la torre di controllo non è un difetto della pista; i 37 `[patterns]` passano. Il test usa una cartella fissa in `%TEMP%`, e un'altra pista stava lanciando i test insieme a questa: causa probabile, non dimostrata.

| Cosa | Esito |
|---|---|
| **NT-06**: tutti i parametri e tutte le catene di trasformazioni dei dieci pattern | **fatta**: 0 nascite sotto la cornice, 0 rifiuti |
| 1000 seed per pattern, da 100 in su | stessi eventi a parità di seed; sempre preavviso sulla griglia |
| File sbagliati, uno per regola | un errore solo, con campo e motivo; catalogo vuoto |
| Copertura dello slot: tutti i parametri, ogni ondata sulla prima o sull'ultima nota possibile, spostamento 0 o 4, ogni scala | almeno 75 %; almeno 50 % nel primo slot per i corti, mentre i lunghi sono rifiutati (`OutsideSlot`) |
| Contesto musicale rotto | rifiutato (`InvalidParameters`) |
| Memoria chiesta mentre si costruisce un pattern | nessuna |
| Linee nodali libere, anche con rotazione e specchio | sì, sulle sei figure del catalogo |
| Errori messi apposta nel codice | 6 su 6 scoperti |

Ho anche **guardato i pattern disegnati**, con uno script fuori dal repository. I test passavano, ma tre cose erano sbagliate e le ho corrette: archi a raggio fisso, innocui per chi sta al centro; preavvisi di due ondate uno sull'altro; barre asimmetriche. Non sostituisce la vista nel gioco (M3.4).

### Revisione, giro 1 (2026-12-10): NON OK

| Difetto | Esito | Correzione |
|---|---|---|
| `DIF-M32C-01` (MED) | **confermato**: 49,90 % a 112 BPM e 49,89 % a 132, sui quattro pattern indicati | preavviso da 6 a 7 sedicesimi in `arc.sweep`, `nodal.lattice`, `radial.bloom`, `ring.echo` |
| `DIF-M32C-02` (MED) | **confermato** | il test prova ora i casi peggiori, anche nel primo slot; con il preavviso a 6 fallisce |
| `DIF-M32C-03` (MED) | **confermato in parte**: nessuna lettura fuori dagli array, ma una griglia rotta era accettata | la griglia deve crescere e restare sotto 2^48 frame; àncora dentro lo slot |

Osservazioni:

| N. | Esito |
|---|---|
| 1, memoria in `antinodeBars` | accolta: tolta, anche quella di `stable_sort`, non segnalata |
| 2, `duration` fino a 128 | scartata: un pattern troppo lungo è rifiutato dal generatore, senza danni |
| 3, dettagli del catalogo | accolti il campo `/archetypes/<i>` e l'errore in più; gli altri due scartati: `max_simultaneous_hazards` non cambia gli eventi, l'ordine di `roles` è contenuto |
| 4, passo oltre la frase | accolta: corretti gli appunti |
| 5, fine dei dischi | accolta: finiscono quando sono usciti del tutto |
| 6, doppio controllo nei generatori | scartata: le definizioni passano solo dal catalogo |
| 7, test | accolta: tolta la riga inutile, aggiunti specchio alto-basso e preavviso a cavallo del cambio di tempo |
| 8, barre spesse | il problema non c'è: provato su tutte le figure fino a 40 u, codice invariato e test aggiunto |

### Revisione, giro 2 (2026-12-14): OK

Zero difetti aperti; `DIF-M32C-01`, `-02` e `-03` chiusi e verificati, nessun difetto nuovo. Il revisore conferma con un ragionamento suo che il test sui casi peggiori basta e che il limite di 625 massimi è esatto. Sono giustificati anche gli scarti delle osservazioni 2, 3 in parte, 6 e 8. Ha compilato e provato solo Release, 415/415; Debug l'ho provato io (vedi «Prove»).

### Per le altre sotto-fasi

- **Coordinamento:** il test `test_m2_suite.cpp:47` usa una cartella fissa in `%TEMP%`. Due copie dei test in parallelo, per esempio da due worktree, possono disturbarsi.

- **M3.3:** i parametri con `followsTension` in `pattern_family.h` si scelgono dalla tensione (`targetTensionMilli`), gli altri dal seed. Le quantità delle trasformazioni sono in `drawableAmounts`. Per `--mapping beat` basta passare un contesto con le maschere a zero.
- **M3.3:** due ondate a cavallo di un cambio di tempo possono annunciarsi nello stesso tick. Il limite di 64 per tick regge per il pattern da solo; quello complessivo lo controlla la coda.
- **M3.4:** decidere da dove il gioco legge `data/patterns` quando è installato. Serve l'owner di `main.cpp` e del CMake della radice.

### Semplificazioni da portare in `deferred_decisions.md`

Portate il 2026-12-14, all'integrazione: `SEM-43`, `-44`, `-45` (M4) e `-46` (M7). Le note per M3.3 e M3.4 sono `NT-25` e `NT-26`.

| Oggi | Da riaprire | Quando |
|---|---|---|
| `min_safe_area` (specifica §11.1) non è nello schema | Rimetterlo, quando il validatore lo può misurare | M4 |
| In `NodalCorridor` il centro della piastra è sempre libero | Un giocatore fermo lì non rischia mai con questa famiglia | M4 |
| Molte barre di `NodalCorridor` stanno lungo il bordo | Quanto contano davvero | M4 |
| Figure con più di 16 barre per segno rifiutate | Ammetterle con un budget proprio | M7 |

### Limiti

- Seno e coseno sono quelli di sistema: fra processori diversi può cambiare l'ultima cifra. «Stessi eventi» è provato su questa macchina.
- Nessuno garantisce ancora che un pattern sia schivabile: è M4.

### Controllo prima dell'integrazione (2026-12-22, chat di coordinamento)

- **Base:** il branch parte da `27024ee`, l'ultimo `main`: nessun riallineamento.
- **Cambio dopo l'OK** (`f7d6d80` → `a305b87`): riletto da una sessione di Claude diversa da quella che l'ha scritto; Gemini non l'ha riletto. `occupied()` ora esclude le minacce finite come `occupancy()` e `queuedHazards()`, e risponde uguale prima e dopo la pulizia della coda. Le prove cambiate sono più severe di prima. Nessun difetto.
- **Prove su `a305b87`**, Release da zero con avvisi come errori: 490/490 senza scheda grafica; `[gpu]` 17/17, la prima volta con il pool vero al posto di quello finto; `[gameplay]` con i tempi 44/44.
