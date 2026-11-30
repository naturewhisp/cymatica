# MEAS-07 — Ritardo del banco gammatone e primo fronte della Trama: diagnostica

- **Origine:** rilievo HIGH della [review esterna](CYMATICA_Algorithms_Measures_CACP_Audit_2026-11-26.md) del 2026-11-26. Previsione scritta in `progress.md` prima della misura (2026-11-30).
- **Strumento:** `binauralOverWindows(..., alignGroupDelay)`, variante **solo diagnostica**: ogni banda si legge spostata del suo ritardo di gruppo, round(4(1−a)/a) campioni (843 a 100 Hz, 27 a 8 kHz). Il profilo `binaural_v1` resta invariato; il manifest aggiunge la chiave `diagnostic_meas07_group_delay_aligned`.
- **Dati:** [`experiments/meas07_binaural_alignment/`](experiments/meas07_binaural_alignment/): manifest di oggi e quello del 2026-11-17, su cui si appoggia D-M2-34.

## Risultati (Release, fixture di oggi, seed 1337)

| Misura | Non allineato (profilo v1) | Allineato |
|---|---:|---:|
| Trama, primo fronte, ILD pesato | **−1,27 dB** | **−0,17 dB** |
| Trama, nota intera (4800 campioni) | −1,41 dB | — |
| Oracolo C4, primo fronte (atteso −6 dB) | −6,00 dB | **−5,00 dB** |
| Trama, IACC pesato | 0,87 | 0,78 |

- C1–C4 identici al manifest del 2026-11-17: il percorso del profilo non è cambiato.
- **Il 2026-11-17 il primo fronte valeva −0,00 dB**; oggi −1,27 dB non allineato. Il contenuto della Trama è cambiato da allora (maschere, motivi), non il codice.

## Esito

| | Esito |
|---|---|
| Previsione: scarto < 0,5 dB | **Mancata:** 1,10 dB |
| Controllo: C4 allineato entro 0,5 dB da −6 | **Mancato:** −5,00 |

## Lettura

- **Il rilievo è confermato sul materiale reale.** Sul brano di oggi la finestra di 5 ms non allineata raccoglie, nelle bande dove la Trama ha energia (430–930 Hz), la coda della nota precedente e la sua eco asimmetrica: ILD di −2,5…−3,9 dB per banda, contro circa 0 allineato.
- **La variante allineata non è la correzione.** Con un ritardo fisso per banda l'oracolo C4 perde 1 dB: la risposta del filtro a un'onda di 3 ms dura più del ritardo di gruppo, e la finestra spostata raccoglie anche la copia ritardata. Una `binaural_v2` va progettata (per esempio filtri a fase zero o finestre sull'inviluppo) e validata su C1–C4 prima di sostituire la misura.
- **D-M2-34 (Trama centrata):** la centratura è un fatto di costruzione (guadagni L = R a potenza costante), e resta. Si indebolisce solo la sua conferma numerica sul primo fronte: lo 0,00 dB del 2026-11-17 non distingue fra primo fronte e coda della nota precedente. Le misure sull'intera nota (−1,33 dB allora, −1,41 oggi) non dipendono dalla finestra di 5 ms.
- **F2b** resta chiusa: si riapre solo per un rilievo d'ascolto spontaneo (D-M2-53).

**Destinazione:** `binaural_v2` è livello B della review, da decidere prima di CP-4 insieme alle altre misure da rivedere. Nessuna decisione cambia oggi.
