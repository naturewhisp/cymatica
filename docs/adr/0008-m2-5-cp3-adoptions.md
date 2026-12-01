# ADR-0008 — Adozioni di CP-3 (M2.5.3–4): melodia T3, basso dentro Corpo, kick fisso

- **Stato:** `accepted for implementation` (approvato dal titolare il 2026-12-01, con le quattro precisioni tecniche di Gemini dello stesso giorno, integrate qui sotto); nessuna voce è `validated` prima del gate dell'esperto di CP-3.
- **Data:** 2026-12-01. **Milestone:** M2.5, fase M2.5.3–4, CP-3.
- **Origine:** [dossier delle adozioni](../M2_5_CP3_Adoption_Dossier.md), approvato dal titolare il 2026-12-01 (opzione c per A1, ii per A2, precisazioni del §6).
- **Relazioni:** emenda D-M2-26 (ADR-0007, riassegnazione delle voci libere «fuori da M2.5»); estende D-M2-47 (tabella `fixture-variants-v1`); deroga alla regola «Pulso sulla tonica della sezione»; non cambia i quattro ruoli di specifica e DESIGN, il budget di 8 voci (D-M2-03) né AC-AO-02. **ABI:** `ScheduledAudioEvent` ha già `flags` (nessun cambiamento); `MusicIntentEvent` riceve un campo di sotto-canale nel padding dopo `role` (`sizeof` invariato), quindi la nota di allineamento M2 della specifica (§7.4) si aggiorna nello stesso cambiamento di D-M2-57.

## D-M2-56 — A1, melodia T3 come alternativa d'autore

