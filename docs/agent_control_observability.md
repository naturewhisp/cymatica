# CYMATICA — Analisi del controllo agentico e dell'osservazione audiovisiva

**Data:** 2026-10-07. **Stato:** analisi e piano incrementale richiesti dal titolare; nessuna funzionalità implementata da questa revisione.

La [specifica tecnica](../CYMATICA_Specifica_Agentica_Sviluppo.md) §31.5 definisce gli invarianti architetturali e §32 assegna i gate alla roadmap. [DESIGN](../DESIGN.md) §17.4.1 definisce i vincoli percettivi. Questo documento approfondisce motivazioni, alternative, esperimenti e verifiche; non è uno schema eseguibile né una seconda fonte dei contratti. I profili numerici sotto sono **proposed**, da congelare prima delle rispettive implementazioni.

## 1. Valutazione della proposta e baseline

La proposta è adatta a CYMATICA come infrastruttura permanente di sviluppo: combina controllo attraverso ingressi reali, stato autoritativo e osservazione di immagini/audio. Permette di distinguere errore del modello, errore del percorso input e problema di percezione. Il beneficio cresce insieme al gioco; non richiede di introdurre subito un server MCP, un modello nel runtime o un editor.

La baseline ispezionata è concreta: `apps/cymatica_game/main.cpp` legge `IsKeyDown(KEY_SPACE)` una volta per ciclo di rendering e pubblica un `AudioControlFrame`: 220 Hz a riposo, 440 Hz durante la pressione, ampiezza 0.08. `engine/audio/audio_engine.cpp` applica il controllo nella callback, genera PCM e pubblica telemetria. Il profilo M1 è 48 kHz logici / 120 Hz simulazione; il polling spazio attuale è però legato al loop render, non un comando già schedulato per tick. La telemetria `pulse.pitchHz` è attualmente impostata a 220 Hz: non è un analizzatore del suono prodotto e non prova il cambio di tono.

[progress.md](progress.md) registra M1 conclusa e M2 attiva. La proposta dice di iniziare in M2; il requisito del titolare anticipa il primo caso alla baseline M1. Si pianifica pertanto una **estensione della baseline M1 all'ingresso di M2**, senza riscrivere i PASS storici o attribuire alla vecchia build capacità assenti. Il README viene riallineato al record di avanzamento, senza rivalidare in questo task le evidenze riportate.

Correzioni necessarie alla proposta:

- API semantica e input del sistema operativo sono prove diverse. Condividere la normalizzazione delle azioni non dimostra funzionamento del focus, della tastiera o del gamepad.
- Il tap master prova il PCM sintetizzato, non ciò che è uscito da casse/cuffie. Driver, buffer, mixer di sistema e device richiedono un altro livello di verifica.
- Uno screenshot non prova durata del telegraph, traiettoria, ordine degli eventi o reazione. Occorrono sequenze con timestamp, audio e input correlati.
- Uno stream ricevuto dall'agente non garantisce ragionamento continuo o riflessi compatibili con un bullet hell. Anche il client deve supportare video/audio e la relativa frequenza di consumo.
- Metriche e giudizi multimodali sono segnali con limiti: non sostituiscono validator, benchmark hardware o playtest umano.

## 2. Quattro usi separati

| Uso | Controllo | Osservazioni | Domanda verificabile |
|---|---|---|---|
| L0 semantico | Azioni normalizzate, tick/step headless | Stato, eventi, trace | La regola e la collisione sono corrette? |
| L1 percettivo | Azioni normalizzate registrate | Vista player, PCM, sequenza; debug per diagnosi | Il feedback è presente e leggibile nel tempo? |
| L2 integrazione input | Input OS/device sul gioco in esecuzione | Vista player e audio; stato usato dall'oracolo separato | L'ingresso reale produce l'effetto previsto? |
| Osservazione del giocatore | Nessun input agente | Sessione live player/debug e clip correlate | Che cosa è accaduto prima e dopo l'errore umano? |

In L2 il controller non riceve stato privilegiato se la prova dichiara percezione esclusivamente player. L'oracolo può verificare l'esito sullo stato a posteriori. Ogni run dichiara le informazioni realmente disponibili al controller: usare safe routes o hazard ID cambia il significato del risultato.

L'agente di sviluppo esterno resta separato dal CIE. Un controller locale diagnostico o una persona del Lab non modifica il director e non acquisisce poteri di sicurezza. La sopravvivenza di un bot non dimostra fairness umana; il suo fallimento non dimostra impossibilità.

## 3. Architettura e confini

```text
Agente / runner / CLI
        | richieste bounded e artefatti
Adapter opzionale MCP -- IPC locale -- gateway diagnostico
                                           |
                                  coordinatore del gioco
                                           |
Input umano o agente -> normalizzazione -> azioni -> simulazione/scheduler
                                           |
                       snapshot owned / eventi / cattura frame
                                           |
                                  worker di esportazione

Audio callback -> tap PCM preallocato SPSC -> worker audio -> WAV/metriche
```

Il nome provvisorio è **CYMATICA Agent Control Plane**, protocollo **CACP**. La semantica deve essere indipendente dal trasporto. Per il primo test è preferibile un runner locale con richieste finite e output su file; l'alternativa named pipe consente comandi durante la sessione, ma aggiunge lifecycle, autenticazione e cancellazione. La scelta dell'IPC resta aperta all'ingresso M2. MCP è un adapter esterno successivo, non una dipendenza di `core`, `audio` o `validation`.

Il gateway accetta richieste fuori dai percorsi realtime; il coordinatore è l'unico owner dell'applicazione delle azioni e l'unico producer degli eventi audio. La cattura sul renderer avviene sul thread che possiede il contesto grafico: il worker riceve slot immutabili, non chiama arbitrariamente raylib o legge buffer live. Parsing, codifica, scrittura e analisi audio sono nei worker/tool.

