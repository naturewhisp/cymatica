# M3.0 — Proposta per D-M3-02, -03, -06, -08, -10 e -11

- **Data:** 2026-12-09. **Stato:** approvata dal titolare il 2026-12-09. Le decisioni sono `accepted for implementation` con [ADR-0011](adr/0011-m3-entry-decisions.md). Nessun valore qui è `validated`.
- **Autore:** Claude. **Revisore:** Gemini ([prompt](M3_0_Decisions_Review_Prompt.md)): **OK al giro 2**, 2026-12-09. Le sue quattro note sono entrate qui dopo l'OK; le verifiche sono a piano nella [proposta d'ingresso](M3_Entry_Proposal.md) §3.2.
- **Fuori da qui:** D-M3-04 e D-M3-07 (Gemini), D-M3-05 ([decisa](M3_Entry_Proposal.md), §8.2), D-M3-01 ([decisa](M3_D-M3-01_Proposal.md)), D-M3-09 (non ora).

## 0. Le scelte del titolare

**Approvate tutte e tre il 2026-12-09**, con una richiesta: segnare ogni semplificazione nella milestone in cui riaprirla. L'elenco è in [`deferred_decisions.md`](deferred_decisions.md).

| Voce | Scelta | Alternativa scartata per ora |
|---|---|---|
| **Quando vieni colpito** (§5) | In M3 il colpo si vede e si conta, ma non si perde: il livello arriva sempre in fondo. Danno e sconfitta arrivano in M5 | Finire dopo N colpi: più tensione, ma N sarebbe inventato e la prova si fermerebbe presto |
| **Muri** (§2) | Fissi per tutto il livello: non compaiono e non si muovono | Muri che compaiono col preavviso: più varietà, ma possono comparirti addosso o chiuderti in un angolo, e il controllo di M4 non c'è ancora |
| **Tasto del dash** (§1) | Spazio; sul gamepad il pulsante in basso. Il tono di prova, oggi sullo Spazio, resta solo negli scenari diagnostici | Shift sinistro, lasciando lo Spazio al tono |

Approvato anche il **piano di prova** di §5, circa 15 minuti di gioco alla fine di M3.

## 1. D-M3-02 — Comandi e cattura delle immagini (D-AO-03)

### 1.1 Comandi

| Aspetto | Scelta |
|---|---|
| Formato | `InputAction` si estende con `MoveX`, `MoveY`, `Dash`; `NormalizedAction` prende un valore intero, −127..127 per gli assi. Il dispatcher consegna alla simulazione **un solo `PlayerCommand` per tick**: assi, pressione del dash, tick, sessione. Interi, così il replay è esatto. **La velocità non supera mai 2 u per tick, da qualunque sorgente:** la simulazione divide `(MoveX, MoveY)` per il maggiore fra 127 e la sua norma |
| Levetta | Zona morta radiale 0,20; da lì la velocità cresce fino al massimo a 0,95. Valori iniziali |
| Tastiera | WASD o frecce; tasti opposti si annullano. Se tastiera e levetta agiscono insieme vale quella con l'ampiezza maggiore |
| Lettura | Una volta per frame, prima dei tick. Gli assi valgono per tutti i tick del frame, la pressione del dash solo per il primo. **Se un frame non esegue tick, la pressione resta in attesa del tick seguente:** non si perde. L'attesa massima è un frame più un tick, circa 25 ms a 60 FPS, oltre al ritardo del sistema |
| Pressione brevissima | `IsKeyPressed` di raylib confronta due stati per frame: un tasto premuto e rilasciato nello stesso frame sfugge. Si legge la coda dei tasti premuti, **in un solo punto per frame** perché la lettura la svuota; test in M3.2a. Il gamepad non ha una coda: limite dichiarato |
| Sorgente | Una sola attiva, come in M2 (D-AO-01). Perdita del focus, pausa, stop, reset e sospensione tecnica aprono una nuova **sessione di input**: rilasciano tutto e invalidano i batch. Il contatore è del coordinatore, **non è l'epoch dell'audio**: un cambio di tempo musicale (`SetTempoMap`) alza l'epoch ma non tocca i comandi |
| Batch dell'agente | Al massimo 4096 voci, in ordine di tick, con sessione di input e ID. Tutto o niente: un batch con una voce in ritardo, non valida, di una sessione vecchia, o con due voci per la stessa azione nello stesso tick, è rifiutato con il suo errore. Lo stesso ID non si applica due volte |
| Registrazione | `input_trace_v1`: i cambi del comando **davvero consegnato al passo `k`**, dopo rilasci e limiti; la pressione del dash vale per quel solo tick. Basta, con seed e versioni, a rifare la partita, anche attraverso pause e perdite del focus. Stop e reset chiudono la registrazione. **Dopo una sospensione tecnica la partita non si rifà identica:** il tick salta, e la registrazione lo segnala |

