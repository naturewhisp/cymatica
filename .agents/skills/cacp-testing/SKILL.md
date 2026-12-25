---
name: cacp-testing
description: >-
  Procedura operativa per testare e validare in prima persona CYMATICA tramite il CACP
  (Cymatica Agent Control & Observation Plane). Usare questa skill ogni volta che si
  sviluppano o verificano feature con impatto audiovisivo o di controllo: esecuzione dei
  runner diagnostici, verifica quantitativa dei manifest JSON e ascolto/ispezione multimodale
  diretta dei file audio WAV (AudioProbe) e dei frame grafici (VisualProbe).
---

# CACP Testing — Guida Operativa di Validazione Multimodale

Il CACP (**Cymatica Agent Control & Observation Plane**) è l'interfaccia di sviluppo e diagnostica che consente agli agenti di interagire con CYMATICA, stimolare il sistema con input normalizzati e osservare in prima persona i risultati audiovisivi tramite capacità multimodali.

Non limitarsi mai a test unitari con asserzioni booleane isolate: per ogni feature con impatto sonoro, visivo o di controllo, l'agente deve eseguire lo scenario diagnostico appropriato ed esaminare direttamente gli artefatti prodotti.

---

## 1. Flusso di Lavoro per la Validazione del Suono (AudioProbe)

In Milestone 2, il controllo del tono e la sintesi audio vengono verificati tramite il tap PCM lock-free `AudioProbe` e il profilo di prova `tone_probe_v0`.

### Passo 1: Esecuzione del Runner Diagnostico

Eseguire lo scenario diagnostico locale tramite CLI del gioco:

```powershell
.\build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run tone_test
```

Il runner opera a scenario finito (3.0 secondi a 120 Hz / 48 kHz = 144.000 campioni stereo):
1. **0.0s – 1.0s:** Baseline `Released` a 220 Hz;
2. **1.0s – 2.0s:** Pressione e tenuta `Pressed`/`Held` a 440 Hz (SPAZIO);
3. **2.0s – 3.0s:** Rilascio `Released` a 220 Hz.

Il runner esporta automaticamente gli artefatti in `artifacts/cacp/`:
- `artifacts/cacp/tone_probe_v0_manifest.json` (metriche quantitative e telemetria);
- `artifacts/cacp/tone_probe_v0.wav` (traccia audio PCM stereo standard a 48 kHz).

### Passo 2: Verifica Quantitativa del Manifest JSON

Leggere il file `artifacts/cacp/tone_probe_v0_manifest.json` tramite `view_file` e verificare:
- `"verdict": "PASS"`
- `"dropped_frames": 0` (zero drop nella ring buffer `AudioProbe`)
- Per ciascuna delle 3 fasi (finestre stabili da 250 ms escludendo i primi 100 ms di transizione):
  - Fase 1: frequenza stimata $220\text{ Hz} \pm 2\text{ Hz}$, RMS $> -40\text{ dBFS}$
  - Fase 2: frequenza stimata $440\text{ Hz} \pm 2\text{ Hz}$, RMS $> -40\text{ dBFS}$
  - Fase 3: frequenza stimata $220\text{ Hz} \pm 2\text{ Hz}$, RMS $> -40\text{ dBFS}$
- `"wav_write_success": true` e `"manifest_write_success": true`

### Passo 2b: Convalida Automatica in CI e Integrità JSON
La pipeline GitHub Actions (`.github/workflows/windows-ci.yml`) esegue questo runner su ogni push e Pull Request in configurazione Release.
- Il manifest JSON generato deve essere rigorosamente conforme a RFC 8259 senza richiedere sostituzioni manuali di caratteri (`.Replace('\', '/')`).
- I percorsi Windows contenenti backslash devono essere serializzati con escape nativo esplicito (`\\`).
- La CI valida il file direttamente tramite `ConvertFrom-Json` in PowerShell e i test Catch2 con `nlohmann::json::parse()`.