Non si esportano scritture dirette a posizione, salute, RNG, cooldown o piani accettati. Reset e caricamento replay sono operazioni di sessione diagnostica con lifecycle esplicito, non azioni player. Fixture artificiali del validator restano fixture, etichettate come tali.

## 4. Controllo temporale e percorso input

Tre modalità distinte: **offline deterministica**, **live controllata dall'agente**, **live osservata con giocatore umano**. `step` e `run_until` sono solo offline; non arrestano una callback con device attivo né simulano che l'audio già udito possa essere riavvolto. Un replay diagnostico parte in una sessione separata.

L'LLM invia batch temporali finiti. Il controller locale li esegue o applica una policy bounded di durata esplicita. Una micro-policy «verso la safe area» è privilegiata e va etichettata; non è introdotta in M1/M2 e non aggira il safety guard. Per comportamento reattivo in M4/M5 il controller deve dichiarare ritardo osservativo, frequenza, rumore e azioni consentite, altrimenti è un oracolo ideale.

Ogni richiesta porta versione, sessione/epoch, ID idempotente, modalità e tick target. Gli ingressi mantengono press/hold/release, anche per azioni continue. Il coordinatore controlla range, valori finiti, ordine, limiti del batch, tick passati e capacità; l'ack distingue ricezione, accettazione e applicazione effettiva. Gli errori includono almeno `unsupported`, `wrong_mode`, `stale_epoch`, `late`, `queue_full`, `invalid_payload`, `cancelled`. Un retry con stesso ID non ripete un dash. Per il primo profilo i comandi in ritardo sono rifiutati: nessuna retrodatazione o applicazione immediata nascosta.

D-AO-01 congela in M2 il nucleo comune `InputAction`/`ActionState` per press/hold/release del tono: SPACE fisico e runner passano dalla stessa normalizzazione e dalla stessa applicazione sul coordinatore, che pubblica il controllo audio. Nessun percorso agent-only o scrittura diretta del runner a `AudioControlFrame`. M2 definisce sorgente esclusiva, ordine e tempi richiesti/effettivi del test finito; D-AO-03 estende questo nucleo in M3 a movimento/dash, scheduling per tick e ordinamento multi-source. Le regole complete dei batch per tick descritte sopra appartengono a questa estensione M3; M2 non le dichiara già implementate. Nella sessione umana l'agente è read-only per default; il controllo esclusivo richiede un cambio esplicito di modalità visibile al giocatore. Disconnessione, timeout, perdita focus, pausa, reset e shutdown rilasciano gli input agente; i batch della vecchia epoch sono invalidati. Non si mescolano due sorgenti silenziosamente.

Un comando semantico `tone_test.hold` potrà condividere la stessa azione normalizzata della tastiera, ma solo un test OS spazio prova il percorso `IsKeyDown`. Lo smoke legacy va preservato fino alla verifica di equivalenza del nuovo dispatcher. Lo spazio del tono è un comando diagnostico della baseline, non la definizione futura del dash.

## 5. Osservazioni e correlazione dei clock

Gli artefatti correlano `run_id`, build/commit, schema e profili, seed/policy/RNG, origine input, modalità player/debug, sequence, epoch e intervalli tick/sample-frame. Lo snapshot descrive il tick realmente osservato, non quello richiesto. Ogni canale ha sequence propria e segnala buchi: latest-value telemetry non equivale a event log lossless.

Per il tempo distinguere:

- tick autoritativo e sample frame logico del transport;
- indice PCM al sample rate effettivo del device e conversione razionale;
- tempo monotono di input, cattura, invio/ricezione e analisi;
- render frame, tick interpolati e alpha;
- cursore/qualità della stima di presentazione audio e incertezza.

Un reset non rende confrontabili timestamp di epoch diverse. Non sottrarre clock non sincronizzati; sull'esterno si misura round-trip oppure si documenta la sincronizzazione e il suo errore. Durante pausa il transport può restare fermo mentre il device produce silenzio: conservare anche la timeline monotona/device della cattura. Una coppia frame+audio deve dichiarare skew e intervalli coperti; non promettere snapshot globale atomico di thread indipendenti.

## 6. AudioProbe: ascolto e misura

Il tap opzionale si colloca sul PCM finale consegnato dal motore al device, dopo mix/gain del gioco, prima della presentazione hardware. In M1 estesa/M2 registra il tono; in M2 evolve al mix procedurale. La callback copia in slot preallocati con singolo producer/consumer, bounded rispetto al massimo blocco supportato. Non alloca, non scrive file, non fa FFT, codifica, IPC, log o attesa. Overflow o blocco oltre capacity produce contatore e gap; mai overwrite dello slot posseduto dal consumer, mai producer che avanza l'indice del reader.

La storia «ultimi N secondi» è costruita nel worker, non tramite una seconda lettura concorrente della ring SPSC. Avvio/arresto del tap e lifetime dei buffer richiedono handshake fuori callback; liberare memoria soltanto dopo quiescenza. Saturazione della cattura degrada l'evidenza, non blocca il device.

WAV PCM è il primo formato: registra sample rate, canali, formato, frame iniziale/finale e segmenti mancanti. Frequenza stimata, RMS, sample peak, DC e conteggio clipping sono sufficienti per il tono. In M2 si aggiungono onset e fase rispetto al Music Intent. LUFS richiede algoritmo/finestra/gating definiti; true peak non coincide con sample peak. Una discontinuità può essere un attacco intenzionale: il detector di crackle va validato con fixture e ascolto, non usato come prova assoluta.

