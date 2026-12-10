# M3.0 — Proposta per D-M3-04 e D-M3-07

- **Data:** 2026-12-09. **Baseline:** ramo `main`, commit `bfb9c11`.
- **Stato:** scelta 1 del §0 approvata dal titolare il 2026-12-09; scelta 2 approvata dal titolare il 2026-12-10, dopo l'ascolto di tre WAV d'esempio (i due estremi e il seed 100); scelta 3 approvata dal titolare il 2026-12-10; revisione tecnica conclusa **OK al giro 3** il 2026-12-10 (con le 5 note non bloccanti del giro 3 già recepite qui). `accepted for implementation` con [ADR-0011](adr/0011-m3-entry-decisions.md). **Nessun valore qui è `validated`.**
- **Autore:** Gemini (musica e orologio musicale). **Revisore:** Claude ([prompt](M3_0_Music_Decisions_Review_Prompt.md): **OK al giro 3**, 2026-12-10; chiusi `DIF-M30M-01..18` e recepite tutte le osservazioni non bloccanti).
- **Dipendenze rispettate:** D-M3-01 ([firme visive](M3_D-M3-01_Proposal.md)), D-M3-02, -03, -06, -08, -10, -11 ([decisioni approvate](M3_0_Decisions_Proposal.md)), D-M3-05 ([proposta d'ingresso](M3_Entry_Proposal.md) §8.2), [ADR-0003](adr/0003-m2-decisions-contracts.md), [ADR-0005](adr/0005-m2-4-inc4-entry-decisions.md), [ADR-0008](adr/0008-m2-5-cp3-adoptions.md). I seed `1`, `2` e `3` sono riservati alla prova finale (D-M3-10) e vietati per prove o tarature.

---

## 0. Scelte per il titolare (aggiornate al giro 3)

Le semplificazioni collegate sono in [`deferred_decisions.md`](deferred_decisions.md) (`SEM-33..SEM-39`). Le scelte 2 e 3 correggono le imprecisioni emerse nei giri 1–2 di revisione di Claude.

| Scelta | Raccomandazione (cosa sente e vede il giocatore) | Alternativa |
|---|---|---|
| **1. Cosa guida le minacce** (§1.1, §1.6) — *approvata il 2026-12-09* | **I quattro strumenti più la memoria dei temi (`Structural`), lasciando i modi più semplici nel jukebox (`--mapping`).** La famiglia nello slot segue quale strumento spinge o varia di più (cassa → onde e impulsi, accordi e basso → corridoi di pericolo, arpeggi → incroci a griglia, melodia → archi rotanti) e si spegne nei tratti in cui quello strumento tace; quando in fondo al brano ritorna il tema dell'inizio, ritorna anche la famiglia d'apertura (ruotata o specchiata). Con `--mapping` puoi confrontare nel jukebox anche «solo battito» e «solo strumenti» sullo stesso seed | Fermarsi ai soli quattro strumenti senza memoria dei temi, oppure togliere `--mapping` tenendo una sola opzione |
| **2. Quale brano suona nei 60–90 s** (§1.4) — *corretta sul registro e sul conteggio; approvata il 2026-12-10* | **Forma breve completa A–B–A′ di 10 frasi (40 battute in `4/4`, 69–81 s) scelta dal seed fra 1 536 profili tutti distinti (`1 536 / 1 536` musiche distinte).** Usa lo stesso motore e gli stessi suoni di M2.5. Il seed sceglie tempi (`112–150 BPM`), armonie, motivi, pause e **4 tonalità pari o più gravi del riferimento `Re4` di M2.5 (`Sib3..Re4`)**: così la melodia **non supera mai** l'altezza massima già ascoltata in M2.5 (`MIDI 84` con T3, `86` col generatore), due seed a caso hanno oltre il 99,9 % di probabilità di avere musica diversa (e sui 100 seed di prova `100..199` hanno `100 / 100` piani di minacce diversi), e il brano chiude con un vero finale | Tagliare i primi 75 s del brano fisso da 3 minuti di M2.5: zero lavoro sulla forma, ma tutti i seed avrebbero la stessa musica e si fermerebbero a metà della sezione B |
| **3. Quali BPM accetta lo scheduler in M3** (§2.3) — *corretto il motivo dei 40 BPM; approvata il 2026-12-10* | **Da 40 a 300 BPM per l'orologio di gioco** (mentre il brano `LevelFormM3_v1` da 40 battute usa `112–150 BPM` per stare nei `60–90 s`). `40 BPM` è una soglia pratica di design: un preavviso di 16 sedicesimi resta già fermo sullo schermo per `6,0 s` (e sotto `32 BPM` persino una forma minima di 3 frasi supererebbe i `90 s`). A `300 BPM` un sedicesimo dura ancora `50 ms` (`6` tick, pari a un dash) e il preavviso di `0,6 s` ci sta in `12` sedicesimi sui `16` ammessi; oltre `400 BPM` D-M3-03 scarterebbe tutti i pattern. Fuori da `[40, 300]` rifiuto immediato | Restringere l'orologio di gioco ai soli tempi medi (es. `80–180 BPM`), rimandando tempi lenti e molto veloci alle milestone degli archetipi |

---

## 1. D-M3-04 — Dalla musica ai pattern

### 1.1 Confronto delle tre strade e perimetro di M3

| Strada | Cosa sente e vede chi gioca | Costo in M3 | Rischio |
|---|---|---|---|
| **1. Solo battito** (`beat`) | Le minacce partono sui battiti ma ignorano gli strumenti e le sezioni: effetto metronomo scollegato dal brano | Minimo | Alto sul design: tradisce DESIGN §4.1 e §8.1–§8.5 |
| **2. Quattro ruoli** (`roles`) | La famiglia segue l'attività e la densità dei quattro strumenti (escludendo chi tace), ma senza memoria di forma: A′ non richiama A | Basso | Medio: spreca la struttura di frase e motivo già nota al planner (contro specifica §7.3) |
| **3. Ruoli + motivo e frase** (`structural`, **scelta**) | Come la 2, e in più riprende la famiglia d'apertura (ruotata o specchiata) quando ritorna il tema, specchia le forme quando il contorno melodico reale s'inverte, sposta la fase con il Pulso spostato e respira alle cadenze | Piccolo: una struct POD in `engine/core` popolata dopo `planPhrase` | Basso, tenendo **un solo pattern attivo per slot** |

**Quanto di «ricordare, sviluppare, sorprendere e ritornare» entra già in M3:**
- **Entra in M3 (a policy fissa):**
  - *ricordare e ritornare:* la famiglia e la figura base scelte sull'apertura di sezione vengono salvate e richiamate (con rotazione o specchio) quando la musica riprende l'apertura (`RecallSectionOpening` all'inizio di A′);
  - *sviluppare:* lungo ogni sezione una curva esplicita di tensione per frase (§1.4), l'ingresso della Trama, i cambi armonici e le trasformazioni melodiche effettivamente udite guidano famiglia, passi dei parametri e trasformazioni spaziali di D-M3-03;
  - *sorpresa controllata di forma:* l'ingresso in B (cambio di tempo, modo, armonia, contorno specchiato e spostamento metrico) **esclude la famiglia d'apertura di A** e cambia famiglia favorita e simmetria.
- **Resta fuori da M3 ([`deferred_decisions.md`](deferred_decisions.md)):**
  - *più pattern sovrapposti nello stesso slot:* **M4** (`SEM-33`, `SEM-10`);
  - *sorpresa adattiva, `PlayerModel` e budget condiviso di sorpresa* (specifica §16.13): **M6** (`SEM-37`);
  - *ascolto dell'esperto sulle nuove coppie di tempo e tonalità gravi* (`AGENTS §5.4` punto 5): **M6** (`SEM-39`);
  - *tabelle diverse per archetipo e verifica umana dei ritorni:* **M7** (`SEM-38`).

### 1.2 Il contratto: `PhraseMusicContext` disaccoppiato dall'audio

- **Verificato nel codice:**
  - `MusicIntentEvent` (`engine/audio/music_intent.h:28-41, 70`, `56` byte) e `ScheduledAudioEvent` (`music_intent.h:54-68, 71`, `<= 48` byte) non portano motivi, accordi o confini di frase e restano **invariati**.
  - `engine/generation` non deve dipendere da `engine/audio`, né `engine/audio` da `engine/generation` (specifica §21.2).
  - Quando `phrase.melodySource == MelodySource::AuthoredT3`, `MusicPlanner::applyMelodyTable` (`engine/audio/music_planner.cpp:2096-2186`) sostituisce interamente le note di `Vettore`, mentre `trace.winningTransformKind` conserva la ricetta scartata del generatore (`music_planner.cpp:1941`).
- **Scelta:**
  - Header puro **`engine/core/phrase_music_context.h`** (`cymatica::core::PhraseMusicContext`, `schema_version = 1`, POD `trivially_copyable` a dimensione fissa, zero puntatori, zero `#include` da `engine/audio`, zero allocazioni heap). **Tutti gli enum del sidecar sono definiti in `cymatica::core`** dentro lo stesso header (`PhraseCadenceGoal`, `PhraseMetricState`, `PhraseBassMode`, `PhraseMotifOrigin`, `PhraseMotifTransform`), con valori numerici `uint8_t` allineati 1:1 a quelli del planner e conversione esplicita verificata da `static_assert` in `MusicPatternBridge` (`DIF-M30M-17`). Così sia `cymatica_audio` (M3.2e) sia `cymatica_generation` (M3.3) dipendono solo da `cymatica_core`.
  - `MappingMode` (`BeatOnly`, `RoleIntent`, `Structural`) è una **configurazione del generatore** (`engine/generation/candidate_generator.h`), non un campo del dato musicale.
  - **Coerenza con ciò che si sente (`DIF-M30M-03`, `DIF-M30M-16`):** quando `trace.melodySource == AuthoredT3`, `MusicPatternBridge` **ignora** `trace.winningTransformKind` e popola `effectiveMotifTransform`, `motifOrigin` e `motifContourSign` dalla frase `t3-melody-v1` con **una regola univoca per sezione** (senza sovrapposizioni):
    - **in tutta la sezione B (`sectionIndex == 1`, frasi T3 `8..15`):** i gradi della tabella sono già specchiati (`7 − g`, `music_planner.cpp:2034`), quindi `effectiveMotifTransform` è **sempre `ContourInversion`** (`motifOrigin = SectionBase` alla prima frase di B, `PreviousWinner` nelle successive);
    - **nelle sole sezioni A e A′ (`sectionIndex != 1`):**
      - apertura di A (`0.0 S`, indice `0`) → `Identity` con `SectionBase`;
      - apertura di A′ (`2.0 S`, indice `16`, `kT3Melody[16] == kT3Melody[0]`, `music_planner.cpp:2046, 2062`) → `Identity` con `RecallSectionOpening` (`recallSectionIndex = 0`);
      - frasi sviluppate `SP` / `V` (`1, 2, 3, 6, 17, 18, 19, 22`) → `PassingOrnament` con `PreviousWinner`;
      - frase `0.4 S` / `2.4 S` (`4, 20`) → `Identity` con `PreviousWinner`; risposta `F` (`5, 21`) → `ModalTranspose` con `PreviousWinner`; chiusure `C` / `Z` (`7, 23`) → `Identity` con `SectionBase`;
    - `motifContourSign` (`-1`, `0`, `+1`) = segno di `lastEmittedVettoreMidi - firstEmittedVettoreMidi` nella frase (`0` se `< 2` note).

| Gruppo | Campi in `core::PhraseMusicContext` | Tipo e unità |
|---|---|---|
| **Coordinate di frase** | `schemaVersion` (`1`), `sectionIndex`, `phraseIndex`, `globalPhraseIndex`, `startBar`, `barCount` (`4`), `slotCount` (`1` o `2`), `barsPerSlot` (`2` o `4`) | `uint32_t` / `uint8_t` |
| **Griglia precalcolata dei sedicesimi** | `leadSixteenthCount` (`0..16`), `phraseSixteenthCount` (`1..128`, `64` in `4/4`), `sixteenthsPerBar[4]`, `gridSixteenthFrames[145]`, `startFrame`, `endFrame`, `barStartFrames[5]`, `transportEpoch` | `uint64_t` a `48 000 Hz` precalcolati dal `MusicClock`. **`gridSixteenthFrames[16]` vale sempre `startFrame`**, e `leadSixteenthCount = min(16, sedicesimi disponibili prima di startFrame)` (`0` alla frase `0`; `4` alla frase `1` in `1/16`; `16` a regime in `4/4`): prima dell'indice `16` sono validi gli indici **`[16 − leadSixteenthCount .. 15]`**, mentre gli eventuali indici inutilizzati **`[0 .. 16 − leadSixteenthCount)`** e `[16 + phraseSixteenthCount + 1 .. 144]` valgono **`0`**. Dopo l'indice `16`, `[16 .. 16 + phraseSixteenthCount]` contiene tutti i confini di sedicesimo della frase fino a `endFrame` |
| **Attività per ruolo e per slot** (`slot = 0..1`, `role = 0..3`) | `sixteenthOnsetMask[4][4]` (ruolo × battuta), `slotRoleOnsetCount[2][4]`, `slotTotalOnsets[2]`, `slotPitchSpanSemitones[2][4]`, `roleMeanVelocityMilli[4]` | Bitmask `uint32_t`; conteggi `uint16_t`; escursione `maxMidi - minMidi` nello slot `uint8_t` (`0` se `< 2` note); millesimi `uint16_t`. In `slotRoleOnsetCount` il basso (`VoiceLane::Bass`) somma in `Corpo` (D-M2-57) |
| **Armonia e basso per slot** | `slotChordChanges[2]` (`0..2`), `slotHasOpenPad[2]`, `bassMode` (`PhraseBassMode`: `None`/`Pedal`/`Cells`), `slotBassOnsetCount[2]`, `isFirstPhraseWithTrama` | `uint8_t` / `bool`. `slotChordChanges[s]` (M3.2e) conta le battute `b` dello slot in cui le **3 classi d'altezza MIDI effettive della triade** (`chordToneMidi % 12` per fondamentale, terza con eventuale `thirdChromaticOffset` e quinta; ignorando quindi la sola etichetta muta `HarmonicFunction`) differiscono dalla battuta immediatamente precedente (**confrontando la battuta `0` della frase con la battuta `3` della frase precedente**; `0` alla battuta `0` della frase `0`) |
| **Forma e motivo udito** | `targetTensionMilli` (`0..1000`), `cadenceGoal` (`PhraseCadenceGoal`), `metricState` (`PhraseMetricState`), `displacementSixteenths`, `rootMotifId`, `winningMotifId`, `motifOrigin` (`PhraseMotifOrigin`), `recallSectionIndex`, `effectiveMotifTransform` (`PhraseMotifTransform`), `motifContourSign`, `isFallbackPhrase`, `isPulsoMasked` | `int32_t`, enum `core::*` (`uint8_t`), ID `uint32_t`, `int8_t`, `bool` |

- **Proprietà e stabilità:** il Coordinatore possiede per valore i `PhraseMusicContext` delle frasi in orizzonte. I pattern generati da un contesto restano revocabili in `PlanScheduler` se e solo se `F_expose(P) >= F_now + M_op` (§2.1).

### 1.3 La tabella di scelta, il punteggio, le pause e le priorità

- **Ambito metrico di §1.3:** il layout a **2 slot di 2 battute** (`32` sedicesimi per slot) vale per il `4/4` di `LevelFormM3_v1` (`SEM-36`). Per metri più corti qualificati dallo scheduler (§2.3), uno slot copre `barsPerSlot = (sixteenthsPerBar >= 8) ? 2 : 4` battute, così ogni slot divide esattamente la frase di 4 battute (es. `24` sedicesimi in `3/8`, `16` in `2/4` o `4/8`, `4` nel caso limite diagnostico `1/16`).
- **Un solo pattern attivo per slot** (o `RecoveryWindow`). Tutte le **attivazioni** del pattern cadono in `[slotStartStep, slotEndStep)`, mentre una minaccia attivata verso fine slot può estendere il proprio `endFrame` nello slot successivo (entro il budget per-tick `[telegraphTick, endTick)` di D-M3-06; `endFrame` è cappato a `endOfFormFrame` nell'ultimo slot). Nel primo slot assoluto della partita (`globalPhraseIndex == 0`, slot `0`, `Intro`, DESIGN §10.1), in M3.3 il generatore sposta l'ancora del pattern a **battuta 1, battito 0** (sedicesimo `16`) e accetta solo candidati le cui attivazioni stanno nella battuta `1` (`[16, 32)`, scartando definizioni da `> 16` sedicesimi di attivazioni senza troncarle a metà), così ogni preavviso fino a `16` sedicesimi cade `>= frame 0` (D-M3-03).
- **Copertura reale dei tick nello slot (garanzia per il 60 % di D-M3-10, `DIF-M30M-15`):** per ogni definizione del catalogo M3 in `4/4`, l'**unione effettiva dei tick `[telegraphTick, endTick)` che cadono dentro i confini del proprio slot `[slotStartTick, slotEndTick)`** (escludendo la coda di preavviso nello slot precedente ed eventuali buchi interni fra ondate) deve coprire **almeno il `75 %` dei tick dello slot** (`>= 360` tick su `480` a `120 BPM`, dove `2` battute = `4,0 s` = `480` tick; nel solo slot `0` di `Intro`, `>= 50 %` dello slot, `>= 240` tick su `480`, perché le attivazioni partono a battuta `1`). Con `17` slot attivi su `20` (senza pause extra di budget), la copertura pesata per slot è `>= 62,5 %` e quella pesata sui tick reali delle quattro coppie `(BPM_A, BPM_B)` di `LevelFormM3_v1` è **`>= 62,3 % > 60 %`** (perché la sezione B più veloce non contiene pause). Se scattano pause aggiuntive di budget o se il pre-controllo esatto di D-M3-10 trova `< 3` famiglie o `< 60 %` dei tick coperti, **decide il pre-controllo fallendo esplicitamente come difetto del catalogo/generatore** (`InvalidGeneratedLevel`, mai ritentando di nascosto un altro seed).

| Famiglia | Ruolo guida (`leadRole`) | Punteggio intero di aderenza allo slot `roleFitScore(f, s) ∈ [0, 500]` (esclusa se `slotRoleOnsetCount[s][leadRole] == 0`) | Geometria e trasformazioni guidate dalla musica |
|---|---|---|---|
| `ExpandingRing` | `Pulso` | `clamp(200 + 25 * min(onsets[Pulso], 8) + ((sectionIndex == 0 && phraseIndex == 0 && s == 0) || metricState == Ritorno ? 100 : 0), 0, 500)` | Anelli/onde di **pericolo** (con varco) sui sedicesimi forti di `Pulso`; velocità da `targetTensionMilli` |
| `RadialPulse` | `Pulso` | `clamp(120 + 30 * min(onsets[Pulso], 10) + (metricState == Spostato ? 120 : 0), 0, 500)` | Raggi di dischi; numero raggi da `targetTensionMilli`; `spostamento in sedicesimi` = `displacementSixteenths` se `Spostato` |
| `NodalCorridor` | `Corpo` | `clamp(180 + 80 * min(slotChordChanges[s], 2) + (slotHasOpenPad[s] ? 80 : 0) + 15 * min(slotBassOnsetCount[s], 6) + (onsets[Trama] == 0 ? 80 : 0), 0, 500)` | Fasce/ file di **pericoli** (mai muri `Structure`, che in M3 sono fissi tutto il livello, D-M3-03) lungo `(n, m)` di Chladni (`1 <= n < m <= 8`), ricordati al ritorno della sezione |
| `CartesianCrossfire` | `Trama` | `clamp(100 + 25 * min(onsets[Trama], 14) + (isFirstPhraseWithTrama && s == 0 ? 90 : 0), 0, 500)` | Corsie ortogonali di **pericolo** sui sedicesimi di `Trama`; numero corsie dalla densità di `Trama`; `rotazione 90°` o `specchio` |
| `RotatingArc` | `Vettore` | `clamp(120 + 25 * min(onsets[Vettore], 8) + 15 * min(slotPitchSpanSemitones[s][Vettore], 12), 0, 500)` | Archi rotanti di **pericolo**; velocità/varco da `targetTensionMilli`; `specchio` (inversione del verso) se `effectiveMotifTransform == ContourInversion` o `motifContourSign < 0` |

**Quando scatta la pausa (`RecoveryWindow`, 3–4 slot su 20 = 15–20 %):**
1. **Chiusura e respiro musicale:** nello slot finale del livello (`phrase 9`, slot `1`, `CadenceGoal::ModalResolution`), nello slot `1` della frase senza cassa in A′ (`phrase 8`, slot `1`, quando `isPulsoMasked == true`), oppure se `isFallbackPhrase` è `SilentRecovery`. **Limite in A′:** in A′ può esserci **al massimo una pausa prima di quella finale**, così A′ mantiene sempre almeno 4 slot attivi su 6.
2. **Tetto di pressione continua (DESIGN §10.2, `DIF-M30M-14`):** dopo **6 slot attivi consecutivi**, il primo slot di fine frase (`s == 1`) diventa `RecoveryWindow`, **a meno che** una pausa della regola 1 non cada già entro i **3 slot successivi** (evitando pause ravvicinate come `15, 17, 19`). Su `LevelFormM3_v1` le pause cadono così a **`{7, 17, 19}`** con riposo della cassa (dopo il `7` i `6` slot pieni sono `8..13`; il primo `s == 1` sarebbe il `15`, soppresso perché il `17` dista `2 <= 3`) e a **`{7, 15, 19}`** senza riposo della cassa (il `19` dista `4 > 3`, quindi il `15` scatta e in A′ c'è quella sola pausa pre-finale): **3 slot su 20 (15 %)** in entrambi i casi.
3. **Ripiego di budget (D-M3-06):** se nessun candidato supera i vincoli duri del passo 1 sotto, lo slot diventa `RecoveryWindow` e registra il motivo.

**Ordine totale di priorità fra i vincoli in uno slot attivo:**
1. **Vincoli duri inviolabili:** geometria dentro `±383 u` e raggio `>= 6 u` post-trasformazione, preavviso `0,6 s .. 16` sedicesimi `>= frame 0` (D-M3-03), budget di pool e coda su `[telegraphTick, endTick)` (D-M3-06), `requires_dash == false` (D-M3-05), e `slotRoleOnsetCount[s][leadRole] > 0` (salvo in `MappingMode::BeatOnly`). Se l'insieme valido è vuoto → `RecoveryWindow`.
2. **Anti-ripetizione sugli ultimi 4 slot attivi (`PatternHistoryWindow`) e contrasto di sezione (`DIF-M30M-18`):** **`RecoveryWindow` non entra nella finestra** (quindi `t-1` e `t-2` sono gli ultimi due **slot attivi**, e una pausa non azzera il divieto di ripetizione).
   - *2a (normale):* scarta i candidati con `family == fam(t-1) == fam(t-2)` (mai `> 2` slot attivi di fila della stessa famiglia), con la stessa coppia `(patternId, trasformazione)` di `t-1`, **oppure — nel primo slot della sezione B (`sectionIndex == 1 && phraseIndex == 0 && s == 0`, solo `Structural`) — con `family == sectionAnchor[0].family`**, garantendo che l'ingresso in B cambi sempre famiglia rispetto all'apertura di A.
   - *2b (rilassamento tracciato se 2a svuota i candidati del passo 1):* ammette la stessa famiglia (incluso il contrasto in B) ma mantiene il divieto sulla stessa coppia `(patternId, trasformazione)` di `t-1` (registrando `AntiRepeatRelaxed`); se ancora vuoto → `RecoveryWindow`.
3. **Ritorno tematico (`motifOrigin == RecallSectionOpening` e `s == 0`, solo `Structural`):** se la famiglia salvata in `sectionAnchor[recallSectionIndex]` ha almeno un candidato che supera 1 e 2a (con trasformazione diversa dall'apertura originale, es. rotazione `90°` o `specchio`), viene scelta; altrimenti si registra `RecallSkipped` e si passa al passo 4.
4. **Punteggio intero totale (`0..1000`) e spareggio:**
   `totalScore = clamp(roleFitScore + (seenInCurrentSection ? 0 : 250) - (fam == fam(t-1) ? 450 : (fam == fam(t-2) ? 200 : 0)), 0, 1000)`. Vince il massimo; a parità, spareggio deterministico su `StreamId::Director` (§1.5).

### 1.4 Il brano del livello (`LevelFormM3_v1`, 60–90 s)

- **Verificato nel codice:**
  - `makeFixtureM24V1Form` dura `182,86 s` (`96` battute); per stare in `60–90 s` con `10` frasi (`40` battute = `160` semiminime in `4/4`), il BPM medio deve stare in `[106,7, 160,0] BPM`.
  - Nella fixture di M2.5 (`engine/audio/music_planner.cpp:807, 835`) **sia** l'inizio di B **sia** l'inizio di A′ hanno `delayCorpoOnsetByOneBeat = true` per non rubare le 2 voci del pad aperto cross-sezione tenuto per 1 battito dalla frase precedente, e la frase `0` ha `BassMode::None` (nessuna coppia in `bassPairs_[0]`).
  - Sul riferimento `Re4 (62)` di M2.5, il `Vettore` tocca `MIDI 84` con `t3-melody-v1` e `MIDI 86` col generatore; salire sopra `Re4` peggiorerebbe le lead acute segnalate dall'esperto a M2.5.6 (ADR-0007 §8.1), mentre `foldBass` (`music_planner.cpp:2208`) ripiega comunque il basso in `MIDI 28..39`.
- **Scelta (`LevelFormM3_v1`):** forma chiusa **A–B–A′ di 10 frasi = 40 battute in `4/4`**, usando `MusicPlanner::planPhrase` invariato (zero modifiche a `makeFixtureM24V1*` e ai golden di M2):
  - **A (frasi `0..2`, battute `0..11`):** tensioni **`0,20 → 0,35 → 0,45`**;
    - frase `0`: `SectionBase`, `maskTrama = true`, `BassMode::None`;
    - frase `1`: `PreviousWinner`, `maskTrama = false` (`isFirstPhraseWithTrama`), `BassMode::Cells` (salva coppia in `bassPairs_[1]`);
    - frase `2`: `SectionBase`, cadenza `ContrastShift`, `BassMode::Pedal`, pad aperto di Corpo nella battuta 3 con `NoteOff` a `frameAtBeat(12 * 4 + 1)` (1 battito dentro B);
  - **B (frasi `3..6`, battute `12..27`, cambio tempo e scala via `SetTempoMap`):** tensioni **`0,55 → 0,70 → 0,65 → 0,50`**, `CandidateRecipeSet::ContrastB` (con `bHarmony ∈ {1, 2}` le frasi `3..5` usano `chordsBLoop` e la frase `6` usa `chordsBCadence`, così il pad uscente resta sulla tonica di B come in `music_planner.cpp:795`);
    - frase `3`: `SectionBase`, **`delayCorpoOnsetByOneBeat = true`**, `BassMode::Pedal`, `Ancorato`;
    - frase `4`: `PreviousWinner`, `MetricState::Spostato`, `maskTrama = true` (rarefazione prima/durante lo spostamento, R-ROL-7), `BassMode::Cells`;
    - frase `5`: `PreviousWinner`, `MetricState::Ritorno`, `maskTrama = false`, `BassMode::Cells`;
    - frase `6`: `SectionBase`, cadenza `ContrastShift`, `BassMode::Pedal`, pad aperto di Corpo nella battuta 3 con `NoteOff` a `frameAtBeat(28 * 4 + 1)` (1 battito dentro A′);
  - **A′ (frasi `7..9`, battute `28..39`, ritorno tempo e scala di A via `SetTempoMap`):** tensioni **`0,35 → 0,45` (`0,25` se `maskPulso`) `→ 0,20`**, `CandidateRecipeSet::RepriseAPrime`;
    - frase `7`: `RecallSectionOpening` (`recallSection = 0`), **`delayCorpoOnsetByOneBeat = true`** (zero furti sul pad uscente da B), `maskTrama = true`, `BassMode::Pedal`;
    - frase `8`: `PreviousWinner`, `maskTrama = false`, `maskPulso` secondo variante, `BassMode::Cells` con **`bassCopyPairFrom = 1`** (copia la coppia effettivamente salvata dalla frase `1` di A, valida anche con `maskPulso = true`, `music_planner.cpp:2246`);
    - frase `9`: `SectionBase`, `CadenceGoal::ModalResolution`, `BassMode::Pedal`, `releaseLeadFrames = 400` prima dello `Stop`.
  Tutte e `10` le frasi mantengono `melodyFollowsChords = true` (D-M2-48) e i livelli `bassVelocity` per sezione della fixture (`music_planner.cpp:850, 856`).
- **Dimensioni estratte dal seed (`4 × 4 × 3 × 4 × 2 × 4 = 1 536` profili, tutti e `1 536` con musiche distinte):**
  1. **Tempi `(BPM_A, BPM_B)`:** `(112, 132)` → `80,52 s`; `(120, 140)` → `75,43 s`; `(126, 144)` → `72,38 s`; `(132, 150)` → `69,24 s` (sempre in **`[69,24 s, 80,52 s]`** $\subset [60, 90]\text{ s}$);
  2. **Tonalità A/A′ ↔ B tutte `<= Re4` (`0`, `-2`, `-3`, `-4` semitoni dal riferimento):** `(Re4 = 62 Dorico ↔ Sol3 = 55 Eolio)`, `(Do4 = 60 Dorico ↔ Fa3 = 53 Eolio)`, `(Si3 = 59 Dorico ↔ Mi3 = 52 Eolio)`, `(Sib3 = 58 Dorico ↔ Mib3 = 51 Eolio)`;
  3. **Armonia di B:** `bHarmony ∈ {0, 1, 2}` (D-M2-49);
  4. **Motivi base di A e B:** `DorianBase`/`AeolianBase` o cellula `AURA` (`2 × 2`);
  5. **Sorgente melodica:** `Generator` a catena oppure 10 frasi di `t3-melody-v1` (`{0, 2, 7}` in A, `{8, 10, 13, 15}` in B, `{16, 21, 23}` in A′);
  6. **Variante metrica e cassa:** spostamento di B a `2` o `3` sedicesimi (frase `4`); riposo del Pulso nella frase `8` attivo o spento (`2 × 2`).

**Validazione percettiva (AGENTS §5.1.2 e §5.4):** in M3.2e i WAV generati da CACP per `LevelFormM3_v1` sono verificati quantitativamente nel manifest e ascoltati tramite **sessione nuova e cieca dell'ascoltatore agente** (fuori dal repository, poiché l'autore non giudica da solo il proprio lavoro, AGENTS §5.4 punti 1, 4 e 7) sulle sole voci del suo ambito (forma A–B–A′, frasi, ritorni, armonia); il giudizio su registro delle tonalità più gravi e fluidità dei cambi di tempo resta riservato al playtest umano di M3.5 e al gate dell'esperto in M6 (`SEM-39`).

### 1.5 Determinismo, ripartizione dei 16 candidati e stream di `RandomKey`

A parità di `(runSeed, kPlannerPolicyVersion, gameplayPolicyVersion, catalogFingerprint64, mappingMode)` l'esito è bit-identico. In ogni slot il generatore costruisce al massimo **`kMaxPatternCandidatesPerSlot = 16`** candidati con **ripartizione round-robin per famiglia e per pattern** (`DIF-M30M-09`, `DIF-M30M-12`), così nessuna famiglia ammessa viene mai esclusa dall'ordine alfabetico:
1. Per ciascuna delle `5` famiglie in ordine enum canonico (`RadialPulse`, `CartesianCrossfire`, `ExpandingRing`, `RotatingArc`, `NodalCorridor`) il cui `leadRole` è attivo nello slot (tutte e `5` in `BeatOnly`), si raccoglie la lista non vuota delle definizioni del catalogo appartenenti a quella famiglia, ordinate per `patternId` lessicografico. Sia $F_{\text{elig}} \in [1, 5]$ il numero di famiglie con almeno una definizione.
2. Si scorrono le $F_{\text{elig}}$ famiglie **a giri round-robin** (`round = 0, 1, 2, ...`): al giro `round`, dalla famiglia $f$ (con $M_f$ definizioni) si estrae **un solo candidato**, sulla definizione di indice `round % M_f`, assegnandogli l'indice progressivo `candIdx` (`0..15`), e ci si ferma appena `candIdx == 16`.
   - I primi $F_{\text{elig}} \le 5$ candidati (`candIdx = 0 .. F_elig - 1`) coprono **sempre tutte le famiglie ammesse** (anche se il catalogo avesse `> 16` definizioni);
   - i posti restanti fino a `16` distribuiscono `3`–`4` varianti parametriche/trasformazioni per famiglia, ciascuna con la propria chiave `RandomKey`:

| Stream (`StreamId`) | Uso in M3 | `decisionId` (`deriveDecisionId`) e `sampleIndex` |
|---|---|---|
| `MusicForm` (`1`) | Scelta dimensioni elementari di `LevelFormM3_v1` (slot `100`: tempi `% 4`; `101`: toniche `% 4`; `102`: `auraMotifA % 2`; `103`: `auraMotifB % 2`; `104`: `melodySource % 2`; `105`: spostamento B `% 2`; `106`: riposo cassa A′ `% 2`); tie-break frasi in `MusicPlanner` (slot `1`) | `deriveDecisionId(0, 0, 0, 100..106, kPlannerPolicyVersion)`, `sampleIndex = 0` |
| `Harmony` (`2`) | Scelta di `bHarmony` per la sezione B di `LevelFormM3_v1` | `deriveDecisionId(1, 0, 12, 0, kPlannerPolicyVersion)`, `sampleIndex = 0` |
| `Director` (`4`) | Spareggio fra candidati a pari punteggio nello slot `s ∈ {0, 1}` della frase `(sec, phrase, startBar)` | `deriveDecisionId(sec, phrase, startBar, 200 + s, gameplayPolicyVersion)`, **`sampleIndex = candIdx` (`0..15`)** |
| `Pattern` (`5`) | Passi interi `0..passi` dei `P` parametri (ordinati per nome) e delle fino a `3` trasformazioni del candidato `candIdx` | `deriveDecisionId(sec, phrase, startBar, 300 + s * 16 + candIdx, gameplayPolicyVersion)`, **`sampleIndex = 0..P+2`** |

Nessun percorso legge `AudioHumanization` (`7`), `Vfx` (`8`) o `Cosmetic` (`9`).

### 1.6 Jukebox e `--mapping`

**Sì:** `GeneratorConfig::mappingMode` (`beat`, `roles`, `structural`, default `structural`) agisce dentro l'unico `CandidateGenerator` di M3.3:
- `structural`: usa l'intera regola di §1.3;
- `roles`: spegne il passo 3 (ritorno tematico) e la derivazione delle trasformazioni dal motivo, lasciando ruoli, densità, pause e anti-ripetizione;
- `beat`: spegne anche la distinzione fra i 4 ruoli (`roleFitScore` sostituito dalla sola densità totale `slotTotalOnsets[s]`, tutte le 5 famiglie ammesse con anti-ripetizione).

Rispetta D-M3-11: stesso audio, stesso scheduler, stesso renderer, zero percorsi dedicati al solo jukebox.

### Scheda riassuntiva D-M3-04

| Voce | Contenuto |
|---|---|
| **Scelta** | Sidecar POD puro `core::PhraseMusicContext` in `engine/core/phrase_music_context.h` con enum propri in `cymatica::core`, griglia dei sedicesimi precalcolata (`[16 − lead .. 16 + phraseSteps]`) e motivo derivato univocamente (`ContourInversion` su tutta B con `AuthoredT3`); `MappingMode` nella config del generatore; fino a `16` candidati/slot ripartiti **round-robin per famiglia**; 1 pattern di pericolo per slot con formula intera `0..500`, copertura intra-slot `>= 75 %` (`>= 50 %` in `Intro`), contrasto d'apertura in B, pause non contate in `PatternHistoryWindow` e al massimo 1 pausa pre-finale in A′ (`{7, 17, 19}` o `{7, 15, 19}`); brano `LevelFormM3_v1` di 10 frasi (`40` battute `4/4`, `69,24–80,52 s`, `1 536 / 1 536` musiche distinte) con tonalità `<= Re4` e `delayCorpoOnsetByOneBeat` in B e A′ |
| **Motivo** | Lega ciò che si vede a ciò che davvero suona senza dipendenze circolari `audio ↔ generation`, evita furti di voce su Corpo e innalzamenti di registro sulle lead, e garantisce la validità D-M3-10 |
| **Alternative scartate** | Puntatore `MusicClock*` nel sidecar (accoppia `generation` ad `audio`); leggere `trace.winningTransformKind` con `AuthoredT3` attiva (segue un motivo non udito); tonalità sopra `Re4` (alzano il Vettore fino a `MIDI 89`); tagliare la fixture a 75 s (uguale fra seed e senza finale) |
| **Contratti toccati** | `engine/core/phrase_music_context.h` (M3.1); ponte e `LevelFormM3_v1` in `engine/audio/` (M3.2e); `GeneratorConfig` in `engine/generation/` (M3.1/M3.3); campi `gameplay_policy_version`, `mapping_mode`, `catalog_fingerprint` in `RunRecord` e manifest CACP. Invariati `MusicIntentEvent`, `ScheduledAudioEvent` e i golden di M2 |
| **Valori iniziali (non `validated`)** | Slot `4/4` = `2` battute (`32` sedicesimi), copertura intra-slot `>= 75 %` (`>= 50 %` in `Intro`); max `16` candidati/slot round-robin per famiglia; inizio attivazioni a battuta `1` battito `0`; pause dopo `6` slot pieni (soppresse entro `3` slot da una pausa musicale → `{7, 17, 19}` o `{7, 15, 19}`); `10` frasi `3 + 4 + 3`, tempi `(112,132)..(132,150)` BPM, toniche `Sib3..Re4` |
| **Come si verifica** | 1) **Test falsificabile `AuthoredT3`:** con `melodySource == AuthoredT3`, tutte e 4 le frasi di B espongono `ContourInversion` e alterare la ricetta scartata del generatore non cambia `PhraseMusicContext`. 2) **Test falsificabile round-robin, silenzio e zero furti:** anche con `>= 16` pattern di una sola famiglia nel catalogo, lo slot prova tutte le famiglie ammesse; `0` `CartesianCrossfire` con `Trama` muta; apertura di B sempre diversa dall'apertura di A; `0` furti Regola 2 su Corpo; Vettore `<= MIDI 86` su tutti i `1 536` profili. 3) **Test su 100 seed (`100..199`) + ascolto cieco CACP WAV** (AGENTS §5.4) in M3.2e |
| **Sotto-fase** | Header in **M3.1**; ponte, `LevelFormM3_v1` e ascolto WAV CACP in **M3.2e** (Gemini); generatore in **M3.3**; integrazione e jukebox in **M3.4** |

---

## 2. D-M3-07 — Con quanto anticipo si fissa il piano

### 2.1 Partizione unica impegno / revoca (Specifica §14.1)

Per non avere zone grigie né sottrarre due volte `L_audio` (`DIF-M30M-01`), audio e pattern usano ciascuno **una sola disuguaglianza complementare** (`<` fissato, `>=` revocabile) riferita al cursore corrente $F_{\text{now}} = \max(400 \cdot k_{\text{sim}},\; F_{\text{render}})$:

1. **Lato audio (`AudioScheduler` → SPSC da 256 posti):**
   - **Impegno fisico nel motore:** `AudioScheduler::dispatchDueEvents` spinge un evento nella SPSC quando `sampleFrame <= F_render + L_audio` (`L_audio = 7 200` frame = `150 ms`, `engine/audio/audio_scheduler.cpp:128-138`), dopo di che non è più revocabile.
   - **Taglio di revoca del coordinatore:** quando il coordinatore ripianifica la coda a $F_{\text{now}}$, fissa `audioCutFrame = F_now + L_audio + M_op` (`16 800` frame = `350 ms`, con `M_op = 9 600` frame = `200 ms`):
     - `sampleFrame < audioCutFrame` → **fissato** (conservato, insieme ai `NoteOff` delle note già fissate);
     - `sampleFrame >= audioCutFrame` → **revocato** (`AudioScheduler::revokeFromFrame(audioCutFrame)`).
2. **Lato gameplay (`PlanScheduler`, pattern atomico $P$ nello slot):**
   - Ogni pattern $P$ ha un **istante di prima esposizione** $F_{\text{expose}}(P) = \min_{h \in P} F_{\text{tel}}(h)$ (in M3 non esistono SFX dedicati sul preavviso, `SEM-35`; se M5 ne introdurrà uno a $F_{\text{sfx}}$, entrerà nel minimo come $\max(0, F_{\text{sfx}} - L_{\text{audio}})$).
   - **Impegno in simulazione:** dal passo $k_{\text{expose}} = \text{sampleFrameToTick}(F_{\text{expose}}(P))$ (`400 * k_sim >= F_expose(P)`) il primo preavviso di $P$ compare e occupa il posto nel pool (D-M3-02, D-M3-06; DESIGN §9.3).
   - **Taglio di revoca del coordinatore a $F_{\text{now}}$:** `patternCutFrame = F_now + M_op` (`9 600` frame = `200 ms`):
     - `F_expose(P) < patternCutFrame` → **pattern fissato intero** (nessuna sua minaccia può cambiare);
     - `F_expose(P) >= patternCutFrame` → **pattern revocabile intero** (`PlanScheduler::revokeFromExposeFrame(patternCutFrame)`).

Non esiste alcun intervallo intermedio: a ogni istante $F_{\text{now}}$ ogni pattern in coda è o fissato o revocabile.

### 2.2 Valori iniziali dell'orizzonte fisso e di quello modificabile

Poiché un pattern $P$ è atomico sull'intero slot di durata $D_{\text{slot}}$ (`2` battute nei metri con `>= 8` sedicesimi/battuta come `4/4`, `3/4`, `2/4`, `5/8`; `4` battute nei metri con `< 8` sedicesimi/battuta come `3/8` o `1/16`), appena `F_expose(P)` scende sotto `F_now + M_op` restano fissate tutte le attivazioni dello slot fino a `< F_slot + D_slot`. Tutte le soglie sono calcolate direttamente sui **frame esatti del `MusicClock`**, tenendo conto anche del fatto che in un passaggio **lento → molto veloce** (es. `60 → 121 BPM`, dove il tempo più che raddoppia) lo slot appena fissato ha la durata $D_{\text{slot}}$ della frase lenta già in coda, non quella più corta della frase nuova (`DIF-M30M-13`):

- Per una frase futura $P = [\text{startFrame}, \text{endFrame})$ di durata $D_{\text{phrase}}(P) = \text{endFrame} - \text{startFrame}$, sia $F_{16/16\text{ prima}}(\text{clock}, P.\text{startFrame})$ il frame ottenuto risalendo di `min(16, disponibili)` sedicesimi sul `MusicClock` prima di `P.startFrame` (`0` per la frase `0`), e sia $D_{\text{slot, max}}(P)$ il **massimo $D_{\text{slot}}$ fra $P$ e tutte le frasi già in coda non ancora terminate a $F_{\text{now}}$**. Il primo punto di blocco possibile della frase è:
  $$F_{\text{first\_lock}}(P) = \min\Big(\max(0,\; P.\text{startFrame} - L_{\text{audio}}),\;\; F_{16/16\text{ prima}}(\text{clock}, P.\text{startFrame})\Big)$$
- **Regola di avanzamento della pianificazione:** a ogni passo $F_{\text{now}}$, **finché restano frasi del livello non ancora pianificate**, il coordinatore pianifica in ordine la prossima frase $P$ finché:
  $$F_{\text{first\_lock}}(P) \le F_{\text{now}} + M_{\text{op}} + H_{\text{mutable, min}}(P), \qquad H_{\text{mutable, min}}(P) = \max\big(D_{\text{phrase}}(P),\; D_{\text{slot, max}}(P) + 48\,000\big)$$
  Questa singola regola garantisce algebricamente — a tempo costante in tutti i metri supportati e, in presenza di cambi di tempo lento → veloce (anche oltre il raddoppio, come `60 → 121 BPM` o `40 → 300 BPM`), in tutti i metri con **`>= 6` sedicesimi/battuta** (`4/4`, `3/4`, `2/4`, `6/8`, `5/8`, `3/8`, che coprono l'intera musica di M3 e dove a `<= 300 BPM` una frase di 4 battute dura sempre `>= 57 600 > 48 000` frame) — che **finché restano frasi da pianificare** oltre l'ultima attivazione possibile dello slot appena fissato ($H_{\text{commit, act}}$) restino **sempre già pianificati e revocabili almeno $48\,000\text{ frame} = 1{,}000\text{ s}$** di piano (`>= 2` battute intere in tutti i profili `4/4` e `3/4` a tempo costante; una volta pianificata l'ultima frase del livello, la coda residua si consuma naturalmente fino a `endOfFormFrame`).

| Componente | Simbolo | Frame audio (48 kHz) | Tempo / tick (120 Hz) | Battute in `4/4` a 120 BPM (`96 000` frame/batt.) | Ruolo |
|---|---|---:|---:|---:|---|
| **1. Anticipo dell'audio** | $L_{\text{audio}}$ | `7 200` | `150 ms` (`18` tick) | `0,075` batt. | Finestra SPSC di `AudioScheduler` (`audio_scheduler.h:16`, D-M2-03) |
| **2. Preavviso** (min .. max) | $T_{\text{tel}}$ | `28 800` .. $\Delta F_{16/16}$ (`96 000` a 120 BPM) | `600 ms` (`72` tick) .. `16` sedicesimi (`2,000 s` a 120 BPM) | `0,300` (`0,3125` su griglia) .. `1,000` batt. | D-M3-03 (`0,6 s` .. `16` sedicesimi sul `MusicClock`) |
| **3. Margine operativo** | $M_{\text{op}}$ | `9 600` | `200 ms` (`24` tick) | `0,100` batt. | Copre catch-up fino a `16` tick (`133,3 ms`, `fixed_step.h:11`), buffer WASAPI e calcolo |
| **Taglio revoca audio / pattern** | `audioCut` / `patternCut` | `F_now + 16 800` / `F_now + 9 600` | `350 ms` / `200 ms` | `0,175` / `0,100` batt. | Soglie esatte di `revokeFromFrame` / `revokeFromExposeFrame` |
| **Orizzonte fisso sull'inizio slot** | $H_{\text{commit, slot}} = M_{\text{op}} + \Delta F_{16/16}$ | **`105 600`** (a 120 BPM; `38 400` con $T_{\text{tel,min}}$) | **`2,200 s`** (`264` tick) | **`1,100` batt.** | Uno slot che inizia entro questa distanza può avere il preavviso già sotto `patternCut` |
| **Orizzonte fisso sull'ultima attivazione dello slot** | $H_{\text{commit, act}} = H_{\text{commit, slot}} + D_{\text{slot}}$ | **`297 600`** (a 120 BPM, slot `2` batt. = `192 000`) | **`6,200 s`** (`744` tick) | **`3,100` batt.** | Massima distanza di un'attivazione appartenente a uno slot atomico già fissato |
| **Orizzonte totale pianificato** (min .. max a regime) | `plannedEnd - F_now` | **`489 600` .. `873 600`** (a 120 BPM; `768 000` a `frame 0`) | **`10,200` .. `18,200 s`** | **`5,100` .. `9,100` batt.** (`2`–`3` frasi in coda) | Frase `P` pianificata appena `F_first_lock(P) <= F_now + M_op + H_mutable,min` |
| **Coda modificabile netta** (oltre $H_{\text{commit, slot}}$ / oltre $H_{\text{commit, act}}$) | — | $\ge$ **`384 000`** / $\ge$ **`192 000`** (a 120 BPM) | $\ge$ **`8,000 s`** / $\ge$ **`4,000 s`** | $\ge$ **`4,000` batt.** (inizi slot) / $\ge$ **`2,000` batt.** (attivazioni) | Almeno `1` frase di inizi slot e `1` intero slot di attivazioni sempre revocabili |

### 2.3 I tempi estremi e i metri supportati dallo scheduler in M3

- **Limiti verificati:**
  1. **Muro algebrico di D-M3-03 (`400 BPM`):** in `MusicClock::frameAtBeatStep` (`engine/audio/music_clock.cpp:198-203`), `16` sedicesimi durano $\lfloor 11\,520\,000 / B \rfloor$ frame in qualunque metro: `28 800` frame (`0,600 s`) a `400 BPM`, `28 728 < 28 800` a `401 BPM` (scarto del 100 % dei pattern).
  2. **Massimo dello scheduler in M3 (`300 BPM`):** `1` sedicesimo = `2 400` frame = `50,0 ms` = `6` tick esatti; `0,6 s` richiedono `12` sedicesimi sui `16` disponibili; densità SPSC in `7 200` frame (`3` sedicesimi) ampiamente sotto il limite di `128` eventi (`music_planner.h:344`).
  3. **Minimo dello scheduler in M3 (`40 BPM`, distinto dai `112–150 BPM` di `LevelFormM3_v1`):** soglia di design scelta perché a `40 BPM` un preavviso massimo di `16` sedicesimi dura già `6,000 s` sullo schermo e un pad aperto di frase + 1 battito dura `25,5 s` (sotto il backstop `kMaxLeaseDurationFrames = 3 456 000` frame = `72,0 s` di `voice_allocator.h:163`). *(Nota aritmetica: il limite sotto cui una forma minima di 3 frasi in `4/4` supera i `90 s` cade più in basso, a `32,0 BPM`, mentre la forma da 10 frasi `LevelFormM3_v1` richiede un tempo medio in `[106,7, 160,0] BPM` ed è ristretta a `112–150 BPM`.)*
  4. **Metri diversi dal `4/4` e cambi di tempo lento → veloce:** a tempo costante lo scheduler e la regola §2.2 supportano tutti i metri di `MusicClock` con denominatore `2, 4, 8, 16` e `<= 32` sedicesimi/battuta (`music_planner.cpp:585`), scalando automaticamente il numero di frasi `K >= 2` in staging (fino a `12` frasi nel caso limite diagnostico `1/16` a `300 BPM`, dove 1 frase dura `9 600` frame). Con cambi di tempo **lento → molto veloce** (es. `112 → 150 BPM` o oltre il raddoppio `60 → 121 BPM`), grazie a $F_{16/16\text{ prima}}$ sul `MusicClock` e a $D_{\text{slot, max}}(P)$ la garanzia `>= 48 000` frame di coda revocabile vale in tutti i metri con **`>= 6` sedicesimi/battuta** (`4/4`, `3/4`, `2/4`, `6/8`, `5/8`, `3/8`), finché restano frasi da pianificare. Tempi `< 40` o `> 300 BPM` sono rifiutati fail-fast dal coordinatore (`UnsupportedGameplayTempo`).

| Profilo (`BPM`, metro, `slot`) | 1 battuta (frame / s) | 1 sedicesimo (frame / tick) | Preavviso su griglia: min → max (sed. / frame) | $H_{\text{commit, slot}}$ / $H_{\text{commit, act}}$ (frame / batt.) | $H_{\text{plan}}$ min a regime (`plannedEnd - F_now`, frame / batt. / frasi $K_0$ a `t=0`) | Coda revocabile netta oltre $H_{\text{commit, slot}}$ / oltre $H_{\text{commit, act}}$ (frame / batt.) |
|---|---:|---:|---:|---:|---:|---:|
| **`40 BPM`, `4/4`** (slot `2` batt.) | `288 000` (`6,000 s`) | `18 000` (`45,0` tick) | `2` (`36 000`) → `16` (`288 000`) | `297 600` (`1,033`) / `873 600` (`3,033`) | `1 449 600` (`5,033` batt., $K_0 = 2$) | `1 152 000` (`4,000`) / `576 000` (`2,000`) |
| **`60 BPM`, `4/4`** (slot `2` batt.) | `192 000` (`4,000 s`) | `12 000` (`30,0` tick) | `3` (`36 000`) → `16` (`192 000`) | `201 600` (`1,050`) / `585 600` (`3,050`) | `969 600` (`5,050` batt., $K_0 = 2$) | `768 000` (`4,000`) / `384 000` (`2,000`) |
| **`120 BPM`, `4/4`** (slot `2` batt.) | `96 000` (`2,000 s`) | `6 000` (`15,0` tick) | `5` (`30 000`) → `16` (`96 000`) | `105 600` (`1,100`) / `297 600` (`3,100`) | `489 600` (`5,100` batt., $K_0 = 2$) | `384 000` (`4,000`) / `192 000` (`2,000`) |
| **`240 BPM`, `4/4`** (slot `2` batt.) | `48 000` (`1,000 s`) | `3 000` (`7,5` tick) | `10` (`30 000`) → `16` (`48 000`) | `57 600` (`1,200`) / `153 600` (`3,200`) | `249 600` (`5,200` batt., $K_0 = 2$) | `192 000` (`4,000`) / `96 000` (`2,000`) |
| **`300 BPM`, `4/4`** (slot `2` batt.) | `38 400` (`0,800 s`) | `2 400` (`6,0` tick) | `12` (`28 800`) → `16` (`38 400`) | `48 000` (`1,250`) / `124 800` (`3,250`) | `201 600` (`5,250` batt., $K_0 = 2$) | `153 600` (`4,000`) / `76 800` (`2,000`) |
| **`120 BPM`, `3/4`** (slot `2` batt.) | `72 000` (`1,500 s`) | `6 000` (`15,0` tick) | `5` (`30 000`) → `16` (`96 000`) | `105 600` (`1,467`) / `249 600` (`3,467`) | `393 600` (`5,467` batt., $K_0 = 2$) | `288 000` (`4,000`) / `144 000` (`2,000`) |
| **`240 BPM`, `3/8`** (slot `4` batt.) | `18 000` (`0,375 s`) | `3 000` (`7,5` tick) | `10` (`30 000`) → `16` (`48 000`) | `57 600` (`3,200`) / `129 600` (`7,200`) | **`177 600` (`9,867` batt., $K_0 = 3$)** | `120 000` (`6,667`) / **`48 000` (`2,667`)** |

### 2.4 Cambio di tempo dopo che una minaccia è stata fissata

1. **Cambio di tempo previsto nella forma (A → B e B → A′ in M3):** il `MusicClock` di pianificazione possiede già tutti i segmenti prima di generare le frasi (`ADR-0005 D-M2-09`). `gridSixteenthFrames` attraversa il confine senza errori: le attivazioni cadono già sulla nuova griglia e l'incremento di `transportEpoch` non tocca né minacce né comandi (D-M3-02).
2. **Cambio di tempo sopravvenuto dopo l'impegno di un pattern (`F_expose(P) < F_now + M_op`):**
   - **Ogni minaccia del pattern già fissato resta immobile ai propri `telegraphFrame`, `activationFrame` ed `endFrame` (e relativi tick):** spostarla altererebbe il riempimento del preavviso già promesso (contro DESIGN §9.3, §9.5.1 e specifica §12.5) e la scollerebbe dalle note audio già nella SPSC (ADR-0003 D-M2-04 §6).
   - **Se l'attivazione non cade più sulla nuova griglia dei sedicesimi:** è l'unica eccezione ammessa alla griglia di D-M3-03 (specifica §4.3). La conformità di griglia vale rispetto alla mappa/epoch con cui il pattern è stato impegnato, marcandolo con `committedBeforeTempoChange = true` nel trace/manifest.
   - **Coda revocabile:** tutti i pattern con `F_expose(P) >= F_now + M_op` (e gli eventi audio con `sampleFrame >= F_now + L_audio + M_op`) vengono revocati interi e rigenerati sulla nuova mappa di tempo.

### 2.5 Chi arriva tardi: Pure Seed e fuori (Specifica §14.6 e §15.9)

Se il cursore raggiunge la scadenza di pubblicazione di uno slot/frase senza piano pronto:
- **Fuori da Pure Seed (§14.6):** audio e simulazione non si fermano mai; lo slot usa `RecoveryWindow` (zero nuove minacce) e, se manca anche la frase musicale, la scala di fallback di `MusicPlanner::buildFallbackLevel` (`PadSustainOnly` o `SilentRecovery`, `music_planner.cpp:1461-1515`); le proposte tardive sono scartate senza consumare ID (§8.6); `RunRecord` registra `planner_deadline_miss` e l'exact replay riproduce il fallback impegnato.
- **In Pure Seed e in Headless (§15.9, AGENTS §3):** budget logico fisso; in Headless l'orologio virtuale non scade mai; in Pure Seed dal vivo uno sforamento della scadenza (o una `technical_suspension` oltre `16` tick) imposta **`RunRecord::pureSeedEligible = false` prima** di applicare il fallback, proseguendo come sessione non confrontabile.

### 2.6 Quanto anticipo dà oggi il `MusicPlanner` (verificato nel codice)

| Componente nel codice (`bfb9c11`) | File e righe | Anticipo verificato oggi |
|---|---|---|
| `MusicPlanner::planPhrase` | `engine/audio/music_planner.h:622, 642-647`; `music_planner.cpp:1535, 1556, 1589` | Nessun timer proprio: funzione sincrona chiamata dal Coordinatore; rifiuta note `< max(phrase.startFrame, committedHorizonFrame)` e `> 128` eventi SPSC in `lookaheadFrames` (`7 200` frame = `150 ms`) |
| `AudioScheduler` | `engine/audio/audio_scheduler.h:16`; `audio_scheduler.cpp:87-149` | Trattiene la coda revocabile in `stagedEvents_` (`revokeFromFrame`) e invia alla SPSC da `256` posti di `AudioEngine` solo gli eventi entro **`7 200` frame (`150 ms` = `18` tick)** da `renderCursor` |
| `FixtureCoordinator` (offline e device WASAPI) | `engine/audio/audio_probe.cpp:2031, 2045-2048, 2080-2083, 2625, 3435, 3521-3534` | A `frame 0` pianifica **2 frasi (`768 000` frame = `16,0 s` a 120 BPM)**. A regime pianifica la frase `N+1` quando `currentFrame >= phrases_[N].startFrame` (`horizon = currentFrame + 7 200`): anticipo fra **1 e 2 frasi**, cioè **`384 000 .. 768 000` frame (`8,00 .. 16,00 s`)** a 120 BPM e **`329 142 .. 658 285` frame (`6,86 .. 13,71 s`)** a 140 BPM (`> 6,83 s` sul device WASAPI). Invia `SetTempoMap` **1 battuta prima** (`2,00 s` / `1,71 s`) |
| `planner_probe_v1` | `engine/audio/audio_probe.cpp:1510-1520, 1735` | Pianifica offline tutte e 2 le frasi (`8` battute = `14,86 s`) prima del render |
| `apps/cymatica_game/main.cpp` | `apps/cymatica_game/main.cpp:498-607` | **Zero:** l'app interattiva usa ancora solo il tono diagnostico `220/440 Hz` e non istanzia `MusicPlanner` né `AudioScheduler` (integrazione in M3.4) |

### Scheda riassuntiva D-M3-07

| Voce | Contenuto |
|---|---|
| **Scelta** | Partizione unica senza zona grigia: audio revocabile se `sampleFrame >= F_now + L_audio + M_op` (`16 800` frame), pattern atomico revocabile se `F_expose(P) >= F_now + M_op` (`9 600` frame); finché restano frasi non pianificate, avanzamento sul `MusicClock` ogni volta che `F_first_lock(P) <= F_now + M_op + max(D_phrase(P), D_slot,max(P) + 48 000)`, garantendo `>= 48 000` frame (`1,0 s`) di coda revocabile oltre lo slot impegnato anche su salti `60 → 121 BPM`; scheduler qualificato su `[40, 300] BPM` e metri con `<= 32` sedicesimi/battuta; pattern fissati immobili su `SetTempoMap` sopravvenuto (`committedBeforeTempoChange`); ritardo con `RecoveryWindow` + fallback musicale e `pureSeedEligible = false` in Pure Seed |
| **Motivo** | Elimina ogni ambiguità o doppio conteggio tra impegno e revoca, tiene conto della durata intera dello slot atomico e dei cambi lento → veloce direttamente sui frame del `MusicClock`, e scala automaticamente a `K >= 2` frasi nei metri brevi e veloci |
| **Alternative scartate** | Due soglie diverse per impegno e revoca (creano una zona morta); ignorare la durata dello slot atomico in $H_{\text{commit, act}}$ (lascia meno di 1 battuta revocabile a fine frase); calcolare l'anticipo con un solo BPM scalare (sottostima i passaggi lento → veloce); spostare una minaccia già in preavviso su cambio tempo (viola DESIGN §9.3) |
| **Contratti toccati** | `PlanScheduler` (`stagePattern`, `revokeFromExposeFrame`, `patternCutFrame`) in M3.1 / M3.2b; trigger d'orizzonte sul `MusicClock` e filtro `[40, 300] BPM` in M3.2e; `RunRecord` (`planner_deadline_miss`); manifest CACP (`committed_before_tempo_change`, orizzonti) |
| **Valori iniziali (non `validated`)** | `L_audio = 7 200` frame (`150 ms`); `M_op = 9 600` frame (`200 ms`); `audioCut = F_now + 16 800`; `patternCut = F_now + 9 600`; `H_mutable,min(P) = max(D_phrase(P), D_slot,max(P) + 48 000)`; range scheduler `[40, 300] BPM`, `<= 32` sedicesimi/battuta; invio `SetTempoMap` `>= max(1 battuta, 16 800 frame)` prima del confine |
| **Come si verifica** | 1) **Test falsificabile di partizione e coda revocabile:** a ogni tick di una corsa a `120 BPM 4/4`, `240 BPM 3/8` e, in `4/4`, a cavallo di `112 → 150 BPM` e `60 → 121 BPM`, verificare `isCommitted(P) == !isRevocable(P)` e, **finché restano frasi non ancora pianificate**, che la coda pianificata revocabile oltre $H_{\text{commit, act}}$ copra sempre `>= 48 000` frame (`>= 192 000` in `120 BPM 4/4` costante). 2) **Test falsificabile cambio tempo post-commit:** un pattern con `F_expose < F_now + 9 600` resta al frame esatto mentre uno con `F_expose >= F_now + 9 600` viene revocato e riallineato. 3) **Test limiti e ritardo:** `39` e `301 BPM` rifiutati; ritardo → `RecoveryWindow` e `pureSeedEligible == false` in Pure Seed |
| **Sotto-fase** | Contratti in **M3.1**; coda e revoca atomica in **M3.2b**; calcolo orizzonti sul `MusicClock` e validazione BPM in **M3.2e** (Gemini); ciclo di gioco in **M3.4** |

---

## 3. Note tecniche proposte per `docs/M3_Entry_Proposal.md` §3.2

| ID | Sotto-fase | Cosa verificare | Origine | Esito |
|---|---|---|---|---|
| NT-13 | M3.2e | `LevelFormM3_v1` (10 frasi, 40 battute): tutti i `1 536` profili producono `1 536` impronte musicali distinte, zero furti Regola 2 su Corpo ai confini di sezione e nota massima del Vettore `<= MIDI 86`; su 100 seed (`100..199`, mai `1..3`) durata in `[60,0, 90,0] s`, `Applied` sui due `SetTempoMap`, `>= 90` impronte musicali distinte, golden di M2 invariati e ascolto cieco CACP WAV (AGENTS §5.4) registrato | D-M3-04 | aperta |
| NT-14 | M3.2e, M3.3 | Isolamento stream, `AuthoredT3`, cambi d'accordo e `--mapping`: consumare `Vfx`/`Cosmetic`/`AudioHumanization` non cambia contesto né minacce; `slotChordChanges` ignora i soli cambi di `HarmonicFunction` a parità di classi d'altezza della triade; con `AuthoredT3` attiva tutte e 4 le frasi di B espongono `ContourInversion` e alterare la ricetta scartata del generatore non cambia `PhraseMusicContext`; sul seed `100` `beat`, `roles` e `structural` danno audio identico e tre piani di minacce diversi | D-M3-04, D-M3-11 | aperta |
| NT-15 | M3.3 | Su 100 seed (`100..199`), `100/100` piani di minacce distinti, tutti validi per D-M3-10 (`>= 3` famiglie, copertura unione tick `>= 60 %`; un livello sotto soglia fa fallire il controllo), slot `0` (`Intro`) con sole definizioni che attivano in `[16, 32)` (zero attivazioni `< frame 28 800`), apertura di B sempre diversa dall'apertura di A in `Structural`, pause in `{7, 17, 19}` o `{7, 15, 19}` (non contate in `PatternHistoryWindow`), zero famiglie il cui ruolo guida tace nello slot e ripartizione round-robin fra famiglie dei fino a `16` candidati/slot con chiavi distinte | D-M3-04 | aperta |
| NT-16 | M3.2b, M3.2e | A tempo costante su `40..300 BPM` in `4/4`, `3/4`, `3/8` (e metro minimo `1/16`, `K = 12`) e, in `4/4` (e metri con `>= 6` sed./batt.), sui cambi lento → veloce `112 → 150 BPM` e `60 → 121 BPM`, finché restano frasi non ancora pianificate il coordinatore mantiene sempre `>= 48 000` frame di coda revocabile oltre $H_{\text{commit, act}}$ e zero consegne tardive; `BPM < 40` o `> 300` rifiutati | D-M3-07 | aperta |
| NT-17 | M3.2b, M3.2e | Partizione esatta `F_expose < F_now + 9 600` (fissato) contro `>=` (revocabile): un `SetTempoMap` sopravvenuto lascia invariati al frame i pattern fissati (`committedBeforeTempoChange`) e revoca/riallinea sulla nuova griglia tutti quelli revocabili | D-M3-07 | aperta |
| NT-18 | M3.2b, M3.4 | Con consegna del piano ritardata oltre la scadenza, scatta `RecoveryWindow` + fallback musicale senza bloccare audio o tick, registrando `planner_deadline_miss` e impostando `pureSeedEligible = false` in Pure Seed | D-M3-07 | aperta |
