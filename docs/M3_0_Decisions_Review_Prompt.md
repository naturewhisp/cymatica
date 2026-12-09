# Revisione: decisioni d'ingresso di M3 (D-M3-01, -02, -03, -06, -08, -10, -11)

Prompt per il revisore indipendente (AGENTS §5.4, §6.2), 2026-12-09. Ramo `main`, base `f994e6a`, poi `55ab035` (D-M3-01) e le modifiche **non ancora committate** della proposta. Leggi la copia di lavoro del repository. Solo documenti: nessun codice del gioco è cambiato, quindi build e test non servono.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.
- Non modificare file. Riporta i difetti come `DIF-M30-NN`, con gravità (HIGH/MED/LOW), file:riga, prova e correzione proposta.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.

## A. D-M3-01, tavola delle firme visive (approvata dal titolare, commit `55ab035`)

Documenti: `docs/M3_D-M3-01_Proposal.md`, `docs/M3_visual_invariants/`, DESIGN §13.3.

1. Guarda `img/scena_colori.png` e `img/scena_bianco_e_nero.png` **prima** di leggere la proposta e scrivi quali segni distingui e quali confondi.
2. `check_tavola.py`: i controlli possono davvero fallire? La formula di L* e le matrici di daltonismo sono giuste?
3. DESIGN §13.3 è coerente con §13.0, §13.2, §14 e §17.2 dopo la modifica?

Le scelte del titolare (opportunità tenue; nella parte B, le tre di §0) non sono in discussione; segnala solo contraddizioni.

## B. Proposta delle sei decisioni

Documento: `docs/M3_0_Decisions_Proposal.md`.

1. **D-M3-02, comandi:** l'ordine dentro il tick è completo e senza ambiguità? La pressione del dash può perdersi o contare due volte, anche con frame a zero tick o a più tick? È coerente con D-AO-01 (ADR-0003), specifica §7.5 e §31.5?
2. **D-M3-02, immagini:** la cattura solo offline soddisfa AC-AO-03, o la specifica chiede la cattura dal vivo già in M3?
3. **D-M3-03:** lo schema copre specifica §11.1–§11.3, §17.3, §17.4 e §23.2? Il preavviso minimo di 72 tick va d'accordo con il commit horizon che dovrai proporre in D-M3-07, anche a BPM estremi? Le cinque famiglie danno abbastanza materiale ai mapping di D-M3-04?
4. **D-M3-06:** i numeri bastano per cinque famiglie in 60–90 s? «Il preavviso occupa già il posto» ha casi che falliscono?
5. **D-M3-10:** le soglie sono verificabili e proporzionate al criterio «giocabile con policy fissa»? Possono passare un livello ingiocabile o bocciarne uno buono?
6. **D-M3-11:** il jukebox resta uno strumento, senza percorsi propri?
7. **`docs/deferred_decisions.md`:** manca qualche semplificazione fatta in D-M3-01..11? La milestone di ciascuna è quella giusta? Includi le tue, quando scriverai D-M3-04 e D-M3-07 (AGENTS §1.2).
8. Qualcosa anticipa M4 o oltre senza motivo, o manca una decisione che blocca M3.1?

## Giro 2

Il giro 1 è finito NON OK con DIF-M30-01..09. Esito e correzione di ciascuno sono in fondo a `docs/progress.md`. Le modifiche sono nella copia di lavoro, non committate.

1. Ogni difetto è davvero chiuso? Tre sono confermati **in parte** (01, 06, 09): se non sei d'accordo, dillo con la prova.
2. Le correzioni ne aprono di nuovi? In particolare:
   - D-M3-02 §1.1: il passo `k`, gli eventi a un frame che non è multiplo di 400, il frame 0, una minaccia che finisce mentre un'altra prende il suo posto;
   - D-M3-02: la «sessione di input» separata dall'epoch, e `input_trace_v1` che la attraversa;
   - D-M3-03: preavviso fra 0,6 s e 16 sedicesimi a BPM estremi;
   - D-M3-06: le capacità nuove;
   - §1.3: coerenza con `PlayerProfile_v1` e D-M3-05.
3. La soglia «almeno tre famiglie e il 60 % del tempo» di D-M3-10 è ragionevole?
4. Immagini rigenerate: il bordo della piastra è più spesso. Disturba la lettura dei pericoli?

I difetti nuovi partono da DIF-M30-10.

## Formato della risposta

```text
Verdetto: OK | NON OK
Difetti: DIF-M30-01 … (gravità, file:riga, prova, correzione)
Osservazioni non bloccanti
Cosa non ho verificato
```
