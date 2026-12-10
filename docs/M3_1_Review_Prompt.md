# Revisione: M3.1, contratti in codice

Prompt per il revisore indipendente, Gemini (AGENTS §5.4, §6.2), 2026-12-10. Ramo `main`, base `60070a1`, più le modifiche **non committate**: `git diff`, e i file nuovi di `git status`.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Non usare i seed 1, 2 e 3.
- Non modificare file. Riporta i difetti come `DIF-M31-NN`, con gravità (HIGH/MED/LOW), `file:riga`, prova e correzione proposta.
- Separa ciò che hai verificato da ciò che deduci. «Non verificato» è sempre ammesso.
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.
- Le scelte del titolare non sono in discussione; segnala solo contraddizioni.

## Perimetro

M3.1 fissa le interfacce che le piste di M3.2 useranno in parallelo. I corpi mancano apposta: le funzioni dichiarate e non definite non sono difetti. Fonte: [ADR-0011](adr/0011-m3-entry-decisions.md) e i documenti che cita.

| Dove | Cosa |
|---|---|
| `engine/core/sim_time.h`, `player_command.h`, `hazard.h`, `phrase_music_context.h`, `input_action.h`, `version_ids.h` | Tempo, comandi, minacce, contesto musicale |
| `engine/audio/music_pattern_bridge.h` | Ponte musica → pattern |
| `engine/gameplay/` | Giocatore, pool, coda del piano, vista per la grafica |
| `engine/generation/` | Formato dei pattern, catalogo, registro, generatore |
| `engine/graphics/`, `engine/cacp/visual_probe_manifest.h` | Firme visive, disegno, cattura e manifest |
| `engine/replay/run_record.*` | Versioni del gioco nel record |
| `tests/unit/test_m3_contracts.cpp` | 17 test |

## Cosa verificare

1. **Fedeltà:** valori, unità e nomi sono quelli delle fonti? In particolare `PhraseMusicContext` e `music_pattern_bridge.h`, che derivano dalle tue decisioni D-M3-04 e D-M3-07.
2. **Bastano?** Con questi header puoi scrivere M3.2e senza cambiarli? E le altre piste? `PhraseContextInput` porta tutto ciò che serve a `slotChordChanges` e al motivo di `AuthoredT3`? Manca un campo che costringerebbe a riaprire un contratto?
3. **Dipendenze:** `generation` non vede `audio` né `gameplay`; `core` non vede nessuno; raylib resta privata di `graphics`.
4. **Minacce:** `HazardTiming::create` lascia costruire una minaccia senza preavviso, o con due momenti nello stesso tick? Forme e moti bastano per le cinque famiglie e per `NodalCorridor`?
5. **NT-01:** i due test sul sedicesimo coprono i denominatori 2, 4, 8 e 16 come intendevi?
6. **RunRecord:** i record di M2 restano identici? Va bene rifiutare un record con solo alcuni dei tre campi nuovi?
7. **Test:** ce n'è qualcuno che non può fallire?

Scelte mie, reversibili, da contestare se sbagliate:
- le minacce pianificate stanno in `engine/core`, perché le scrivono i pattern e le leggono gioco e grafica;
- il minimo di 0,6 s di preavviso è imposto già in `HazardTiming`, non solo dal generatore;
- un muro è un rettangolo con i lati paralleli agli assi;
- `CandidateGenerator::rewindTo` riporta indietro lo stato quando un pattern viene revocato.

Rivedi anche la **CI snellita**, già su `main` in `60070a1` senza revisione: notturna condizionata, etichette e filtri dei preset ([ci.md](ci.md) §1.1 e §1.2).

## Comandi

```powershell
.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
```

Atteso: 386 test su 386 (385 al giro 1).

## Giro 2

Il giro 1 è finito NON OK con DIF-M31-01..04. Esiti e correzioni sono in fondo a [`progress.md`](progress.md). Le modifiche sono nella copia di lavoro, non committate.

1. **DIF-M31-01:** `nextPhraseHasMusicalRest` basta per le pause `{7, 17, 19}` e `{7, 15, 19}` (NT-15)? Il suo significato è chiaro per M3.2e?
2. **DIF-M31-02:** `PlanScheduler::occupancy()` e `core::OccupancyInterval` bastano a collegare coda e generatore?
3. **DIF-M31-03:** la figura di Chladni passa dal generatore (`PatternBuffer::figure`) alla grafica (`SimulationView::figure`), e «nessuna» è ammessa. Il modo in cui la vista descrive il gioco dal vivo è coerente con l'ordine del passo `k` (sei decisioni, §1.1)?
4. **DIF-M31-04:** `hasGridIndex` è corretto?
5. **Punto 4 del giro 1, da rifare.** Hai citato una forma `Band` e i moti `Stationary`, `Linear`, `Expanding` e `Rotating`: in `engine/core/hazard.h` non ci sono. Le forme sono `Disc`, `Bar`, `Ring`, `Arc`; il moto è una sola struct, `HazardMotion`. Rileggi il file: bastano per le cinque famiglie?
6. **CI:** la notturna guarda ora l'ultima esecuzione conclusa e salta solo se era riuscita sullo stesso commit. Chiude il caso che avevi segnalato?
7. Le correzioni aprono difetti nuovi?

I difetti nuovi partono da DIF-M31-05.

## Formato della risposta

```text
VERDETTO: OK | NON OK
Difetti: DIF-M31-NN | gravità | file:riga | prova | correzione
Osservazioni non bloccanti
Non verificato
```