**Il tempo.** `S(k)` è lo stato sul confine del tick `k`, cioè al frame audio `400 × k`. Il **passo `k`** porta da `S(k)` a `S(k+1)`, con `k` da 0. Un evento entra nel passo `sampleFrameToTick(frame)`, come vuole la specifica §7.5: mai prima del suo suono.

**Ordine dentro il passo `k`**, uguale per giocatore, agente e piano:
1. controllo di sessione (pausa, reset, focus);
2. comando del giocatore; fra le voci di un batch, prima i rilasci, poi gli assi, poi le pressioni;
3. eventi del piano del tick `k`, in ordine `(priorità, sampleFrame, eventId)`, con priorità fine → attivazione → preavviso ([ADR-0011](adr/0011-m3-entry-decisions.md) §2, P-10). La fine **libera subito il posto** della minaccia; la dissolvenza è solo un effetto visivo;
4. *qui `VisualProbe` fotografa il confine `k`:* una minaccia che si attiva ora appare già accesa, nella posizione di partenza;
5. moto del giocatore da `k` a `k+1`, con lo sweep contro muri e bordo;
6. moto delle minacce, da `P(k − attivazione)` a `P(k + 1 − attivazione)`;
7. collisioni sull'intero intervallo, con lo sweep del moto relativo, per le minacce con `attivazione ≤ k < fine`. Ogni minaccia colpisce una volta sola: un segno sul suo posto, azzerato quando il posto si riusa.

### 1.2 VisualProbe

| Aspetto | Scelta |
|---|---|
| Modo | **Solo offline in M3:** la simulazione avanza a passi e nessun frame si perde. La cattura dal vivo, con code e profilo acceso/spento, è di M5 (D-AO-05) |
| Quando | Ogni 4 tick (30 immagini al secondo), **più** i tick esatti di inizio preavviso, ultimo prima dell'attivazione, attivazione e fine |
| Tempo | Sempre sul confine di un tick: interpolazione 0, dichiarata. L'audio è reso dallo stesso piano: un tick vale 400 frame audio, quindi lo scarto logico è 0. **Non misura il ritardo reale di schermo e cuffie** (M5) |
| Viste | `player` e `debug`, 1280×720, dallo stesso stato. La `debug` aggiunge forme di collisione, ID e tick |
| Finestra | Da un tick a un altro, a scelta, per al massimo 10 s: anche a metà brano |
| Budget | 256 MB per scenario; oltre, la cattura si ferma e il manifest dice «incompleta» |
| PNG | Con l'encoder di raylib, già nel progetto e attivo. Il `png_writer` di CACP non comprime: 2,8 MB a immagine |
| Manifest | `visual_probe_v1`: build, seed, versioni di profili e catalogo, e per ogni immagine tick, frame audio, epoch dell'audio, interpolazione, file. Più gli eventi delle minacce, le entità presenti, il WAV, i buchi e gli scarti |
| Foglio riassuntivo | Una sola immagine con i momenti chiave di una minaccia: un agente guarda bene poche immagini, non trecento |

- **Moduli:** la lettura dei pixel sta nella grafica; `engine/cacp` resta senza raylib.
- **CI:** la macchina della CI non ha GPU. I test della cattura prendono l'etichetta `gpu` e girano solo in locale, dove restano obbligatori prima di chiudere M3; quelli del manifest girano ovunque.
- **Diagnostic Observation Bundle:** è il manifest qui sopra. Le maschere di collisione restano a M4 (D-AO-04).

