# Revisione del jukebox, primo tempo

Sei il revisore indipendente del jukebox (AGENTS §5.1.1 e §6.2). Non modificare file, non committare, non fare push. Puoi compilare e lanciare i test. L'autore intanto è fermo.

## Giro 1

**Dove:** cartella `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, branch `m3/jukebox`. Controllalo con `git status` prima di cominciare; se non è così, fermati e dillo.

**Cosa leggere:**
- `git diff main...m3/jukebox` (tutto il lavoro);
- gli appunti, [`jukebox.md`](jukebox.md);
- le fonti: [ADR-0011](../adr/0011-m3-entry-decisions.md) D-M3-11, P-03, P-04 e P-10; [proposta d'ingresso](../M3_Entry_Proposal.md) §3.1 e §3.2 (NT-11, NT-25, NT-29, NT-30, NT-31, NT-32).

**Cosa non aprire:** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Non usare i seed 1, 2 e 3.

**Cosa verificare:**
1. **Perimetro.** Nessun header di M3.1 e nessun file di `engine/generation/` è cambiato. Non sono toccati il `CMakeLists.txt` della radice e `docs/progress.md`. La modifica a `main.cpp` è piccola.
2. **Stesso percorso del gioco.** `PlanScheduler`, `HazardPool`, `ArenaRenderer` con `showPlayer` falso, un solo owner dell'audio. Nessun disegno e nessuna regola solo per il jukebox.
3. **Minacce di prova.** Sono dichiarate nel titolo della finestra e nel manifest, mai sull'immagine. Il pattern non dipende dalla musica. C'è un solo punto da sostituire in M3.4.
4. **Audio.** Tempo, `Start` e prime note sono in coda prima che il dispositivo parta. I cambi di tempo e lo stop arrivano in tempo anche con blocchi grandi. Una pausa in qualunque momento, anche subito prima di un cambio di tempo o della fine, non perde note né blocca il brano.
5. **Tick e disegno.** Nessun tick saltato. `PresentationFollower` non torna indietro e non supera l'audio reso, anche dopo uno stallo, in pausa e a fine brano. L'interpolazione resta sotto 1.
6. **Controllo di sincronia.** `explainWaves` in `jukebox_scenario.cpp` usa le note suonate e non il piano. Può passare quando dovrebbe fallire?
7. **NT-29 e verdetto.** Ogni guasto che riguarda immagini, audio, note, tempi o WAV porta a `FAIL` e a un codice d'uscita diverso da zero.
8. **Test.** Ogni esito di `jukebox.md` §3 è sostenuto da un test che può fallire?
9. **Immagini.** Dopo la cattura apri `sheet_radial.spiral.png`, `sheet_crossfire.grid.png`, `player_00002619.png` e `debug_00002619.png`. Separa ciò che vedi da ciò che deduci.
10. **Ascolto.** Ascolta `jukebox_v1.wav`: il brano è intero, senza buchi, click o distorsioni evidenti? Confronta gli istanti di qualche attivazione nel manifest (tick diviso 120 = secondi) con ciò che si sente. «Non so» è sempre ammesso; non inventare note o istanti.
11. **Misure dal vivo.** La riga finale dice solo cose misurate, e il ritardo fra schermo e cuffie resta «non misurato». Il comando di `jukebox.md` §4 basta per il confronto con OBS?

**Build, test e cattura:**

```powershell
$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
ctest --test-dir build\x64-release -L '^gpu$' --output-on-failure
build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 100
```

Attesi 507 test e 18 della scheda grafica. I file finiscono in `artifacts/cacp/jukebox_v1_seed_100/`. Facoltativo, con audio: `cymatica_game.exe --jukebox 100` (P pausa, Esc esce).

**Formato della risposta:**
1. **Verdetto:** OK oppure NON OK. È OK solo con zero difetti aperti.
2. **Difetti:** sigla `DIF-M3JB-NN`, gravità (HIGH, MED, LOW), `file:riga`, prova, correzione proposta.
3. **Controlli:** per ciascuno degli undici punti, l'esito con `file:riga`, anche quando va bene, dopo aver riletto il file. «Non verificato» è sempre ammesso.
4. **Comandi lanciati** e il loro risultato.
5. **Osservazioni** non bloccanti, a parte.

## Giro 2

I difetti del giro 1 sono verificati e corretti nel commit `817d736`. Esiti e motivi: [`jukebox.md`](jukebox.md) §6. Valgono le stesse regole del giro 1, anche su cosa non aprire.

**Cosa leggere:** `git diff bffbd8c...m3/jukebox` e `jukebox.md` §3, §4 e §6.

**Cosa ricontrollare:**
1. **DIF-M3JB-01.** `notesOffPlan` ed `explainWaves` in `jukebox_scenario.cpp`: resta un modo di perdere, spostare o aggiungere una nota senza che la cattura fallisca? Il test «a lost note is not a silent role» fallisce se si toglie il controllo sul piano?
2. **DIF-M3JB-02.** La distanza è assoluta. Accetti che non ci sia un test dedicato? Se no, porta un caso concreto.
3. **DIF-M3JB-03.** Verifica i conteggi con i preset di `CMakePresets.json`, anche la mia correzione sul 481.
4. **Osservazioni 1-5.** Gli esiti sono corretti? Per la 1 leggi il motivo del rifiuto.
5. **Confronto con OBS.** La tabella di `jukebox.md` §4 riporta fedelmente le tue misure?
6. **Regressioni.** Le correzioni hanno rotto qualcosa che al giro 1 andava bene? Il WAV del seed 100 deve avere ancora lo stesso SHA-256, quindi non serve riascoltarlo; non serve ripetere nemmeno le prove con OBS.

**Build, test e cattura:** gli stessi comandi del giro 1. Attesi 500 test headless e 18 della scheda grafica.

**Formato della risposta:** come al giro 1. I difetti nuovi partono da `DIF-M3JB-04`. Per ciascuno dei tre vecchi scrivi: chiuso oppure aperto, con `file:riga`.
