# M2.5.5, E2: ricalibrazione del profilo degli onset sul contenuto congelato — pre-registrazione

- **Data:** 2026-12-02. **Milestone:** M2.5.5, lavoro E2 ([ingresso](../M2_5_5_Entry.md), approvato dal titolare).
- **Decisioni:**
  - D-M2-60: nessun `descriptors_v2`; δ si ricalibra sul contenuto congelato.
  - D-M2-61: contenuto congelato ai golden di `0785e5d`.
  - D-M2-62: calibrazione sul solo seed 1337; la verifica è E3, sui 63 seed.
- **Domanda:** quale profilo degli onset (δ e scarto per ruolo) dà la procedura di M2.4 sul contenuto congelato?

## 1. Procedura: quella di M2.4, invariata

Fasi a, b e c della [calibrazione di M2.4](M2_4_Inc5_AC-AO-02_Calibration.md), §2, senza alcuna modifica:
- **a, latenza intrinseca** sul set sintetico A;
- **b, calibrazione sul seed 1337:**
  - griglia δ ∈ {0,02, 0,03, 0,05, 0,07, 0,10, 0,15, 0,20, 0,30};
  - scarto = mediana dell'errore firmato entro ±100 ms;
  - **scelta = F massimo a ±50 ms; a parità vince la δ maggiore**;
- **c, congelamento:** il profilo calcolato si scrive nel codice come **`stem_onset_profile_v2`** (`frozenStemProfileV2`), con il suo SHA-256 bloccato da un test, **prima** di E3. `stem_onset_profile_v1` resta per confronto e per i manifest storici.

Restano anche le regole di validità del §2.9: catture valide, analisi per ruolo valide, ricostruzione esatta.

## 2. Che cosa è diverso dal 2026-10 (dichiarato)

- **Contenuto:** kick Do2 con click +3 dB, basso dentro Corpo, T3, Trama con rilascio di 80 ms.
- **Riferimenti di Corpo:** comprendono i NoteOn del basso, cioè dello slot 1, perché per il verificatore e per il gioco il basso è Corpo (D-M2-57). La rilevazione è sullo stem di Corpo, che contiene il basso.
- **Numeri già visti:** l'ultima `full_m2_suite` ha eseguito `acao02_v1` al commit `83fc071`, prima del rilascio della Trama di D-M2-59.
  - Ha calcolato la griglia su quel contenuto. Il profilo che ne esce è diverso da v1 (`37fb44b6…` contro `1ad44100…`), e per questo `acao02_v1` è `INCONCLUSIVE`.
  - Quei numeri li ho visti scrivendo questo documento. La regola però è quella di M2.4 e non contiene scelte: la sua uscita è determinata dal contenuto.
  - Il contenuto congelato differisce solo per il rilascio della Trama, che tocca soprattutto le rilevazioni sui rilasci della Trama.

## 3. Predizioni (sul contenuto congelato)

| Ruolo | Predizione |
|---|---|
| Pulso | F indipendente da δ (0,9989 su tutta la griglia a `83fc071`): la regola sceglie δ 0,30. Scarto intorno a −12,6 ms |
| Corpo | F crescente con δ, massimo all'**estremo** della griglia (0,30, F ≈ 0,94). Scarto intorno a +4,2 ms |
| Trama | δ 0,30 (F ≈ 1,00 già a `83fc071`). Con 80 ms le rilevazioni sui rilasci calano, quindi F a δ bassi sale rispetto a `83fc071` |
| Vettore | F piatta da 0,07 a 0,30 (0,9904): a parità vince 0,30. Scarto intorno a −9,9 ms |
| Profilo | SHA-256 diverso sia da v1 sia da `37fb44b6…`, perché cambia la Trama |

**Limite dichiarato:** per Corpo, e forse per tutti, il massimo cade sull'estremo della griglia. La regola non estende la griglia, e non la estendo ora: estenderla dopo aver visto i numeri sarebbe una scelta a posteriori. Il limite va registrato per CP-5 e per M6, con `descriptors_v2` (D-M2-60).

## 4. Esecuzione

1. `acao02_v1` sul commit congelato, solo le fasi a, b e c; la verifica della fase d con i seed della fixture è sostituita da E3.
2. Il profilo calcolato si copia nel codice come `frozenStemProfileV2`, con il test dello SHA-256.
3. Release e Debug `/WX`, suite.

`acao02_v1` torna `MEASURED` solo se il profilo ricalibrato coincide con il congelato. Con v2 congelato si verifica anche questo, perché il congelato diventa v2.

## 5. Che cosa non si cambia dopo

Griglia, regola di scelta e validità non cambiano dopo i numeri.
