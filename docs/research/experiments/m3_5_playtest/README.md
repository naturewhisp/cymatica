# Prova di giocabilità D-M3-10: partite, risposte, misure

Passo 4 del [piano di M3.5](../../../M3_5_Gate_Plan.md), 2026-12-25. Misure di Claude, sul codice di `352c5bf`.

**Esito: la prova passa, secondo le soglie scritte** ([D-M3-10](../../../M3_0_Decisions_Proposal.md) §5). Un percorso intero senza dash e senza colpi esiste in tutti e tre i livelli (G-5).

| File | Cosa contiene |
|---|---|
| [scheda_compilata_2026-12-25.md](scheda_compilata_2026-12-25.md) | risposte, ordine delle partite, limiti |
| [risposte_titolare_2026-12-25.md](risposte_titolare_2026-12-25.md) | testo originale e chiarimenti |
| `level_*.json` | riscaldamento e sette partite, copiate da `artifacts/playtest/D-M3-10/` del checkout principale |
| `SHA256SUMS` | impronte di partite e risposte, uguali a quelle degli originali. Qui `.gitattributes` impedisce a git di cambiare i fine riga |
| `analisi/` | programma delle misure per ondata e uscite di tutti i calcoli |

Controllo delle impronte, da questa cartella: `sha256sum -c SHA256SUMS`.

## 1. Soglie

| Soglia | Dato | Esito |
|---|---|---|
| I tre livelli sono validi | §2 | **passa** |
| Tutte le partite arrivano in fondo, senza crash né sospensioni | otto su otto, 0 sospensioni | **passa** |
| Domanda 3 «sì» in tutti e tre | sì, sì, sì | **passa** |
| Domanda 1 almeno «quasi sempre» in due su tre | sempre, sempre, sempre | **passa** |
| Al massimo un livello con un momento senza uscita confermato | nessuno, §3 e §4 | **passa** |

Il titolare alla domanda 2 ha segnalato momenti in tutti e tre i livelli. Per ognuno la registrazione della stessa partita dice che col dash pronto si usciva: secondo il chiarimento del 2026-12-22 (`1e62687`) non contano per la soglia e si annotano per M4.

## 2. Validità

| | Livello 1 | Livello 2 | Livello 3 | Soglia |
|---|---|---|---|---|
| Durata | 72,38 s | 72,38 s | 69,24 s | |
| Famiglie diverse | 5 | 5 | 5 | almeno 3 |
| Minacce o preavvisi presenti | 86,1 % | 92,0 % | 87,8 % | almeno 60 % |

**Partite:** tutte finite; 60 immagini al secondo in media, la più lenta 17,3 ms; 0 sospensioni, 0 note perse, 0 pause, nessun intervento del gioco. Rilette con `--check-replay`: **otto su otto identiche**.

## 3. Vie d'uscita sull'intero livello

Programma [`escape_routes`](../../../../tools/escape_routes/README.md), con `--reaction --verify`; uscite in `analisi/uscite/level_*.txt`.

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| **Percorso intero a piedi, 0 colpi, ogni mossa ricontrollata (G-5)** | **esiste** | **esiste** | **esiste** |
| **Posti chiusi anche col dash pronto** | **0** | **0** | **0** |
| Posti già persi a piedi, istante peggiore | 58,6 % a 50,80 s | 83,4 % a 50,57 s | 77,8 % a 35,13 s |
| Posti chiusi subito dopo un dash, istante peggiore | 5,2 % | 6,2 % | 5,1 % |

- «Posto» è un punto libero di una griglia di 2 u. «Perso a piedi» vuol dire che da lì, senza dash, prima o poi si prende un colpo.
- «Mai chiuso col dash pronto» vale per i punti della griglia: una chiusura più piccola di 2 u può sfuggire.
- Le quote a piedi possono essere un po' severe. Con una griglia due volte più fine, attorno alle C, scendono di 1–2,5 punti: §4.

**Nelle sette partite** il titolare non è mai stato in un posto chiuso anche col dash pronto. In tre partite libere è stato per 0,1–0,2 s in un posto da cui si usciva solo col dash, che si stava ricaricando: livello 1 a 3,9, 4,3 e 51,0 s; livello 2 col pad a 4,3 s; livello 3 a 41,0 e 49,4 s. Non contano per la soglia.