### Passo 2c: Verifica Quantitativa di Headroom e Assenza di Clipping
Prima di considerare valido qualsiasi artefatto audio generato:
- Verificare che il numero di campioni saturati a fondo scala ($\pm 32767$ in 16-bit PCM o $|x| \ge 1.0\text{f}$ in float) sia **esattamente pari a 0**.
- Verificare che il picco massimo dell'ampiezza non superi **$-6\text{ dBFS}$** ($\approx 0.50\text{f}$), confermando il rispetto del gain staging nominale di progetto (ADR-0003 D-M2-06). Vale per gli scenari di M2; `jukebox_v1` e `play_v1` controllano solo che il segnale non saturi.
- **Gestione Lock File Windows:** prima di sovrascrivere file WAV in rigenerazioni locali, verificare che non siano bloccati in lettura esclusiva da player esterni o app di messaggistica (`[Errno 13] Permission denied`).

### Passo 3: Ascolto Multimodale Diretto (AC-AO-01B)

**Audio e video: `AGENTS.md` §5.4, punto 8** (dal 2026-12-25). L'ascolto e la visione li fa Gemini Carbon a ragionamento medio: un subagente durante il lavoro, una sessione a parte se è alla cieca. I passi seguenti valgono per lui.

Verificare preliminarmente se il client/modello in uso dispone della capacità di ingestione multimodale audio (`audio/wav`).
Qualora l'ambiente o il client non supportino l'ingestione multimodale di audio binario, registrare formalmente lo stato come **`unsupported`** o **`blocked`** (Spec §31.5). L'assenza di tale capacità esterna non blocca il gate semantico mandatory AC-AO-01A (che resta validato quantitativamente dal manifest e dai test Catch2), ma non deve mai essere spacciata per ascolto avvenuto.

Se la capacità multimodale audio è attiva, invocare lo strumento `view_file` sul file binario:

```text
tool: view_file
AbsolutePath: <repo_root>/artifacts/cacp/tone_probe_v0.wav
```

Il sistema inietta la traccia audio direttamente nel contesto multimodale dell'agente. L'agente formula un **giudizio percettivo qualitativo** valutando:
1. **Purezza del timbro:** la sinusoide deve risultare pulita e stabile, priva di armoniche spurie indesiderate;
2. **Transizioni:** il passaggio 220 $\to$ 440 $\to$ 220 Hz deve avvenire senza click, pop, salti di fase violenti o distorsioni di clipping;
3. **Dinamica:** il livello sonoro percepito deve rimanere costante ed equilibrato tra le fasi;
4. **Artefatti temporali:** assenza totale di crackle, dropouts, jitter o discontinuità di buffer.

Registrare il giudizio percettivo formale nell'evidenza di milestone (es. `docs/m2_tone_probe_evidence.md`) includendo:
- Identificativo client / modello agente;
- Capacità multimodale verificata (`audio/wav`);
- Hash crittografico SHA-256 dell'artefatto WAV;
- Sessione e timestamp di valutazione;
- Giudizio percettivo ed esito formale.

### Passo 3b: Ammissibilità dei giudizi dell'agente (ADR-0005 D-M2-11, decisione del 2026-10-21)

Regole obbligatorie per ogni giudizio percettivo di un agente. L'analisi con misure e fonti è in [`docs/research/M2_4_CACP_Evaluation_Methods.md`](../../../docs/research/M2_4_CACP_Evaluation_Methods.md).

1. **Il giudizio è supplementare.** I verdetti vengono solo da test, manifest e descrittori quantitativi. Un giudizio positivo non annulla un check fallito; uno negativo apre un'indagine, non un FAIL.
2. **Dichiarare le capacità del canale:** canali, risoluzione e token/s. Con l'API Gemini l'audio è **mono a 16 Kbps, 32 token/s**.
3. **Affermazioni vietate:**
   - sullo stereo (larghezza, panorama, delay L/R) se il canale è mono: lo stereo si valuta con il descrittore Side/Mid o con lo spettrogramma Side;
   - su click o discontinuità più brevi della risoluzione del canale (~31 ms con 32 token/s): si valutano con i check PCM;
   - dalla lettura di spettrogrammi senza riferimenti etichettati. Senza riferimenti un agente ha ottenuto 2 giudizi corretti su 6 in un test alla cieca.
