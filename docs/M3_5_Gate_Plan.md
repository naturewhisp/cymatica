# M3.5 — Piano del gate

- **Data:** 2026-12-25. **Stato:** approvato dal titolare il 2026-12-25, regole G-1..G-5 comprese, a prova ancora chiusa. **Concluso** il 2027-01-01: tutti i passi fatti, M3 chiusa ([dossier](M3_5_Dossier.md)). **Base:** `main` a `bc9c14e`.
- **Scopo:** raccogliere le prove che chiudono M3. Nessuna funzione nuova: si cambia il codice solo per correggere un difetto.
- **Fanno fede:** specifica §32, Milestone 3; [D-M3-10](M3_0_Decisions_Proposal.md) §5; AGENTS §5.1 e §5.1.1; [note tecniche](M3_Entry_Proposal.md) §3.2.

## 1. Passi

| | Cosa | Chi | Finisce quando |
|---|---|---|---|
| 1 | **Preparazione** sul branch `m3/gate`, cartella `m3-core`: programma delle vie d'uscita (NT-36), pacchetto di suono e immagini, dossier con un'evidenza o un buco per ogni criterio | Claude, chat nuova | il pacchetto è pronto e i buchi sono elencati |
| 2 | **Controllo di suono e immagini** sul pacchetto | Gemini, sessione nuova; Claude sullo stesso materiale | ogni voce ha un esito |
| 2 bis | **Due video**, jukebox e partita vera, prima della prova (aggiunto dal titolare il 2026-12-25, S-M3-11; lo stesso giorno spostato da dopo a prima della prova, così un difetto si corregge a livelli 1, 2 e 3 ancora chiusi): istruzioni e domande in [gate.md](m3/gate.md) §7 | Claude registra il jukebox, il titolare gioca la partita; Gemini Carbon, ragionamento medio, guarda alla cieca in una sessione a parte; Claude ricontrolla | ogni punto di Gemini ha un esito. Si rifà se poi cambia ciò che si vede o si sente. Non sostituisce la prova e non cambia le soglie |
| 3 | **Prova del titolare** sul checkout principale: finale del seed 102 (NT-27), poi i livelli 1, 2 e 3 | titolare | la [scheda](m3/playtest_d_m3_10.md) è compilata |
| 4 | **Risultati nel dossier**, calcolo delle vie d'uscita sui tre livelli, correzioni se servono | Claude, stessa chat del passo 1 | nessun criterio senza esito |
| 5 | **Revisione finale** (AGENTS §5.1.1) sul branch fermo, a giri | Gemini su tutto; Claude, chat nuova, sulle parti scritte da Gemini | due OK con zero difetti aperti sullo stesso commit |
| 6 | **Integrazione e verifiche finali** su `main` (§4), poi chiusura | torre di controllo; decide il titolare | «chiudi M3» del titolare |

**Unione in due tempi (titolare, 2026-12-25):** i passi 1, 2 e 2 bis sono su `main` prima della prova (PR 10), perché le correzioni cambiano ciò che si vede e si sente. Il resto segue al passo 6.

I passi vanno in fila. La prova viene prima delle verifiche finali: se fa emergere una correzione, le build finali si fanno una volta sola. Claude non può ascoltare: sul suono fa solo misure e lo dichiara.

## 2. Criteri da dimostrare

| Criterio | Prova prevista |
|---|---|
| Catalogo validato al caricamento | test di M3.2c |
| Pattern deterministici per chiave | test di M3.2c e M3.3 |
| Nessun pericolo senza preavviso | test di coda e generatore; immagini del passo 2 |
| Budget delle entità rispettato | test di M3.2b e M3.3 |
| Livello di 60–90 s giocabile con policy fissa | prova del titolare, soglie di D-M3-10 |
| AC-AO-03 | test sui confini di tick, `play_v1` e controllo del passo 2 |
| Tavola delle invarianti visive anche sui segnaposto | test di M3.2d e immagini |
| Deliverable della specifica, uno per uno | file e test |
| Quattro configurazioni di AGENTS §5.1.1, più `[gpu]` (NT-12) | §4 |

Note da chiudere: **NT-12, NT-27, NT-36, NT-37**. Da guardare senza bloccare: SEM-48 (aperture spesso uguali) e la nota dubbia del seed 100 ([ascolto](research/M3_2e_Listening_Results.md), L4).

## 3. La prova del titolare

Circa 25 minuti in tutto, a PC libero, con cuffie, tastiera e pad.