Per driver/device utilizzare, quando autorizzato e disponibile, loopback di sistema o misura esterna separata dal tap. Il loopback include il percorso software ma non prova da solo l'uscita acustica. Ascolto umano e misure hardware restano evidenze distinte. Le capacità del client si negoziano: se non può ingerire audio, il risultato è «misurato quantitativamente, ascolto agente non eseguito».

## 7. VisualProbe, sequenze e streaming

`player` conserva l'immagine del giocatore e il profilo di accessibilità attivo; `debug` aggiunge ID, forme autoritative e clock. La cattura debug non forza overlay sulla finestra del giocatore. Quando entrambe sono prodotte, condividono identità di render frame e dati di interpolazione; una composizione separata va misurata perché può costare un pass aggiuntivo. La futura mask `semantic` resta differita finché non serve a una diagnosi concreta.

Evoluzione necessaria:

1. **M1 estesa/M2:** clip WAV del cambio tono; eventuale frame di contesto come cattura statica diagnostica opzionale, fuori dal gate del tono e non ancora contratto VisualProbe.
2. **M3:** sequenza ordinata di frame player/debug, manifest dei tempi e audio correlato; permette di esaminare telegraph → attivazione → attraversamento.
3. **M4:** buffer circolare nel worker e salvataggio di una finestra pre/post evento; selezione per hit, dash, fallback o intervento tecnico, con limiti di frequenza e quota disco. **Cambiato per M4** (D-M4-16, [ADR-0012](adr/0012-m4-entry-decisions.md)): niente buffer durante il gioco. La clip si rifà dalla partita registrata, da 3 s prima a 2 s dopo l'evento, al massimo 8 per partita e 256 MB l'una; i buchi si dichiarano. Non mostra ciò che lo schermo ha mostrato davvero, con ritardi e immagini saltate: la cattura durante il gioco torna in M5 (SEM-63).
4. **M5:** osservazione live read-only della sessione umana tramite flusso di frame timestampati; registrazione locale con qualità sufficiente per analizzare il timing. Non attendere M7 per il primo live.
5. **M6–M7:** spike su video/audio continuo a latenza ridotta e successiva valutazione. Codec, container, trasporto e client si scelgono solo dopo il benchmark; un esito negativo conserva sequenze/clip e documenta il limite.

«Live» e «registrazione completa» richiedono politiche diverse. Il live conserva il frame recente, scarta ritardo accumulato e mostra età/gap; la clip cerca continuità e segnala incompletezza. Se il receiver si ferma, il gioco continua. Preview ridotta non basta a giudicare una hitbox piccola: la clip diagnostica mantiene risoluzione e frequenza adeguate al fenomeno.

Una sequenza PNG+WAV evita subito una dipendenza codec, ma non è già uno stream video consumabile da ogni modello. A 1280×720 RGBA8, un frame raw occupa 3.686.400 byte; 60 frame/s sono 221.184.000 byte/s, prima di copie e overhead. Dieci secondi raw richiedono circa 2,21 GB decimali: non è un budget accettabile implicito. Riduzione preview, compressione worker, buffer bounded e readback GPU asincrono vanno valutati; leggere il framebuffer può introdurre stall anche senza file I/O.

Nessuna adozione automatica di FFmpeg, browser runtime, WebRTC o encoder. Una soluzione con API native Windows può essere studiata, ma non è già scelta né verificata. SDK/codecs nuovi richiedono inventario, pinning dove applicabile, licenze e decisione d'ingresso. La disponibilità del client a ricevere streaming è una verifica dipendente dalle capacità esterne, separata dal gate obbligatorio di produzione e misura del progetto (§10).

## 8. Latenza: che cosa misurare

Il percorso umano resta locale e non attraversa gateway, tool call o modello. A 120 Hz un tick vale circa 8,333 ms; il render nominale a 60 Hz vale circa 16,667 ms. Questi intervalli non sono la latenza totale né la sua garanzia.

| Segmento | Evidenza necessaria | Limite |
|---|---|---|
| Input OS → polling/normalizzazione | Timestamp ingresso osservato e consumo | Il polling non misura il contatto fisico del tasto |
| Azione → applicazione | Tick target/effettivo, ack | Un test schedulato nasconde la variabilità OS |
| Applicazione → immagine | Frame render e presentazione stimata/misurata | Cattura framebuffer non misura fotoni sul display |
| Applicazione → audio | Primo campione con effetto e presentation quality | Il tap non misura suono acustico |
| Cattura → agente | Enqueue, encoding, trasporto, decode, età osservazione | Clock esterni e coda client aggiungono incertezza |
| Agente → azione successiva | Durata inferenza/tool e ack | Nessun budget realtime affidato all'LLM |

In M5 fissare profilo hardware, buffer audio, vsync, risoluzione e scena; confrontare capture OFF/ON/consumer lento, tastiera/gamepad, carico nominale e scena densa. Riportare p50/p95/p99/massimo, numerosità, warmup, drop e suspension, oltre alla frequenza nominale. Soglie di input-to-effect e overhead si congelano **prima** della misura M5; in M7 si verificano sul contenuto finale. Misure input-to-photon/acoustic richiedono hardware/procedura dedicati, non si deducono da ack software.

## 9. Scenario minimo: spazio e cambio di tono

Primo task implementativo in M2: introdurre il nucleo minimo del dispatcher comune con `InputAction`/`ActionState` del tono (D-AO-01), poi collegare SPACE fisico e runner finito sulla baseline M1 alla stessa azione hold/release normalizzata, con tap PCM, manifest e report. In una prova separata, input OS sulla finestra focalizzata verifica il tasto spazio. Se il client non può controllare app native, questa parte resta manuale o usa un adapter locale esplicitamente implementato: non dichiararla automatizzata per il solo successo dell'API semantica.

