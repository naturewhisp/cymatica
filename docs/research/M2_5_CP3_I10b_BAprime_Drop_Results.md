# M2.5 CP-3 — I10 bis, scarico prima del passaggio 2→3: risultati

- **Pre-registrazione:** [documento](M2_5_CP3_I10b_BAprime_Drop_Preregistration.md). Dati: `experiments/m25_cp3_motif/ba_drop.{py,json}`. Solo offline, seed 1337; nulla adottato.

| ID | Esito |
|---|---|
| F1 | W uguale a I10 (CSV identico, render diverso di 0); fuori da Pulso e Trama nelle battute 60–63 tutto identico: confermata |
| F2 | K2: 18 eventi tolti (battute 62–63); K4: 36 (battute 60–63); nessun attacco di Pulso o Trama nelle battute tolte: confermata |
| F3 | MEASURED, limiter 0, picco −5,7 dBFS, estratti entro 0,002 LU: confermata |

- **Pacchetto per Gemini:** `artifacts/expert_listening/cymatica_ascolto_agente_i10b_2026-12-01.zip`, SHA-256 `b319a55fd64a68fe19263e7dc03184dde19d06b97d6f63fdb96968def8b05aab`. Una prima versione dello zip diceva «il passaggio a metà» mentre il confine è a 0:24 di 40 s: corretta prima della consegna, stessi audio e stessa chiave (aggiornato solo l'hash dello zip); la vecchia è rinominata `scartato_LEGGIMI1_i10b.zip`.

## Ascolto agente (Gemini 4 Carbon, 2026-12-01)

[Trascrizione](experiments/m25_cp3_motif/risposte_i10b_gemini_2026-12-01.txt) delle due sessioni, entrambe nuove e fuori dal progetto, `repository` e `code_execution` falsi; salvata prima della chiave (SHA-256 LF `72d2be09…313f`).

**Chiave, aperta dopo:** 1 = K2, 2 = K2 (duplicato), 3 = K4, 4 = W.

| Estratto | Sessione 1 | Sessione 2 |
|---|---|---|
| 4, W | un po' forzato; «la batteria si interrompe» (**falso**: in W non si ferma) | un po' forzato; «la pulsazione resta presente in modo continuo» (esatto) |
| 1 e 2, K2 | un po' forzato, entrambi | un po' forzato, entrambi; «la percussione si alleggerisce brevemente» (esatto) |
| 3, K4 | un po' forzato | **naturale**; «la percussione si interrompe per alcuni secondi» (esatto) |
| Tempo | «accelera», in tutti (**falso**: rallenta, 140 → 120) | «non so», in tutti |
| Preferenza | 1 = 2 = 3 = 4 | **K4**, poi K2 = K2, poi W |

| ID | Esito |
|---|---|
| H1, W «brusco» o «un po' forzato» in entrambe | Confermata |
| H2, K2 o K4 «naturale» in entrambe | **Mancata:** K4 naturale solo nella sessione 2 |
| H3, duplicato coerente | Confermata in entrambe |
| H4, rallentamento riconosciuto in almeno una | **Mancata:** «accelera» e «non so» |

**Regola:** H2 mancata, quindi **nessuna versione è candidata**. Per R4 il giudizio su K4 non coincide fra le sessioni, quindi è **dubbio** e passa all'esperto (R6).

**Lettura**
- **La sessione 2 è accurata su tutto ciò che si può verificare:** batteria continua in W, alleggerita in K2, ferma in K4, duplicato riconosciuto, ordine W < K2 < K4 uguale alla quantità di scarico. Sul tempo dice «non so» invece di indovinare.
- **La sessione 1 non distingue le versioni** e descrive una pausa della batteria anche in W, dove non c'è, e un'accelerazione che è un rallentamento. Due errori di fatto in una sessione cieca: per la taratura di R8 è un dato contrario.
- **Nessuna delle due sessioni sente il rallentamento** (I10 compresa): per l'ascoltatore agente il cambio di tempo a questo confine non è affidabile.
- **K4 è il candidato più promettente**, ma lo dice una sessione su due.

**Destinazione:** coppia W contro K4 al gate dell'esperto di CP-3, con il contesto (40 s) e il duplicato. Se l'esperto preferisce K4 e sente il passaggio naturale, K4 diventa candidata; un'adozione richiede una maschera di Pulso sulla frase 15 e la riga relativa in ADR (D-M2-44).

**Destinazione (2026-12-02):** con l'opzione A del titolare il confronto di W con K4 non va all'esperto in CP-3. Il passaggio 2→3 passa a **M6**; il materiale (`artifacts/cacp/tempo_ramp_v1_i10b`) resta archiviato.