1. **Finale del seed 102**, un minuto e mezzo. Una domanda: l'ultima nota suona naturale? *Sì / no / non so.* Chiude NT-27; un «no» si registra e si decide dove correggerlo.

   ```powershell
   build\x64-release\apps\cymatica_game\cymatica_game.exe --jukebox 102
   ```
2. **Apertura della prova:** `"open": true` in `data/playtest/d_m3_10.json`, con un commit su `main` approvato dal titolare, e build Release di quel commit.
3. **Partite e domande** della [scheda](m3/playtest_d_m3_10.md). In più, solo informativa: i livelli ti sono sembrati cominciare tutti uguali? (SEM-48)

**Regole approvate prima di aprire la prova (titolare, 2026-12-25):**

| | Regola |
|---|---|
| G-1 | Le soglie restano quelle di D-M3-10. Se la prova non passa, M3 resta aperta: si corregge e si ripete su **tre livelli mai visti, seed 4, 5 e 6**, che gioco e catture rifiutano già |
| G-2 | Se dopo la prova cambia il codice, le partite registrate devono rileggersi identiche. Se non succede, o se cambia ciò che si vede o si sente, il titolare decide quali livelli rigiocare |
| G-3 | Dopo la prova il file resta aperto: i seed 1, 2 e 3 non sono più segreti e le partite devono potersi rileggere |
| G-4 | Le partite della prova e la scheda compilata si versionano in `docs/research/experiments/m3_5_playtest/`: sono la prova del criterio e casi per M4 |
| G-5 | Su ognuno dei tre livelli si calcola anche se esiste un percorso intero senza dash e senza colpi. Il chiarimento del 2026-12-22 dice cosa conta per la soglia; non toglie la regola di DESIGN §6.2.1, «nessun pattern di M3 richiede il dash». Se un percorso non si trova, decide il titolare |

## 4. Verifiche finali su `main`

Sul commit definitivo, dopo l'unione, senza altri lavori pesanti sul PC. Gli esiti si riportano per intero, anche se la CI ha già provato lo stesso albero.

```powershell
.\scripts\build.ps1 -Config Release -Clean -Test -Headless -WarningsAsErrors
```

```powershell
.\scripts\build.ps1 -Config Debug -Clean -Test -Headless -WarningsAsErrors
```

```powershell
ctest --test-dir build\x64-release -L "gpu|device|perf" --output-on-failure
```

```powershell
.\scripts\build.ps1 -Config Release -Run -SmokeSeconds 4 -WarningsAsErrors
```

Poi `play_v1` e `jukebox_v1` sul seed 100, e la CI completa avviata a mano (`Windows CI (full)`). M3 si dichiara chiusa solo con dossier completo, due OK e «chiudi M3» del titolare.

## 5. Messaggi

### 5.1 Preparazione (Claude, chat nuova in `m3-core`)

