# Revisione: ADR-0011, decisioni d'ingresso di M3

Prompt per il revisore indipendente, Gemini (AGENTS §5.4, §6.2), 2026-12-10. Ramo `main`, base `18e4e20`, più le modifiche **non committate**: leggi la copia di lavoro (`git diff`, e i file nuovi di `git status`). Solo documenti: build e test non servono.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Non usare i seed 1, 2 e 3.
- Non modificare file. Riporta i difetti come `DIF-M30D-NN`, con gravità (HIGH/MED/LOW), `file:riga`, prova e correzione proposta.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.
- Le scelte del titolare non sono in discussione; segnala solo contraddizioni.

## Cosa leggere

1. [`adr/0011-m3-entry-decisions.md`](adr/0011-m3-entry-decisions.md), il documento da rivedere.
2. Le fonti che cita: [proposta d'ingresso](M3_Entry_Proposal.md), [firme visive](M3_D-M3-01_Proposal.md), [sei decisioni](M3_0_Decisions_Proposal.md), [decisioni musicali](M3_0_Music_Decisions_Proposal.md).
3. I documenti allineati: [`player_contract_m1.md`](player_contract_m1.md) §6 (nuova), DESIGN §6.2, §6.2.1 e §24 Q3, specifica §32 (M3) e §36 (5 e 7), AGENTS §1 e §5.3, `M3_Entry_Proposal.md` §3 e §3.2 (NT-13..18), [`agent_control_observability.md`](agent_control_observability.md) (riga D-AO-03).

## A. ADR-0011

1. **Fedeltà:** ogni riga di §1 dice la stessa cosa della sua fonte? Controlla i numeri, le date di approvazione e i rimandi ai paragrafi. Per D-M3-04 e D-M3-07, che sono tue, il riassunto è giusto?
2. **Completezza:** fra ADR e fonti, ogni decisione ha scelta, motivo, alternative, contratti, valori con unità, verifica e stato (AGENTS §1.1)? Manca una decisione che blocca M3.1?
3. **Precisazioni di §2:** le fonti si contraddicono davvero lì? La regola scelta è quella giusta? In particolare:
   - P-01, il generatore di candidati in `engine/generation`;
   - P-03, il jukebox in due tempi;
   - P-05, P-06 e P-07: sono regole nuove sul giocatore. Creano casi ambigui con l'ordine del passo `k` (sei decisioni, §1.1)?
4. **Contraddizioni rimaste:** ne trovi altre, oltre a quelle di §2?
5. **A-01 (§3):** il titolare ha deciso che i livelli di M3 non hanno muri. È compatibile con D-M3-04 e con le altre fonti, o qualche passo li dà per presenti?

## B. Documenti allineati

1. `PlayerProfile_v1` §6 è coerente con §2–§4 dello stesso documento, con la proposta d'ingresso §8.2 e con le sei decisioni §1.3? Davvero non cambia nessun valore?
2. DESIGN §6.2.1: tutte le righe della tabella «Decisione richiesta» hanno ora una risposta, oppure una milestone?
3. NT-13..18 sono uguali alle tue?

## C. Modifiche mai riviste

Le quattro note del tuo giro 2 sono entrate nelle [sei decisioni](M3_0_Decisions_Proposal.md) **dopo** il tuo OK (elenco in fondo a [`progress.md`](progress.md), voce «giro 2»):

1. §3: le minacce «insieme» si contano sui tick, preavviso incluso e fine esclusa;
2. §1.1: `input_trace_v1` registra il comando davvero consegnato, e la sospensione tecnica è segnalata;
3. §2: il sedicesimo nei metri con denominatore 2, 4, 8 e 16;
4. §2: le minacce nascono dentro il filo interno del bordo (±383 u).

Sono scritte come le intendevi?

## Giro 2

Il giro 1 è finito NON OK con DIF-M30D-01 e -02. Esiti e correzioni sono in fondo a [`progress.md`](progress.md). Le modifiche sono nella copia di lavoro, non committate.

1. **DIF-M30D-01** è confermato in parte. Sei d'accordo che, con i limiti di D-M3-06, in gioco un annuncio non poteva restare senza posto? Se no, dillo con la prova.
2. **P-10:** l'ordine `(priorità, sampleFrame, eventId)` con i tre tick crescenti (NT-19) lascia casi ambigui? La precisazione nella specifica §7.5 tocca qualcosa dell'audio?
3. **P-11:** muri fuori dai JSON. È coerente con la specifica §11.1 e con D-M3-05 (proposta d'ingresso §8.2)?
4. Le osservazioni accolte sono scritte come le intendevi?
5. Le correzioni aprono difetti nuovi?

I difetti nuovi partono da DIF-M30D-03.

## Formato della risposta

```text
Verdetto: OK | NON OK
Difetti: DIF-M30D-01 … (gravità, file:riga, prova, correzione)
Osservazioni non bloccanti
Cosa non ho verificato
```
