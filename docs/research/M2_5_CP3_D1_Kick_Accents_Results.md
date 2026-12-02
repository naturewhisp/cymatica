# CP-3, D1: kick sugli accenti e spinta del basso — risultati delle misure

- **Pre-registrazione:** [bis](M2_5_CP3_D1_Kick_Accents_Preregistration_bis.md), SHA-256 (LF) `97e686f6…92d8`. La [prima versione](M2_5_CP3_D1_Kick_Accents_Preregistration.md) è stata ritirata prima di ogni codice.
- **Dati:** `experiments/m25_cp3_d1/d1_versions.{py,json}`; render in `artifacts/cacp/tempo_ramp_v1`. La cartella precedente (I10 bis) è rinominata `tempo_ramp_v1_i10b`.
- **Materiale:** produzione a `ee42c23`, seed 1337. Solo offline, nulla adottato; l'ascolto avverrà nel pacchetto unico del gate.

| | G0 | G1 | G2 |
|---|---|---|---|
| Kick | 436 | **218** | 218 |
| Note di basso | 243 | 252 | 323 |
| Accenti della banda con kick (oltre il caso) | 76 % (+35,5) | **93 % (+63,1)** | 93 % (+63,1) |
| Kick con basso oltre il caso (l'esperto: +17,7) | +4,3 | **+30,7** | +22,1 |
| Sincope per attacco, kick / basso (l'esperto: 0,40 / 0,50) | 0,87 / 0,77 | **0,42** / 0,70 | 0,42 / **0,88** |
| P_body A / B / A′ (dB) | 6,30 / 6,76 / 7,19 | 7,20 / 6,97 / 7,78 | 7,20 / 8,84 / 8,01 |
| P_click A / B / A′ (dB) | −0,62 / 2,88 / −0,11 | **0,79 / 3,82 / 1,19** | 0,79 / 3,82 / 1,17 |
| Q100 A / B / A′ | 0,754 / 0,761 / 0,759 | 0,753 / 0,762 / 0,759 | come G1 |
| Picco (dBFS) / loudness (LUFS) | −5,2 / −18,32 | −4,3 / −18,54 | −4,9 / −18,64 |

## Predizioni

| ID | Esito |
|---|---|
| D-a, accenti con kick ≥ +20 punti | **Confermata** (+63 in G1 e G2). G0 è già a +35,5: anche il kick di oggi cade spesso sugli accenti, ma suona molto di più fuori |
| D-b, kick–basso fra +10 e +30 | **Mancata per G1** (+30,7, 0,7 punti oltre la soglia); G2 confermata (+22,1) |
| D-c, sincope | **Mancata per G2**: basso 0,88 > 0,80, perché gli anticipi sono per costruzione sincopati. Kick 0,42 ≤ 0,60 e basso di G1 0,70 ≤ 0,70: confermate |
| D-d, margini del kick | **Confermata:** P_body, R e Q100 sopra soglia in ogni sezione |
| D-e, invarianza | **Confermata:** diade, Trama e Vettore identici; frasi 12–13 e 22 uguali a G0 |
| D-f, render | **Confermata:** MEASURED, limiter 0 nei 9 render, picchi ≤ −4,3 dBFS |

Per la regola, le mancate fra D-a e D-d si riportano e non si correggono; l'ascolto si fa comunque.

## Lettura

- **Il kick si dimezza e diventa più squadrato:** sincope 0,87 → 0,42, vicino all'esperto (0,40). È la direzione indicata da I8 («squadrare di più»).
- **Effetto non previsto: il click torna leggibile.** P_click sale sopra 0 in A e A′ (era −0,62 e −0,11 con T3, J5 mancato). Con meno colpi, quelli che restano cadono dove la melodia attacca, e non sotto le sue note tenute. L'ho osservato dopo i dati: è un'osservazione, non una predizione.
- **G1 lega kick e basso un po' più dell'esperto** (+30,7 contro +17,7), ma molto meno del prototipo di I8 (+43).
- **In G2 l'anticipo cade sempre sulla fondamentale della battuta.** La regola firmata vuole che in `k` non attacchi già una nota di basso, quindi il ramo «stessa nota del kick» non scatta mai. È una conseguenza della formulazione, non un errore di codice. Il doppio colpo sulla stessa nota avviene solo quando la fondamentale coincide con la nota che segue.

## Prossimo passo

Gli estratti 0:40–1:18 di G0, G1 e G2, con un duplicato, entrano nel pacchetto unico del gate insieme al brano intero e a W contro K4. La composizione del pacchetto si decide nel suo documento.

**Destinazione (2026-12-02):** con l'opzione A del titolare non si fa un nuovo ascolto dell'esperto in CP-3. D1 passa a **M6** con questi materiali; si potrà ascoltare in coda al gate di M2.5.6 come orientamento.
