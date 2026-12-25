# Gate di M3 (M3.5): appunti

- **Branch:** `m3/gate`, base `f8a7ceb`. **Autore:** Claude. **Piano:** [M3_5_Gate_Plan.md](../M3_5_Gate_Plan.md). **Criteri ed esiti:** [M3_5_Dossier.md](../M3_5_Dossier.md).
- **Stato, 2026-12-25:** passi 1 e 2 fatti; DIF-M35-01, i preavvisi coperti, chiuso con la revisione OK di Gemini; nuovo finale (P-13) in `de82762`, da rivedere ([dossier](../M3_5_Dossier.md) §9). La prova D-M3-10 è chiusa. I §1–4 sono stati fatti su `f8a7ceb`; da allora cambiano solo il disegno dei preavvisi e la dissolvenza finale: §1 resta valido, §4 tranne la riga «Finale».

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

**Prove del programma:** sei casi costruiti, sei giuste. Rifiutati i seed 1, 2, 3, 4, 50, un nome a caso e una partita alterata. Cinque partite vere accettate. Con `--until-tick 8400` il seed 100 ridà i numeri vecchi. **Non provato:** che accetti i seed 1–3 a prova aperta, perché la prova è chiusa.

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

1. Partite e scheda del titolare in `docs/research/experiments/m3_5_playtest/` (G-4).
2. Vie d'uscita sui tre livelli e sui momenti segnalati (G-5), con `--verify` se serve.
3. Tabella dei margini di ogni colpo con `--reaction`, solo informativa. Il «primo cambio di comando» non misura la reazione: non si usa.
4. Esiti nel dossier, poi `docs/M3_5_Closure_Review_Prompt.md`.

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

**A Gemini,** sessione nuova, solo i due video, ritagliati all'inizio e alla fine:

```text
Guarda e ascolta i due video di questa cartella: jukebox.mp4, senza giocatore, e partita.mp4, giocata da una persona. Rispondi in italiano. Non cercare altro fuori da qui.
Nei primi due o tre secondi di ogni video il suono può mancare: è un limite della registrazione, non segnalarlo.
Prima di tutto di' quanti fotogrammi al secondo hai davvero esaminato e se hai ascoltato l'audio. Separa ciò che vedi e senti da ciò che deduci. «Non so» è sempre ammesso; non inventare istanti o cause.
1. Mentre tutto si muove, si capisce dove sta per comparire un pericolo? Cita i momenti in cui non si capisce.
2. Quando una forma accesa sta per riaccendersi nello stesso punto, si nota?
3. Solo in partita.mp4: il punto controllato dal giocatore si segue sempre? E quando viene colpito, si vede?
4. Scatti, immagini ferme, sfarfallii? Suono interrotto o fuori tempo rispetto alle immagini?
5. Il finale: suono e immagine danno insieme il senso di una conclusione?
Per ogni voce: video, esito, istante, sicurezza alta, media o bassa. Alla fine elenca ciò che non hai potuto verificare.
```

## 8. Verifiche video a Gemini (proposta, S-M3-12)

Oggi AGENTS §5.4 dice: «musica a Gemini, grafica a Claude, il resto intercambiabile; ciascuno rivede l'altro». Dei video non parla.

**Testo proposto, da aggiungere lì. In attesa del titolare:**

> **Video:** ciò che si vede in movimento e l'insieme di suono e immagine li esamina Gemini, in una sessione nuova con i soli video e le domande. Dichiara quanti fotogrammi al secondo ha guardato e se ha ascoltato l'audio. Claude ricontrolla ogni punto sui fotogrammi e sulle misure prima che diventi un difetto. Durate brevi e ritardi si misurano, non si stimano dal video. Il giudizio di chi gioca resta al titolare.
