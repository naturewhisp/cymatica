# CP-3, D-M2-57: misura dello slot libero per il basso — pre-registrazione

- **Data:** 2026-12-01. **Milestone:** M2.5, CP-3, passo 1 di [ADR-0008](../adr/0008-m2-5-cp3-adoptions.md).
- **Domanda:** quale slot dell'allocatore non riceve mai un attacco nel contenuto attuale, così il basso di Corpo può occuparlo senza rubare voci a nessuno?
- **Candidati:** slot 1 (secondo di Pulso) e slot 5 (secondo di Trama). Oggi la selezione prende lo slot 0 del ruolo quando è `Idle` e passa al secondo solo se il primo suona ancora o è in rilascio.

## 1. Che cosa si sa già (dichiarato prima della misura)

Prima di scrivere questo documento ho guardato il piano esportato della fixture (`fixture_intents_seed1337.csv`), solo sul piano simbolico, senza il motore:

- **Pulso:** 436 note, distanza minima fra due attacchi 214 ms; il kick è one-shot e si spegne da solo dopo 1 ms di attacco e al più 75 + 105 × 0,45 ≈ 122 ms di decadimento (F4c). Nessuna sovrapposizione attesa.
- **Trama:** 252 note, 40 casi in cui una nota arriva prima che la precedente finisca, con i 2 ms di rilascio. Lo slot 5 dovrebbe quindi suonare **già oggi**.

Questo sguardo è un indizio, non la misura: la misura conta gli attacchi nel motore reale.

## 2. Strumento

- Un contatore di attacchi per slot nell'allocatore (8 interi preallocati, incremento in `onNoteOn` dopo una selezione valida; nessuna allocazione, nessun lock, nessun effetto sul suono).
- Il contatore si legge a fine render con gli altri contatori di voce (`VoiceConfounders`) e si scrive nel manifest.
- Scenario nuovo `slot_occupancy_v1`; il manifest del render offline del piano (`warped_plan_render_v1`) riporta anche i conteggi per slot.
- **Controllo dello strumento:** il PCM della fixture resta identico al golden (lo strumento non cambia il suono); C1 eseguito due volte con conteggi identici; la somma degli attacchi per ruolo uguale al numero di NoteOn applicati del ruolo.

## 3. Casi

| Caso | Contenuto | Perché |
|---|---|---|
| C1 | Fixture di riferimento, seed 1337 | Il brano che l'esperto ascolta |
| C2 | Tutte le 384 combinazioni di `fixture-variants-v1` (4 × 4 × 4 × 2 × 2 × 3), seed 1337 | Le varianti d'autore |
| C3 | Seed 1–64 con la variante estratta dal seed (stesso insieme dello scenario di diversità) | Il planner su altri seed |
| C4 | C1 con rilascio di 80 ms su tutte le note (override offline esistente) | Emula H-03 di CP-4 per la Trama; prudente per gli altri ruoli |
| C5 | Render offline di I10 bis (W, K2, K4: melodia T3, kick Do2 con click) | Il contenuto più vicino a quello adottato |
| S1 | Lettura del codice: carico W di `profile_probe_v1` e test unitari che usano Pulso come ruolo a due slot | Contenuto sintetico, non musicale: da adattare nell'implementazione, non conta come esito |

## 4. Predizioni

- **P1:** zero attacchi sullo slot 1 in C1–C5.
- **P2:** più di zero attacchi sullo slot 5 in C1.
- **P3:** attacchi sullo slot 5 in C4 maggiori o uguali a C1.

## 5. Regola di decisione

- Se P1 vale in tutti e cinque i casi, il basso prende lo **slot 1**: diventa riservato al sotto-canale del basso e Pulso usa solo lo slot 0.
- Se P1 manca anche in un solo caso, mi fermo e riporto al titolare con i conteggi: nessuno slot si sceglie senza una nuova decisione.
- Lo slot 5 è escluso se ha attacchi in C1 o in C4, qualunque sia l'esito di P1.
- S1 produce un elenco di adattamenti per l'implementazione (carico W con 1 voce di Pulso più il basso, per restare a 8 voci simultanee; test delle regole di selezione spostati su un altro ruolo a due slot).

## 6. Che cosa non si cambia dopo

Nessuna soglia o caso si cambia dopo aver visto i numeri. Errori di questo documento si annotano in `docs/progress.md` e nei risultati.
