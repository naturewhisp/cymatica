# M4: messaggi d'avvio

Una chat nuova per lavoro, aperta **dentro la cartella di chi lo scrive** (AGENTS §6.3). Si incolla il blocco comune e, sotto, quello del lavoro. Se l'app propone di creare un worktree, va lasciato disattivato.

| Lavoro | Cartella | Branch | Chi | Revisore | Stato, 2027-01-01 |
|---|---|---|---|---|---|
| **M4.1** Contratti e prova di costo | `C:\Users\dendo\Documents\GitHub\cymatica-wt\claude` | `m4/contratti` | Claude | Gemini | da avviare |
| **M4.2c** Giocatore simulato, prova breve | `C:\Users\dendo\Documents\GitHub\cymatica-wt\gemini` | `m4/giocatore-simulato` | Gemini | Claude | da avviare, insieme a M4.1 |

Gli altri lavori e il loro ordine sono nella [proposta](M4_Entry_Proposal.md) §5.1. I loro messaggi si scrivono quando si possono avviare. La cartella `terza` è libera.

La **torre di controllo** è la chat aperta su `cymatica` (`main`). Valgono le regole di [M3](M3_2_Start_Prompts.md), «Torre di controllo».

## Blocco comune

```text
Lavori a CYMATICA, milestone M4. Rispondi sempre in italiano, con parole semplici.
Leggi AGENTS.md, soprattutto §5 e §6: i commit sul branch di questa cartella sono liberi; il push, mai; su main non si lavora.

Prima di tutto controlla di essere nella cartella e sul branch del tuo lavoro (git status). Se non è così, fermati e dillo.

Poi leggi:
- docs/adr/0012-m4-entry-decisions.md: decisioni, precisazioni P-14..P-17 e limiti approvati;
- docs/M4_Entry_Proposal.md: fa fede per valori e dettagli. Ti servono soprattutto §1.2, §4, §5 e le decisioni indicate nel tuo blocco.

Confini:
- I file di ciascuno sono in §5.3 della proposta. Non toccare quelli dell'altro né docs/progress.md, che aggiorna la torre di controllo. In tests/CMakeLists.txt e nei CMakeLists dei moduli aggiungi solo i tuoi file.
- Per cambiare una decisione D-M4, un'interfaccia già su main o PlayerProfile_v1, fermati e spiegami perché.
- Seed: 100–199 per lavorare. 1, 2 e 3 solo per salvare le scene della prova D-M3-10, in M4.1. Mai 4, 5 e 6. Non usare 200–299 e 1000–1999, tenuti per i controlli, né 2000–2099, riservati alla chiusura.
- Non aprire CHIAVE_*, NON_APRIRE, artifacts/sealed.
- Non cancellare file non versionati, soprattutto artifacts/plays e artifacts/playtest. Quelli da conservare segnalali.
- I valori di M4 sono sperimentali. Ciò che non hai misurato scrivilo «non misurato».

Gli appunti vanno nel file indicato dal blocco del tuo lavoro: cosa è cambiato, con quali prove, cosa resta aperto. Chi semplifica una meccanica la segna lì (AGENTS §1.2).

Build e test, sempre puliti da avvisi:
  $env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
  .\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
La prima volta aggiungi -Clean: la cartella ha cambiato nome e la build vecchia non vale più.
I test device e perf e ogni misura di tempo vanno fatti da soli, con il PC libero: avvisami prima, così fermo l'altra chat.
Python: C:\Users\dendo\Documents\GitHub\cymatica\tools\pyenv\.venv\Scripts\python.exe -I -B
Preferenze mie, solo da leggere (per Claude): C:\Users\dendo\.claude\projects\C--Users-dendo-Documents-GitHub-cymatica\memory\MEMORY.md

Comincia con un piano breve e aspetta il mio via.

Revisione, una sola e a lavoro finito, non a ogni commit (AGENTS §6.2):
- Committa tutto sul branch, scrivi il prompt in docs/m4/<lavoro>_Review_Prompt.md e fermati: mentre il revisore lavora non modificare e non compilare in questa cartella.
- Il prompt dice cosa leggere (git diff main...<branch>), cosa verificare, cosa hai eseguito e su quale commit, cosa non aprire e il formato della risposta. Chiede file e riga per ogni affermazione.
- Verifica ogni difetto prima di accettarlo, correggi, committa e aggiungi al prompt il giro seguente. Il giro seguente va alla stessa chat del revisore.
- Dopo l'OK fermati e dammi il resoconto: PR e unione su main si preparano nella torre di controllo.

Il tuo lavoro:
```

## M4.1 — Contratti e prova di costo (Claude)

