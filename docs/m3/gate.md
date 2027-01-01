# Gate di M3 (M3.5): appunti

- **Branch:** `m3/gate`, base `f8a7ceb`. **Autore:** Claude. **Piano:** [M3_5_Gate_Plan.md](../M3_5_Gate_Plan.md). **Criteri ed esiti:** [M3_5_Dossier.md](../M3_5_Dossier.md).
- **Stato, 2026-12-25:** passi 1–4 fatti. La prova D-M3-10 passa: §6. Revisione finale: **due OK su `dec177f`**, di Gemini e di Claude, con DIF-M35-02 corretto (§7.6): [esiti](../M3_5_Closure_Review_Prompt.md). Verifiche finali su `main` passate e M3 chiusa dal titolare il 2027-01-01 ([dossier](../M3_5_Dossier.md) §5). DIF-M35-01 e il nuovo finale (P-13) sono rivisti e su `main` con la PR 10. I §1–4 sono stati fatti su `f8a7ceb`: §1 resta valido, §4 tranne la riga «Finale».

## 1. Vie d'uscita (NT-36)

Programma in [`tools/escape_routes`](../../tools/escape_routes/README.md), fuori dalla build del gioco. Rispetto a quello di M3.4:

| | |
|---|---|
| Percorsi | relativi al repository |
| Seed sotto 100 | rifiutati; quelli della prova solo con la chiave di `loadPlaytest` |
| Fine | la fine vera del livello, non più il tick 8400 |
| Intervallo stampato | `--from`, `--to` |
| Partite registrate | livello ricavato con `session::levelOf`, modo compreso; ciò che `checkRecording` respinge è rifiutato col motivo |
| Errore trovato | il dash scivolava lungo il bordo, il gioco lo ferma: corretto |
| Aggiunti | `--self-test`, `--verify`, `--reaction` |

**Prove del programma:** sei casi costruiti, sei giuste. Rifiutati i seed 1, 2, 3, 4, 50, un nome a caso e una partita alterata. Cinque partite vere accettate. Con `--until-tick 8400` il seed 100 ridà i numeri vecchi. A prova aperta accetta i seed 1–3 (§6).

**Seed 100–109, `structural`, livelli interi.** Posti liberi già persi nell'istante peggiore:

| Seed | Durata | Percorso a piedi, 0 colpi | A piedi | Dash pronto | Dash appena usato |
|---|---|---|---|---|---|
| 100 | 69,24 s | sì | 91,4 % | 0 | 13,7 % |
| 101 | 69,24 s | sì | 70,7 % | 0 | 5,3 % |
| 102 | 75,43 s | sì | 90,5 % | **0,007 %** | 17,3 % |
| 103 | 72,38 s | sì | 59,6 % | 0 | 5,0 % |
| 104 | 72,38 s | sì | 93,4 % | 0 | 19,4 % |
| 105 | 75,43 s | sì | 76,2 % | 0 | 11,2 % |
| 106 | 69,24 s | sì | 90,1 % | 0 | 6,4 % |
| 107 | 69,24 s | sì | 92,4 % | 0 | 7,2 % |
| 108 | 80,53 s | sì | 66,0 % | 0 | 4,2 % |
| 109 | 69,24 s | sì | 68,6 % | 0 | 5,0 % |

**Seed 102, tick 1618–1621.** Chiusura vera anche col dash pronto, in una zona di circa 8×6 u sul bordo in alto. Riferita al titolare, che ha chiesto di verificarla e poi di andare avanti. Verifica: su 2640 partenze, 320 restano senza uscita; 24 di queste, ricercate a 0,5 u, sono tutte chiuse; 12 partenze di controllo, aperte, sono tutte trovate aperte. Dettagli in [game.md](game.md) §3.5.

**Tempi di reazione e scala di difficoltà:** [nota](../research/M3_5_Reaction_Time.md), S-M3-08, SEM-57. È una proposta per M4.

## 2. Pacchetto per il controllo di suono e immagini

`C:\Users\dendo\Desktop\ascolti cymatica\controllo_agente_2026-12-25`, 339 MB, 1989 file. Dentro solo WAV, immagini, manifest e `DOMANDE.md`: la partita dimostrativa registrata, che `play_v1` salva accanto alle immagini, è stata tolta.

**Famiglie visibili nelle immagini** (non scritto nel pacchetto):

