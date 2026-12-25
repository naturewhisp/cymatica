# Vie d'uscita

Dice se un livello si attraversa senza colpi, a piedi o col dash, e quando un giocatore registrato ha perso l'ultima via d'uscita. Serve alla prova D-M3-10 (NT-36). Non fa parte della build del gioco e non è il validatore di M4.

## Compilare

Dalla radice del repository, con le stesse dipendenze del gioco. `<deps>` è la cartella delle dipendenze già scaricate; senza le ultime tre opzioni CMake le scarica.

```powershell
cmake -S tools/escape_routes -B build/escape_routes -G "Visual Studio 18 2026" -A x64 -DCYMATICA_WARNINGS_AS_ERRORS=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DFETCHCONTENT_SOURCE_DIR_RAYLIB=<deps>/raylib -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=<deps>/nlohmann_json
```

```powershell
cmake --build build/escape_routes --config Release --target escape_routes --parallel
```

## Usare

```powershell
build\escape_routes\Release\escape_routes.exe [opzioni] <seed o partita.json>...
```

| Opzione | Cosa fa |
|---|---|
| `--self-test` | sei casi costruiti, di cui si conosce la risposta |
| `--mapping <modo>` | modo del livello, per i seed. Una partita porta già il suo |
| `--from <s> --to <s>` | stampa in dettaglio questi secondi |
| `--until-tick <t>` | si ferma prima della fine; serve solo a rifare i numeri vecchi |
| `--verify` | ricontrolla ogni momento chiuso col dash pronto: movimento vero del gioco e ricerca a 0,5 u |
| `--reaction` | quanto tempo resta fra il preavviso e l'ultima via d'uscita. Con una partita, anche per ogni colpo |

Uscita: `0` livello attraversabile a piedi e mai chiuso col dash pronto; `3` una delle due cose non è vera; `1` rifiutato; `2` errore.

I seed sotto 100 sono rifiutati. Quelli della prova passano solo con la chiave di `loadPlaytest`, letta da `data/playtest/d_m3_10.json`: non c'è un'opzione per indicare un altro file. Una partita modificata, o che non si rilegge identica, è rifiutata col motivo.

**Lettere del dettaglio:** `+` si esce a piedi; `d` serve il dash, ed è pronto; `w` si uscirebbe solo col dash, che si sta ricaricando; `x` chiuso anche col dash pronto.

## Quanto valgono le risposte

- Griglia di 2 u, passi di 4 tick, collisioni del gioco, ricerca all'indietro dalla fine del livello.
- **Il percorso a piedi** è ricontrollato mossa per mossa con le collisioni continue: se c'è, c'è davvero.
- **«Chiuso»** può essere troppo severo: la griglia conosce solo certe mosse. Per questo c'è `--verify`.
- **«Mai chiuso»** vale per i punti della griglia: una chiusura più piccola di 2 u può sfuggire.
- Esistere non vuol dire essere trovabile da una persona.
- Un livello richiede circa un minuto e 12 thread.