**Verifica (AC-AO-03):** stessa sequenza di comandi da tastiera simulata e da agente, stesso stato a ogni tick; test di pressione e rilascio sui confini, frame senza tick, batch rifiutati; una sequenza preavviso → attivazione → fine guardata e ascoltata.

### 1.3 Precisazioni sul giocatore

Completano `PlayerProfile_v1` e D-M3-05 senza cambiarli; ADR-0011 le riporta.

| Aspetto | Scelta |
|---|---|
| Bordo | Il centro del Seme sta in ±380 u, quindi il Seme tocca a ±383 u: **lì comincia il bordo disegnato**, che arriva a ±400 u. Nessun muro invisibile. Solo il lato esterno vibra |
| Partenza del dash | Nel passo che riceve il comando, cioè il primo dopo la pressione: è il «tick successivo» di D-M3-05 |
| Ricarica | 60 tick contati dalla **partenza**: il dash seguente può partire al tick `partenza + 60` |
| Dash contro un muro o il bordo | Il moto si ferma, ma il dash dura comunque 6 tick e il Seme resta invulnerabile fino alla fine |

## 2. D-M3-03 — Schema e catalogo dei pattern

| Aspetto | Scelta |
|---|---|
| File | Un JSON per pattern in `data/patterns/`, `schema_version` 1. Campi sconosciuti rifiutati, numeri finiti, ID unici |
| Campi | Quelli della specifica §11.1: `id`, `generator` (fra quelli registrati), `roles`, `archetypes`, `duration`, `telegraph`, `parameters`, `hard_limits`, `descriptors`. In più `safe_baseline` (una configurazione di partenza) e `transforms` (quelle ammesse, con l'effetto sui descrittori). Il generatore dichiara il costo: quante minacce di ogni tipo, al massimo |
| Errori | Il catalogo si carica tutto o niente, e l'errore elenca file, campo e motivo di **ogni** problema |
| Tempo | In sedicesimi interi: un sedicesimo di semibreve, cioè `16 / denominatore` parti del battito di `MusicClock` (8 in /2, 4 in /4, 2 in /8, 1 in /16). Si calcola con `frameAtBeatStep`, e l'attivazione sta sempre sulla griglia musicale. Il preavviso si allunga all'indietro, un sedicesimo alla volta, finché dura almeno **0,6 s (28 800 frame audio, 72 tick)**. I passi si leggono dal `MusicClock`, quindi valgono anche a cavallo di un cambio di tempo. **Al massimo 16 sedicesimi**; se non bastano, o se il preavviso cadrebbe prima dell'inizio del brano, il pattern è scartato. Valori iniziali, da rivedere in M4 |
| Spazio | `[0,1]²` nel file, `(p − 0,5) × 800` nel mondo. Velocità in arene al secondo (1 = 800 u/s). Le minacce nascono dentro il filo interno del bordo (±383 u): **un disco ci sta tutto**, così la cornice non nasconde il preavviso; onde, barre e archi possono avere l'origine sul filo |
| Parametri | Ogni intervallo ha `min`, `max` e un numero intero di passi: `min + k × (max − min) / passi`, con `k` estratto da `RandomKey` (stream `Pattern`). Nessun passo decimale, quindi nessun errore d'arrotondamento sul numero dei valori |
| Posizioni | Formula chiusa dal tick di attivazione, mai somme ripetute: nessuna deriva |
| Forme | Disco, barra, anello (anche con un varco), arco. Il muro, che blocca e non ferisce, non è una forma dei pattern ([ADR-0011](adr/0011-m3-entry-decisions.md) §2, P-11) |
| Preavviso | Una minaccia si crea solo fornendo preavviso, attivazione e fine, in quest'ordine: **senza preavviso non si può costruire** |
| Figure di Chladni | `1 ≤ n < m ≤ 8`: esclude `m = n` e i doppioni a segno invertito. Una figura alla volta, senza fusioni |
| Vincoli di M3 | `requires_dash` esiste ma deve essere falso; lo stesso vale per `dash_passable`, che sta nel muro e non nei JSON (P-11). Muri fissi per tutto il livello; i livelli generati in M3 non ne hanno (ADR-0011 §3) |
| Identità | Impronta del catalogo a 64 bit, sui contenuti in ordine di ID, con i mixer stabili di `engine/core`. Entra nel manifest e nel record della partita |

**Cinque famiglie:** `RadialPulse`, `CartesianCrossfire`, `ExpandingRing`, `RotatingArc`, `NodalCorridor`. Usano tutte le forme e nessuna insegue il giocatore. Restano fuori `VectorPursuit` (dipende dal giocatore), `FractureBurst`, `DriftField` e `PolymetricOverlay` (più pattern insieme: serve il controllo di M4). `RecoveryWindow` è la pausa e non conta fra le cinque.

**Trasformazioni:** rotazione di 90°, specchio, spostamento in sedicesimi, scala. Al massimo tre, in quest'ordine; ogni famiglia dichiara quali accetta. Il controllo si fa **dopo** le trasformazioni: raggio di almeno 6 u e nascita dentro il filo interno, altrimenti il pattern è scartato.

**Opportunità e nodi sicuri:** in M3 non si generano, quindi non hanno una forma nello schema.

**Cartelle:** la specifica §21 dice `engine/generation` e `engine/graphics`; la proposta d'ingresso scriveva `engine/patterns` e `engine/render`. **Si usano i nomi della specifica.**

**Verifica:** file sbagliati, uno per regola, tutti rifiutati con il motivo giusto; stesso seed e stessa decisione, stessi eventi; seed diversi, eventi diversi; nessun evento senza preavviso su 1000 seed per famiglia.

**Alternative scartate:** un JSON Schema con una libreria (dipendenza nuova); tempi in battute con la virgola (arrotondamenti); pattern scritti solo in C++ (contro specifica §4.7).

## 3. D-M3-06 — Budget delle entità

| Risorsa | Capacità | Limite nel piano |
|---|---:|---:|
| Proiettili (dischi) | 512 | 256 insieme |
| Barre, anelli, archi | 128 | 64 insieme |
| Muri | 16 | 16 |
| Minacce in coda nel piano | 1024 | — |
| Creazioni per tick | — | 64 |

- **Il preavviso occupa già il posto della minaccia.** Non esiste un pool separato: se una minaccia è stata annunciata, il posto per attivarla c'è di sicuro.
- **Una voce in coda per minaccia,** con preavviso, attivazione e fine insieme.
- **Si controlla prima:** «insieme» conta ogni minaccia dal tick del **preavviso**, incluso, a quello della fine, escluso. Si contano i tick e non i frame audio, perché due eventi di frame diversi possono cadere nello stesso passo. Un pattern che sfora il limite, o non entra in coda, è scartato intero prima del preavviso, e il rifiuto si registra. Mai a metà. La capacità doppia è un margine.
- **Se tutti i candidati sono scartati,** la frase resta senza minacce nuove (`RecoveryWindow`) e il livello continua.
- **Memoria:** tutto allocato all'avvio, nessuna allocazione durante il gioco. Riferimenti con indice e generazione.
- **Grani e particelle** sono a parte, al massimo 3000, e i primi a ridursi.
- **Tempo:** tick di simulazione sotto 1 ms (p95, Release, pool pieni). Il limite della specifica è 4 ms per tutto.

**Verifica:** test a pool pieno e oltre; conteggio delle allocazioni a zero; misura del tick con etichetta `perf`.

## 4. D-M3-08 — Lavoro in parallelo

Già approvata dal titolare (proposta d'ingresso §8.1) e in AGENTS §6.3. In ADR-0011 si trascrive, senza novità: un worktree e un branch per pista (`m3/visual`, `m3/music`, `m3/core`) in `cymatica-wt`, al massimo tre insieme, `scripts/new_worktree.ps1` e la variabile `CYMATICA_DEPS_SRC`. Owner dei file condivisi: M3.1 per CMake, M3.4 per `main.cpp`.

## 5. D-M3-10 — Prova di giocabilità

**Domanda:** il livello di 60–90 s si gioca? Non «è bello»: quello è M7.

| Aspetto | Scelta |
|---|---|
| Chi | Il titolare. Un solo giocatore basta al criterio di M3; il limite si dichiara |
| Cosa | **Tre livelli**, seed 1, 2 e 3, fissati ora: **nessuno li usa per mettere a punto i pattern**. Due partite ciascuno, più 2 minuti di riscaldamento sul seed 100. Circa 15 minuti |
| Come | Tastiera. In ogni livello una partita **senza mai usare il dash** e una libera; una delle libere col gamepad, se c'è |
| Livello valido | Prima di giocare si misura che non sia vuoto: almeno tre famiglie diverse, e minacce o preavvisi presenti per almeno il 60 % del tempo |
| Colpi | Ogni minaccia conta al massimo un colpo. L'anello del Seme si spezza per un quarto di secondo. Nessuna sconfitta |
| Registrato dal gioco | Comandi, colpi con tick e minaccia, dash, sospensioni tecniche, FPS |

**Domande dopo ogni livello**, sulle due partite insieme («non so» è ammesso, ma non fa passare):
1. Quando sei stato colpito, avevi visto arrivare il pericolo? *Sempre / quasi sempre / a volte / mai / nessun colpo*
2. C'è stato un momento senza via d'uscita? *No / sì, circa quando*
3. I comandi hanno fatto quello che volevi? *Sì / in parte / no*
4. Hai confuso un segno con un altro? *No / sì, quali*
5. Il livello segue la musica? *Sì / in parte / no* (solo informativa)
6. Immagini e musica si sentono come una cosa sola? *Sì / in parte / no* (solo informativa; aggiunta dal titolare il 2026-12-22, S-M3-01)
7. Il finale ti è sembrato vuoto? *No / un po' / sì* (solo informativa; aggiunta dal titolare il 2026-12-22, S-M3-02)

**Passa se:**
- i tre livelli sono validi;
- tutte le partite arrivano in fondo, senza crash né sospensioni tecniche. Se il disturbo viene da fuori, per esempio una finestra trascinata, quella partita si ripete una volta;
- domanda 3 «sì» in tutti e tre i livelli;
- domanda 1 almeno «quasi sempre» (o nessun colpo) in almeno due livelli su tre;
- un momento senza uscita confermato in un livello al massimo. **Si conferma sulla registrazione di quella stessa partita**, non rigiocando. Quelli confermati diventano casi di prova per M4.
  **Chiarito dal titolare il 2026-12-22, prima di aprire la prova:** è «senza uscita» solo il momento da cui non si esce nemmeno col dash pronto. Vale per tutte le partite, anche per quelle giocate senza dash. Una chiusura che si supera col dash, o che è chiusa solo perché il dash si sta ricaricando, non conta per la soglia: si annota lo stesso e diventa un caso di prova per M4 (SEM-02). Motivo e misure: [game.md](m3/game.md) §3.5.

Le soglie sono fissate prima della prova. Il titolare può fermarsi quando vuole.

**Limite:** M3 non garantisce che ogni pattern sia schivabile; lo fa M4.

## 6. D-M3-11 — Jukebox

Si adotta la §3.1 della [proposta d'ingresso](M3_Entry_Proposal.md), chiesta dal titolare, con questi dettagli:
- `--jukebox <seed>` dal vivo e `--cacp-run jukebox_v1` per le catture;
- `--mapping` esiste solo se D-M3-04 lascia più opzioni nel suo contratto: nessuna strada in più solo per il jukebox;
- seed e versioni nel titolo della finestra e nel manifest, mai sopra l'immagine; `P` pausa, `Esc` esce;
- arriva dopo M3.2b e M3.2d. **Non è un criterio di accettazione di M3.**

**Verifica:** stesso seed, stessi eventi del gioco; nessun codice di disegno proprio.

## 7. Dopo l'approvazione

1. Gemini: D-M3-04 e D-M3-07.
2. ADR-0011 con D-M3-01..11 e il rimando a [`deferred_decisions.md`](deferred_decisions.md).
3. M3.1, contratti in codice.