| Cartella | Tick delle immagini | Ondate | Pattern | Famiglie |
|---|---|---|---|---|
| 1, `play_v1`, seed 100 | 0–1200 | 6 | `ring.echo`, `nodal.lattice`, `radial.bloom` | `ExpandingRing`, `NodalCorridor`, `RadialPulse` |
| 2, `jukebox_v1`, seed 100 | 2019–3219 | 9 | coda di `ring.echo`, `nodal.breath`, `radial.spiral` | `NodalCorridor`, `RadialPulse` |
| 3, `jukebox_v1`, seed 103 | 350–1550 | 7 | coda di `ring.echo`, `arc.sweep`, `crossfire.weave`, `nodal.breath` | **`RotatingArc`**, **`CartesianCrossfire`**, `NodalCorridor` |
| 4, seed 102 | nessuna | | solo suono | |

Tutte e cinque le famiglie si vedono. Il seed 103 è scelto perché in 10 s mostra insieme le due che mancavano. Le domande 2, 3 e 4 dicono che non valgono per il seed 102, che non ha immagini né manifest.

**Comandi**, ciascuno in una cartella vuota sotto `artifacts/gate_pack/`, con l'eseguibile Release di `f8a7ceb`:

```powershell
cymatica_game.exe --cacp-run play_v1
```

```powershell
cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 100
```

```powershell
cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 102
```

```powershell
cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 103 --jukebox-from-tick 350
```

| WAV | SHA-256 | Durata | Picco |
|---|---|---|---|
| seed 100 (cartelle 1 e 2, identici) | `c2ad8c65…92d966f2` | 69,44 s | −4,37 dBFS |
| seed 103 | `be9d3595…a6de71b8` | 72,58 s | −5,12 dBFS |
| seed 102 | `d183dcfe…93aebb4f` | 75,63 s | −5,62 dBFS |

**Dopo DIF-M35-01** le immagini delle cartelle 1, 2 e 3 sono superate; WAV e dati dei manifest no. Il pacchetto resta com'era, perché è quello che Gemini ha giudicato. Le catture nuove sono in `artifacts/gate_pack/fix/c1`, `c2`, `c3`.

## 3. Cosa ho visto

Guardati gli otto fogli `sheet_*` e altre 16 immagini, 12 `player` e 4 `debug`, su 1970. Il resto è controllato solo dai manifest.

- **Preavviso:** in tutti gli otto fogli il contorno tratteggiato compare prima, si riempie e diventa pericolo nel tick giusto. Nei manifest, tutte le 169 minacce con preavviso e accensione dentro la finestra hanno un'immagine in tutti e due i tick, almeno 72 tick (0,6 s) l'uno dall'altro. **Non vuol dire che si veda sempre:** Gemini ha trovato preavvisi coperti da barre accese, che a me erano sfuggiti ([dossier](../M3_5_Dossier.md) §9).
- **Distinguere:** Seme bianco con anello, preavviso scuro tratteggiato, pericolo acceso chiaro e pieno, bordo blu, linee nodali appena visibili. Non ne ho confuso uno con un altro. Muri: non ce ne sono nei livelli.
- **Vista `debug`:** le forme di collisione coincidono con i segni.

| Osservazione | Dove | Destinazione |
|---|---|---|
| Sopra un pericolo acceso il cerchio del Seme sparisce, resta il punto centrale | cartella 1, tick 432 e 436 | già nota: SEM-56 |
| Un preavviso piccolo passa in parte sotto un anello acceso | cartella 1, tick 436; cartella 3, tick 358 | corretto con DIF-M35-01 |
| Gli anelli che escono si disegnano anche sopra la cornice, dove il Seme non può andare | cartella 1, tick 560 e 666 | nessuna: non confonde |

## 4. Cosa ho misurato sul suono

**Non posso ascoltare.** Queste sono misure; il giudizio è di Gemini e del titolare.

| Misura, sui tre brani | Esito |
|---|---|
| Campioni al massimo (saturazione) | 0 |
| Silenzi di almeno 50 ms dentro il brano | nessuno |
| Salti improvvisi, possibili click | nessuno |
| Controllo del metodo: un click e un buco di 100 ms messi apposta | trovati tutti e due |
| Energia degli acuti all'inizio di un'ondata, seed 100 e 103 | sale di 5,7 e 5,1 dB (mediana); in momenti a caso 0 dB |
| Finale | dopo l'ultima nota c'è silenzio pieno, ma ci arriva in circa 10 ms: è un taglio, non una coda ([dossier](../M3_5_Dossier.md) §9) |

