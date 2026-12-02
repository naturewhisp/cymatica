# M2.5.5, E4: pacchetto con il seed nuovo — risultati

- **Pre-registrazione:** [documento](M2_5_5_E4_New_Seed_Pack_Preregistration.md), SHA-256 (LF) `17294369…0377`.

## Prima generazione

- **Esecuzione:** `evaluation_pack_v4`, build `b7096d3` più il codice di E4 non committato. I seed sono quelli estratti e impegnati in `progress.md`:
  - brano `34a8a3c1…1fe6`;
  - selezione `429f4b46…0580`.
- **Esito: `FAILED` per il controllo 8.** Il pacchetto **non è stato scritto**: nessuna directory pubblica o sigillata. Il [manifest](experiments/m25_5_e4/evaluation_pack_v4_manifest_first.json) contiene solo conteggi e impegni.

## Controlli del generatore

| # | Controllo | Esito |
|---|---|---|
| 1–2 | Probe e cattura | superati |
| 3 | T3 su 24 frasi, nessuna rifiutata | superato (24, 0) |
| 4 | Limitatore | superato (0 dB) |
| 5 | Voci perse | superato (0) |
| 6 | Due generazioni identiche | **non eseguito**: il controllo 8 ferma prima della scrittura |
| 7 | `GENERATED` | no |
| 8 | Almeno 4 unità per classe e p minimo ≤ 0,01 per ruolo | **fallito per Pulso e Corpo** |

## Struttura delle unità (`presence_stats_v2`), dalla sola verità

| Ruolo | Unità | Positive | Negative (solo rimozione) | Assegnazioni | p minimo | Esito |
|---|---|---|---|---|---|---|
| Pulso | 12 | 9 | **3** (3) | 220 | 0,0045 | fallito: 3 < 4 |
| Corpo | 12 | 9 | **3** (3) | 220 | 0,0045 | fallito: 3 < 4 |
| Trama | 13 | 5 | 8 (2) | 1287 | 1·10⁻⁴ (Monte Carlo) | superato |
| Vettore | 13 | 9 | 4 (4) | 715 | 0,0014 | superato |

24 gruppi musicali (impronta simbolica); n_eff atteso 20,5 positivi e 18,4 negativi.

**Perché.**
- Pulso e Corpo suonano in tutte le frasi, quindi i loro negativi vengono solo dalle clip di rimozione.
- Il generatore fa una rimozione per gruppo di test e bilancia il **numero** di rimozioni per ruolo, non i **super-gruppi** che coprono.
- Più rimozioni dello stesso ruolo nello stesso super-gruppo si fondono in una sola unità. Restano così 3 unità negative.

Il p minimo sarebbe comunque sotto 0,01. Manca solo il numero di unità.

## Predizioni

| ID | Esito |
|---|---|
| P1 controlli 1–7 | **non verificabile per 6 e 7**: superati 1–5; 6 e 7 non eseguiti |
| P2 struttura simile a v3 | **mancata**: unità 12–13 come previsto, ma p minimo 0,0045 per Pulso e Corpo, oltre 0,002 |
| P3 Corpo e Vettore con negativi solo da rimozione | confermata; lo stesso vale per Pulso |
| P4 staging e v1–v3 invariati | confermata (progress, E4 codice) |

## Che cosa succede ora (regola del §4, punto 8)

- Il pacchetto non si consegna.
- I seed non cambiano: **non si estrae un altro seed**.
- La revisione decide il titolare e si pre-registra di nuovo, con gli stessi seed.

Vie possibili, da decidere:
- **A, rimozioni bilanciate sui super-gruppi.** Si sceglie il ruolo da togliere guardando quanti super-gruppi negativi ha già, non quante rimozioni. Il numero di finestre resta lo stesso (circa 44). È la via che consiglio.
- **B, più rimozioni,** due per gruppo di test. Più finestre da ascoltare per Gemini.
- **C, consegnare così.** In E5 Pulso e Corpo risulterebbero `INSUFFICIENT_DATA`, e il test misurerebbe solo Trama e Vettore.

## Seconda generazione, regola bis (2026-12-03)

- **Pre-registrazione bis:** [documento](M2_5_5_E4_New_Seed_Pack_Preregistration_bis.md), SHA-256 `55cda0f8…a40a`. Opzione A del titolare.
- **Seed:** gli stessi `S_f` e `S_p`. Gli impegni del sigillato coincidono con quelli registrati prima della prima generazione.
- **Esito: `GENERATED`.** [Manifest](experiments/m25_5_e4/evaluation_pack_v4_manifest.json); SHA256SUMS della parte [pubblica cieca](experiments/m25_5_e4/public_blind_SHA256SUMS) e di quella [sigillata](experiments/m25_5_e4/sealed_SHA256SUMS).

| # | Controllo | Esito |
|---|---|---|
| 1–5 | Probe, cattura, T3 (24, 0 rifiutate), limitatore 0 dB, 0 voci perse | superati |
| 6 | Due generazioni identiche byte per byte | superato |
| 7 | `GENERATED` | superato |
| 8 | Struttura delle unità | **superato in tutti i ruoli** |

| Ruolo | Unità | Positive | Negative (solo rimozione) | Assegnazioni | p minimo |
|---|---|---|---|---|---|
| Pulso | 15 | 9 | 6 (6) | 5005 | 1·10⁻⁴ (Monte Carlo) |
| Corpo | 15 | 9 | 6 (6) | 5005 | 1·10⁻⁴ (Monte Carlo) |
| Trama | 12 | 5 | 7 (1) | 792 | 0,0013 (esatto) |
| Vettore | 15 | 9 | 6 (6) | 5005 | 1·10⁻⁴ (Monte Carlo) |

**Il pacchetto.**
- 44 finestre cieche: 21 di test, 21 di rimozione, 1 duplicato e 1 di controllo.
- Rimozioni per ruolo: Pulso 6, Corpo 6, Trama 1, Vettore 8.
- 9 super-gruppi, 24 gruppi musicali, 12 riferimenti, 146 file pubblici.

**Fughe, controllate:**
- il pacchetto pubblico non contiene i seed, la sorgente, i super-gruppi, i gruppi, i tipi di negativo né i ruoli tolti;
- espone solo gli impegni.

**Predizioni bis:**

| ID | Esito |
|---|---|
| Q1 Pulso e Corpo ad almeno 4 unità negative | confermata (6 e 6) |
| Q2 Trama e Vettore ad almeno 4 | confermata (7 e 6) |
| Q3 controlli 1–7 | confermata |
| Q4 v1–v3 identici | confermata (SHA256SUMS delle tre directory, seed della suite) |

**Test della regola.** È unitario sulla funzione di scelta (`chooseRemovalRoleV4`), con quattro casi: super-gruppo non coperto, meno coperto, meno rimozioni, indice.
- La pre-registrazione bis parlava di una sorgente costruita a mano. Il test esercita invece direttamente la regola.
- Che v3 non cambi lo prova Q4.

**Confondente dichiarato (D-M2-64).** Per Pulso, Corpo e Vettore tutti i negativi vengono da clip di rimozione, perché questi ruoli suonano in tutte le frasi. Per Trama i negativi sono quasi tutti naturali. In E5 i due tipi si riportano a parte.