Profilo sperimentale `tone_probe_v0` (**proposed**, da accettare all'ingresso): 1 s baseline, 1 s hold, 1 s release, 48 kHz logici, canali/rate device registrati; finestre di analisi stabili da 250 ms escludono i primi 100 ms di ogni transizione. Tolleranza iniziale di stima ±2 Hz attorno a 220/440/220 Hz. Non è una soglia di latenza input, né un tuning del gameplay. Una cattura di 3 s stereo float32 a 48 kHz pesa 1.152.000 byte; capacità effettiva della ring e massimo blocco si fissano dopo ispezione del device.

L'identificatore `AC-AO-01` designa due verifiche distinte:

- **`AC-AO-01A` — mandatory, sotto controllo del progetto:** dispatcher comune e runner; press/hold/release attraverso lo stesso ingresso normalizzato; cattura PCM/WAV e analisi quantitativa non tautologica 220 → 440 → 220 Hz nelle finestre previste, con segnale non silente; manifest con tick/epoch, tempi richiesti/effettivi e qualità di presentazione; gap/overflow dichiarati e RT test con tap attivo e consumer stall (zero allocazioni e lock bloccanti). Include la prova SPACE OS sulla finestra focalizzata, automatica oppure con procedura manuale ed evidenza registrata. La sola presenza del campo richiesto a 440 Hz non produce PASS. Un requisito mancante o fallito di 01A impedisce la chiusura M2 secondo AGENTS §5.1.
- **`AC-AO-01B` — capability-dependent, supplementare:** audio effettivamente consegnato al client agente e giudizio percettivo registrato. Esito `passed`, `failed`, `blocked` o `unsupported`; `unsupported` richiede evidenza della capacità assente, `blocked` descrive un impedimento a una capacità prevista. Nessun ascolto è dichiarato senza ingestione effettiva. L'assenza della capacità esterna non blocca la chiusura dell'implementazione M2 e non rende superata 01B. Un fallimento percettivo con possibile difetto del gioco genera un finding da verificare: non viene ignorato perché il criterio è supplementare.

## 10. Roadmap delle verifiche

L'esecuzione di M2 è suddivisa in M2.1–M2.5 nella specifica §32: contratti, tono/sonde, transport/scheduler, musica procedurale e verifica integrata. AC-AO-01A/01B appartengono a M2.2, AC-AO-02 alla verifica M2.5; le sonde vengono così costruite prima della valutazione della musica complessa. Dipendenze e gate restano definiti nella specifica, stato ed evidenze in [progress.md](progress.md). Questa suddivisione non anticipa VisualProbe o streaming e non modifica l'obbligatorietà dei criteri.

Questi ID identificano le estensioni in specifica §32; i dettagli dei profili si congelano nei decision record all'ingresso di ogni milestone. I gate del progetto restano obbligatori: produrre/correlare artefatti, verificare budget e contratti e registrare il risultato. La consegna audiovisiva al modello e il suo giudizio sono verifiche supplementari dipendenti dal client, da riportare separatamente anche in M3–M8. In M6/M7 il report dello spike e il benchmark locale sono obbligatori; ricezione/analisi video live da parte del client possono risultare `unsupported`/`blocked` senza impedire la chiusura della milestone. Nessun criterio originale di ascolto umano, accessibilità, hardware o playtest viene reso facoltativo; una capacità mancante nel progetto non si riclassifica come limite del client.

| Milestone | Incremento | Accettazione dell'estensione |
|---|---|---|
| Baseline M1, task in M2 | Tono controllabile e PCM osservabile | `AC-AO-01A` mandatory (dispatcher comune, PCM, RT, manifest e prova OS anche manuale); `AC-AO-01B` supplementare dipendente dal client; nessuna modifica ai PASS storici |
| M2 | Music Intent, AudioProbe e primo contratto versionato | `AC-AO-02`: capture bounded, overflow/lifecycle testati; onset correlati all'intent; adapter dichiara capacità e limiti |
| M3 | Input scheduling del nucleo player e VisualProbe sequenziale | `AC-AO-03`: stesso percorso normalizzato del player, press/release ai confini, sequenza telegraph/hazard con player/debug e audio, gap/skew dichiarati |
| M4 | Step/headless, scenario/replay e clip evento | `AC-AO-04`: stessi hash per input/decisioni accettati; late/epoch/capacity rifiutati, fixture fairness resta autoritativa; pre/post evento e capture OFF/ON confrontate |
| M5 | Osservazione live umana e test input end-to-end | `AC-AO-05`: agente read-only, disconnessione innocua, controlli comparati, latenza/overhead entro soglie prefissate; regressioni validator per cambi player |
| M6 | Explanation trace e spike video/audio continuo | `AC-AO-06`: scelta CIE e interventi correlabili; exact replay completo; report spike con età/gap/costo/client, senza promettere riflessi LLM |
| M7 | Corpus percettivo e gate qualità del video | `AC-AO-07`: player view, sequenze dense, reduced flashes, audio e sincronismo; benchmark streaming con esito esplicito, playtest umano e gate originali preservati |
| M8 | Lab e personas riusano contratti/scenari | `AC-AO-08`: risultati indicizzati/versionati e corpus senza leakage; distingue controller privilegiati, percettivi e umani |
| M9–M11 | Pacchetti/custom audio | Riutilizzo delle sonde per caricamento, confidence, mix/stem; nessuna dipendenza tool nel game |
| M12 | Portabilità | Nuovo profilo input/capture/device misurato su Android, senza assumere 120 Hz o codec Windows |
| M13 | Studio | UI del controllo solo se approvata; WebMCP eventualmente adapter dell'editor |

MCP viene valutato dopo il runner locale M2, con obiettivo M3/M4 se il client lo supporta. Il gate riguarda il contratto e un adapter utilizzabile, non impone un vendor o una GUI. `.cymtest` è il formato degli scenari di M4 (D-M4-16); prima bastavano fixture finite versionate. Non duplicare `RunRecord`/decision trace: lo scenario li referenzia e il manifest lega hash e versioni.

## 11. Evidenze, failure e riservatezza

Ogni run produce un manifest con configurazione, input richiesti/accettati/applicati, eventi, riferimenti a `RunRecord` e trace, artefatti audio/frame, metriche con algoritmo/versione e giudizio agente separato. I risultati dei gate del progetto sono `passed`, `failed`, `not_run`, `blocked` o `inconclusive`; le verifiche supplementari del client distinguono anche `unsupported` documentato; catture incomplete non diventano PASS percettivi. Un timeout non equivale a successo, né un missing frame a telegraph assente.

### 11.1 Validazione multimodale in prima persona e skill di progetto

Per evitare test tautologici o verifiche limitate a meri valori scalari, lo sviluppo con CACP integra direttamente le capacità multimodali dell'agente. Ogni scenario diagnostico esporta sia metriche machine-readable (manifest JSON) sia artefatti percettivi completi (`.wav` generati da `AudioProbe`, e da M3 sequenze di frame grafici da `VisualProbe`). L'agente esamina in prima persona questi artefatti tramite ingestione multimodale (audio e immagine) per esprimere un giudizio percettivo qualitativo (purezza del timbro, assenza di artefatti o click, coerenza e leggibilità audiovisiva). La procedura operativa per eseguire e convalidare questi test è codificata e mantenuta nella skill locale del repository: [`.agents/skills/cacp-testing/SKILL.md`](../.agents/skills/cacp-testing/SKILL.md), aggiornata ed estesa progressivamente a ogni incremento.

Gli artefatti diagnostici non entrano nell'hash gameplay; la cattura può comunque alterare scheduling/deadline reali. Il confronto OFF/ON è necessario: ogni intervento o deadline miss continua a influire sull'idoneità Pure Seed secondo la specifica. Il replay exact registra azioni effettive e decisioni accettate; seed da solo non riproduce una run adattiva. Non promettere PCM o pixel bit-identici fra driver/GPU diversi.

Sessione osservata opt-in, indicatore visibile e stop immediato; cattura confinata al gioco e al suo audio, senza microfono o desktop impliciti. Artefatti locali per default, quota/durata e cancellazione definite dal profilo. Invio a modelli esterni distinto dalla semplice registrazione locale. Il gateway è disabilitato nella distribuzione normale, accessibile localmente con permessi di sessione; niente shell, script arbitrari o scritture fuori dalla directory artefatti. Il singolo controllo esclusivo evita anche ingressi conflittuali da più client.

## 12. Decisioni da congelare e rischi

| Decisione futura | Scadenza | Contratti / verifica |
|---|---|---|
| D-AO-01: nucleo input comune, runner/IPC, versione e discovery | Prima di AC-AO-01A in M2 | `InputAction`/`ActionState` tono, normalizzazione condivisa SPACE/runner, press/hold/release, ordine/sorgente esclusiva e tempi del test; alternative file runner/named pipe, schema/limiti, idempotenza, timeout/sessione; capability test separato dal gate progetto |
| D-AO-02: tap e `tone_probe_v0` | Prima del primo task M2 | Capacità in frame/byte, massimo blocco, overflow, lifecycle, rate/channels; RT test e prova tono |
| D-AO-03: estensione dispatcher e visual capture — **decisa**, D-M3-02 in [ADR-0011](adr/0011-m3-entry-decisions.md) | Prima del nucleo M3 | Estendere il nucleo M2 a movement/dash, scheduling per tick e ordine multi-source; budget readback, FPS/risoluzione; equivalenza input e sequenze |
| D-AO-04: scenario e retention clip — **decisa**, D-M4-16 in [ADR-0012](adr/0012-m4-entry-decisions.md) | M4 ingresso | Schema `.cymtest` o alternativa, pre/post in s, quota in byte, gap; replay/overflow |
| D-AO-05: latenza/live preview | M5 ingresso | Soglie in ms, preview FPS/byte/s, qualità clip e hardware; OFF/ON/stall, tastiera/gamepad. **Condizioni d'ingresso proposte (2026-10-21):** ricerche R-M5-1..6 del [dossier sui metodi di valutazione CACP](research/M2_4_CACP_Evaluation_Methods.md) §7.1 (monitor audio live, trasporto verso l'agente, onset per ruolo, affidabilità dei giudizi live, capacità aggiornate dei modelli, loopback/device) |
| D-AO-06: video continuo | Spike M6, valutazione M7 | Codec/trasporto/client/licenze, p95 età/skew/overhead; alternative sequenze, API native, codec esterno approvato. **Condizioni d'ingresso proposte (2026-10-21):** ricerche R-M6-1..5 del [dossier sui metodi di valutazione CACP](research/M2_4_CACP_Evaluation_Methods.md) §7.2 (streaming verso i modelli, sincronismo A/V, codifica e dipendenze, affidabilità dei modelli video, validazione del critic) |

