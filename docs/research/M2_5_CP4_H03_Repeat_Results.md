# CP-4, K1: ripetizione del null test di H-03 — risultati

- **Pre-registrazione:** [documento](M2_5_CP4_H03_Repeat_Preregistration.md), SHA-256 (LF) `4a17358e…7883`, approvata dal titolare con la revisione di Gemini (2026-12-02).
- **Dati:** `experiments/m25_cp4_h03_repeat/` (manifest di `release_null_v1` e di `release_variants_v1`). Seed 1337, contenuto dopo CP-3.
- **Strumento:** l'override offline del rilascio non tocca più la corsia del basso, che resta a 2 ms; `release_null_v1` esclude lo slot 1 da NoteOff, finestre e diadi di Corpo. C'è un test nuovo per l'override. La produzione non cambia.

## Controlli

| ID | Esito |
|---|---|
| C1–C7 | **Tutti superati.** C2 −18,271 dB; C5 differenza 0; C6 0 tagli e 0 furti nei mezzi-render; C7 0 / 12 / 70 / 190 note a −60 / −40 / −20 / −10 dBFS |
| C8, slot 5 della Trama a 80 ms | **Superato:** 896 render (768 varianti, seed 1–64 come estratti, seed 1–64 con la melodia scambiata), 0 tagli, 0 furti, nessun errore. 80 ms è il massimo della griglia, quindi copre ogni candidato minore |

NoteOff contati dallo strumento: diade di Corpo 192 (190 coincidenti, 2 liberi), Trama 252 (40 / 212), Vettore 259 (255 / 4). Il basso è escluso come previsto.

## Parte A

| R | Rilevazioni sui rilasci della Trama, profilo ricalibrato (congelato) | Trama, Δ LU | Vettore: rilevazioni, Δ LU, quota del residuo | Mix, Δ LU | Limiter | Tagli di Corpo |
|---|---|---|---|---|---|---|
| 2 ms | 212 (212) | | 4 | | 0 | 190 |
| 15 ms | 212 (212) | +0,05 | 1, +0,02, 91 % | +0,009 | 0 | 190 |
| 30 ms | 212 (206) | +0,11 | 1, +0,05, 92 % | +0,021 | 0 | 190 |
| 50 ms | 132 (22) | +0,19 | 1, +0,09, 92 % | +0,036 | 0 | 190 |
| 80 ms | **11** (1) | **+0,33** | 1, +0,15, 92 % | **+0,057** | 0 | 190 |

## Parte B (diade di Corpo, senza basso)

| | Residuo rispetto allo stem di Corpo | Note segnalate da M_hi |
|---|---:|---:|
| B0 (taglio contro rilascio vero di 2 ms) | −32,7 dB | 10 (5 accordi) |
| B1 15 / 30 / 50 / 80 ms | −30,6 / −27,2 / −24,9 / −22,8 dB | 22 (11 accordi) a ogni R |

## Predizioni

| ID | Esito |
|---|---|
| P1 | residuo di Pulso 0: confermata |
| P2 | tagli della diade 190 a ogni R, uguali a 2 ms; energia del residuo di Corpo nelle finestre 100 %: confermata |
| P3 | energia nelle finestre ≥ 99,9 % per Trama e Vettore, 0 tagli e furti: confermata |
| P4 | residui di Trama e Vettore crescenti con R: confermata |
| P5 | Vettore 91–92 % del residuo (≥ 80 %): confermata |
| P6 | limiter 0, mix entro ± 0,2 LU fino a 50 ms (+0,036): confermata |
| P7 | Trama a 2 ms 212 ≥ 191; Vettore 4 < 20: confermata |
| P8 | B0 −32,7 dB, fra −60 e −25: confermata |
| P9 | B1 −27,2 dB a 30 ms e −22,8 a 80 ms, crescente: confermata |
| P10 | 22 note segnalate a 30 ms, al più 24: confermata |
| P11 | candidato della Trama 80 ms: confermata |

## Regola applicata (§6 firmato e §6 della ripetizione)

| Ruolo | Esito |
|---|---|
| **Trama** | **80 ms adottato:** 11 rilevazioni su 212 (≤ 20 %); Trama +0,33 LU (entro ± 0,5); mix +0,057 LU (entro ± 0,2); limiter, tagli e furti 0; C8 superato |
| Vettore | `NOT_APPLICABLE` (4 rilevazioni a 2 ms, meno di 20): nessun candidato, resta a 2 ms |
| Corpo | 22 note segnalate ≥ 19: la regola propone un A/B d'ascolto. Per l'opzione A del titolare l'A/B va **in coda al gate di M2.5.6**; la diade resta a 2 ms |
| Basso e Pulso | 2 ms, nessuna modifica |

## Applicazione nel motore ([ADR-0009](../adr/0009-m2-5-cp4-decisions.md))

- **Rilascio della Trama:** un NoteOff ordinario della Trama (timbro > 0) usa ora 80 ms, cioè `fs × 80 / 1000` frame, esatto.
  - Pause, Stop, rilasci di sicurezza e la modalità di prova senza timbro restano a 2 ms.
  - L'override offline continua a prevalere.
- **Verifica sul render di produzione:**
  - stem di Pulso, Corpo e Vettore identici byte per byte a prima;
  - Trama +0,327 LU, lo stesso valore della parte A a 80 ms;
  - mix +0,005 LU, limiter 0, picco −5,2 dBTP;
  - piano e trace invariati.
- **Golden PCM aggiornati con il motivo:** fixture `17434780870029734029`, `meter_change_v1` `16871442997988413157`.

**Limite:** il candidato serve al rivelatore, non all'orecchio. Il 2026-11-03 l'esperto non ha sentito differenze fra 2 e 80 ms. La regola usa il profilo ricalibrato; con quello congelato darebbe 50 ms.

**Nota per il futuro (revisione di Gemini, 2026-12-02):** dopo D-M2-59 la produzione rilascia la Trama in 80 ms. Una nuova corsa di `release_null_v1` senza un override esplicito di 2 ms userebbe 80 ms già nella base, quindi non confronterebbe più con 2 ms. I dati di questo documento sono stati raccolti prima della modifica, contro la base di 2 ms. Una ripetizione futura deve dichiarare la base.