La riga sulle ondate dice che gli attacchi del suono cadono dove li mette il manifest. Il controllo dei click vede salti di circa −22 dBFS; più deboli possono sfuggire.

## 5. Da conservare, non versionato

- Il pacchetto sul Desktop.
- `artifacts/plays/` in `m3-core`: le partite del titolare del 2026-12-22, usate nella nota sui tempi di reazione. **Spariscono con la cartella.**
- `artifacts/escape_routes/` e `artifacts/gate_pack/` in `m3-core`: uscite e catture. Si possono rifare.
- `artifacts/gate_pack/covered/`: il programma che misura i preavvisi coperti. Serve a ricontrollare una correzione.

## 6. Passo 4, dopo la prova

Fatto il 2026-12-25 su `352c5bf`. Tutto in [m3_5_playtest](../research/experiments/m3_5_playtest/README.md): scheda, partite con SHA-256, misure, limiti. Verdetto nel [dossier](../M3_5_Dossier.md) §6: **passa**.

- Nessuna modifica al codice. Il programma dei conteggi per ondata è usa e getta ed è conservato accanto alle misure.
- `--verify` non ha avuto nulla da ricontrollare: nessun posto chiuso col dash pronto.
- La precisazione su G-5 è arrivata dopo la prova: misurata a parte, registrata per M4 (S-M3-14), fuori dal verdetto.
- Revisione finale: [M3_5_Closure_Review_Prompt.md](../M3_5_Closure_Review_Prompt.md).

## 7. Video del jukebox e di una partita (S-M3-11)

Idea del titolare, approvata il 2026-12-25: passo 2 bis del [piano](../M3_5_Gate_Plan.md). È un controllo in più: non è un criterio di M3 e non sostituisce la prova D-M3-10. Se trova un difetto vero, si tratta come gli altri.

**Cosa aggiunge:** il movimento, la finestra vera, il suono mentre il gioco gira e il finale fino a «FINE». Le catture non li danno.
**Cosa non dà:** ritardi misurati, perché anche OBS può aggiungerne; e non si sa quanti fotogrammi al secondo Gemini guardi davvero.

**Quando:** prima della prova (titolare, 2026-12-25), così un difetto si corregge a livelli ancora chiusi. Se poi il codice cambia ciò che si vede o si sente, il video si rifà. Non coi livelli 1, 2 e 3.

**Cosa registrare** (titolare, 2026-12-25), con il profilo e la scena «CYMATICA» di OBS, che prendono solo finestra e suono del gioco:

| | Cosa | Chi |
|---|---|---|
| `jukebox.mp4` | jukebox, seed 100, intero | Claude: avvia OBS, il gioco va da solo |
| `partita.mp4` | una partita vera, seed da 100 in su | gioca il titolare |

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 100 --mapping structural --smoke-seconds 78
```

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --play 100
```

**Prova generale, Claude, 2026-12-25,** jukebox seed 100 su `de82762`. Vale come video definitivo solo se fino alla revisione finale non cambia ciò che si vede o si sente:

- livello intero, 60,0 fotogrammi al secondo, il peggiore 17,0 ms, 0 sospensioni, 0 note perse;
- finale: il suono del video segue quello della cattura entro 0,1 dB fino al silenzio, 2,9 s dopo la fine;
- **OBS perde l'inizio del suono**, 1,2 s qui e 2,2 s nella partita, finché non aggancia il gioco: è un limite della registrazione, e a Gemini va detto;
- nel jukebox «FINE» non compare, ed è voluto: si disegna solo con il giocatore;
- non l'ho ascoltato: sono misure. OBS prende il suono dal programma, non dalle casse.

Il video è `CYMATICA 2026-12-25 14-51-45.mp4` nella cartella dei video di OBS, SHA-256 `0704258b…`, non versionato.

**Partita del titolare, 2026-12-25,** seed 100 su `de82762`, registrata allo stesso modo e alle stesse condizioni:

