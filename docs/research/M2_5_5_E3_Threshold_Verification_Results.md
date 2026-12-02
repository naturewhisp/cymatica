# M2.5.5, E3: verifica delle soglie di AC-AO-02 sui seed di controllo — risultati

- **Pre-registrazione:** [documento](M2_5_5_E3_Threshold_Verification_Preregistration.md), SHA-256 (LF) `f440d99d…9d19d`. La lettura della seconda parte di V3 è stata fissata in `progress.md` prima dell'esecuzione.
- **Esecuzione:** `threshold_verification_v1`, build `c07ce9e` più le modifiche di E3 non committate (il `build_id` non le distingue, vedi E2). Profilo `stem_onset_profile_v2`, `37fb44b6…`. Dati: [manifest](experiments/m25_5_e3/threshold_verification_v1_manifest.json).
- **Esito:** `MEASURED`. 64 seed, **nessuno non valido**. Varianti estratte:
  - melodia del generatore in 33 seed, T3 in 31;
  - armonie di B: 19, 27 e 18.

## Soglie: reggono tutte su tutti i 64 seed

| Ruolo | Richiamo (soglia) | min / mediana | Precisione (soglia) | min / mediana | Senza rilasci (0,95) | min |
|---|---|---|---|---|---|---|
| Pulso | 0,90 | 0,997 / 0,998 | 0,95 | 1,000 / 1,000 | regge | 1,000 |
| Corpo | 0,75 | 0,862 / 0,944 | 0,50 | 0,944 / 0,958 | regge | 1,000 |
| Trama | 0,70 | 1,000 / 1,000 | 0,40 | 1,000 / 1,000 | regge | 1,000 |
| Vettore | 0,90 | 0,933 / 0,994 | 0,45 | 0,764 / 0,985 | regge | 1,000 |

Divisi per melodia:
- **Vettore** è l'unico ruolo in cui la melodia conta.
  - Con il generatore la precisione va da 0,764 (seed 8) alla mediana 0,826.
  - Con T3 è 0,985 in tutti i 31 seed, con richiamo 0,996.
  - La tabella T3 è la stessa in ogni seed, quindi per Vettore quei 31 seed sono quasi un solo caso.
- **Corpo:** il richiamo più basso è 0,862 (seed 58, T3).

## Rilascio della Trama, 80 ms contro 2 ms

- La precisione della Trama su tutte le rilevazioni è più alta a 80 ms **in tutti i 64 seed**:
  - a 2 ms va da 0,00 a 0,30;
  - a 80 ms è 1,00;
  - la differenza minima è 0,70, la mediana 0,89.
- A 2 ms quasi ogni rilevazione della Trama era un rilascio: D-M2-59 le toglie.

## Predizioni

| ID | Esito |
|---|---|
| V1 Pulso | confermata |
| V2 Corpo | confermata |
| V3 Trama, soglie e rilascio | confermata (tutte e due le parti) |
| V4 Vettore | confermata |
| V5 H-02 a 0,95 | confermata (1,00 in ogni ruolo e seed) |
| V6 nessun seed non valido | confermata |

## Che cosa porta a CP-5 (senza sceglierlo qui)

1. **Le soglie H-01 reggono** su musica diversa dal seed di calibrazione: non c'è da abbassarne nessuna.
2. **Margini diversi.**
   - Pulso e Trama hanno margini ampi.
   - Corpo sta a 0,11 sopra la soglia di richiamo.
   - Vettore con il generatore sta a 0,31 sopra la soglia di precisione e a 0,03 sopra quella di richiamo (0,933 contro 0,90).
3. **Proposte di M2.4 da rivedere.** Le soglie che la regola di M2.4 proponeva in E2 (Trama 0,90/0,95) sarebbero più strette di H-01 e reggerebbero anch'esse. Quale delle due ratificare è una scelta di CP-5.
4. **H-02 a 0,95** regge con margine pieno in ogni ruolo.
5. **Limite:** la variabilità di Vettore viene quasi tutta dai 33 seed con il generatore. Il pacchetto nuovo di E4 userà un seed fuori da 1–64.

## Erratum registrato

D-M2-62 dice «63 seed»: i seed 1–64 diversi dal 1337 sono 64 (nota in `progress.md`, pre-registrazione §1).
