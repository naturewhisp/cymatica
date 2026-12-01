# CP-3, D-M2-57: misura dello slot libero per il basso — risultati

- **Pre-registrazione:** [documento](M2_5_CP3_Slot_Occupancy_Preregistration.md). Dati: [riepilogo](experiments/m25_cp3_slot_occupancy/slot_occupancy_summary.json), dal manifest di `slot_occupancy_v1` e da quello di `warped_plan_render_v1` (I10 bis).
- **Build:** Release e Debug `/W4 /WX`, 334 test superati.

## Strumento

| Controllo | Esito |
|---|---|
| PCM della fixture uguale al golden con il contatore | PASS |
| C1 ripetuto due volte | conteggi identici |
| Conteggi per slot uguali agli slot del log degli eventi applicati, in tutti gli 835 render dello scenario | sì, nessun overflow |
| Render di I10 bis (C5) rieseguiti | WAV identici byte per byte a prima |

## Attacchi per slot

Slot 0–1 Pulso, 2–3 Corpo, 4–5 Trama, 6–7 Vettore. Per C2 e C3 il massimo sui render del caso.

| Caso | Render | 0 | **1** | 2 | 3 | 4 | **5** | 6 | 7 |
|---|---|---|---|---|---|---|---|---|---|
| C1 fixture | 2 | 436 | **0** | 96 | 96 | 229 | 23 | 258 | 258 |
| C2 varianti | 768 | 512 | **0** | 96 | 96 | 360 | 35 | 384 | 302 |
| C3 seed 1–64 | 64 | 512 | **0** | 96 | 96 | 357 | 27 | 384 | 300 |
| C4 rilascio 80 ms | 1 | 436 | **0** | 96 | 96 | 229 | 23 | 258 | 258 |
| C5 W (I10 bis) | 1 | 436 | **0** | 96 | 96 | 229 | 23 | 131 | 128 |
| C5 K2 | 1 | 428 | **0** | 96 | 96 | 219 | 23 | 131 | 128 |
| C5 K4 | 1 | 420 | **0** | 96 | 96 | 209 | 23 | 131 | 128 |

Lo slot 5 suona in 732 render di C2 su 768 e in 59 di C3 su 64.

## Predizioni

| ID | Esito |
|---|---|
| P1, zero attacchi sullo slot 1 in C1–C5 | **confermata** in tutti gli 838 render (835 dello scenario più i 3 di C5) |
| P2, slot 5 già in uso in C1 | confermata (23 attacchi) |
| P3, slot 5 in C4 ≥ C1 | confermata, ma **solo per uguaglianza** (23 = 23): con questo piano il rilascio di 80 ms non aggiunge attacchi sullo slot 5. L'esclusione dello slot 5 resta, perché suona già oggi |

## Decisione, secondo la regola pre-registrata

Il basso prende lo **slot 1**. Diventa riservato al sotto-canale del basso; Pulso usa solo lo slot 0.

**S1, adattamenti per l'implementazione:**

- Il carico W di `profile_probe_v1` diventa 1 voce di Pulso, il basso, 2 di Corpo, 2 di Trama e 2 di Vettore: restano 8 voci simultanee.
- I test delle regole di selezione che usano Pulso come ruolo a due slot passano a un altro ruolo. In `test_voice_allocator.cpp` sono le regole 0–2 e la sanificazione dei NaN.

## Errata

- La pre-registrazione dà 384 combinazioni per C2, ma il prodotto 4 × 4 × 4 × 2 × 2 × 3 fa 768. Le combinazioni eseguite sono tutte e 768, come dice l'elenco dei fattori. Il documento firmato non è stato modificato.