## 4. I momenti segnalati

Le «C» sono gli anelli con un'apertura che si allargano da un punto: `ring.echo` e `ring.pulse`. **In nessun caso sono chiuse a piedi da ogni posizione, e col dash pronto non sono mai chiuse.**

| Momento | Persi a piedi, istante peggiore | Con la griglia fine | Col dash pronto |
|---|---|---|---|
| Livello 1, coppia di C fra 35,5 e 40,7 s | 40,4 % a 37,57 s | 38,0 % | 0 |
| Livello 1, coppia di C fra 48,8 e 53,7 s | **58,6 %** a 50,80 s | 57,2 % | 0 |
| Livello 2, C di fila fra 48,9 e 55,7 s | **83,4 %** a 50,57 s | 82,0 % | 0 |
| Livello 3, tre C fra 34,0 e 40,4 s | **77,8 %** a 35,13 s | 76,9 % | 0 |
| Livello 3, coppia di C fra 46,7 e 52,0 s | 47,0 % a 48,90 s | 45,5 % | 0 |

**Che cosa è successo al titolare:** «segno» è l'istante in cui compare il preavviso di quella C.

| Colpo | Ultima uscita a piedi | Dash pronto |
|---|---|---|
| Livello 1 senza dash, 37,84 s | 1,89 s dopo il segno, 0,49 s prima del colpo | si usciva fino al colpo |
| Livello 1 senza dash, 51,13 s | 0,62 s dopo il segno, 1,71 s prima del colpo | si usciva fino al colpo |
| Livello 2 senza dash, 52,88 s | **0,54 s prima del segno** | si usciva fino al colpo |
| Livello 2 senza dash, 53,29 s | **1,49 s prima del segno** | si usciva fino al colpo |
| Livello 2 senza dash, 53,83 s | 1,83 s dopo il segno, 0,33 s prima del colpo | si usciva fino al colpo |
| Livello 3 senza dash, 36,42 s | 0,40 s dopo il segno | si usciva fino al colpo |
| Livello 3 senza dash, 37,42 s | **0,80 s prima del segno** | si usciva fino al colpo |
| Livello 3 libera, 36,08 s | 0,50 s dopo il segno | si usciva fino al colpo |
| Livello 3 libera, 37,24 s | 1,00 s dopo il segno | si usciva fino al colpo |

- **Livello 1:** la partita senza dash ha un colpo di C in ciascuna delle due coppie. La descrizione del titolare, «non si ha la possibilità di raggiungere l'apertura in tempo», combacia meglio con quella a 51,13 s. È una deduzione: la risposta non dice quando.
- **Livello 2:** le C di fila sono quattro, non tre. La prima il titolare l'ha evitata; i tre colpi sono della seconda, terza e quarta. Per i primi due l'uscita a piedi era già persa verso 49,2 s, quando era annunciata solo la prima C.
- **L'impressione del titolare è giusta:** dal punto in cui era, senza dash, quelle C non si potevano evitare. Altri punti di partenza c'erano.

## 5. Raggiungere il percorso da qualunque punto (informativa, non è una soglia)

> **Arrivata dopo la prova.** Il titolare l'ha scritta il 2026-12-25, a partite finite e risposte date. **Non entra nel verdetto e non cambia né le soglie né G-5.** È una richiesta per il validatore di M4: SEM-57, SEM-02, S-M3-14.

Richiesta: non basta che un percorso esista, bisogna poterlo raggiungere da dovunque ci si trovi, perché chi non conosce il livello non sa cosa sta per arrivare.

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| **A piedi:** posti già persi quando compare un segno, caso peggiore | 50,8 % (3,10 s) | 82,3 % (50,72 s) | 77,5 % (35,23 s) |
| A piedi, `--reaction`: l'ultima uscita è **prima** del segno | 2,2 % dei casi | 8,0 % | 7,9 % |
| A piedi, restano meno di 0,25 s dopo il segno | 4,5 % | 12,0 % | 11,1 % |
| A piedi, restano meno di 0,50 s dopo il segno | 7,2 % | 15,8 % | 14,4 % |
| **Col dash pronto:** posti da cui non si esce | 0 | 0 | 0 |
| Col dash pronto, tempo minimo dopo il segno | 0,57 s | 0,57 s | 0,54 s |

