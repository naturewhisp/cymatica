# Pista nucleo: appunti

## M3.2c — Pattern

- **Data:** 2026-12-10. **Branch:** `m3/core`, dalla base `d62fa84`. **Stato:** da rivedere.
- **Fonti:** [SD §2](../M3_0_Decisions_Proposal.md), [MU §1.3](../M3_0_Music_Decisions_Proposal.md), [ADR-0011](../adr/0011-m3-entry-decisions.md). Nessun valore è `validated`.

### Cosa c'è

| Parte | File |
|---|---|
| Lettura e controllo dei JSON, impronta | `engine/generation/pattern_catalog.cpp` |
| Registro, cinque famiglie, limiti dei parametri | `engine/generation/pattern_family.h`, `pattern_families.cpp` |
| Griglia, preavviso, trasformazioni, controllo del bordo | `engine/generation/pattern_emitter.h`, `.cpp` |
| Ventri delle figure di Chladni | `engine/generation/chladni.h`, `.cpp` |
| Dieci pattern, due per famiglia | `data/patterns/` |
| Prove, etichetta `[patterns]` | `tests/unit/test_pattern_catalog.cpp`, `test_pattern_families.cpp` |

Gli header di M3.1 non sono cambiati. Di ogni famiglia un pattern è corto (attivazioni in 12 sedicesimi), perché stia anche nel primo slot del livello.

### Scelte

1. **`NodalCorridor`: pericolo sui ventri, linee nodali libere.** MU dice «lungo la figura»; DESIGN §13.0 vuole le linee come quiete e dice che il campo non mente. Presentata al titolare nel piano. Conseguenze:
   - rotazione e specchio solo se `n + m` è pari, altrimenti la figura disegnata sarebbe un'altra;
   - nessuna scala;
   - al massimo 16 barre per segno: le figure più fitte sono rifiutate.
2. **Ondate sulla musica.** La durata si divide in finestre, una per ondata. L'ondata parte sulla prima nota del ruolo guida nella prima metà della finestra; se il ruolo tace, all'inizio della finestra. Così uno strumento rado non svuota lo slot.
3. **Maschera delle note:** il bit k è il sedicesimo k della battuta (confermato dalla torre di controllo il 2026-12-10).
4. **Trasformazioni:** rotazione da 1 a 3 quarti; specchio 0 sinistra-destra, 1 alto-basso; spostamento da −16 a 16 sedicesimi; scala a passi di un ottavo (75, 87,5, 112,5, 125 %). Una che non cambia niente è rifiutata.
5. **Durata.** `duration` è lo spazio delle attivazioni. La fine è un'altra cosa: dischi e anelli finiscono uscendo dal bordo, archi e barre dopo `life` sedicesimi. Oltre la fine della frase, dove la griglia non arriva, si prosegue con il passo dell'ultimo sedicesimo.
6. **Bordo.** Vale la regola di SD §2: disco tutto dentro, le altre forme con l'origine dentro. I pattern spediti sono più severi: anche barre e archi nascono tutti dentro.

### Prove

Build pulita con `-WarningsAsErrors`; test headless **411/411** in Release e in Debug, di cui 33 `[patterns]`.

| Cosa | Esito |
|---|---|
| **NT-06**: tutti i parametri e tutte le catene di trasformazioni dei dieci pattern | **fatta**: 0 nascite sotto la cornice, 0 rifiuti |
| 1000 seed per pattern, da 100 in su | stessi eventi a parità di seed; sempre preavviso sulla griglia |
| File sbagliati, uno per regola | un errore solo, con campo e motivo; catalogo vuoto |
| Copertura dello slot, tempi del livello | almeno 75 %; almeno 50 % nel primo slot per i corti, mentre i lunghi sono rifiutati (`OutsideSlot`) |
| Linee nodali libere, anche con rotazione e specchio | sì, sulle sei figure del catalogo |
| Errori messi apposta nel codice | 6 su 6 scoperti |

Ho anche **guardato i pattern disegnati**, con uno script fuori dal repository. I test passavano, ma tre cose erano sbagliate e le ho corrette: archi a raggio fisso, innocui per chi sta al centro; preavvisi di due ondate uno sull'altro; barre asimmetriche. Non sostituisce la vista nel gioco (M3.4).

### Per le altre sotto-fasi

- **M3.3:** i parametri con `followsTension` in `pattern_family.h` si scelgono dalla tensione (`targetTensionMilli`), gli altri dal seed. Le quantità delle trasformazioni sono in `drawableAmounts`. Per `--mapping beat` basta passare un contesto con le maschere a zero.
- **M3.3:** due ondate a cavallo di un cambio di tempo possono annunciarsi nello stesso tick. Il limite di 64 per tick regge per il pattern da solo; quello complessivo lo controlla la coda.
- **M3.4:** decidere da dove il gioco legge `data/patterns` quando è installato. Serve l'owner di `main.cpp` e del CMake della radice.

### Semplificazioni da portare in `deferred_decisions.md`

| Oggi | Da riaprire | Quando |
|---|---|---|
| `min_safe_area` (specifica §11.1) non è nello schema | Rimetterlo, quando il validatore lo può misurare | M4 |
| In `NodalCorridor` il centro della piastra è sempre libero | Un giocatore fermo lì non rischia mai con questa famiglia | M4 |
| Molte barre di `NodalCorridor` stanno lungo il bordo | Quanto contano davvero | M4 |
| Figure con più di 16 barre per segno rifiutate | Ammetterle con un budget proprio | M7 |

### Limiti

- Seno e coseno sono quelli di sistema: fra processori diversi può cambiare l'ultima cifra. «Stessi eventi» è provato su questa macchina.
- Nessuno garantisce ancora che un pattern sia schivabile: è M4.
