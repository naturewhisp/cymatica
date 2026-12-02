# M2.5.5, E3: verifica delle soglie di AC-AO-02 sui seed di controllo — pre-registrazione

- **Data:** 2026-12-02. **Milestone:** M2.5.5, lavoro E3 ([ingresso](../M2_5_5_Entry.md)).
- **Decisioni:**
  - D-M2-62: la verifica si fa sui seed 1–64 diversi dal 1337, prima che le soglie si ratifichino a CP-5;
  - D-M2-61: contenuto congelato;
  - E2: profilo `stem_onset_profile_v2`, congelato (`37fb44b6…`).
- **Domanda:** le soglie proposte in M2.4 (H-01), e l'alternativa sulla precisione senza i rilasci (H-02), reggono su musica diversa dal seed di calibrazione?
- **Le soglie non si toccano qui.** Si misura quanto reggono; la ratifica è del titolare a CP-5.

## 1. Erratum su D-M2-62 (prima della misura)

ADR-0009 e l'ingresso di M2.5.5 parlano di «63 seed». I seed 1–64 diversi dal 1337 sono **64**: il 1337 non è nell'intervallo. La verifica li usa tutti e 64, e l'errore si annota in `progress.md`.

## 2. Dati

- **Seed 1–64,** ciascuno con la **variante estratta dal seed** (`drawFixtureVariant`): melodia del generatore o T3, una delle tre armonie di B, ingresso della Trama, spostamento di B, pausa del kick in A′.
- Il manifest riporta per ogni seed variante e melodia, e i conteggi per melodia e per armonia.
- **Render:** il probe della fixture offline, con la cattura degli stem e del registro degli eventi applicati, come in `acao02_v1`. Golden `NOT_APPLICABLE`; gli altri controlli del probe sono obbligatori.
- **Profilo:** `frozenStemProfileV2`, senza ritocchi.

## 3. Misure (le stesse di `acao02_v1`, §2 della calibrazione di M2.4)

Per seed e per ruolo, a ±50 ms con abbinamento a cardinalità massima:
- richiamo;
- precisione su tutte le rilevazioni;
- precisione senza le rilevazioni entro ±50 ms da un NoteOff applicato del ruolo (H-02);
- numero di riferimenti e di rilevazioni.

Riferimenti di Corpo: diade e basso (D-M2-57).

## 4. Soglie da verificare

| Ruolo | Richiamo (H-01) | Precisione, tutte le rilevazioni (H-01) | Precisione senza rilasci (H-02) |
|---|---|---|---|
| Pulso | 0,90 | 0,95 | 0,95 |
| Corpo | 0,75 | 0,50 | 0,95 |
| Trama | 0,70 | 0,40 | 0,95 |
| Vettore | 0,90 | 0,45 | 0,95 |

## 5. Regola di lettura (per CP-5)

- **Una soglia «regge» per un ruolo** se vale su **tutti** i seed validi.
- Si riportano anche la quota di seed che la rispettano, il minimo e la mediana, divisi per melodia (0 e 1).
- **Un seed non è valido** se il probe fallisce, la cattura non copre i frame o un'analisi per ruolo non è `MEASURED`. Un ruolo senza riferimenti in un seed è `NO_REFERENCES` e non conta.
- **Con più di 6 seed non validi** (10 %) l'esito di E3 è `INCONCLUSIVE`.
- **Dove una soglia non regge,** CP-5 sceglie fra due vie: ratificare una soglia più bassa con la regola di M2.4 (minimo − 0,05, arrotondato per difetto a 0,05), oppure ratificare la variante H-02. Qui non si sceglie.

## 6. Predizioni

| ID | Predizione |
|---|---|
| V1 | Pulso: richiamo ≥ 0,90 e precisione ≥ 0,95 su tutti i seed |
| V2 | Corpo: richiamo ≥ 0,75 su tutti i seed; precisione ≥ 0,50 su tutti |
| V3 | Trama: richiamo ≥ 0,70 e precisione ≥ 0,40 su tutti i seed; con il rilascio di 80 ms la precisione su tutte le rilevazioni è più alta che a 2 ms |
| V4 | Vettore: richiamo ≥ 0,90 su tutti i seed; precisione ≥ 0,45 su tutti |
| V5 | H-02: precisione senza rilasci ≥ 0,95 in ogni ruolo e seed |
| V6 | Nessun seed non valido |

## 7. Esecuzione

Nuovo scenario `threshold_verification_v1` in `engine/cacp`, con lo stesso codice di valutazione di `acao02_v1`. Release e Debug `/WX`. Nessun ascolto.

## 8. Che cosa non si cambia dopo

Seed, profilo, soglie, regola e predizioni non cambiano dopo i numeri.
