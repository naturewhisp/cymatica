# Prompt di revisione della proposta d'ingresso di M4

Da AGENTS §6.2. Autore della proposta: Claude. Revisore: Gemini, in sola lettura. Il titolare incolla il blocco dell'ultimo giro in una sessione aperta sulla cartella del progetto e riporta il verdetto all'autore.

## Giro 1

Sei il revisore indipendente della **proposta d'ingresso di M4** di CYMATICA. Sola lettura: **non modificare file, niente commit né push, niente build**. Rispondi in italiano, con parole semplici.

### Cosa leggere

- **Cartella e branch:** `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, `m4/entry`. **Base:** `main` a `0278c23`. **Commit:** l'ultimo del branch; annotalo con `git rev-parse HEAD`.
- `git diff --stat main...m4/entry` deve mostrare **solo** `docs/M4_Entry_Proposal.md` e `docs/M4_Entry_Review_Prompt.md`. Se mostra altro, fermati e dillo.
- **Documento da rivedere:** [`M4_Entry_Proposal.md`](M4_Entry_Proposal.md).
- **Norme:** specifica §12, §14.5, §14.6, §27.1, §31.5, §32 (Milestone 4) e §36; DESIGN §6.2.1, §14.4; AGENTS §1.1, §1.2, §5, §6; [`PlayerProfile_v1`](player_contract_m1.md).
- **Basi:** [semplificazioni da riaprire](deferred_decisions.md), tabella M4; [ADR-0011](adr/0011-m3-entry-decisions.md) §6; [tempi di reazione](research/M3_5_Reaction_Time.md); [giocatore simulato](research/M4_Simulated_Player_Research.md); [prova D-M3-10](research/experiments/m3_5_playtest/README.md); [appunti di M3.4](m3/game.md) §3.5; [controllo agente](agent_control_observability.md) §12, §13.2, §13.6; [`escape_routes`](../tools/escape_routes/README.md).
- **Non aprire** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Seed da 100 in su; 1, 2 e 3 solo per rileggere la prova; **mai 4, 5 e 6**.

### Cosa non è in discussione

Le risposte del titolare in §2.1 (D-M4-01..07) sono decise. Puoi dire se sono **riportate male**, se si contraddicono fra loro o con le norme, o se una conseguenza scritta è sbagliata. Non proporre di cambiarle per gusto.

### Cosa è stato eseguito, e cosa no

- **Eseguito dall'autore:** riconteggi sulle uscite già salvate in `analisi/uscite/onde_*.txt`; conti geometrici; le prove già scritte del giocatore di Dreamforge (8 su 8).
- **Non eseguito:** nessuna build, nessun test di CYMATICA, nessuna misura del validatore, che non esiste ancora. Non riportare come tuoi i numeri dell'autore: rifalli o scrivi «non rifatto».

### Cosa verificare

1. **Completezza.** Ogni deliverable e ogni criterio di §32 e di AC-AO-04 ha un modo di essere verificato che possa anche fallire? Le open question 5, 6 e 7 hanno una risposta o una data?
2. **Le 27 voci.** Confronta §3 con la tabella M4 di `deferred_decisions.md`, una per una: nessuna saltata, esito e motivo sensati, destinazione esistente. SEM-01..07 hanno ciascuna il proprio esito?
3. **Il modello (D-M4-08).** È la traduzione giusta di D-M4-01, 02 e 03? Cerca un controesempio: una scena che la regola accetta e che lascia senza uscita chi ce l'aveva, oppure una scena buona che rifiuta sempre. Guarda in particolare ricarica, ondate successive, dash in corso al momento del segno, e fine delle minacce.
4. **Griglia e margini (D-M4-09, D-M4-10).** I conti tornano? Il margine di mezza diagonale basta davvero per tutti i punti fra quelli della griglia, anche vicino al bordo, dove il dash si ferma? Usare lo stesso margine «prima» e «dopo» può nascondere una perdita vera? La scelta in due tempi, prima il costo e poi la correttezza, regge?
5. **Composizione (D-M4-11).** Ricontrollare i segni dal primo del candidato in poi basta, o serve altro?
6. **Costo (D-M4-12).** Il piano regge se la misura va male? I 60 ms per slot sono un conto corretto, anche a 300 BPM e dopo un cambio di tempo?
7. **Guard e scorta (D-M4-14, D-M4-15).** Rispettano §12.5 e §14.5? **Parte musicale, tua competenza:** la scelta dei pattern semplici sugli stessi accenti è fattibile con i segnali di oggi? I ruoli proposti hanno senso?
8. **Scenari e partite registrate (D-M4-16, D-M4-18).** C'è tutto ciò che D-AO-04 chiede? Rifiutare le partite di M3 nella build nuova è accettabile, dato che si rileggono con `e659a9b`?
9. **Casi di prova (§4).** Le risposte note lo sono davvero? Rifai a mano almeno due casi di §4.2. Gli esiti dichiarati ignoti lo sono?
10. **Numeri.** Scegline almeno dieci, sparsi nel documento, e risali alla fonte: misura, conto o valore iniziale. Un numero senza fonte è un difetto.
11. **Ruoli e sotto-fasi (§5).** Dipendenze giuste, nessuno che giudica il proprio lavoro, file condivisi con una regola chiara. La misura dei pattern (§5.2) viene da uno strumento davvero controllato prima, e i limiti dei numeri per il titolare sono detti tutti? Ciò che è assegnato a te è fattibile?
12. **Chiusura (§6).** La regola del titolare del 2027-01-01 è riportata giusta? Contraddice AGENTS in punti che M4.0 non elenca?

### Formato della risposta

1. Commit letto, modello e livello di ragionamento, comandi eseguiti.
2. Un esito per ognuno dei dodici punti, con `file:riga`. Separa ciò che hai verificato da ciò che deduci.
3. Difetti: sigla `DIF-M40-NN` da 01, gravità (HIGH, MED, LOW), `file:riga`, prova, correzione proposta.
4. Osservazioni non bloccanti, a parte.
5. Verdetto: **OK** solo con zero difetti aperti, altrimenti **NON OK**.

## Esito del giro 1

Commit letto: `4c3e123`. Verdetto di Gemini, ragionamento medio: **NON OK**, dieci difetti. L'autore li ha verificati uno per uno su codice e documenti.

| Difetto | Esito | Verifica dell'autore | Correzione |
|---|---|---|---|
| `DIF-M40-01` HIGH | confermato | chi ha il dash appena usato può non avere già più un'uscita: il controllo lo salta e non vede la perdita di chi ha meno ricarica | D-M4-08 punto 4: ogni valore di ricarica, in ogni istante. Corrette le deduzioni in D-M4-01 e D-M4-03 |
| `DIF-M40-02` MED | confermato | un dash partito nell'ultimo tick atterra 5 tick dopo la fine di R | D-M4-08: il controllo arriva a `F = R + 7 tick`; spiegato il dash in corso |
| `DIF-M40-03` HIGH | confermato | rifatto il conto: 2,0 u a 45°, fino a 96 u con angolo radente | D-M4-10 punti 2–5: dash valido solo se atterra tutta la cella; muri allargati; arrotondamenti nel tempo |
| `DIF-M40-04` HIGH | confermato | un passaggio più stretto del margine manca già in «prima» | D-M4-10: garanzia dichiarata con `M`, soglie allineate in D-M4-09, §5.2 e §6.2; corretta l'alternativa scartata |
| `DIF-M40-05` HIGH | confermato, con una precisazione | i 120 tick valgono per la coda, non per slot. All'avvio non si pianifica tutto il livello, ma le frasi entro l'orizzonte (`planOne`, `shouldPlanPhrase`) | D-M4-12: conto per durata dello slot, avvio e cambio di tempo a parte, differenza da §27.1 dichiarata; 300 BPM in D-M4-03 e SEM-12 |
| `DIF-M40-06` MED | confermato | `kLeadRole` fisso, ruoli muti in `level_form_m3.cpp`, campi sconosciuti rifiutati dal catalogo | D-M4-13 e D-M4-15; schema 2 ed emettitore in M4.1; niente `ring.*` per la risoluzione |
| `DIF-M40-07` MED | confermato | formule del disco rifatte con una simulazione tick per tick, fuori dal repository: nessuna differenza | §4.2 |
| `DIF-M40-08` MED | confermato in parte | **respinto il punto (b):** un test che rilegge una partita di M3 esiste, `game_folder_names` (`tests/check_game_folder_names.cmake:4`, registrato in `tests/CMakeLists.txt:97`) | A-8, D-M4-16 e §3.3; in D-M4-18 il test ora ha il nome |
| `DIF-M40-09` MED | confermato | §12.5 chiede la prima presentazione stimata | D-M4-14: registrazione, tre fasce di ritardo; soglie da rivedere in M5 |
| `DIF-M40-10` MED | confermato | `ci.md` §1.2 chiede ancora l'avvio manuale | M4.0 e §6.2. La regola sui `CMakeLists.txt` resta, chiesta dalla torre di controllo: diventa un'eccezione scritta in AGENTS §6.3. Tabella dei file completata |

**Osservazioni:** tutte e sei accolte: §4.2 (1), D-M4-09 (2 e 3), M4.5 (4), M4.0 (5), tabella dei muri (6).

## Giro 2

Sei il revisore indipendente della **proposta d'ingresso di M4** di CYMATICA, secondo giro. Sola lettura: **non modificare file, niente commit né push, niente build**. Rispondi in italiano, con parole semplici.

- **Cartella e branch:** `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, `m4/entry`. Leggi l'ultimo commit del branch e annotalo con `git rev-parse HEAD`.
- **Cosa è cambiato:** `git diff 4c3e123..HEAD`. Devono comparire solo `docs/M4_Entry_Proposal.md` e `docs/M4_Entry_Review_Prompt.md`.
- Valgono ancora le fonti, i divieti e «Cosa non è in discussione» del giro 1.
- **Eseguito dall'autore:** lettura del codice citato, conto dell'atterraggio al bordo, simulazione delle formule del disco, controllo di collegamenti e tabelle. **Non eseguito:** build, test, misure del validatore.