| Campo | Contenuto |
|---|---|
| **Decisione** | Il motivo N2 di 4 battute con il suo sviluppo (T3 di [I9 septies](../research/M2_5_CP3_I9g_Incipit_Results.md)) entra come **alternativa d'autore** della melodia di Vettore in A, B e A′: nuova dimensione `melody` di `fixture-variants-v1`, alternativa 1 = T3. La fixture di riferimento la usa; il generatore a una battuta e la catena di D-M2-45/46 restano attivi per l'alternativa 0 e per gli scenari di diversità e lignaggio |
| **Contenuto, versionato** | Tabella chiusa `t3-melody-v1`: motivo N2 (sedicesimo, durata, grado); forme di frase per sezione (S, S′, V, S′, S, F, V, C; in A′ Z al posto di C); cellule x, y, z e loro uso per frase; inizi sviluppati delle frasi 2, 3, 4 e 7; risposta della F (respiro pieno); in B gradi specchiati (7 − g); regola dei conflitti di classe 1, 6, 11 con Corpo (spostamento al grado più vicino, prima sotto, al massimo 2). Valori identici a `incipit.py` |
| **Motivo** | Terzo ascolto dell'esperto: J1–J5 confermate, controlli B0 superati; Gemini concorde in cieco |
| **Alternative scartate** | Generalizzazione nel planner ora (opzione b: rischio di non riprodurre T3); T3 al posto del generatore (spegnerebbe la catena sugli altri seed) |
| **Contratti toccati** | `FixtureVariant` (nuovo campo), estrazione dal seed su `StreamId::Director` (una dimensione in più, **in coda**: `kVariantDecisionBase + 6`, dopo `bHarmony`, così le dimensioni esistenti restano bit-identiche nei test di lignaggio e diversità), hash canonico del piano (versione di formato), trace (origine della melodia), golden di piano, trace e PCM della fixture |
| **Verifica** | Piano della fixture uguale nota per nota a `k3_T3.csv` di I9 septies sul Vettore (stessi frame, altezze, durate); fuori dal Vettore invariato rispetto a oggi; misure di lignaggio e diversità rieseguite con l'alternativa 0 invariate; render integrato MEASURED, limiter 0 |
| **M6** | La generazione procedurale di motivi di 4 battute con queste operazioni è obiettivo dichiarato di M6 (F5), con T3 come riferimento d'ascolto. **Emendamento della specifica §32, riga M6**, nello stesso cambiamento |
| **Implementazione (2026-12-01)** | [Risultati](../research/M2_5_CP3_T3_Integration_Results.md). Dimensione `melody` estratta per ultima; tabella di 24 frasi generata da `incipit.py`; sostituzione del Vettore del vincitore dopo le riparazioni, con la regola dei conflitti del prototipo; trace e hash canonico di formato 8. Verifiche confermate: 259 note uguali a `k3_T3.csv`, 1123 eventi fuori dal Vettore identici, alternativa 0 con l'hash di D-M2-57, render MEASURED e limiter 0. Una deviazione: l'ultima nota di A′ finisce 8 ms prima per il rilascio prima dello Stop (D-M2-08). Rilievi aperti per il gate: P_click del kick sotto 0 in A e A′ con T3 (J5 mancato; l'esperto ha già detto «è giusto» su W); 384 false relazioni di T3 nell'alternativa armonica 2 di B. Specifica §32, Milestone 6, emendata |

## D-M2-57 — A2, basso dentro Corpo su una voce libera

| Campo | Contenuto |
|---|---|
| **Decisione** | Sul piano del gioco il basso **è Corpo** (specifica §7.1, DESIGN §21.4); nell'audio è una **linea monofonica propria** su uno slot libero, con un sotto-bus suo, a **−3 LU rispetto a Corpo** (I3 bis). La voce bassa della diade di Corpo **resta com'è** |
| **Linea** | Linea V2 del prototipo (`bass_line(ev, 'g0')`): ottavi, fondamentale prevalente, pedale nelle frasi indicate, scala della sezione. Tabella e regole versionate `bass-v2-v1`, valori identici al prototipo |
| **Slot** | Uno slot che nella fixture e nelle sue varianti non suona mai (oggi la selezione preferisce lo slot 0 di ogni ruolo: candidati lo slot 1 di Pulso e lo slot 5 di Trama). Si sceglie **con una misura** prima del codice: zero attacchi sullo slot in fixture, varianti e scenari CACP. Preferenza dichiarata per lo slot 1 di Pulso: il kick è one-shot e per F4c (D-M2-37) non si sovrappone; lo slot 5 di Trama servirà al rilascio di 80 ms di H-03 a CP-4 per evitare `ReleaseCut`. **Esito (2026-12-01, [risultati](../research/M2_5_CP3_Slot_Occupancy_Results.md)): slot 1**, zero attacchi in 838 render (fixture, 768 varianti, seed 1–64, rilascio 80 ms, I10 bis); lo slot 5 suona già oggi (23 attacchi nella fixture). L'evento porta un indicatore esplicito di sotto-canale; le note del basso vanno sempre sul loro slot e **non rubano mai** le voci della diade |
| **Bus** | Il sotto-bus del basso conserva il comportamento ascoltato in W (nessun ducking di Pulso), poi si somma allo stem e alla telemetria di Corpo. Il verificatore cieco e AC-AO-02 continuano a vedere quattro ruoli |
| **Motivo** | «UN BASSO» (2026-11-23), livello «giusto» e distinto dalla cassa (2026-11-30); regola di I3 soddisfatta; I3 bis −3 LU. La regola congiunta I1–I3 era fallita per 0,73 LU fra V1 e V2m (loudness del mix): si rilegge qui con −3 LU, criterio sotto |
| **Alternative scartate** | Quinto `MusicRole` (emendamenti di specifica e DESIGN, budget a 10 voci, verificatore a cinque ruoli); voce bassa di Corpo spostata un'ottava sotto (V1: preferita V2m dall'esperto) |
| **Contratti toccati** | **Emenda D-M2-26**; `MusicIntentEvent` (sotto-canale nel padding, `sizeof` invariato) e `ScheduledAudioEvent::flags`; allocatore (sotto-canale, slot riservato): **`onNoteOff` e `SimulatedVoiceTracker`** cercano oggi solo in `[roleFirstSlot(role), +2)` e devono includere lo slot del basso, così O3 (`EventChainLog`) resta a zero NoteOff orfani; bus di Corpo, gain staging, golden PCM; carico W di `profile_probe_v1` (D-M2-10, oggi 2 voci per ruolo) e test unitari che usano Pulso come ruolo a due slot |
| **Verifica** | Zero furti sulle voci della diade; budget di 8 voci invariato; margine pre-master (`.agents/rules/realtime_and_serialization.md` §4) con diade e basso attivi insieme; loudness del mix entro +0,5 LU dal render di W in I9 septies e limiter 0; stem di Corpo = diade + basso; nessuna allocazione o lock nella callback |
| **Implementazione (2026-12-01)** | [Risultati](../research/M2_5_CP3_Bass_Integration_Results.md). Linea generata dal planner dalle regole del prototipo (fondamentali dagli accordi del piano, identiche alla tabella nella fixture), spazio di id proprio, `VoiceLane::Bass` e `kEventFlagBassLane`, slot 1, sotto-bus senza ducking. B1–B7 confermate: 243 note uguali al prototipo (attacchi entro 1 frame), resto del piano e trace invariati, stem di Pulso, Trama e Vettore identici, basso entro 10⁻⁵ LU dal prototipo, mix a 0,002 LU dalla somma offline, limiter 0. La regola «mix entro +0,5 LU da W» è verificata contro la somma offline con la melodia di oggi, perché T3 entra con D-M2-56. Hash canonico di formato 7. Basso delle alternative armoniche 1–2 mai ascoltato: 320 false relazioni nella 2 (voce aperta per D-M2-56 e il gate) |

