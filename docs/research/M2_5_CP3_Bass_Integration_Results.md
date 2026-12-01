# CP-3, D-M2-57: basso dentro Corpo nel motore — risultati

- **Decisione:** [ADR-0008](../adr/0008-m2-5-cp3-adoptions.md) D-M2-57. **Verifiche B1–B7** dichiarate in `docs/progress.md` (2026-12-01) prima del codice. Slot scelto dalla [misura dello slot](M2_5_CP3_Slot_Occupancy_Results.md).
- **Dati:** [controllo del piano](experiments/m25_cp3_bass_integration/plan_check.json) e [misure audio](experiments/m25_cp3_bass_integration/integrated_measures.json), con i loro script. Riferimento senza basso: render e piano di D-M2-58.

## Che cosa fa il motore

- **Planner:** genera la linea `bass-v2-v1` frase per frase, dopo il vincitore, con le regole del prototipo V2.
  - Celle e coppie sono scelte sulla coincidenza con il kick, con obiettivo 0,36.
  - Pedali nelle frasi 1, 7, 8, 15, 16 e 23; la frase 0 è senza basso.
  - A′ riprende le coppie di A.
  - Le fondamentali vengono dagli accordi del piano; nella fixture coincidono con la tabella del prototipo.
  - Solo la forma della fixture dichiara il basso.
  - Gli eventi del basso hanno un proprio spazio di id, quindi gli altri eventi e la trace non cambiano.
- **Eventi:** il basso è `Corpo` con `lane = Bass` in `MusicIntentEvent`, nel padding dopo `role` (dimensione invariata, 56 byte). In `ScheduledAudioEvent` la corsia viaggia in `flags`. L'hash canonico del piano passa al formato 7: la corsia si aggiunge solo quando non è quella normale, così i piani senza basso conservano il loro hash.
- **Allocatore:**
  - Il basso va sempre sullo slot 1 e non entra mai nelle regole di selezione.
  - Pulso seleziona solo lo slot 0.
  - Il NoteOff del basso guarda solo lo slot 1. Il tracker del planner ha la stessa regola per Pulso; il basso non vi entra, perché non contende voci.
  - La voce del basso è centrata con il fattore 0,925, la media dei guadagni dei due slot di Corpo.
  - La telemetria di densità, altezza e target di bus non conta il basso né per Pulso né per la diade.
- **Bus:** il basso ha un sotto-bus senza ducking, con guadagno di Corpo × 10^(1,978/20), il livello del prototipo in A. In B e A′ la velocità del basso è scalata sui livelli calibrati (−3 LU sotto Corpo). Il sotto-bus si somma all'uscita di Corpo, cioè a stem, telemetria e mix.

## Verifiche

| ID | Esito |
|---|---|
| B1, linea del piano = prototipo | **Confermata:** 243 note su 243, altezze e durate identiche; 119 attacchi spostati di 1 frame (griglia del clock contro arrotondamento del prototipo in B e A′), dentro ±1 |
| B2, resto del piano invariato; slot | **Confermata:** 1396 eventi identici; slot 2 e 3 a 96 attacchi come prima, slot 1 a 243 (C1 di `slot_occupancy_v1`), zero furti, zero NoteOff orfani |
| B3, stem e contributo del basso | **Confermata:** Pulso, Trama e Vettore identici byte per byte; basso dentro lo stem di Corpo entro 10⁻⁵ LU dal prototipo per sezione |
| B4, mix | **Confermata:** −18,632 LUFS contro −18,634 della somma offline (0,002 LU); limiter a 0, picco −4,9 dBFS |
| B5, gain staging | **Confermata:** ingresso del sotto-bus −12,1 dBFS al picco (≤ −6) |
| B6, tempo reale | **Confermata:** test di zero allocazione superati; 8 voci; carico W ancora a 8 voci con una sottrazione per blocco |
| B7, golden | **Confermata:** cambiano solo piano e PCM della fixture; la forma A→B, `meter_change_v1` e la trace restano invariati |

## Kick con il basso (D-M2-58, verifica rimandata a qui)

Stesse misure e soglie dei [risultati di I1–I3](M2_5_CP3_I1_I3_Kick_Bass_Joint_Results.md).

| Sezione | P_body con basso (senza) | P_click | Q100 | R sui kick coincidenti |
|---|---|---|---|---|
| A | **6,30** (23,61) | 0,56 | **0,754** | 10,8 |
| B | 6,76 (14,64) | 7,60 | 0,761 | 12,0 |
| A′ | 7,19 (23,61) | 0,96 | 0,759 | 11,5 |

Tutte le soglie sono rispettate: P_body ≥ 6, R ≥ 6, P_click ≥ 0 con un calo ≤ 0,5, Q100 ≥ 0,75. **I margini però sono stretti:**
- P_body in A ha 0,30 dB di margine; in I3 era 7,9, con il basso eguagliato sulle basse anziché a −3 LU.
- Q100 ha 0,004 di margine, come prima.

Sono soglie ragionate, non validate: il giudizio resta all'esperto al gate.

## Altre conseguenze

- **Misure armoniche delle alternative di B** (64 seed, `harmony_alternatives`): H-FR e H-IC conservano la loro definizione sulla diade, e lì restano a zero. Il basso si conta a parte:
  - semitoni o tritoni fra Vettore e basso: 45 nell'alternativa 0, 84 nella 1, 145 nella 2;
  - **false relazioni del basso nell'alternativa 2: 320.** Nella 2 la sensibile Fa♯ entra negli accordi, mentre le note di passaggio del basso restano sulla scala eolia.

  Nella fixture di riferimento le note di Vettore in semitono con il basso sono 2 su 516, entrambe in B. Il basso delle alternative 1 e 2 non è mai stato ascoltato: si apre una voce per D-M2-56 e il gate.
- **Gruppi simbolici della fixture:** passano da 20 a 23. Il basso cambia coppia di celle da una frase all'altra, quindi le frasi 5, 18 e 19 non ripetono più le frasi simili. Previsione del test aggiornata con il motivo.
- **Test e scenari adattati:**
  - le regole di selezione a due slot si provano su Trama, e lo scenario `voice_probe_v1` su Vettore;
  - il carico W mette il basso al posto della seconda voce di Pulso e lo riattacca ogni quinto blocco, altrimenti la riserva di 72 s delle note aperte lo spegnerebbe;
  - le verifiche della diade (C1c, pad, ottava di V1) guardano la sola corsia normale.