**Cosa verificare:**
1. **I dieci difetti.** Per ognuno: chiuso o ancora aperto, con `file:riga`. Per `DIF-M40-08` (b) apri il test citato e di' se il respingimento è giusto.
2. **Modello (D-M4-08).** Cerca un controesempio alla regola nuova: ogni valore di ricarica, `F = R + 7 tick`, rifiuto di una minaccia che si accende entro `F`. È vero che così fra due istanti controllati non sfugge niente?
3. **Garanzia (D-M4-10).** `M = 2m` è dichiarato sperimentale: il modo di controllarlo può davvero fallire? La regola del dash al bordo e quella dei muri sono sicure? Il limite a D-M4-01 è detto al titolare con chiarezza?
4. **Costo (D-M4-12).** I conti per slot tornano con `shouldPlanPhrase` e con due slot per frase? La regola per il cambio di tempo regge?
5. **Musica (D-M4-15), tua competenza.** Agganciare la scorta a un ruolo che suona basta per restare a tempo?
6. **Segno mostrato (D-M4-14).** Le tre fasce rispettano §12.5? La rilettura resta identica?
7. **Casi (§4.2).** Rifai a mano le righe cambiate.
8. **Difetti nuovi** portati dalle correzioni, e contraddizioni fra sezioni.

**Risposta:** come nel giro 1. I difetti nuovi partono da `DIF-M40-11`. Verdetto **OK** solo con zero difetti aperti.
