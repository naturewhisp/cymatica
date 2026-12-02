# ADR-0009 — Decisioni di CP-4 (M2.5): rilascio, normalizzazione, congelamento, dati e adapter

- **Stato:**
  - K1, K2, K3, K5 e K6 `accepted for implementation`: approvate dal titolare con l'[ingresso di CP-4](../M2_5_CP4_Entry.md) il 2026-12-02. K1 è implementata.
  - K4 (H-05) `proposed`: la direzione B + C è approvata dal titolare, la definizione del §4.1 del dossier attende conferma.
  - Nessuna voce è `validated` prima del gate di M2.5.6.
- **Data:** 2026-12-02. **Milestone:** M2.5, CP-4.
- **Relazioni:** decide le voci di CP-4 di ADR-0007 §5 (H-03, H-04, contenuto congelabile, H-05 e sessione alla cieca, separazione dei dati, adapter). Non cambia ruoli, budget di voci, ABI né piano.

| ID | Decisione | Contenuto | Verifica |
|---|---|---|---|
| **D-M2-59** (K1) | **Rilascio della Trama 80 ms** | Un NoteOff ordinario della Trama (timbro > 0) rilascia in `fs × 80 / 1000` frame. Pause, Stop, rilasci di sicurezza, modalità di prova e override offline restano come prima. Diade di Corpo, basso, Vettore e Pulso a 2 ms. È il candidato della regola firmata di H-03, ripetuta sul contenuto dopo CP-3 ([risultati](../research/M2_5_CP4_H03_Repeat_Results.md)): 11 rilevazioni su 212, Trama +0,33 LU, mix +0,06 LU, C1–C8 superati. **L'A/B di Corpo** che la regola propone (22 note segnalate) va in coda al gate di M2.5.6 | Stem di Pulso, Corpo e Vettore identici a prima; Trama +0,327 LU come la misura; limiter 0; golden PCM di fixture e `meter_change_v1` aggiornati con il motivo |
| **D-M2-60** (K2) | **Nessun `descriptors_v2` in M2.5** | Si tiene `descriptors_v1` con M-NORM. δ si ricalibra sul contenuto congelato in M2.5.5. La normalizzazione locale o robusta (AG-ADR-07) va a **M6** | Ricalibrazione di M2.5.5, con i dati di D-M2-62 |
| **D-M2-61** (K3) | **Congelamento del contenuto** | Il contenuto è congelato al commit che applica D-M2-59: golden di piano (`0xcced6498e58e466c`), trace (`14195447651844631551`) e PCM (`17434780870029734029`) della fixture. Ogni cambiamento successivo riapre il congelamento con un ADR | I golden; la suite |
| **K4** (H-05) | **Statistica della sessione alla cieca** (proposta) | [Dossier R-M25-6](../research/M2_5_R-M25-6_Group_Statistics.md): super-gruppi di parentela; test di permutazione dentro le celle super-gruppo × ruolo, con le affermazioni fisse e i margini conservati (§4.1); `presence_stats_v1` descrittiva; nuova `presence_stats_v2`. Prima dell'ADR si leggono per intero le due fonti principali. Le soglie si fissano a CP-5 | Test su casi costruiti; calcolo di p minimo sul pacchetto reale prima della sessione |
| **D-M2-62** (K5) | **Separazione dei dati per AC-AO-02** | **Calibrazione:** seed 1337 sul contenuto congelato.<br>**Verifica delle soglie** da ratificare a CP-5: i seed 1–64 diversi dal 1337, cioè 63 seed che coprono le due melodie (`melody` 0 e 1, come estratte) e le tre armonie di B.<br>**Misura finale** con soglie congelate: un pacchetto con un seed nuovo, fuori da 1–64, estratto a M2.5.5 e mai usato prima.<br>**Limite dichiarato:** forma, fixture e timbri sono comuni a tutti i seed | Il manifest di ogni insieme riporta seed, varianti e melodia |
| **D-M2-63** (K6) | **Evidenza dell'adapter di AC-AO-02** | **Solo offline.** Si esercita l'adapter sui render offline e si documenta il percorso dei dati; nessuna sessione reale dal vivo in M2.5. Un esito `INSUFFICIENT_DATA` su sensibilità o specificità non è un fallimento.<br>**Confine:** K6 riguarda l'adapter, cioè come il verificatore riceve i dati. La **sessione alla cieca di M2.5.5** riguarda il verificatore: le sue affermazioni sui pacchetti e la statistica di K4. Sono due prove distinte | Manifest dell'adapter in M2.5.5 o M2.5.6 |

**Da registrare alla chiusura di CP-4** (precisione 3 di Gemini):
- il riesame di D-M2-53: timbri, LFO, saturazione e supersaw confermati a M7, senza osservazioni libere che li segnalino;
- la chiusura definitiva di F2b, senza rilievi spontanei entro CP-4.