- livello intero, 12 colpi, 23 dash, nessuna pausa; 60,0 fotogrammi al secondo, il peggiore 17,2 ms, 0 sospensioni, 0 note perse;
- riletta identica con `--check-replay`; il suono del video coincide con quello del gioco, finale compreso;
- «FINE» e i colpi appaiono mentre l'ultima nota sfuma;
- guardando i fotogrammi dei colpi: sopra una forma accesa il Seme si distingue poco, perché ha quasi la stessa luce. È già SEM-56, non un difetto nuovo.

Partita: `artifacts/plays/play_seed_100_structural_20261225T135807Z.json`. Video: `CYMATICA 2026-12-25 14-56-30.mp4`, SHA-256 `4b01bbb5…`. Non versionati, da tenere.

**A Gemini Carbon,** ragionamento medio, alla cieca: sessione nuova aperta dal titolare solo sulla cartella con i due video, ritagliati all'inizio e alla fine:

```text
Guarda e ascolta i due video di questa cartella: jukebox.mp4, senza giocatore, e partita.mp4, giocata da una persona. Rispondi in italiano. Non cercare altro fuori da qui.
Nei primi due o tre secondi di ogni video il suono può mancare: è un limite della registrazione, non segnalarlo.
Prima di tutto di' che modello sei, con quale livello di ragionamento, quanti fotogrammi al secondo hai davvero esaminato e se hai ascoltato l'audio. Separa ciò che vedi e senti da ciò che deduci. «Non so» è sempre ammesso; non inventare istanti o cause.
1. Mentre tutto si muove, si capisce dove sta per comparire un pericolo? Cita i momenti in cui non si capisce.
2. Quando una forma accesa sta per riaccendersi nello stesso punto, si nota?
3. Solo in partita.mp4: il punto controllato dal giocatore si segue sempre? E quando viene colpito, si vede?
4. Scatti, immagini ferme, sfarfallii? Suono interrotto o fuori tempo rispetto alle immagini?
5. Il finale: suono e immagine danno insieme il senso di una conclusione?
Per ogni voce: video, esito, istante, sicurezza alta, media o bassa. Alla fine elenca ciò che non hai potuto verificare.
```

### 7.1 Esito, 2026-12-25

Gemini Carbon, ragionamento medio, sessione alla cieca sui due video, riportata dal titolare. 15 fotogrammi al secondo, audio ascoltato. Claude ha ricontrollato sul piano del livello, sulla partita registrata e sui fotogrammi.

| Cosa dice | Verifica | Esito |
|---|---|---|
| Trova i 12 colpi, con gli istanti | tutti e 12, con scarti fra 0,03 e 0,08 s | esatto |
| Una barra che si riaccende da accesa si nota «quasi per nulla» | tre casi su cinque sono veri; il segno c'è, ma è di 2 pixel | **confermato**, da decidere: SEM-58 |
| Il colpo si vede molto poco e non ha suono; il Seme sparisce sulle forme piene | il Seme è disegnato sopra, non sotto, ma ha quasi la stessa luce | confermato, già SEM-56 e SEM-54 |
| Preavvisi che durano 0,13–0,33 s | **no:** sul seed 100 il più corto è 0,600 s. Fra 43 e 46 s il secondo gruppo dura 0,6 s. Altrove due preavvisi si sovrappongono e il secondo compare 0,12 s prima che parta il primo | respinto nella durata; la confusione fra corone sovrapposte è vera |
| Una corona passa da 8 a 10 punti | sono due corone di 8, ruotate | respinto nel conteggio, giusto l'istante |
| Preavvisi piccoli sui bordi, archi e anelli che ci passano sopra | visibili nei fotogrammi | già S-M3-07, SEM-25 |
| L'anello si spezza in 4 trattini | sono 6 | dettaglio sbagliato |
| Arena vuota: due pause e circa 4 s nel finale | 2,2 s, 2,4 s e 4,0 s nel piano | esatto, già SEM-37 e SEM-51 |
| Nessuno scatto; suono continuo e a tempo | il gioco dice 60 fotogrammi al secondo e 0 sospensioni | concorda |
| Finale: musica conclusa; con «FINE» chiude anche l'immagine, nel jukebox no | «FINE» nel jukebox non c'è, ed è voluto | concorda |

**Quanto fidarsi:** ottimo su istanti, colpi e su ciò che si nota o no; da ricontrollare su conteggi e durate brevi. È la regola di AGENTS §5.4, punto 8.