4. **Ogni affermazione indica finestra e metodo:** frame o battute; ascolto, spettrogramma, descrittore oppure codice. I valori letti nel codice (costanti, parametri) non si presentano come percezione.
5. **Controlli di falsificazione:** confrontare ogni affermazione con i dati dello scenario, almeno i ruoli presenti nella finestra secondo gli intent. Un giudizio che descrive ruoli assenti va respinto.
6. **Usare finestre generate dal repo**, non slice creati ad hoc da script esterni. Da Inc-5 si usa il pacchetto `evaluation_pack_v1` (finestre annotate, spettrogrammi Mid/Side con riferimenti, descrittori, hash) con il risultato di valutazione strutturato v0, che esegue i controlli in automatico. *Implementato in Inc-5 fase 5d (ADR-0006 D-M2-15, precisazioni 5d-01..17):*
   - generazione: `cymatica_game --cacp-run evaluation_pack_v1 --pack-seed <N>`. Il seed va scelto nuovo per ogni sessione alla cieca: con il seed di default il pacchetto è riproducibile ma non è mai qualificato «alla cieca». L'output va in `artifacts/cacp/evaluation_pack_v1/public_blind/` e `public_diagnostic/`, mentre la verità resta in `artifacts/sealed/evaluation_pack_v1/` (`--sealed-dir` per cambiarla);
   - al valutatore alla cieca si consegna **solo** `public_blind/`, copiato fuori dal repository. Il valutatore risponde con un JSON `evaluation_result_v0` che contiene: modalità, valutatore, canale (canali, token/s), accessi (`repository`, `sealed`, `diagnostic_pack`, `code_execution`), `spectrogram_references_used`, SHA-256 dei file ricevuti e affermazioni tipizzate `claims_v0` (`claimed_value: null` = non determinabile);
   - controllo: `cymatica_game --cacp-check-evaluation <result.json>`. Il report va accanto al risultato (`.check.json`) e non è mai un gate;
   - un agente che ha generato il pacchetto, o che ha accesso al repository, non produce evidenza «alla cieca»: lo dichiara negli accessi.
   - da Inc-5 fase 5e.2 c'è `cymatica_game --cacp-run evaluation_pack_v2 --pack-seed <N>`, con output in `artifacts/cacp/evaluation_pack_v2/` e verità in `artifacts/sealed/evaluation_pack_v2/`; per controllarlo si passa `--sealed-dir artifacts/sealed/evaluation_pack_v2`. Contiene:
     - gruppi musicali;
     - negativi per rimozione bilanciati per ruolo;
     - la vista a pentagramma nel pacchetto diagnostic.

     Il report usa `presence_stats_v1`, con il gruppo musicale come unità e `n_eff`. Gli stati `DESCRIPTIVE_ONLY` e `INSUFFICIENT_DATA` sono esiti legittimi, non errori; gli intervalli sono `model_based_unverified`.

---

## 1.2 Flusso di Validazione Polifonia e Voice Stealing (voice_probe_v1 — Inc-1)

In M2.4 Inc-1, l'allocazione delle voci, il ciclo di vita ADSR, il voice stealing e le transizioni di trasporto vengono verificate con il runner `voice_test` (alias `voice_probe_v1`):

### Esecuzione del Runner Diagnostico

```powershell
.\build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run voice_test
```

Lo scenario diagnostico offline (circa 2.5 secondi a 48 kHz):
1. **0.0s – 0.5s:** Attivazione simultanea di 2 voci sullo stesso ruolo (occupazione slot 0 e 1, 220 Hz + 330 Hz);
2. **0.5s – 1.0s:** Attivazione di una terza voce sullo stesso ruolo (440 Hz): verifica del **voice stealing** deterministico dello slot più vecchio con rampa di de-click di 2 ms (96 campioni) su steal tail statica;
3. **1.0s – 1.8s:** Transizione **Pause / Resume**: verifica della rampa fisica di de-click di 2 ms verso silenzio numerico assoluto (0.0f) e ripresa priva di discontinuità;
4. **1.8s – 2.5s:** Comando **Stop**: verifica della de-click tail lineare di 2 ms e reset a Idle di tutti gli 8 slot.

Artefatti esportati in `artifacts/cacp/`:
- `artifacts/cacp/voice_probe_v1_manifest.json` (metriche di voice allocation, drop count, de-click e verifiche di soglia);
- `artifacts/cacp/voice_probe_v1.wav` (traccia audio PCM stereo 48 kHz).