- **Col dash pronto la richiesta è già rispettata** in questi tre livelli, sui punti della griglia. **A piedi no**, in nessuno dei tre.
- Le quote alte si trovano mentre una C si allarga o sta per arrivare. Nel livello 3, quando compare il segno della prima delle tre C, è già perso a piedi il 50,3 % dei posti.
- Un «caso» di `--reaction` è un punto, uno ogni 16 u, e una minaccia che colpirebbe chi resta lì fermo.
- Subito dopo un dash i posti chiusi arrivano al 5–6 %: la regola di M4 deve dire se vale anche mentre il dash si ricarica.

## 6. Come cominciano i livelli (SEM-48)

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| Primo pattern | `ring.echo` | `ring.echo` | `ring.echo` |
| Secondo | `arc.orbit` | `radial.spiral` | `arc.orbit` |
| Terzo | `crossfire.weave` | `crossfire.weave` | `crossfire.weave` |

L'impressione «cominciano uguali» è confermata: il primo e il terzo pattern sono gli stessi in tutti e tre, e i livelli 1 e 3 hanno uguali tutti i primi tre. Si somigliano anche a metà: C, `crossfire.grid`, `arc.orbit`, `nodal.*`, nello stesso ordine, negli slot 10–13 di tutti e tre.

## 7. Barre, gabbie e cassa

**Quali pattern sono:** guardate le immagini delle partite, le gabbie a rombo sono `nodal.lattice` e quelle quadrate, con le barre che si alternano, `nodal.breath`. Occupano circa 16 s nei livelli 1 e 2 e 11 s nel livello 3. **Zero colpi su 48**, riscaldamento compreso.

**A tempo con la cassa:** ondate che si accendono insieme a un colpo di cassa, entro 8 ms, nei tre livelli.

| Pattern | Sulla cassa |
|---|---|
| C: `ring.*` | 23 su 23 |
| Esplosioni: `radial.spiral` | 20 su 22 |
| Esplosioni: `radial.bloom` | 5 su 8 |
| Raffiche: `crossfire.grid` | 7 su 19 (1 su 6, 5 su 7, 1 su 6) |
| Raffiche: `crossfire.weave` | 3 su 14 |
| Archi: `arc.*` | 29 su 39 |
| Barre e gabbie: `nodal.*` | 15 su 34 |

- L'ultima esplosione del livello 3, che il titolare trova «la più in sincronia», è `radial.spiral`: quattro ondate su quattro sulla cassa.
- Che le «raffiche veloci» siano i `crossfire.*` è una deduzione: sono le ondate di palline più fitte, una ogni 0,3–0,6 s.
- Non essere sulla cassa non vuol dire essere fuori tempo: le ondate seguono comunque la griglia della musica ([game.md](../../../m3/game.md) §4).

## 8. Rifare i calcoli

`escape_routes` si compila come dice il suo README. `analisi/moments.cpp` usa la stessa ricerca, inclusa così com'è, e aggiunge solo i conteggi per ondata. Non fa parte del progetto. Dalla radice:

```powershell
cmake -S docs/research/experiments/m3_5_playtest/analisi -B build/moments -A x64
```

```powershell
cmake --build build/moments --config Release --target moments
```

| Uscita in `analisi/uscite/` | Comando |
|---|---|
| `level_N.txt` | `escape_routes --reaction --verify N` |
| `play_*.txt` | `escape_routes --reaction <partita>` |
| `onde_N.txt` | `moments N <da> <a> …`, in secondi: ogni ondata, poi gli intervalli scelti |
| `griglia_fine.txt` | `moments N --fine <da> <a>`: solo a piedi, griglia di 1 u |
| `cassa.txt` | `moments N --kick` |

Il «primo cambio di comando» stampato nelle uscite (`RESPONSE`) non misura la reazione e non si usa.
