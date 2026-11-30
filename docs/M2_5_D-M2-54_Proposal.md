# Proposta D-M2-54 — Verificatore delle prove cieche: punti della review che cambiano il contratto

- **Stato:** **approvata** dal titolare il 2026-11-30: D1 (b), D2 (b), D3 (b), D4 (c), D5 (b), con le precisazioni del §4. Implementata; registro: ADR-0006 5d-18, ADR-0007 D-M2-54.
- **Origine:** rilievi CACP-01 e CACP-03 della [review esterna](research/CYMATICA_Algorithms_Measures_CACP_Audit_2026-11-26.md) del 2026-11-26, controllati sul codice.
- **Regole toccate:** ADR-0006 5d-08 (astensione «contata a parte, mai successo»), 5d-10 (catch trial fallito se si **afferma** presenza), 5d-15 (ripetizioni), D-M2-15 (qualifica cieca), riga «astensioni contate a parte, con i tassi nel caso peggiore».
- **Scadenza:** prima della prossima valutazione cieca da parte di un agente (H-05, M2.5.5). Gli ascolti umani non usano questo verificatore.

## 1. Già corretto, perché era un difetto rispetto al contratto (2026-11-30)

| Rilievo | Correzione |
|---|---|
| CACP-03.1 | `stereo_wider_than` da spettrogramma richiede le immagini **Side** di entrambe le finestre (5d-15: il file richiesto dal metodo) |
| CACP-01, ordine | L'astensione conta solo per un'affermazione che il metodo poteva fare: prima i controlli di attribuibilità |
| CACP-01, omissioni | Nuovo campo `omitted`: ruoli misurabili del campione di presenza senza alcuna affermazione. Descrittivo, non entra nei tassi |

## 2. Rilievi non confermati come difetti

| Rilievo | Perché |
|---|---|
| CACP-03.3, «`seenClaims` senza metodo» | Senza il metodo nella chiave, la stessa affermazione ripetuta con un altro metodo è già `inadmissible` (AG-5d-01): è la scelta più severa. Scegliere metodi diversi su finestre diverse non è una ripetizione |
| CACP-03.4, `dropout` | Per `dropout` non esiste un descrittore: l'esito è sempre `unverifiable` (5d-07). Nessun vantaggio possibile |
| CACP-03.5, solo `SHA256SUMS` | Il risultato diventa ammissibile, ma ogni affermazione richiede il file della sua finestra: tutte `inadmissible` |

## 3. Da decidere

| ID | Punto | Opzioni | Proposta |
|---|---|---|---|
| D1 | **Astensione selettiva** (CACP-01): astenendosi sulle finestre difficili, J_L e la baseline si calcolano solo sulle facili. La review mostra un classificatore sotto la baseline che passa sopra | a) com'è (tassi nel caso peggiore solo descrittivi); b) `MEASURED` solo se astensioni + omissioni ≤ una quota fissata prima, altrimenti `ABSTENTION_EXCESS`; c) J_L calcolato contando astensioni e omissioni come errori | **b**, con quota del 10 % delle finestre del campione, e J_L del caso peggiore riportato accanto. Conserva il senso di 5d-08 (l'astensione resta onesta) e chiude il vantaggio |
| D2 | **Catch trial senza risposta**: oggi astenersi o non rispondere sulla finestra di silenzio lo supera | a) com'è; b) la catch richiede una risposta su ogni ruolo, altrimenti `catchTrialFailed` | **b**: la catch serve proprio a vedere se si afferma ciò che non c'è |
| D3 | **Duplicato senza risposta**: senza valori non si confronta nulla | a) com'è; b) duplicato senza risposte = coppia non confrontata, riportata come tale | **b**, solo riportato: il duplicato è un controllo di coerenza, non un esito |
| D4 | **`code_execution`** (CACP-03.2): dichiarato ma non usato nella qualifica cieca | a) com'è; b) `code_execution: true` toglie la qualifica cieca; c) b, e il metodo `descriptor` richiede `code_execution: true` | **c**: eseguire codice sui WAV pubblici è misurare, non percepire |
| D5 | **Coppie stereo invertite**: `A più larga di B` e `B più larga di A` sono due affermazioni ammesse, quindi una delle due è sempre giusta | a) com'è; b) la coppia si normalizza: la seconda affermazione sulla stessa coppia è `inadmissible` | **b**, coerente con AG-5d-01 |

**Effetti:** D1–D5 cambiano gli esiti di `evaluation_check_selftest_v1` dove toccano astensioni, catch e coppie; la tabella attesa di ADR-0006 va aggiornata nello stesso cambiamento. Nessun pacchetto o golden audio cambia.

## 4. Precisazioni del titolare (2026-11-30), applicate

1. **D1:** la quota vale sulle coppie (finestra, ruolo) misurabili, **per classe**; astenute e omesse contano come errori nei tassi e nel J_L del caso peggiore. Verifica degli estremi: in v1 i negativi misurabili sono 8, quindi floor(0,8) = **0** astensioni ammesse fra i negativi; in v2 e v3 3 su 35. Nessun caso con meno di una coppia per classe.
2. **D2:** risposta booleana attribuibile su tutti i ruoli misurabili della catch; astensione o omissione danno `catchTrialFailed`.
3. **D3:** il JSON riporta `duplicate_pairs_expected` e `duplicate_pairs_not_compared`.
4. **D4:** nella modalità diagnostica i descrittori già in `truth.json` restano leggibili senza `code_execution`.
5. **D5:** chiave `(min, max)` della coppia in `seenClaims`.
6. **Correzione della review del titolare:** un'affermazione copre una coppia solo se è percettiva ed entra nel campione (risposta o astensione); prima anche un'affermazione `code` o `descriptor` azzerava `omitted`.