## D-M2-58 — A3, kick ad altezza fissa Do2 con click +3 dB

| Campo | Contenuto |
|---|---|
| **Decisione** | Pulso suona sempre Do2 (MIDI 36), indipendente dalla tonica della sezione; scala del click ×1,4125 (+3 dB). Oggi esiste solo come opzione offline (`setPulsoFixedMidi`, prefisso `k3_`): diventa il comportamento di produzione |
| **Motivo** | I1–I2 «proponibile»; «è giusto» in tre ascolti dell'esperto; «non ho gradito il cambio di nota sul kick» (2026-11-19) |
| **Deroga dichiarata** | La regola «Pulso sulla tonica» non vale più per l'altezza del kick; resta per i ruoli tonali |
| **Contratti toccati** | Planner o voce di Pulso (altezza), click, golden PCM; l'override offline `k3_` diventa ridondante e si rimuove dal renderer con il suo test |
| **Verifica** | Q100 e P_body rimisurati **con il basso di D-M2-57 attivo** nella versione integrata; margine dichiarato (era 0,004 in A); picco e limiter (D-M2-10) |
| **Implementazione (2026-12-01)** | Altezza nel planner (`kPulsoFixedMidi = 36`, il piano dice ciò che suona), click `kPulsoClickGain` = 10^(3/20) nell'allocatore, override `k3_` tolto da `warped_plan_render_v1`. Render di produzione identico byte per byte al kick candidato offline di I1–I2 (mix e quattro stem); nel piano cambiano solo le altezze di Pulso; trace invariata. Golden aggiornati con motivo: piano e PCM della fixture, piano della forma A→B, PCM di `meter_change_v1`. Gli override offline del motore (`setPulsoFixedMidi`, `setPulsoClickScale`) restano per gli esperimenti storici, ora relativi alla nuova produzione. Q100 e P_body con il basso (2026-12-01, [risultati](../research/M2_5_CP3_Bass_Integration_Results.md)): soglie rispettate, margini stretti (P_body 6,30 dB in A, Q100 0,754) |

## Ordine e chiusura

1. Misura dello slot libero (D-M2-57), prima del codice: fatta, slot 1.
2. Implementazione in quest'ordine: D-M2-58, D-M2-57, D-M2-56; per ciascuna test, golden aggiornati con motivo, Release e Debug `/WX`, suite. D-M2-58, D-M2-57 e D-M2-56 fatte.
3. Pacchetto del gate (dossier §2): due sessioni cieche di Gemini, poi l'esperto, con W contro K4 e il brano integrato.
4. Stato `validated` solo dopo il gate; un esito contrario dell'esperto riapre la voce.