### Verifica Quantitativa e Multimodale
- **Manifest JSON:** `"verdict": "PASS"`, `"voice_steals_detected": 1`, `"dropped_frames": 0`, `"dsp_anomalies_passed": true`.
- **Dinamica e Headroom:** 0 campioni saturati a fondo scala, picco massimo $\le -6\text{ dBFS}$ (tipicamente $\approx -9.37\text{ dBFS}$).
- **Ispezione multimodale supplementare (capability-dependent; `view_file` su `voice_probe_v1.wav`):** Invocare `view_file` per ascoltare direttamente l'audio nel contesto multimodale e formulare un giudizio percettivo esplicito:
  - *Timbro:* purezza sinusoidale senza ronzii o asprezze da aliasing;
  - *Accordi:* chiarezza dell'intervallo di quinta (220+330 Hz) e quarta (330+440 Hz) senza intermodulazione parassita;
  - *Voice Stealing:* transizione fluida e continua tra 220 Hz e 440 Hz a 500 ms senza click percettibili;
  - *Pause / Resume / Stop:* decadimento a zero lineare senza click, silenzio assoluto durante la pausa e al termine dello stop.
  Dichiarare esplicitamente lo stato di disponibilità dello strumento multimodale audio nelle evidenze.

---

## 1.3 Flusso di Validazione Music Planner e Candidate Search (planner_probe_v1 — Inc-3)

In M2.4 Inc-3, la generazione musicale gerarchica FormPlan $\to$ SectionPlan $\to$ PhrasePlan, la ricerca bounded di candidati, il voice tracking cross-frase e l'orchestrazione delle triadi vengono verificati con il runner `planner_test` (alias `planner_probe_v1`):

### Esecuzione del Runner Diagnostico

```powershell
.\build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run planner_test
```

Lo scenario diagnostico offline (remediation 2026-10-20): contenuto di 8 battute = 713.142 frame (14,857 s: 384.000 frame a 120 BPM + 329.142 a 140 BPM), finestra renderizzata 741.200 frame (1.853 tick) con margine di rilascio; lookahead nominale 7.200 frame:
1. **Battute 0..3 (Sezione A, 120 BPM, Re dorico):** Corpo realizza un accordo per battuta (i–IV–v–i) con note di una battuta; griglia di onset da `MusicClock::frameAtBeatStep`.
2. **Battute 4..7 (Sezione B, 140 BPM, Sol eolio):** `SetTempoMap` con ack `Applied` al frame 384.000 ed epoch 2. La frase è a pad aperto: Corpo sostiene la tonica i ed è chiuso dal `NoteOff` del planner a fine frase, mentre la progressione i–VI–VII–i è seguita solo dai toni di colore di Trama.
3. **Stop:** inviato dopo l'ultimo `NoteOff` (frame 737.200); silenzio numerico dopo la coda di de-click.

Artefatti esportati in `artifacts/cacp/`:
- `artifacts/cacp/planner_probe_v1_manifest.json` (trace delle decisioni, ack, contabilità dello scheduler, check);
- `artifacts/cacp/planner_probe_v1.wav` (PCM stereo 48 kHz).

### Verifica Quantitativa e Multimodale
- **Manifest JSON** — `"verdict": "PASS"` richiede tutti i check:
  - `determinism_passed`: confronto completo di intent, `NoteOff` del planner e trace di due esecuzioni indipendenti;
  - `stream_isolation_passed`: test metamorfico (cambiando seed cambiano solo le decisioni a pari punteggio) e assenza di collisioni della chiave di tie-break con altri stream;
  - `motif_invariance_passed`: invarianti delle trasformazioni rieseguiti dal trace e note di Vettore verificate su frame di griglia e altezza MIDI;
  - `triad_budget_passed`: sovrapposizione di Corpo ≤ 2 voci su tutta la timeline degli intent;
  - `tempo_ack_passed`, `note_off_pairing_passed`, `scheduling_accounting_passed`: ack al frame esatto; ogni `NoteOn` accoppiato; zero drop, deferred e note orfane;
  - `fallback_passed`, `non_silent_audio_passed` (battuta 1 di ciascuna sezione), `zero_clipping_passed`, `dsp_anomalies_passed`;
  - `true_peak_passed`: stima 4× BS.1770 Annex 2 ≤ −1,0 dBTP. È un check ingegneristico della probe, non un gate M2.5 (ADR-0004 §5).
