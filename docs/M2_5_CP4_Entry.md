# M2.5, CP-4 — ingresso: decisioni, evidenze e piano

- **Data:** 2026-12-02. **Stato:** **approvato dal titolare il 2026-12-02** (K1–K6 e ordine), con tre precisioni della revisione di Gemini (§4).
- **Riferimenti:**
  - [ADR-0007](adr/0007-m2-5-entry-decisions.md), §4 (checkpoint) e §5 (calendario delle decisioni);
  - [dossier delle evidenze di M2](m2_procedural_evidence.md), §4.1 (H-01..H-05);
  - [chiusura di CP-3](research/M2_5_CP3_Gemini_Check_Results.md), [ADR-0008](adr/0008-m2-5-cp3-adoptions.md).
- **Domande di CP-4 (ADR-0007):**
  - quale rilascio (H-03)?
  - quale normalizzazione (H-04)?
  - il contenuto è congelabile?
  - come si imposta la sessione alla cieca (H-05)?

  Il calendario vi aggiunge la separazione dei dati per AC-AO-02 e l'evidenza dell'adapter.
- **Vincolo del titolare (opzione A, 2026-12-02):** nessun ascolto dell'esperto prima del gate di M2.5.6.

## 1. Decisioni e proposte

| # | Decisione | Evidenza oggi | Proposta | Che cosa serve prima |
|---|---|---|---|---|
| K1 | **H-03, rilascio per ruolo** | [Null test](research/M2_5_H03_Release_Null_Test_Results.md) del 2026-11-25 **sul contenuto di allora**: Trama candidata a 80 ms (11 rilevazioni su 212, mix +0,14 LU); Vettore `NOT_APPLICABLE`; Corpo sopra soglia di poco (24 note, regola: A/B d'ascolto); Pulso invariato | **Ripetere il null test** sul contenuto attuale (T3, basso, kick, Fa♯) con la **stessa regola firmata**, come prevedevano i risultati («se CP-3 cambia il contenuto, la misura si ripete»). Poi:<br>• Trama al valore che la regola dà;<br>• Corpo resta a 2 ms (l'A/B della regola richiederebbe un ascolto, escluso dall'opzione A): va in coda al gate di M2.5.6 come orientamento;<br>• il basso, che è Corpo, resta a 2 ms;<br>• Vettore e Pulso invariati | Una pre-registrazione breve della ripetizione: stessa regola, contenuto nuovo, e in più il controllo della slot 5 di Trama (oggi 23 attacchi a 2 ms e a 80 ms). Il valore adottato cambia il golden PCM: va un ADR |
| K2 | **H-04, normalizzazione del rivelatore** | `descriptors_v1` ratificato come versione congelata (M-NORM globale); la normalizzazione locale o robusta resta aperta per un `descriptors_v2` (5e.3b, AG-ADR-07); δ ricalibrato a 0,15 nel null test | **Nessun `descriptors_v2` in M2.5.** Si tiene M-NORM e si ricalibra δ sul contenuto congelato, dopo H-03, in M2.5.5. Il limite si dichiara; `descriptors_v2` passa a M6 | Nulla: è una decisione di perimetro |
| K3 | **Contenuto congelabile** | A1–A3 nel motore e verificate per misura; rilievi aperti tutti con destinazione (gate di M2.5.6, M6, M7) | **Sì, dopo H-03.** Il contenuto congelato è la fixture al commit che applica H-03: golden di piano, trace e PCM. Ogni cambiamento successivo riapre il congelamento | Che K1 sia applicata |
| K4 | **H-05 e sessione alla cieca** | La ricerca R-M25-6 (statistica per gruppi, permutazioni) era prevista «prima di CP-4» e **non è stata fatta**. I gruppi simbolici della fixture sono oggi 24 (erano 5 gruppi di test a 5e.2): il limite n_eff ≤ 5 va riletto | **Fare R-M25-6 ora**, come dossier breve: test di permutazione per gruppi, n_eff dichiarato, gruppi condivisi fra sezioni. Poi la proposta di H-05 | R-M25-6 |
| K5 | **Separazione dei dati per AC-AO-02** | Le soglie proposte (H-01, H-02) vengono dalla calibrazione di M2.4 sul solo seed 1337; la verifica su altri seed era impossibile, perché i seed 1–32 producevano lo stesso contenuto | **Tre insiemi dichiarati prima di M2.5.5:**<br>• calibrazione: il seed 1337 sul contenuto congelato, come la calibrazione di M2.4, che usava il solo 1337;<br>• verifica delle soglie da ratificare a CP-5: i seed 1–64 diversi dal 1337. Nel 2026-11 erano tutti uguali al 1337 (insieme vuoto); oggi le varianti e la melodia li rendono diversi, e la scansione di allora li usava solo per cercare la diversità, non per scegliere parametri;<br>• misura finale con soglie congelate: un pacchetto con un seed nuovo, fuori da 1–64, estratto a M2.5.5 e mai usato prima.<br>Dove il materiale coincide (stessa fixture e forma), il limite si dichiara | Nulla |
| K6 | **Evidenza dell'adapter di AC-AO-02** | — | **Nessuna sessione reale in M2.5:** evidenza offline sull'adapter. Un esito `INSUFFICIENT_DATA` su sensibilità o specificità non è un fallimento (ADR-0007) | Conferma del titolare |

**Già chiuse a CP-3:**
- rampa di tempo: non serve (dossier delle adozioni, §4);
- P-M25-06, F5 e ablazione: F5 va a M6, con l'emendamento della specifica §32 di D-M2-56.

## 2. Ordine proposto

1. **R-M25-6** (K4) e la **pre-registrazione della ripetizione di H-03** (K1), in parallelo perché non dipendono l'una dall'altra.
2. **Ripetizione del null test di H-03**, poi un ADR con il valore della Trama, il codice, il golden aggiornato e la suite.
3. **Congelamento** (K3) e **piano dei dati** (K5) scritti; **decisioni K2 e K6** registrate in ADR-0007 o in un ADR di CP-4.
4. **CP-4 chiuso**; poi M2.5.5: ricalibrazione di δ e di AC-AO-02 sui dati separati, pacchetto con il seed nuovo, sessione alla cieca.

## 3. Ascolti

- **Nessun ascolto umano in CP-4.**
- Il rilascio della Trama tocca transitori e timbro: è fuori dall'ambito di Gemini (R5), quindi decide la misura (D-M2-30).
- L'A/B di Corpo, se la ripetizione lo richiede ancora, va in coda al gate di M2.5.6.

## 4. Precisioni della revisione di Gemini (2026-12-02, accolte)

1. **H-03:**
   - il ruolo del basso (slot 1 dentro Corpo) va dichiarato nelle parti A e B, senza sporcare C5, P2 e il residuo della diade;
   - la regola vale anche per Vettore, se a 2 ms supera le 20 rilevazioni;
   - la slot 5 della Trama va controllata, al candidato, anche sulle varianti.

   Tutto questo è nella [pre-registrazione della ripetizione](research/M2_5_CP4_H03_Repeat_Preregistration.md).
2. **K5 e K6, per M2.5.5:**
   - la verifica sui seed 1–64 copre sia `melody = 0` sia `melody = 1`, e le tre armonie di B;
   - l'ADR di CP-4 traccia il confine fra K6 (evidenza offline dell'adapter, nessuna sessione reale dal vivo) e la sessione alla cieca del verificatore in M2.5.5.
3. **Voci in scadenza a CP-4** (ADR-0007 §8.1, D-M2-53): alla chiusura di CP-4 si registrano il riesame di D-M2-53 (timbri, LFO, saturazione e supersaw confermati a M7) e la chiusura definitiva di F2b, senza rilievi entro CP-4.