**Seconda esecuzione (§5.4, punto 4):** serve, perché la prima segnala un problema. Se il segno cambia, si fa sul video nuovo.

### 7.2 Colori spenti nei video di OBS

- **Trovato il 2026-12-25, dopo il giudizio di §7.1:** nei video di OBS i colori sono più spenti di quelli disegnati dal gioco. Nucleo del pericolo L* 68 invece di 87; il bianco del Seme circa 75 invece di 100; il fondo 6 invece di 2.
- È già così nei file originali di OBS, anche in uno del 2026-12-22; il ritaglio non c'entra. Causa probabile, non provata: lo schermo è in HDR e OBS converte in SDR.
- **Conseguenza:** istanti, conteggi e suono di §7.1 restano validi. I giudizi su quanto un segno **si nota** (barre che si riaccendono, colpo, Seme) vengono da immagini con meno contrasto del vero: vanno riguardati su video con i colori giusti. Il titolare, che gioca sullo schermo vero, aveva però già confermato quelli su colpo e Seme (S-M3-05).
- **D'ora in poi** i video da giudicare per ciò che si vede si disegnano dalla partita registrata, senza OBS: colori esatti e suono dall'inizio. OBS resta buono per fluidità e finestra vera.

### 7.3 Prova di un segno sulle barre che si riaccendono

Scelta dal titolare il 2026-12-25. Copia di prova: **il gioco non cambia**. Stessa partita (seed 100, 12 colpi), tre aspetti; il segno compare solo se la forma annunciata è nello stesso posto di una ancora accesa.

| | Oggi | Segno 1: linea scura | Segno 2: strisce scure |
|---|---|---|---|
| Aspetto | solo contorno tratteggiato | il riempimento del preavviso cresce dal centro, sopra la barra accesa, fino a metà | tacche scure di traverso |
| Barra più scura di L* 60, a 33,17 s | 18 % | 43 % | 45 % |
| Forma | invariata | resta chiusa e quasi piena | spezzata: può sembrare che fra le tacche si passi |
| Vale per anelli e archi | sì | sì | no, solo barre |
| Lampi, 18–36 s, misura di prova | 0,271 % | uguale | uguale |

**Scelta del titolare, 2026-12-25: segno 1.** Esito in §7.4. Era previsto: codice, test «DIF-M35-01» esteso, NT-11 con il misuratore del progetto, DESIGN §13.3, revisione. **Non eseguito:** giudizio in movimento, altri seed.

### 7.4 Segno 1 nel gioco

Codice in `27793cc`. Il riempimento del preavviso si vede anche sopra la minaccia accesa, se è la stessa forma nello stesso posto, e si ferma a metà.

- **Uguale alla prova scelta:** 4171 immagini su 4171 identiche sulla partita del titolare; 50 cambiano rispetto a prima, quasi tutte ai tre momenti noti e una sola a 10,9 s.
- **Test:** i due nuovi controlli fallivano prima della modifica. Release: 537 su 537, più 22 su 22 `[gpu]`. Dieci partite rilette identiche.
- **Dopo la correzione della riga di log**, `af4dc3d`: 538 su 538, `[gpu]` 22 su 22, lampi uguali, dieci partite identiche.
- **Conteggi corretti il 2026-12-25:** qui avevo scritto 538 e 539, contando un test di troppo. Trovato da Gemini nella revisione finale.
- **Lampi (NT-11):** caso peggiore 0,31 % (seed 100), 0,19 % (107), 0,16 % (123), 0,17 % (146); limite 2,08 %.
- **Non eseguiti:** Debug, finestra vera, giudizio in movimento.
- **Restano:** forme che coincidono solo in parte hanno il solo contorno; oltre metà preavviso il segno non dice quanto manca (SEM-58).

**Secondo giro alla cieca:** `partita.mp4`, stessa partita disegnata dal gioco con i colori giusti e il suono intero, senza la scritta «FINE», che disegna la finestra. SHA-256 `c80eead6…`, non versionato. Domande uguali al primo giro; il jukebox non si rifà, perché il livello è lo stesso.

[Revisione del codice](../M3_5_SEM-58_Review_Prompt.md).

### 7.5 Esiti: revisione e secondo giro, 2026-12-25

