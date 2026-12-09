# Revisione: decisioni musicali d'ingresso di M3 (D-M3-04 e D-M3-07)

Prompt per il revisore indipendente Claude (AGENTS §5.4, §6.2), 2026-12-09. Ramo `main`, commit base `bfb9c11`, più le modifiche **non ancora committate** nella copia di lavoro del repository:
- `docs/M3_0_Music_Decisions_Proposal.md` (nuovo);
- `docs/deferred_decisions.md` (righe `SEM-33..SEM-39`).

Solo documenti: nessun codice del gioco o CMake è cambiato, quindi build e test non servono.

## Regole

- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`. Non usare i seed `1`, `2` e `3` (riservati a D-M3-10).
- Non modificare file. Riporta ogni difetto come `DIF-M30M-NN`, con gravità (`HIGH`, `MED`, `LOW`), `file:riga`, prova e correzione proposta.
- Separa ciò che hai verificato (`file:riga`, calcolo) da ciò che deduci. «Non verificato» è sempre ammesso.
- Le tre scelte del §0 sono già approvate dal titolare (2026-12-09) e non sono in discussione; segnala solo eventuali contraddizioni interne o conflitti con i documenti normativi e le decisioni già approvate (`D-M3-01, -02, -03, -05, -06, -08, -10, -11`, ADR-0001..0010).
- Il verdetto è **OK** solo con zero difetti aperti; altrimenti **NON OK**.

## A. D-M3-04 — Dalla musica ai pattern

Documento: `docs/M3_0_Music_Decisions_Proposal.md` §1.

1. **Contratto `PhraseMusicContext` (§1.2):** campi, tipi e unità bastano al generatore di M3.3 senza accoppiare `engine/generation` ai tipi interni di `engine/audio` (specifica §16.13, §21.2) e senza toccare `MusicIntentEvent` o `ScheduledAudioEvent` (ADR-0003 D-M2-02/03, ADR-0008 D-M2-57)? Ci sono ambiguità su proprietà, lifetime o revoca?
2. **Tabella, pause e anti-ripetizione (§1.3):** lo slot di 2 battute con un solo pattern attivo, la prima attivazione a battuta 1 battito 0, le tre regole di `RecoveryWindow` e la memoria sugli ultimi 4 slot vanno d'accordo con D-M3-03 (preavviso `0,6 s .. 16` sedicesimi, mai prima di `frame 0`), D-M3-06 (conteggio sui tick `[preavviso, fine)`) e D-M3-10 (`>= 3` famiglie e `>= 60 %` del tempo con minacce o preavvisi)? Esistono casi limite che producono livelli vuoti o bocciati da D-M3-10?
3. **Brano `LevelFormM3_v1` (§1.4):** verifica nel codice di `engine/audio/music_planner.h/.cpp` e `music_clock.cpp` se una forma A–B–A′ di 10 frasi (`3 + 4 + 3 = 40` battute in `4/4`) funziona senza attriti con `planPhrase`, i pad aperti cross-sezione, `applyMelodyTable` (`t3-melody-v1`), `commitBassLine` (`bass-v2-v1`, inclusi `bassCopyPairFrom` e `kBassPhraseMemory`) e `SetTempoMap`, restando sempre in `60–90 s` e lasciando intatti i golden di M2.
4. **Determinismo e `--mapping` (§1.5, §1.6):** gli stream e i `decisionSlot` di `RandomKey` (`MusicForm`, `Harmony`, `Director`, `Pattern`) sono privi di collisioni con `MusicPlanner` e coerenti con D-M3-03? I tre valori di `mappingMode` (`beat`, `roles`, `structural`) rispettano D-M3-11 («nessuna strada in più solo per il jukebox»)?

## B. D-M3-07 — Con quanto anticipo si fissa il piano

Documento: `docs/M3_0_Music_Decisions_Proposal.md` §2.

1. **Regola e formule (§2.1, §2.2):** la condizione $F_{\text{lock}}(h) = \min(\max(0, F_{\text{audio}} - L_{\text{audio}}), F_{\text{tel}})$, $H_{\text{lock}} = 16\,800$ frame, $H_{\text{commit}}(B) = 16\,800 + \Delta F_{16/16}(B)$ e $H_{\text{plan}}(B) = \max(\text{1 frase}, H_{\text{commit}}(B) + \max(\text{1 battuta}, 48\,000))$ coprono ogni caso di specifica §14.1, D-M3-02 (arrotondamento `sampleFrameToTick` a blocchi di `400` frame) e D-M3-03 (incluso un preavviso a cavallo di un cambio di tempo da lento a veloce o da veloce a lento)?
2. **Tempi estremi e metri (§2.3):** ricalcola tutte le righe della tabella (`40`, `60`, `120`, `240`, `300 BPM` in `4/4`, `120 BPM` in `3/4`, `240 BPM` in `3/8`) e la soglia dei `400 BPM` contro `MusicClock::frameAtBeatStep`. Ci sono errori di calcolo, problemi di densità SPSC (`<= 128` eventi in `7 200` frame) o casi scoperti nei metri con denominatore `2, 4, 8, 16` e `<= 32` sedicesimi/battuta?
3. **Cambio di tempo post-commit e ritardo (§2.4, §2.5):** mantenere fermi i frame delle minacce già impegnate (`committedBeforeTempoChange`) e revocare a pattern interi la coda modificabile è coerente con DESIGN §9.3, specifica §4.3/§12.5 e ADR-0003 D-M2-04 §6? La gestione del ritardo rispetta la differenza fra Pure Seed (§15.9, `pureSeedEligible = false` prima del fallback) e partita ordinaria (§14.6)?
4. **Anticipo attuale verificato nel codice (§2.6):** controlla tutti i riferimenti `file:riga` e i valori numerici dichiarati per `MusicPlanner`, `AudioScheduler`, `FixtureCoordinator`, `planner_probe_v1` e `apps/cymatica_game/main.cpp` sul commit `bfb9c11`.

## C. Semplificazioni, note tecniche e passaggio a M3.1

1. **`docs/deferred_decisions.md` (`SEM-33..SEM-39`):** manca qualche semplificazione fatta in D-M3-04 o D-M3-07? Ogni voce è nella milestone giusta?
2. **Note tecniche proposte `NT-13..NT-18` (§3):** i test indicati possono davvero fallire e sono assegnati alle sotto-fasi corrette?
3. **Completezza per M3.1:** c'è qualcosa che anticipa indebitamente M4+, oppure manca una decisione su musica o orologio che bloccherebbe gli header di M3.1?

## Giro 2

Il giro 1 è finito **NON OK** con `DIF-M30M-01..11` (1 HIGH, 7 MED, 3 LOW) e 6 osservazioni non bloccanti. Ogni rilievo è stato verificato sul codice e sui calcoli prima di correggerlo; le modifiche sono nella copia di lavoro (`docs/M3_0_Music_Decisions_Proposal.md` e `docs/deferred_decisions.md`, non committate; `docs/progress.md` non è stato toccato in rispetto della regola dell'incarico `M3_0_Music_Decisions_Prompt.md:9`, per essere aggiornato dall'owner unico all'integrazione). Le scelte 2 e 3 del §0 sono marcate come aggiornate per la riconferma del titolare dopo il verdetto del giro 2.

| Difetto | Grav. | Esito verifica | Correzione applicata |
|---|---|---|---|
| DIF-M30M-01 | HIGH | **Confermato** (zona grigia di `350 ms`, `L_audio` contato due volte e durata dello slot atomico omessa in `H_commit`, che lasciava `79 200 < 96 000` frame) | §2.1–§2.3: partizione unica senza zona grigia (`audioCut = F_now + 16 800`, `patternCut = F_now + 9 600` su `F_expose(P)`), `H_commit,slot` distinto da `H_commit,act = H_commit,slot + D_slot`, e trigger sul `MusicClock` `F_first_lock(P) <= F_now + M_op + max(D_phrase, D_slot + 48 000)` che garantisce sempre `>= 48 000` frame (`2` battute in `4/4` e `3/4`) di attivazioni revocabili oltre lo slot fissato. Tabella §2.3 ricalcolata |
| DIF-M30M-02 | MED | **Confermato** (3 frasi superano `90 s` solo `< 32 BPM`; 10 frasi a `40 BPM` durano `240 s`) | §0 (scelta 3) e §2.3: separati i tempi di `LevelFormM3_v1` (`112–150 BPM`, media richiesta `106,7–160 BPM`) dal range `[40, 300] BPM` dello scheduler, motivato dalla durata massima del preavviso (`6,0 s` a `40 BPM`) |
| DIF-M30M-03 | MED | **Confermato** (`applyMelodyTable` sostituisce il Vettore in `music_planner.cpp:2096`, ma `trace.winningTransformKind` resta quello del generatore) | §1.2 e `NT-14`: con `AuthoredT3`, `MusicPatternBridge` ignora `trace.winningTransformKind` e deriva `effectiveMotifTransform`, `motifOrigin` e `motifContourSign` dalla frase T3 (`ContourInversion` in B, `RecallSectionOpening` su `2.0 S`) e dalle note Vettore emesse, con test falsificabile |
| DIF-M30M-04 | MED | **Confermato** (`MusicClock*` accoppia `generation` ad `audio`; mancavano sedicesimi precedenti, metriche per slot e campi armonici/basso) | §1.2: POD puro `core::PhraseMusicContext` in `engine/core/phrase_music_context.h` (zero dipendenze da `engine/audio`), con `gridSixteenthFrames[145]` (inclusi i `16` sedicesimi prima di `startFrame`), conteggi ed escursione MIDI per slot e campi `slotChordChanges`, `slotHasOpenPad`, `bassMode`, `slotBassOnsetCount` |
| DIF-M30M-05 | MED | **Confermato** (`music_planner.cpp:835` ritarda Corpo anche all'inizio di A′, e la frase `0` ha `BassMode::None`) | §1.4 e `NT-13`: `delayCorpoOnsetByOneBeat = true` anche alla frase `7` (zero furti sul pad di B); frase `7` con `BassMode::Pedal` e frase `8` con `BassMode::Cells` e `bassCopyPairFrom = 1` (copia dalla frase `1` di A) |
| DIF-M30M-06 | MED | **Confermato** (i 4 ruoli suonano insieme in 16–18 slot su 20 e `makePhrasePlan` tiene la tensione piatta nella sezione) | §1.3 e §1.4: formula intera esplicita `roleFitScore ∈ [0, 500]` per famiglia basata su densità, escursione melodica, cambi d'accordo, pad e basso nello slot; curva esplicita di `targetTension` per ciascuna delle 10 frasi |
| DIF-M30M-07 | MED | **Confermato** (`1 344` musiche distinte su `1 536` profili → ~`2,5 %` di probabilità di zero collisioni su 100 seed; attesi ~`96,4`) | §0, §1.4, `NT-13` e `NT-15`: testo allineato ai `1 344` brani distinti, soglia `NT-13` fissata a `>= 88` impronte musicali distinte su 100 seed (`100..199`) e `100/100` piani di minacce distinti in `NT-15` |
| DIF-M30M-08 | MED | **Confermato** (`Mi4` e `Fa4` alzavano il Vettore fino a `MIDI 87/89`; mancava l'ascolto previsto da AGENTS §5.1.2 e §5.4) | §0 (scelta 2), §1.4, `NT-13` e `SEM-39`: 4 coppie tonali tutte `<= Re4` (`Sib3`, `Si3`, `Do4`, `Re4` ↔ `Mib3`, `Mi3`, `Fa3`, `Sol3`, picco Vettore `<= MIDI 86`, basso invariato in `MIDI 28..39`); ascolto CACP WAV dell'agente in M3.2e (solo forma/armonia) e voce `SEM-39` per l'esperto su registro e cambi di tempo |
| DIF-M30M-09 | LOW | **Confermato** (stesso `decisionId` e `sampleIndex` per candidati dello stesso slot) | §1.5 e `NT-15`: max `16` candidati/slot in ordine canonico, con `candIdx` in `sampleIndex` su `Director` e nel `decisionSlot` `300 + s * 16 + candIdx` su `Pattern` |
| DIF-M30M-10 | LOW | **Confermato** (formula di `3/8` incoerente con la riga, slot da `12 < 16` sedicesimi, `1/16` a `300 BPM` richiede `> 2` frasi e singolo BPM sottostima lento → veloce) | §1.3, §2.2, §2.3 e `NT-16`: slot da 2 battute dichiarato per `>= 8` sed./batt. (`4` batt. sotto `8`, es. `3/8` = `24` sed.); anticipo calcolato direttamente da `F_first_lock(P)` sul `MusicClock` (esatto anche su lento → veloce) scalando a `K >= 2` frasi quante ne servono |
| DIF-M30M-11 | LOW | **Confermato** (pause a `15, 17, 19` svuotavano metà di A′; mancavano copertura minima per slot, esito sotto il 60 % e priorità tra vincoli) | §1.3: copertura `>= 24/32` sedicesimi per pattern del catalogo M3 (fallimento esplicito se un livello scende sotto D-M3-10), al massimo 1 pausa pre-finale in A′ (regola dei 6 slot soppressa entro 3 slot da una pausa musicale → pause `{7, 17, 19}` o `{7, 13, 19}`), e ordine totale di priorità in 4 passi con rilassamento tracciato |

**Osservazioni non bloccanti del giro 1:** tutte accolte (`MappingMode` spostato in `GeneratorConfig`; `NodalCorridor` precisato come pericoli e mai muri `Structure`; aggiunta `SEM-39`; testata chiarita; `NT-13` e `NT-16` corrette).

### Cosa ricontrollare nel giro 2

1. `DIF-M30M-01..11` sono tutti davvero chiusi, senza contraddizioni residue?
2. Le nuove formule e i numeri della tabella §2.2–§2.3 (`patternCut`, `audioCut`, `H_commit,slot`, `H_commit,act`, `H_plan` min, coda revocabile oltre `H_commit,act` sempre `>= 48 000` frame, `K_0 = 3` in `240 BPM 3/8`, passaggi lento → veloce) tornano al frame?
3. Con le modifiche di §1.4 (`delayCorpoOnsetByOneBeat` su frasi `3` e `7`, `bassCopyPairFrom = 1` sulla frase `8`, curva di tensione per frase, 4 coppie tonali `Sib3..Re4`), i `1 536` profili di `LevelFormM3_v1` passano tutti in `MusicPlanner::planPhrase` con `0` furti su Corpo, `0` rifiuti di T3, `0` fallback e picco Vettore `<= MIDI 86`?
4. `core::PhraseMusicContext` in `engine/core/phrase_music_context.h`, l'ordine di priorità in 4 passi di §1.3 e le chiavi `RandomKey` di §1.5 bastano per aprire M3.1 senza ambiguità?

Eventuali difetti nuovi partono da `DIF-M30M-12`.

## Giro 3

Il giro 2 ha chiuso `DIF-M30M-01, -02, -05, -07, -08` ed è finito **NON OK** con `DIF-M30M-12..18` (1 MED, 6 LOW) e 5 osservazioni non bloccanti. Ogni punto è stato verificato sul codice e sui calcoli prima di correggerlo in `docs/M3_0_Music_Decisions_Proposal.md` (copia di lavoro; `docs/progress.md` resta intatto per la regola dell'incarico `M3_0_Music_Decisions_Prompt.md:9`).

| Difetto | Grav. | Esito verifica | Correzione applicata |
|---|---|---|---|
| DIF-M30M-12 | MED | **Confermato** (un ordinamento lessicografico puro su `patternId` farebbe consumare tutti i `16` posti al primo pattern se avesse `>= 16` varianti, escludendo le altre famiglie) | §1.5 e `NT-15`: ripartizione **round-robin per famiglia ammessa** (`RadialPulse`..`NodalCorridor`) e per `patternId` interno (`round % M_f`), fino a `16` candidati: i primi `F_elig <= 5` posti coprono sempre tutte le famiglie ammesse, ognuno con `candIdx` distinto in `RandomKey` |
| DIF-M30M-13 | LOW | **Confermato** (1. se il tempo più che raddoppia, es. `60 → 121 BPM`, lo slot impegnato è quello lento; 2. `2/4`, `4/8`, `5/8` e `1/16` hanno `< 24` sed./slot; 3. dopo l'ultima frase la coda residua si consuma fino a fine forma) | §1.3, §2.2, §2.3 e `NT-16`: `H_mutable,min(P) = max(D_phrase(P), D_slot,max(P) + 48 000)` con `D_slot,max(P)` massimo fra `P` e le frasi già in coda non terminate; tolto «sempre `>= 24` sedicesimi»; aggiunto «finché restano frasi del livello non ancora pianificate» e il test `60 → 121 BPM` in `NT-16` |
| DIF-M30M-14 | LOW | **Confermato** (dopo la pausa allo slot `7`, i `6` slot attivi sono `8..13` e il primo `s == 1` successivo è il `15`, che dista `4 > 3` dal `19`) | §1.3 e `NT-15`: corretto in `{7, 15, 19}` senza riposo della cassa (`{7, 17, 19}` con riposo della cassa) |
| DIF-M30M-15 | LOW | **Confermato** (la coda di preavviso nello slot precedente e i buchi interni fra ondate possono far scendere l'unione sotto il `60 %`) | §1.3 e `NT-15`: il requisito del catalogo conta l'**unione effettiva dei tick `[telegraphTick, endTick)` dentro i confini del proprio slot `[slotStartTick, slotEndTick)`** (`>= 75 %` negli slot ordinari, `>= 50 %` nello slot `0` di `Intro` → unione disgiunta `>= 62,5 %`), fermo restando il pre-controllo esatto di D-M3-10 con fallimento esplicito `InvalidGeneratedLevel` |
| DIF-M30M-16 | LOW | **Confermato** (`1.0 S` e le frasi `10, 13, 15` di B ricadevano in due regole) | §1.2 e `NT-14`: partizione disgiunta per sezione — in tutta B (`sectionIndex == 1`, frasi T3 `8..15`) vale sempre `ContourInversion`; le regole per `S / SP / V / F / C / Z` valgono solo per A e A′ (`sectionIndex != 1`) |
| DIF-M30M-17 | LOW | **Confermato** (indici `< 16 - leadSixteenthCount` non specificati e `1/16` ha solo `4` sedicesimi prima della frase `1`; enum di `music_planner.h` non includibili in `core`) | §1.2: `leadSixteenthCount = min(16, disponibili)`, validi `[16 - leadSixteenthCount .. 16 + phraseSixteenthCount]` con `gridSixteenthFrames[16] == startFrame` e `0` altrove; enum propri in `cymatica::core` (`PhraseCadenceGoal`, `PhraseMetricState`, `PhraseBassMode`, `PhraseMotifOrigin`, `PhraseMotifTransform`) verificati da `static_assert` nel ponte |
| DIF-M30M-18 | LOW | **Confermato** (con `BassMode::Pedal` alla frase `7` e `bassCopyPairFrom = 1` alla `8`, i profili hanno `1 536 / 1 536` musiche distinte; il bonus d'apertura su `ExpandingRing` valeva anche in B) | §0, §1.1, §1.3, §1.4 e `NT-13/15`: aggiornato il conteggio a `1 536 / 1 536` (`>= 90` su 100 seed in `NT-13`); bonus `+100` di `ExpandingRing` limitato alla sola apertura di A (`sectionIndex == 0`) ed esclusa all'apertura di B la famiglia `sectionAnchor[0]` nel passo `2a` |

**Osservazioni non bloccanti del giro 2:** tutte accolte:
- **Ascolto in M3.2e (§1.4, `NT-13`):** precisato che l'ascolto agente CACP WAV avviene in **sessione nuova e cieca fuori dal repository** secondo AGENTS §5.4 (chi ha scritto il materiale non lo giudica da solo).
- **Anti-ripetizione (§1.3 passo 2):** precisato che `RecoveryWindow` non entra in `PatternHistoryWindow` (`t-1` e `t-2` sono gli ultimi slot attivi).
- **`slotChordChanges` (§1.2 tabella):** precisato che la battuta `0` della frase si confronta con la battuta `3` della frase precedente (`0` alla battuta `0` della frase `0`).
- **`1/16` a `300 BPM` (§2.3, `NT-16`):** corretto `15` → `12` frasi in coda (`12 × 9 600 = 115 200` frame, che copre `9 600 + 64 000 = 73 600`).
- **«Sempre pattern diversi» (§0 scelta 2):** riformulato come fatto verificabile sui 100 seed di prova `100..199` (`100 / 100` in `NT-15`).

### Cosa ricontrollare nel giro 3

1. `DIF-M30M-12..18` e le 5 osservazioni del giro 2 sono tutti chiusi senza effetti collaterali o nuove contraddizioni?
2. Con `D_slot,max(P)` in §2.2, la coda revocabile oltre `H_commit,act` resta `>= 48 000` frame finché ci sono frasi da pianificare anche nel salto `60 → 121 BPM` (e `40 → 300 BPM`)?
3. Con il bonus d'apertura ristretto a `sectionIndex == 0` e il vincolo di contrasto nel passo `2a`, l'apertura di B cambia davvero famiglia rispetto all'apertura di A sia con `AuthoredT3` sia col `Generator`?
4. Gli header di M3.1 (`core::PhraseMusicContext` con enum propri in `cymatica::core`, `GeneratorConfig`, `PlanScheduler`) sono ora completamente privi di ambiguità?

Eventuali difetti nuovi partono da `DIF-M30M-19`.

## Esito finale (Giro 3: OK, 2026-12-10)

Verdetto **OK** con zero difetti aperti (`DIF-M30M-01..18` chiusi). Le 5 osservazioni non bloccanti del giro 3 sono state tutte accolte e integrate in `docs/M3_0_Music_Decisions_Proposal.md`:
1. **Tick dello slot e copertura temporale (§1.3):** corretto `>= 360` su `480` tick a `120 BPM` (`>= 240` nello slot `0`) e indicata sia la media per slot (`>= 62,5 %`) sia quella pesata sui tick reali delle coppie di tempo di `LevelFormM3_v1` (`>= 62,3 %`), lasciando al pre-controllo di D-M3-10 la decisione finale in caso di pause extra di budget.
2. **Indici inutilizzati della griglia (§1.2):** corretto in `[0 .. 16 − leadSixteenthCount)`.
3. **Metri con cambi di tempo (§2.2, §2.3, `NT-16`):** precisato che a tempo costante la garanzia vale per tutti i metri supportati e che con cambi lento → veloce vale per i metri con `>= 6` sedicesimi/battuta (`4/4`, `3/4`, `2/4`, `6/8`, `5/8`, `3/8`), con salti di tempo provati in `4/4` in `NT-16`.
4. **M3.3 (`Intro` e coda nello slot successivo, §1.3 e `NT-15`):** precisato che una minaccia attivata nello slot può terminare nello slot successivo (entro il budget D-M3-06) e che nello slot `0` (`Intro`) il generatore seleziona solo definizioni le cui attivazioni stanno in `[16, 32)` (senza troncare pattern a metà).
5. **M3.2e (`slotChordChanges`, §1.2 e `NT-14`):** precisato il confronto sulle sole 3 classi d'altezza MIDI effettive della triade (`chordToneMidi % 12`), ignorando `HarmonicFunction`.

## Formato della risposta

```text
Verdetto: OK | NON OK
Difetti: DIF-M30M-01 … (gravità, file:riga, prova, correzione)
Osservazioni non bloccanti
Cosa non ho verificato
```