- **Ispezione multimodale supplementare (capability-dependent; strumento di lettura audio su `planner_probe_v1.wav`):** Se il client supporta l'ingestione audio, ascoltare il WAV e registrare modello, capacità, hash SHA-256 del WAV e timestamp; altrimenti registrare `unsupported` o `not_run`. Il giudizio non sostituisce l'ascolto umano. Aspetti da valutare:
  - *Struttura e Coerenza Armonica:* riconoscibilità dei centri tonali (Re Dorico $\to$ Sol Eolico) e fluidità degli accordi di sottofondo;
  - *Interlocking Ritmico:* alternanza e complementarietà tra i pattern euclidei di Pulso e i riff arpeggiati di Trama;
  - *Espressività Melodica:* presenza della melodia di Vettore con variazioni motiviche organiche;
  - *Dinamica e Limiting:* assenza di pompaggi eccessivi, distorsione, click o salti di fase.

---

## 2. Flusso di Collaudo dal Vivo (Smoke Run)

Per verificare l'applicazione completa end-to-end (inclusi finestra grafica raylib, context OpenGL e riproduzione fisica sugli altoparlanti WASAPI):

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1 -Run -SmokeSeconds 4
```

Da M3.4 parte il gioco: seed 100, `structural`. Con `-SmokeSeconds` si chiude da solo; nessuno muove il Seme.

- Riga finale da controllare: `level=OK`, `audio=OK`, `suspensions=0`, `dropped_notes=0`, `late_plans=0`, `avg_fps` vicino a 60; exit code 0.
- Il tono di prova 220/440 Hz non è più nella finestra: resta in `--cacp-run tone_test` (M3_0_Decisions_Proposal, «Tasto del dash»).

Opzioni del gioco:

```powershell
build\x64-release\apps\cymatica_game\cymatica_game.exe --play 100 --mapping structural
```

- **Comandi:** WASD, frecce o levetta; Spazio o pulsante in basso per il dash; P pausa; Esc esce.
- **Registrazione:** ogni partita, anche interrotta, va in `artifacts/plays/play_seed_<seed>_<mapping>_<data UTC>.json` (`play_record_v1`: comandi, colpi con tick e minaccia, dash, sospensioni, immagini al secondo).
- `--replay <file>` la fa rivedere nella finestra; `--check-replay <file>` la rifà senza finestra né audio e dice `IDENTICAL`, oppure il motivo.
- Una partita con una sospensione tecnica o un piano in ritardo è segnata `reproducible=no` e non si confronta.

---

## 2b. Baseline sul device (device_probe_v1 — M2.5.1)

Suona la fixture sul dispositivo predefinito per circa 184 s: è udibile, va eseguita senza altri carichi e non fa parte di CI né di `full_m2_suite`.

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run device_probe_v1 --device-usage games
```

- `--device-capture-pcm` confronta l'uscita della callback col render offline e col golden: è a monte del mixer di Windows.
- `--device-loopback` registra il mix di Windows: chiudere ogni altra sorgente sonora, poi usare `analyze_loopback.py` in `docs/research/experiments/m25_device_baseline/`. Ogni nuova uscita richiede un controllo positivo.
- `--device-usage` accetta `default`, `games` e `pro_audio`; il manifest è `artifacts/cacp/device_probe_v1_<usage>_manifest.json`.
- Stato `MEASURED`: fixture completa, ack esatti, nessun evento scartato o rinviato. `INVALID` altrimenti. Non è un gate.
- `suspected_underruns` è una stima dagli intervalli fra callback, perché WASAPI condiviso non espone gli underrun: zero non prova l'assenza di crackle.

