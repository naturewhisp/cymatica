# M2.5.5, E2: ricalibrazione del profilo degli onset — risultati

- **Pre-registrazione:** [documento](M2_5_5_E2_Recalibration_Preregistration.md), SHA-256 (LF) `fdf78213…bb45`.
- **Esecuzione:** `acao02_v1` sul contenuto congelato (build `3955e70`, D-M2-61). Dati: [manifest](experiments/m25_5_e2/acao02_v1_manifest.json).

## Profilo calcolato: `stem_onset_profile_v2`

| Ruolo | δ | Scarto | F a ±50 ms sulla griglia 0,02 → 0,30 |
|---|---|---|---|
| Pulso | 0,30 | −12,56 ms | 0,9989 costante |
| Corpo (basso incluso) | 0,30 | +4,21 ms | 0,21 → **0,94, crescente fino all'estremo** |
| Trama | 0,30 | +10,94 ms | 0,57 → 1,00 |
| Vettore | 0,30 | −9,90 ms | 0,57 → 0,99, piatta da 0,07 |

**SHA-256** `37fb44b64bc12eec74efd842e7a23a111cf694358aeea5a19d4e85a3be816f1f`.
- È congelato nel codice come `frozenStemProfileV2` e bloccato da un test.
- `acao02_v1` ora lo usa come profilo congelato. Coincide con il calibrato, e lo scenario torna **`MEASURED`**: era `INCONCLUSIVE` dalla fine di M2.4, perché il contenuto era cambiato.
- v1 (`1ad44100…`) resta per la storia e per i confronti.

## Predizioni

| Ruolo / voce | Esito |
|---|---|
| Pulso: δ 0,30, scarto ≈ −12,6 ms | confermata |
| Corpo: massimo all'estremo (0,30), F ≈ 0,94, scarto ≈ +4,2 ms | confermata |
| Vettore: piatta da 0,07, vince 0,30, scarto ≈ −9,9 ms | confermata |
| Trama: δ 0,30 | confermata |
| Trama: F a δ basse più alta che a `83fc071` | **mancata, e la premessa era sbagliata** (vedi sotto) |
| SHA-256 diverso da `37fb44b6…` | **mancata, per la stessa premessa** |

**Erratum sulla premessa.** Il §2 della pre-registrazione dice che i numeri della suite a `83fc071` venivano da prima del rilascio della Trama. Non è così.
- La suite era stata eseguita con D-M2-59 già nel working tree, non ancora committato. Il `build_id` del manifest riporta l'ultimo commit (`83fc071`), non lo stato dei file.
- Quei numeri erano quindi già sul contenuto congelato: per questo la griglia di oggi è identica e lo SHA-256 è lo stesso.
- Le due predizioni sulla Trama e sullo SHA-256 poggiavano su questa premessa. Restano mancate come scritte.
- Il documento firmato non è stato modificato.
- **Lezione:** il `build_id` non distingue un build con modifiche non committate. Va annotato per gli strumenti di provenienza (CACP).

## Che cosa resta dalla verifica del vecchio protocollo

`acao02_v1` esegue ancora la sua fase d. Qui è **solo diagnostica**: la verifica di D-M2-62 è E3.
- **Seed 1–32 con la variante di riferimento:** danno lo stesso contenuto del 1337, quindi l'insieme è vuoto e `INCONCLUSIVE`, come in M2.4. E3 userà le varianti estratte.
- **Soglie che la regola di M2.4 proporrebbe:** recall/precisione 0,90/0,95 per Pulso, 0,75/0,50 per Corpo, 0,90/0,95 per Trama e 0,90/0,45 per Vettore. Non si adottano qui: si ratificano a CP-5 sui dati di E3.

## Limite

Per Corpo il massimo cade sull'estremo della griglia (δ 0,30). Non estendo la griglia a posteriori; va a CP-5 e a M6, con `descriptors_v2` (D-M2-60).