Il [dossier sui metodi di valutazione CACP](research/M2_4_CACP_Evaluation_Methods.md) (2026-10-21) documenta i limiti misurati e documentati dei metodi d'ascolto e lettura degli agenti (§3). Il titolare ha approvato per Inc-5 (2026-10-21) gerarchia dei metodi, pacchetto di evidenza riproducibile, risultato di valutazione strutturato v0, AC-AO-02 per ruolo, strumenti e calibrazione (§6, R1–R6); R1 è registrata in ADR-0005 D-M2-11. I contratti di R2–R6 per Inc-5 (registro degli eventi applicati, stem per ruolo, descrittori, pacchetto `public/`/`sealed/`, risultato v0, calibrazione) sono in [ADR-0006](adr/0006-m2-4-inc5-entry-decisions.md), `accepted for implementation`, attuati in Inc-5 e ratificati dal titolare il 2026-11-03 ([registro](m2_4_decision_ratification.md)).

D-AO-01 e D-AO-02 sono decise in [ADR-0003](adr/0003-m2-decisions-contracts.md), D-AO-03 in ADR-0011 e D-AO-04 in ADR-0012. D-AO-05 e D-AO-06 restano **deferred**. Ogni decision record deve riportare opzione, alternative, motivazione, contratti, parametri con unità, criteri ed esito; i principi integrati in specifica e le decisioni prese qui sopra sono **accepted for implementation**, nessun parametro nuovo è **validated**. Non si blocca la musica M2 su codec M6 o design M5.