## 2c. Strumento d'insieme e di sviluppo (ensemble_tools_v1 — M2.5.1c)

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run ensemble_tools_v1
```

- Offline, simbolico, pochi secondi; manifest `artifacts/cacp/ensemble_tools_v1_manifest.json`. Mai un gate, mai nello scoring del planner.
- Eseguire dalla radice del repository: senza la pre-registrazione, o con un hash diverso, lo stato è `INCONCLUSIVE` e il comando esce con 1 (DIF-M2.5.1c-STEP4-01). Controllare poi `horse_criterion.met == true`; le predizioni mancate stanno in `horse_criterion.missed_predictions` e si riportano, non si correggono ritoccando le fixture.
- Variogramma M4 per ruolo contro un nullo di 1000 permutazioni; limiti da dichiarare in ogni uso: M4 è categorica sugli intervalli e cieca solo alla trasposizione cromatica. **Non ha rilevato lo sviluppo nei controlli F8 (Bach) e F9 (subagente)**, entrambi `ORDER_FREE`: non è validata come indicatore dello sviluppo musicale; usarla solo per ripetizioni e ritorni letterali.
- Controlli F7–F9 in `docs/research/experiments/m25_ensemble_tools/` e `controls/`; si misurano solo se l'hash della loro aggiunta alla pre-registrazione coincide. Conversione con `convert_control.py`.
- F7 (controllo positivo) richiede un file scritto da una persona in `docs/research/experiments/m25_ensemble_tools/positive_control.json`; senza, resta `NOT_RUN`.

## 2d. Jukebox (jukebox_v1 — M3)

Un livello generato (il brano `LevelFormM3_v1` e le sue minacce), visto e sentito: senza giocatore e senza collisioni. È lo stesso `session::LevelCoordinator` del gioco (M3.4). Trova `data/patterns` da solo, da qualunque cartella; gli artefatti finiscono in quella corrente. I seed vanno da 100 in su.

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 100 --mapping structural
```

`--mapping` vale `beat`, `roles` o `structural` (quello del gioco, e il valore se manca). La musica è la stessa nelle tre; cambiano le minacce.

- Serve la scheda grafica; dura circa mezzo minuto. Tutto finisce in `artifacts/cacp/jukebox_v1_seed_<seed>_<mapping>/`: `jukebox_v1.wav` (il brano intero), le immagini `player_*` e `debug_*`, i fogli `sheet_<pattern>.png`, `visual_probe_v1.json` (le immagini) e `jukebox_v1_manifest.json` (musica, minacce e verdetto).
- Le immagini coprono 10 s, a cavallo del passaggio da A a B. Per un'altra finestra: `--jukebox-from-tick <tick>` (120 tick al secondo). Una cattura nuova con lo stesso seed riscrive i file con lo stesso nome e lascia gli altri: fanno fede quelli elencati in `visual_probe_v1.json`.
- **Cosa controllare:** `verdict` = `PASS`; in `visual_probe_v1.json` sia `complete` = `true` sia `missing_ticks` vuoto; `dropped_events` e `deferred_events` = 0; `late_plans`, dal vivo, 0; `level_check.valid` = `true`; ogni ondata con `explained` = `true`. `starts_with` dice se l'ondata parte su una nota del ruolo guida (`lead_note`) o all'inizio della sua finestra perché quel ruolo tace (`window`). `displacement_sixteenths` è lo spostamento del pattern nelle frasi in cui la cassa è spostata.
- Il campione `k` del WAV è il frame `k` del piano: il tick `t` comincia al campione `400 × t`.
- `slots` elenca i 20 slot con pattern o pausa, e `theme_recalled` dove torna l'apertura di A. Un livello non valido si ferma con il motivo: nessun altro seed viene provato.