Si incolla sotto il blocco comune dei [messaggi d'avvio](M3_2_Start_Prompts.md).

```text
M3.5, gate di M3. Cartella m3-core, branch m3/gate, appunti in docs/m3/gate.md.
Leggi docs/M3_5_Gate_Plan.md per intero: fai i passi 1 e, dopo la mia prova, 4. Nessuna funzione nuova.

Passo 1:
1. NT-36, programma delle vie d'uscita. Parti da C:\Users\dendo\Documents\GitHub\cymatica\artifacts\m3_4_vie_di_uscita\ (copialo, non modificare l'originale). Serve a provare un criterio, quindi proponi nel piano dove versionarlo, fuori dalla build del gioco. Da correggere:
   - i percorsi puntano a cymatica-wt\m3-core;
   - rifiuta i seed 1, 2 e 3: deve accettarli solo con la chiave di loadPlaytest;
   - si ferma al tick 8400, cioè a 70 s, mentre i livelli durano 69–81 s: deve arrivare in fondo. Rifai i seed 100–109 e, se cambia qualcosa, correggi docs/m3/game.md §3.5;
   - stampa in dettaglio solo i secondi 33–39: l'intervallo diventa un parametro.
2. Pacchetto per il controllo di suono e immagini, in una cartella nuova dentro C:\Users\dendo\Desktop\ascolti cymatica: play_v1 e jukebox_v1 del seed 100, un secondo seed diverso scelto da te, il WAV del seed 102. Dentro solo WAV, immagini, manifest e domande: niente repository, ipotesi o risultati attesi.
3. Dossier docs/M3_5_Dossier.md: una riga per ogni criterio di §2 del piano, con commit, comando, esito e posizione della prova. Ciò che manca si scrive «non eseguito». Non riportare come tuoi risultati di altri.
4. Guarda tu le immagini dello stesso pacchetto. Sul suono fai solo misure e scrivilo: non puoi ascoltarlo.
Poi committa e fermati.

Passo 4, quando ti porto scheda e partite: risultati e verdetto secondo le soglie scritte, senza interpretarle; vie d'uscita sui tre livelli (G-5) e sui momenti che ho segnalato; versiona partite e scheda (G-4). Se serve una correzione al codice, dimmelo prima di farla.

Note: NT-12, NT-27, NT-36, NT-37. La prova D-M3-10 la apre solo il titolare: non modificare data/playtest/d_m3_10.json.
A fine passo 4 scrivi docs/M3_5_Closure_Review_Prompt.md partendo da §5.3 del piano, e fermati.
```

### 5.2 Controllo di suono e immagini (Gemini, sessione nuova)

Aperta solo sulla cartella del pacchetto. Basta una sessione: non sceglie fra versioni e segue la prova del titolare (AGENTS §5.4).

```text
Ascolta e guarda il materiale di questa cartella. Rispondi in italiano. Non cercare altro fuori da qui.
Per ogni file di' se lo hai davvero ascoltato o guardato, con quale strumento e con quali limiti. Separa ciò che senti o vedi da ciò che leggi nei manifest e da ciò che deduci. «Non so» è sempre ammesso; non inventare istanti o cause.

1. Suono, brano per brano: click, buchi, distorsioni? Le parti si distinguono? Il finale suona concluso? L'ultima nota suona naturale?
2. Immagini: ogni pericolo ha un preavviso visibile prima di accendersi? Distingui Seme, preavviso, pericolo acceso e struttura? C'è un segno che si confonde con un altro?
3. Suono, immagini e manifest insieme: scegli tre ondate per brano e controlla che immagine, istante nel WAV e manifest dicano la stessa cosa. Il campione k del WAV corrisponde al tick k/400.
4. I manifest dicono PASS, complete vero, missing_ticks vuoto, zero eventi persi? Qualche dato contraddice ciò che vedi o senti?

Per ogni voce: esito, file, istante, sicurezza alta, media o bassa. Alla fine elenca a parte ciò che non hai potuto verificare.
```

### 5.3 Revisione finale (due revisori, in sola lettura)

Sotto il blocco «Revisore» dei messaggi d'avvio, nella cartella `m3-core`. Prima uno e poi l'altro, perché entrambi compilano. L'autore completa commit ed elenco dei documenti.

```text
Revisione finale di M3 (AGENTS §5.1.1), branch m3/gate, commit <da completare>.
Parti da docs/M3_5_Dossier.md, poi specifica §32 Milestone 3, DESIGN.md §6.2.1 e §13, ADR-0011, docs/M3_0_Decisions_Proposal.md §5.
Perimetro: Gemini, tutta M3 (git diff 9c0aacf...m3/gate, dalla chiusura di M2). Claude, le parti scritte da Gemini: ponte musicale e brano, giocatore, generatore e validatore.

1. Norme: ogni criterio ha una prova vera sul commit giusto; nessun criterio indebolito. Leggi il chiarimento su «senza uscita» (1e62687, NT-37): è arrivato dopo la revisione di M3.4. È coerente con «nessun pattern di M3 richiede il dash»? È stato scritto prima di aprire la prova?
2. Calcoli: confini di tick e campione, nessuna deriva, chiavi deterministiche, nessun test che si dà ragione da solo.
3. Tempo reale: nel callback audio nessuna allocazione, attesa, file o ciclo senza limite.
4. Robustezza: file rovinati, pool e coda pieni, cambi di tempo, ritardi, nessun avviso.
5. Verifica: esegui tu i comandi di §4 del piano e riporta i numeri.
6. Prova del titolare: rileggi le partite con --check-replay e controlla che il verdetto segua le soglie scritte. I seed 1, 2 e 3 ora sono aperti solo per questo.
7. Semplificazioni e note: ognuna ha un esito o una destinazione; i limiti dichiarati sono onesti.

Difetti con sigla DIF-M35-NN, gravità, file:riga, prova e correzione. OK solo con zero difetti aperti; ciò che non hai verificato va detto.
```
