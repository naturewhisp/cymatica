# Prova di giocabilità D-M3-10: scheda

Protocollo e soglie: [M3_0_Decisions_Proposal.md](../M3_0_Decisions_Proposal.md) §5. Questa scheda dice solo cosa lanciare, in che ordine, e dove scrivere le risposte. Si usa in M3.5.

## Prima

1. Il titolare apre la prova: in `data/playtest/d_m3_10.json` si mette `"open": true`, con un commit.
2. Si compila in Release e si annota il commit.
3. Facoltativo: confronto con e senza OBS, [game.md](game.md) §7.

Finché il file dice `false`, i livelli 1, 2 e 3 non partono in nessun modo. Per provare la procedura si aggiunge `--trial`: tutto si gioca sul seed 100 e i file vanno in una cartella a parte.

## Partite, circa 15 minuti

Comandi dalla radice del repository. Il riscaldamento dura 2 minuti: si può rilanciare.

| | Comando | Comandi di gioco |
|---|---|---|
| Riscaldamento | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 0` | tastiera e pad |
| Livello 1, senza dash | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 1 --no-dash` | tastiera |
| Livello 1, libera | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 1` | tastiera |
| Livello 2, senza dash | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 2 --no-dash` | tastiera |
| Livello 2, libera | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 2` | pad |
| Livello 3, senza dash | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 3 --no-dash` | tastiera |
| Livello 3, libera | `build\x64-release\apps\cymatica_game\cymatica_game.exe --playtest 3` | tastiera |

- Con `--no-dash` il tasto del dash non fa nulla: non si può sbagliare.
- Si gioca fino alla scritta FINE, poi Esc. L'ultima riga dice `partita valida` oppure `DA RIPETERE` e perché. Una partita disturbata da fuori si ripete una volta. Oltre alle sospensioni fanno ripetere un piano in ritardo e note perse: sono regole aggiunte in M3.4.
- Ogni partita è un file in `artifacts/playtest/D-M3-10/`. **Non è versionato: va conservato** insieme a questa scheda compilata.

## Domande, dopo le due partite di ogni livello

«Non so» è ammesso, ma non fa passare. 5, 6 e 7 sono solo informative.

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| 1. Quando sei stato colpito, avevi visto arrivare il pericolo? *Sempre / quasi sempre / a volte / mai / nessun colpo* | | | |
| 2. C'è stato un momento senza via d'uscita? *No / sì, circa quando* | | | |
| 3. I comandi hanno fatto quello che volevi? *Sì / in parte / no* | | | |
| 4. Hai confuso un segno con un altro? *No / sì, quali* | | | |
| 5. Il livello segue la musica? *Sì / in parte / no* | | | |
| 6. Immagini e musica si sentono come una cosa sola? *Sì / in parte / no* | | | |
| 7. Il finale ti è sembrato vuoto? *No / un po' / sì* | | | |

## Un momento senza uscita si conferma sulla sua partita

Conta per la soglia solo se non si esce nemmeno col dash pronto, anche nelle partite senza dash ([protocollo](../M3_0_Decisions_Proposal.md) §5). Alla domanda 2 si risponde comunque con quello che si è provato: gli altri momenti si annotano per M4. Se guardando non è chiaro, si rifà il calcolo di [game.md](game.md) §3.5 su quella partita.

`<file>` è quello stampato a fine partita. La prima riga la fa rivedere, la seconda ne prepara 10 secondi di immagini, dal tick scelto (120 al secondo):

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --replay <file>
```

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run play_v1 --recording <file> --from-tick <tick>
```