Dal vivo, con P per la pausa ed Esc per uscire:

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --jukebox 100 --mapping structural
```

All'uscita stampa FPS medi, fotogramma più lento, sospensioni tecniche, note scartate, piani in ritardo e l'esito del controllo del livello (`level=OK`). Il ritardo fra schermo e cuffie **non è misurato**.

## 2e. Una partita vista e sentita (play_v1 — M3, AC-AO-03)

Come `jukebox_v1`, con dentro una partita registrata dal gioco (`artifacts/plays/*.json`). Senza `--recording` mostra una partita dimostrativa sul seed 100.

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run play_v1 --recording <file> --from-tick <tick>
```

- Tutto finisce in `artifacts/cacp/play_v1_<nome della partita>/`. Senza `--from-tick` i 10 s stanno a cavallo del primo colpo.
- **Cosa controllare**, oltre a §2d: `game.same_as_recorded` = `true`. In `game.player_at_images` c'è lo stato del Seme a ogni immagine: `invulnerable` nei 6 tick del dash, `ticks_since_hit` da 0 a 29 con l'anello spezzato, `dash_ready`.
- I seed 1–3 sono della prova D-M3-10 e si aprono solo dal file `data/playtest/d_m3_10.json`: non modificarlo.

## 3. Evoluzione del CACP nelle Milestone e Sottofasi

Il CACP si sviluppa in parallelo continuo e proporzionato con il codice: ogni incremento con impatto audiovisivo o di controllo introduce o aggiorna il relativo profilo diagnostico.

- **Milestone 2.2 / M2.3:** `tone_probe_v0` (`--cacp-run tone_test` / `tone_probe_v0`) — tap PCM lock-free, stima spettrale/RMS.
- **Milestone 2.4 (Sviluppo Parallelo Incrementale):**
  - **Inc-1:** `voice_probe_v1` (`--cacp-run voice_test` / `voice_probe_v1`) — 8 voice slot, voice stealing, steal tails 2 ms, de-click Pause/Resume/Stop.
  - **Inc-2:** `timbre_bus_probe_v1` (`--cacp-run timbre_test` / `synth_test` / `timbre_bus_probe_v1`) — palette timbrica 4 ruoli, 4 bus, ducking, protezione terminale zero-latency.
  - **Inc-3:** `planner_probe_v1` (`--cacp-run planner_test` / `planner_probe_v1`) — generazione simbolica, invarianti motivici, trace diagnostico.
  - **Inc-4 (implementato):** `fixture_probe_v1` (alias `fixture_test`) per contenuto e segnale della fixture A-B-A' di 96 battute (manifest `artifacts/cacp/fixture_probe_v1_manifest.json`, WAV ~35 MB), e `profile_probe_v1` (alias `profile_test`) per il profiling D-M2-10 (W e F × CACP OFF/ON × 3 ripetizioni; W include il tono diagnostico a 0,8 e richiede riduzione di guadagno del limiter > 0 dB; i tempi sono vincolanti solo in Release); verdetti separati ([ADR-0005](../../../docs/adr/0005-m2-4-inc4-entry-decisions.md) D-M2-11). Il manifest della fixture riporta `perceptual_judgement: not_run`: un eventuale giudizio dell'agente va registrato a parte. Da Inc-5 fase 5a il manifest (versione 1.2) riporta anche `jit_plan_hash` con `jit_golden_status`, il `content_fingerprint` del contenuto musicale e il blocco `event_chain` (riconciliazione O3 per identità, [ADR-0006](../../../docs/adr/0006-m2-4-inc5-entry-decisions.md) D-M2-12): verificare `event_chain.passed` e `mismatches == 0`. Da Inc-5 fase 5e.1 lo scenario `procedural_v1` (alias `procedural`) rende la stessa fixture con l'intera catena in un manifest (`artifacts/cacp/procedural_v1_manifest.json`). Il verdetto PASS/FAIL copre solo i controlli vincolanti; true peak, LUFS, onset per ruolo e presenza per frase sono `MEASURED`, mai gate. Da M2.5.1c `measures.loudness_per_stem` riporta la loudness BS.1770 di ogni stem e del bus mix, sul brano e per sezione, con il livello relativo al bus in LU; i valori sono `null` se il loro stato non è `MEASURED`, e lo stato del blocco non entra in `measures.status`. Produce una vista a pentagramma per frase in `artifacts/cacp/procedural_v1/staff_pNN.png`, con la legenda nel manifest e, da M2.5.1c, anche nell'immagine (nomi di strumento per corsia, numeri di battuta, griglia di battute, quarti e sedicesimi): va ispezionata in modo multimodale insieme al WAV. Da 5c (DIF-5c-01) il manifest riporta il `run_seed` effettivo e `golden_applicable`: con un seed diverso dal 1337 i golden fissi sono `NOT_APPLICABLE`, mentre `jit_offline_plan_match`, determinismo e catena O3 restano vincolanti.
  - **Inc-5:** Suite diagnostica consolidata, artefatti WAV definitivi e dossier CACP per il gate M2.5.
- **Milestone 3:** `VisualProbe` (cattura sequenziale di frame grafici, verifica telegraph, maschere di collisione e hazard visuali); `jukebox_v1` unisce immagini, WAV e manifest dello stesso piano (§2d); `play_v1` aggiunge una partita registrata (§2e).
- **Milestone 4:** Scenari deterministici `.cymtest`, clip pre/post evento, replay comparativo e structured evaluation results.
- **Milestone 5:** Valutazione live della latenza end-to-end e osservazione non invasiva del gameplay in tempo reale.