```text
M4.1, contratti e prova di costo. Cartella claude, branch m4/contratti, appunti in docs/m4/contratti.md.
Fonti: proposta §4.1, D-M4-08..18 e §5.3; docs/deferred_decisions.md, SEM-55 e SEM-62; docs/agent_control_observability.md §12; tools/escape_routes/README.md.

Fai, in quest'ordine:
1. Il formato degli scenari (.cymtest) quanto basta per salvare le scene di §4.1, e il loro salvataggio con il programma di oggi, PRIMA di toccare catalogo, generatore o pianificatore musicale.
2. La prova di costo: un prototipo che fa il lavoro vero di D-M4-09 (due ricerche per ogni segno, tutti i livelli di ricarica) sulle scene salvate, con griglia da 2 e 4 u e passo di 4 e 8 tick. I suoi «passa» e «non passa» non si usano e non si riportano. Confronta i tempi con i totali per slot di D-M4-12.
   Poi committa e fermati: voglio i numeri prima del resto. Se il costo non ci sta, decido io come proseguire.
3. Le interfacce del validatore in engine/fairness/, senza il validatore, che è M4.2a.
4. Versioni e difficoltà nella partita registrata, con il rifiuto motivato (D-M4-18, SEM-55), e i tre punti di SEM-62. Il controllo sui profili musicali di SEM-62 viene prima di ogni modifica al pianificatore.
5. Lo schema 2 del catalogo e la scelta del ruolo musicale nell'emettitore (D-M4-13, D-M4-15). L'ordine musicale dei ruoli lo scrive Gemini: lo trovi con
   git show m4/giocatore-simulato:docs/m4/ruoli_scorta.md
   Se non c'è ancora, chiedimelo.

Confini:
- data/patterns/: solo il passaggio allo schema 2, senza cambiare i valori. engine/audio/: solo ciò che serve a SEM-55 e SEM-62.
- Niente varianti gentili, scorta, validatore, guard o clip: sono lavori successivi.
- Il modulo engine/generation non dipende da gameplay.

Verifica:
- I livelli dei seed 100–199 restano identici prima e dopo: confrontali tutti e cento.
- Una partita vera di M3 è rifiutata con il motivo; una partita nuova si rilegge identica; versione diversa e campo sconosciuto sono rifiutati.
- Scene salvate e rilette uguali, minaccia per minaccia.
- Del costo riporta p50, p95, p99 e massimo per ogni combinazione, macchina e condizioni comprese, e cosa resta «non misurato».
```

## M4.2c — Giocatore simulato, prova breve (Gemini)

```text
M4.2c, giocatore simulato, prova breve. Cartella gemini, branch m4/giocatore-simulato, appunti in docs/m4/giocatore_simulato.md.
Fonti: proposta, D-M4-06; docs/research/M4_Simulated_Player_Research.md §5, §6, §7 e §10; docs/player_contract_m1.md; tools/escape_routes/ come esempio di programma separato dal gioco.

Prima di tutto, perché serve a M4.1: scrivi docs/m4/ruoli_scorta.md, l'ordine musicale dei ruoli per ciascun ruolo di scorta di D-M4-15, frase per frase di LevelFormM3_v1, evitando per i pattern pulsati i ruoli muti, ritardati o spostati. Solo documento, niente codice. Committalo e avvisami.

Poi, in quest'ordine:
1. La pre-registrazione in docs/m4/giocatore_simulato_prereg.md: prove P1 e P3, scene, seed, quante partite, numeri da guardare e soglie. Committala PRIMA di lanciare qualsiasi partita di prova. Poi fermati e fammela vedere.
2. Il programma in tools/simulated_player/, compilato a parte come escape_routes: un solo profilo, il medio, con e senza limiti, più il paragone che scappa senza immaginare.
3. Le prove P1 e P3 sui seed 100–109, e il costo di calcolo per partita.
4. Il verdetto: passa o non passa, secondo le soglie scritte prima. Se non passa ci si ferma: resta per M8.

Confini:
- Usa movimento e collisioni del gioco (stepPlayer, touchesPlayer), non una copia. Nessuna modifica a engine/, apps/, data/ o al CMakeLists.txt della radice: se ti serve, dimmelo.
- Il giocatore sa solo ciò che è già comparso, e lo vede in ritardo: mai il piano, il seed o le vie d'uscita.
- Limiti contati in passi, non in millisecondi; il caso ha un flusso proprio. Stesso seed, stessa partita.
- Di Dreamforge si riprende il metodo, non il codice.
- P3 si fa su scene dove il profilo medio viene colpito, scelte prima. Le scene più facili si costruiscono dentro il programma, non nei pattern del gioco.
- Un solo profilo: principiante, esperto e P2 vengono dopo il validatore, solo se questa prova passa.

Verifica:
- Due esecuzioni uguali danno la stessa partita, tick per tick.
- Ogni colpo del giocatore senza limiti è spiegato (P1).
- Riporta tutti e dieci i seed, non solo la media. Non trarre conclusioni sulla difficoltà per le persone.
```

## Revisore

Una chat nuova per ogni lavoro, aperta nella cartella dell'autore, che intanto è ferma; i giri seguenti restano nella stessa chat. Per il lavoro di Claude serve una sessione nuova di Gemini, per quello di Gemini una chat nuova di Claude. Sotto il blocco si incolla il prompt scritto dall'autore.

```text
Sei il revisore indipendente di un lavoro di CYMATICA, milestone M4. Rispondi in italiano, con parole semplici.
Leggi AGENTS.md §5.1.1 e §6.2. Non modificare file, non committare, non fare push. Puoi compilare e lanciare un test per dimostrare o escludere un sospetto; non ripetere quelli già eseguiti sullo stesso commit e scrivi «non eseguito» (AGENTS §5).

Prima di tutto controlla di essere nella cartella e sul branch indicati dal prompt (git status). Se non è così, fermati e dillo.

- Per ogni affermazione, anche per gli OK, indica file e riga dopo aver riletto il file. Non citare nomi a memoria.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Non aprire CHIAVE_*, NON_APRIRE, artifacts/sealed. Mai i seed 4, 5 e 6, né 2000–2099.
- Il verdetto è OK solo con zero difetti aperti.

Build e test:
  $env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
  .\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors

Il prompt della revisione:
```