Il rischio principale è costruire un'infrastruttura più grande del gioco: ogni incremento serve un caso verificabile della milestone corrente. Seguono costo di readback/codifica, leakage di informazioni privilegiate, falsa precisione temporale, disponibilità del client e conservazione eccessiva di dati. La mitigazione è una baseline finite-run, capacità negoziate, budget espliciti e risultati onesti su prove non eseguibili.

## 13. Contributo Dreamforge: valutazione ed evoluzione

Riferimento consultato tramite GitHub il 2026-10-07: [Dreamforge, commit 71210140df8861745d210e9ee84d726355d143ea](https://github.com/naturewhisp/dreamforge-engine/tree/71210140df8861745d210e9ee84d726355d143ea). L'albero consultato contiene AGENTS e documentazione; non attesta un motore implementato o risultati sperimentali. Stato più recente in §13.6. La [specifica Dreamforge](https://github.com/naturewhisp/dreamforge-engine/blob/71210140df8861745d210e9ee84d726355d143ea/docs/01_specifica_tecnica_agent_native_graphics_engine.md) §3, §5.6, §6.2, §7 e §8 offre pattern utili per parità delle API, diagnosi, critic e separazione dei flussi. Il testo allegato dal titolare propone la loro adattazione a CYMATICA; gli esempi che seguono sono analisi progettuale, non schemi già accettati o implementati.

### 13.1 Agent UI Parity e separazione dei flussi

La parità significa stessa semantica degli ingressi umani e agentici per le capacità rilevanti alla milestone; non disponibilità immediata di API per ogni menu. Le capacità supportate e quelle differite vanno dichiarate. Il runtime deve funzionare senza agenti e i contratti non dipendono da un modello. CACP è l'interfaccia di controllo/osservazione per lo sviluppo, mentre CIE prende le decisioni di gioco; il critic esterno non è un componente decisionale del runtime.

Distinguere **control plane** (discovery, richieste finite, scenario, riferimenti agli artefatti) e **data plane** (PCM, eventi, frame, clip e telemetria, con trasporto locale bounded). Sono responsabilità dei contratti esistenti, non nuovi sottosistemi. D-AO-01 documenterà questa distinzione nel runner/IPC; D-AO-06 la applicherà allo streaming. MCP può restituire singole immagini/audio o riferimenti, ma non diventa il percorso ad alta frequenza dei frame o dei riflessi.

### 13.2 Structured Evaluation Result e ciclo di correzione

**Deciso in D-M4-16** ([ADR-0012](adr/0012-m4-entry-decisions.md)): in M4 c'è solo il rapporto del validatore; lo schema per i critici si decide in M7, dove si usa.

Evoluzione proposta in M4 (D-AO-04), da usare nel corpus percettivo M7: risultato versionato con evaluation/finding ID, scenario e run/build/profile, criterio/versione, tipo di valutatore (assertion, misurazione, umano, critic agente), esito, severità, evidenze referenziate e informazioni disponibili al valutatore. Gli intervalli tick/sample-frame richiedono epoch, unità e convenzione degli estremi. Registrare viste player/debug effettivamente consumate, gap/skew, versione del modello/prompt se pertinente e breve descrizione del finding. La confidence è opzionale, finita e non calibrata per default: 0.84 non significa probabilità validata di difetto.

Un finding visivo identifica entità tramite ID e generazione quando disponibili; non inventa ID desunti dai pixel. Proposte di correzione sono advisory, mai comandi eseguibili automaticamente. Parser con limiti e validazione dei riferimenti prima di archiviare; testo/schema invalido genera errore di valutazione, non approvazione. L'esito del critic resta distinto dal gate del progetto e dai risultati autoritativi: un giudizio positivo non annulla collisioni, unknown o assertion fallite.

Il ciclo è `execute → observe → evaluate → diagnose → correct → verify`. Controller e critic hanno ruoli separati; per giudicare leggibilità il critic riceve prima la vista player, poi eventualmente dati privilegiati per diagnosi, registrando i due passaggi. La review indipendente di AGENTS resta il gate di chiusura, non viene sostituita da un secondo prompt dello stesso autore. Non introduce un obbligo di delegazione per ogni task ordinario.

La verifica dopo una modifica distingue exact replay compatibile dalla riesecuzione dello scenario: cambiando regole, contenuto o schema non si assume che un vecchio replay sia compatibile. Riportare divergenze e confrontare criteri/versioni, non aggiornare golden automaticamente. Gli assertion/hardware/playtest rimangono nei propri ambiti; un critic segnala problemi da investigare e non certifica da solo la qualità.

### 13.3 Diagnostic Observation Bundle

In D-AO-03/M3 valutare un manifest che raggruppa frame player e debug, snapshot autoritativo, eventi, entità/generation ID, coordinate dell'arena, tick/epoch, interpolazione e intervallo PCM correlato. Il bundle è una raccolta di riferimenti con provenienza e skew, non uno snapshot globale atomicamente acquisito.

**Deciso in D-M4-16** ([ADR-0012](adr/0012-m4-entry-decisions.md)): nessuna maschera in M4. Le zone trovate dal validatore sono dati, disegnati nella vista debug.

Semantic ID mask, forme di collisione e fasi del telegraph sono **opzioni proposed** da confrontare con dati strutturati/overlay, con obiettivo di una decisione entro M4 (D-AO-04), non un nuovo mandatory M2 o una promessa di tutte le mask. Distinguere classe semantica dall'ID d'istanza; versionare mapping e trasformazione pixel/coordinate logiche. Una collision mask rasterizzata è diagnostica: non sostituisce primitive, swept transitions o raggiungibilità del validator. Un'area non occupata non è automaticamente una safe region validata. Nessuna importazione di depth/wireframe 3D.

La scelta richiede un caso diagnostico concreto, budget di memoria/readback e confronto OFF/ON; dati mancanti sono dichiarati. La vista privilegiata non influenza una valutazione dichiarata player-only e non diventa input nascosto di un controller percettivo.

### 13.4 Development Episode offline

**Rinviato a M8** (D-M4-16, [ADR-0012](adr/0012-m4-entry-decisions.md)).

Proposta da definire insieme agli scenari/evidenze M4 e consolidare nel tooling M8: un episodio collega scenario/versione, baseline commit/run, finding, modifica commit o diff identificato, run di verifica e disposizione del finding. Stati proposti: open, resolved, unresolved, inconclusive, dismissed con motivazione; chiusura soltanto con evidenza verificata. Una modifica non committata può essere identificata da hash del diff, senza inventare un commit.

Conservare anche fallimenti e falsi positivi, con quota, retention e privacy già previste; se gli artefatti scadono, dichiararlo. Referenziare RunRecord/trace/manifest senza duplicarli o alterare la run storica. JSON/JSONL nel tooling è una prima opzione, non una decisione di storage congelata; SQLite resta eventuale scelta Lab, mai dipendenza introdotta qui nel runtime.

Raccogliere episodi non autorizza training. Un eventuale dataset richiede provenienza/licenza, review delle etichette, separazione per seed/family/episodio e regressioni secondo specifica §19.5. I soli PASS di un critic non rendono dati validati; nessuna soglia Dreamforge di numerosità viene trasferita automaticamente.

### 13.5 Impatto e alternative escluse

M2.1–M2.5, AC-AO-01A/01B e AC-AO-02 restano invariati: parità e separazione dei flussi chiariscono invarianti già necessari, senza nuovi deliverable M2. Bundle, risultato strutturato ed episodio sono evoluzioni: il bundle è deciso in M3 (D-M3-02); per gli altri due M4 ha deciso il rinvio, a M7 e a M8 (D-M4-16, §13.2 e §13.4). Finché tali contratti non sono congelati, non sono gate implementativi aggiuntivi.

Non si adottano stack Rust/wgpu, browser/Three.js/Playwright, SceneDelta per scrivere stato gameplay, A2A, inferenza locale, LoRA o zero-copy GPU. Il ciclo di correzione opera su codice/policy/asset offline con verifica e contratti di CYMATICA; non corregge posizione, cooldown, RNG o piano accettato durante la run. Nessuna dipendenza o requisito hardware Dreamforge viene introdotto.

### 13.6 Aggiornamento del 2026-12-27: Dreamforge ora ha codice e misure

§13.1–13.5 descrivono Dreamforge quando conteneva solo documenti. Al commit [`5141a6b`](https://github.com/naturewhisp/dreamforge-engine/tree/5141a6becbe769e5b21d24ed425f6d06624a47b9) contiene un verificatore, un piccolo gioco 3D, un giocatore simulato e un ciclo di miglioramento. Tre metodi possono servire qui. Sono **proposte da approfondire in questo progetto**: nessun requisito, dipendenza o criterio cambia. Si riprende il metodo, non il codice, che è in TypeScript.

| Metodo | Dove può servire | Risultato in Dreamforge | Da approfondire qui |
|---|---|---|---|
| **Casi casuali con risposta nota per costruzione** ([codice](https://github.com/naturewhisp/dreamforge-engine/blob/5141a6becbe769e5b21d24ed425f6d06624a47b9/tools/conformance/random.ts), [risultati](https://github.com/naturewhisp/dreamforge-engine/blob/5141a6becbe769e5b21d24ed425f6d06624a47b9/docs/06_risultati_m0.md) §2–3) | Validatore di M4, accanto alle fixture approvate e ai sei casi di `escape_routes --self-test` | La prima esecuzione trovò 984 falsi allarmi e un difetto mancato su 72.000 oggetti, sfuggiti ai casi scritti a mano. Dopo le correzioni, zero errori su 6.000 stanze, con 108.448 difetti inseriti | Come costruire scene di minacce in cui la via d'uscita c'è, o manca, per costruzione. In Dreamforge le stanze sono ferme; qui conta anche il tempo |
| **Miglioramento a cricchetto** ([codice](https://github.com/naturewhisp/dreamforge-engine/blob/5141a6becbe769e5b21d24ed425f6d06624a47b9/agent-runtime/src/ratchet.ts), [risultati](https://github.com/naturewhisp/dreamforge-engine/blob/5141a6becbe769e5b21d24ed425f6d06624a47b9/docs/07_risultati_m1a.md) §2–3): si tiene una modifica solo se rispetta i vincoli, alza il voto totale e non peggiora altri aspetti | Ricerca offline dei parametri dei pattern per le difficoltà basse (SEM-57): oggi a piedi nessun livello provato rispetta la regola proposta ([nota](research/M3_5_Reaction_Time.md) §3) | Voto di un livello da 34 a 89 su 100 in 320 tentativi | Quali aspetti misurare e con quali seed riservati. Il voto del ciclo è ottimistico: 0,913 contro 0,887 rimisurato. I vincoli di fairness vengono sempre prima del voto |
| **Giocatore simulato con errori separati** ([codice](https://github.com/naturewhisp/dreamforge-engine/blob/5141a6becbe769e5b21d24ed425f6d06624a47b9/engine-core/web/src/game/playtest.ts)) | SEM-60 e la sua [ricerca](research/M4_Simulated_Player_Research.md) | Misura la quota di tentativi riusciti per ogni passaggio, con errori di tempo, direzione e spinta | Solo esempio di struttura: conosce tutto il livello, non reagisce in ritardo e **non è stato confrontato con persone**. Non soddisfa le prove del §6 di quella ricerca |

Nell'altra direzione, Dreamforge riprende da qui le vie d'uscita, il tempo di reazione e il protocollo della prova D-M3-10. Voce del registro: S-M3-19 in [ADR-0011](adr/0011-m3-entry-decisions.md) §6.

### 13.7 Aggiornamento del 2026-12-31: la musica come servizio, e una musica che dà il tempo

Due idee del titolare, nate lavorando a Dreamforge. Sono **proposte da approfondire in questo progetto**: nessun requisito, contratto, dipendenza o criterio cambia, e nessuna riga di codice è stata scritta qui. Se e quando farle lo decide CYMATICA, con le sue milestone; Dreamforge ne sarebbe un cliente e funziona anche senza.

**Generare musica per altri progetti.** Il compositore di M3 diventerebbe un programma da riga di comando: seme e richiesta in ingresso, WAV e scheda in uscita. MCP sarebbe un involucro sottile sopra lo stesso programma. È una cosa **diversa** dal server MCP del §3 e dello [studio CACP v2](research/CACP_Multimodal_Ears_And_Eyes_Gemini_Claude_Study_2026-11-26.md) §5.3, che serve a valutare questo gioco: confini, permessi e dati non sono gli stessi. Tre comandi proposti ([ADR-031 di Dreamforge](https://github.com/naturewhisp/dreamforge-engine/blob/e9c7d0b41a301b322e00ef92c1dd9046bbd37fa3/docs/03_adr_decisioni_architetturali.md)):

| Comando | Che cosa fa |
|---|---|
| `compose` | genera un brano da un seme e da un'intenzione: durata, carattere, tensione nel tempo |
| `describe` | dice tempo, sezioni e momenti forti, per sincronizzare ciò che si vede |
| `render_stems` | scrive le parti separate, se è il gioco a mescolarle |

La prova di fattibilità è stata fatta **fuori da questo repository** ([ricerca 002](https://github.com/naturewhisp/dreamforge-engine/blob/e9c7d0b41a301b322e00ef92c1dd9046bbd37fa3/docs/ricerche/002_che_cosa_riusare.md)): il motore musicale compila su Linux cambiando tre righe, per una differenza di tipi tra compilatori; scrive un brano di 69 s in 0,8 s; la composizione ha la stessa impronta registrata su Windows (`741e6353448fb369`), il file audio non è identico byte per byte.

**Una musica che dà il tempo ai gesti.** Se la musica scandisce i salti, chi gioca è invogliato ad andare a tempo e trova da sé il ritmo giusto. È l'altra faccia di S-M3-01: là la musica segue ciò che succede, qui lo guida. Che cosa servirebbe:

1. **Ricevere i momenti da sottolineare,** in battiti, oltre al seme. Oggi il compositore sceglie da solo: quattro coppie di tempi (`engine/audio/level_form_m3.cpp`, da 112/132 a 132/150) e il cambio a metà brano.
2. **Tenere un tempo solo,** se il livello è costruito su un battito. In Dreamforge si corre a 6 m/s: a 120 BPM un battito sono 3 metri.
3. **Aspettare chi cade o si ferma,** o ripartire dal battito seguente: altrimenti si viene puniti due volte.

Che cosa si sa finora ([ricerca 005](https://github.com/naturewhisp/dreamforge-engine/blob/e9c7d0b41a301b322e00ef92c1dd9046bbd37fa3/docs/ricerche/005_vista_e_ritmo.md)): su sette partite di una persona i salti **non** seguono alcun battito, perché quel livello non è costruito su un ritmo. Prima va costruito il livello a battiti, poi si chiede la musica. La prima prova si fa in Dreamforge con un battito semplice, senza CYMATICA: se non aiuta con la musica a tempo più che con la stessa musica spostata di mezzo battito, l'idea cade e qui non serve niente.

Voce del registro: S-M3-20 in [ADR-0011](adr/0011-m3-entry-decisions.md) §6.

## 14. Riferimenti verificati

Consultati il 2026-10-07, come riferimenti e non dipendenze:

- [MCP — Tools](https://modelcontextprotocol.io/specification/2025-11-25/server/tools): strumenti con schemi e risultati strutturati; supporta contenuti immagini/audio, non garantisce consumo video live o latenze del modello. L'adapter deve verificare le capacità del client.
- [Chrome — WebMCP](https://developer.chrome.com/docs/ai/webmcp): standard web proposto, API JavaScript/form HTML. Conferma la pertinenza a un eventuale editor web, non impone un browser al gioco nativo.
- [GameWorld — sito del progetto](https://gameworld-project.github.io/): riferimento per benchmark di agenti di gioco; non prova prestazioni o fairness di CYMATICA.
- [miniaudio — manuale](https://miniaud.io/docs/manual/): confini della callback/device. Il tap proposto resta un componente da implementare e verificare sul commit pinned del progetto.

I riferimenti secondari Agent Surface e Doom Agent Arena della proposta non sono assunti come fondamento normativo. L'architettura qui descritta è una valutazione progettuale per CYMATICA, non una proprietà dimostrata dai benchmark citati.