**Revisione del codice, Gemini: OK**, zero difetti su `27793cc` e `af4dc3d`, riportata dal titolare; 22 su 22 `[gpu]`, 91 su 91 disegno e partite, dieci partite identiche. Ricontrollata: a 10,9 s il segno compare per una sola immagine su 215 pixel e lì la luce sale soltanto (0,06, 0,22, 0,73), quindi non è un lampo. Non ricontrollati: i suoi tempi di disegno e i valori dei lampi «prima».

**Secondo giro alla cieca, Gemini Carbon**, ragionamento medio, 24 fotogrammi al secondo, audio ascoltato:

| Cosa dice | Verifica | Esito |
|---|---|---|
| 12 colpi, con gli istanti | tutti, entro 0,02 s | esatto |
| Nei tre momenti veri vede «una striscia centrale scura che si allarga», ma il preavviso netto resta breve: 0,46, 0,42 e 0,21 s | nel piano 0,46, 0,40 e 0,20 s | **confermato:** il segno ora si vede. Il buio breve viene dai tempi di `nodal.breath`: SEM-58 |
| Barre che si riaccendono senza spegnersi, quasi invisibili, a 4,5–5,2 e 59,2–60,5 s | in quei momenti non c'è nessun preavviso: sono barre accese e basta | **respinto** |
| Un suono d'impatto a ogni colpo | impossibile: l'audio è quello del livello senza giocatore e il gioco non ha effetti (SEM-54) | **respinto** |
| Il Seme si perde per 1–3 fotogrammi sopra le forme accese; il colpo si nota poco | confermato sui fotogrammi, **anche con i colori giusti**; il Seme è disegnato sopra, non sotto | già SEM-56 |
| Preavvisi coperti da altre forme, corone in rapida sequenza, segni piccoli ai bordi | come al primo giro; il contorno resta sopra, il riempimento no | già SEM-25, SEM-58, S-M3-07 |
| Nessuno scatto, suono a tempo | il video è disegnato immagine per immagine: vale per il suono, non per la fluidità | concorda |
| Finale: la musica chiude, l'immagine no | qui manca «FINE»; nel gioco c'è, l'arena resta vuota | già SEM-51 |

**Esito del passo 2 bis: chiuso**, nessun difetto nuovo. Cade la riserva di §7.2 su colpo e Seme. **Quanto fidarsi:** ottimo sugli istanti; ma ha «sentito» un suono che non c'è e «visto» preavvisi inesistenti, con sicurezza alta. Ogni punto va ricontrollato (AGENTS §5.4, punto 8).

### 7.6 DIF-M35-02: il gioco si chiudeva con un accento nel percorso

Trovato da Claude il 2026-12-25 preparando una copia portable del gioco, mentre Gemini faceva la revisione finale su `d0ef800`. **Gravità: MED.** Corretto con il via del titolare.

- **Difetto:** in una cartella come `C:\Users\Niccolò\Desktop` il gioco si chiudeva subito (`0xC0000409`), contro NT-25. Non tocca livelli, partite registrate né la prova D-M3-10.
- **Causa:** raylib dà la cartella dell'eseguibile nella codifica di sistema di Windows; `data_path.cpp` la leggeva come UTF-8.
- **Correzione:** `apps/cymatica_game/cymatica_game.manifest` dichiara UTF-8 come codifica del programma. Vale per la cartella, per gli argomenti da riga di comando e per i messaggi che stampano un percorso.
- **Test:** `game_folder_names` copia il gioco in tre cartelle (senza accenti, `Niccolò è qui`, `日本 – Ελλάδα`), rilegge una partita con un nome uguale e prova anche un pattern rovinato. Prima della correzione falliva nelle ultime due. Gira anche nella CI: non apre finestra né audio.
- **Limite:** serve Windows 10 versione 1903 o successiva. Prima di quella resta il comportamento vecchio. raylib tiene al massimo 260 caratteri per la cartella del programma: oltre, i dati possono non trovarsi. Non provato su un altro PC.
- **Revisione di Gemini, giro 2:** OK, zero difetti su `dec177f`.

## 8. Verifiche video a Gemini (S-M3-12)

Approvata dal titolare il 2026-12-25 ed estesa a ogni analisi di file audio o video: Gemini Carbon, ragionamento medio. Alla cieca in una sessione a parte; durante un altro lavoro, come una revisione, tramite un subagente. La regola è in [AGENTS.md](../../AGENTS.md) §5.4, punto 8.
