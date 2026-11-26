# CYMATICA — Studio Architetturale CACP v2: "Orecchie e Occhi" per Agenti Gemini e Claude

- **Data:** 2026-11-26
- **Commit baseline:** `7d47a95`
- **Stato:** Studio architetturale e proposta non normativa (*proposed*). Nessuna modifica a codice di runtime, contratti, ADR, golden, `docs/dependencies.md` o file di configurazione.
- **Riferimenti normativi consultati (FT):**
  - [Specifica tecnica](../../CYMATICA_Specifica_Agentica_Sviluppo.md) (§31.5 *Controllo agentico e osservazione audiovisiva incrementale*, §31.6 *Riferimento Dreamforge*, §32 *Roadmap revisionata*: `AC-AO-01..08`);
  - [DESIGN.md](../../DESIGN.md) (§13 *Visual language*, §17.4.1 *Osservazione agentica della sessione*, §19.6 *Gate di accessibilità della vertical slice*);
  - [AGENTS.md](../../AGENTS.md) (§5.1.2 *Validazione in prima persona tramite CACP e capacità multimodali*);
  - [Analisi CACP](../../docs/agent_control_observability.md) (§1–§14, D-AO-01..06);
  - [Contratto minimo del giocatore `PlayerProfile_v1`](../../docs/player_contract_m1.md) (arena $800 \times 800$ in $[-380, +380]$, $R_{\text{hit}} = 3.0\text{ px}$, $R_{\text{graze}} = 12.0\text{ px}$, $V_{\max} = 240.0\text{ px/s}$ a $120\text{ Hz}$, $D_{\text{dash}} = 96.0\text{ px}$ in $6\text{ tick}$ / $50\text{ ms}$, cooldown $60\text{ tick}$);
  - [Metodi di valutazione CACP (2026-10-21)](M2_4_CACP_Evaluation_Methods.md);
  - [Lacune della verifica audio autonoma (2026-11-16)](M2_5_Measurement_Gaps_Research.md);
  - [Skill operativa CACP](../../.agents/skills/cacp-testing/SKILL.md).

## Separazione Epistemica

In conformità a [`.agents/rules/document_driven_engineering.md`](../../.agents/rules/document_driven_engineering.md), il presente documento distingue categoricamente:

1. **Fatti dimostrati:** proprietà analitiche, misure su file PNG e codice sorgente verificati direttamente al commit `7d47a95` (`engine/cacp/*`, `artifacts/cacp/*`), oltre ai limiti fisici di banda/risoluzione dei canali API documentati dai fornitori.
2. **Invarianti normativi approvati:** separazione rigorosa tra gate deterministici C++ (`model_agnostic_core`) e giudizi agentici supplementari (`AC-AO-01B`, D-M2-11, Specifica §31.5); divieto di controllo in tempo reale affidato a LLM; separazione tra vista `player` e vista `debug` (`DESIGN.md` §17.4.1); nessuna nuova dipendenza esterna nel runtime.
3. **Ipotesi progettuali (*proposed*):** architettura CACP v2 (`gemini_multimodal_v2` vs `claude_vision_acoustic_v2`), layout CAIS $1536 \times 1024$, Audio Microscope `--cacp-zoom`, Delta-Pack A/B, Contact Sheet $4 \times 3$, Synesthesia Strip, metriche visive C++ (`visual_metrics.*`), protocollo `evaluation_result_v2` e server MCP opzionale `tools/cacp_mcp/`.
4. **Risultati sperimentali:** dimensioni, aspect ratio e ispezione multimodale diretta dei 5 PNG reali della baseline `7d47a95`, più stime di costo token basate sulle formule documentate dei provider.
5. **Questioni aperte:** decisioni rimaste al titolare per l'ingresso delle milestone M2.5.5, M3 (`D-AO-03`), M4 (`D-AO-04`), M5 (`D-AO-05`) e M6–M7 (`D-AO-06`).

---

## Registro Bibliografico e Fonti Verificate

*Nota metodologica:* i livelli di verifica seguono le convenzioni del repository (`FT` = testo letto direttamente; `AM` = abstract e metadati verificati; `SEC` = fonte secondaria / sintesi da ricerca web verificata alla data indicata, da confermare su testo primario prima di elevare parametri a soglia normativa).

| ID | Fonte | Identificativo / Link | Livello | Data verifica | Contributo allo studio |
|---|---|---|---|---|---|
| `G-DOC` | Google, *Gemini API — Audio / Image / Video Understanding & Media Resolution* | [ai.google.dev/gemini-api/docs/audio](https://ai.google.dev/gemini-api/docs/audio) (`image-understanding`, `video-understanding`, `media-resolution`) | `FT` (Audio 2026-10-21) + `SEC` | 2026-11-26 | Audio combinato in mono, downsample $16\text{ Kbps}$, $25\text{–}32\text{ tok/s}$; tiling immagini $768 \times 768\text{ px}$; `media_resolution` (`low=280`, `medium=560`, `high=1120`, `ultra_high=2240`); `box_2d` in $[0, 1000]$; video `1 FPS` default + `fps` custom |
| `C-VIS` | Anthropic, *Claude Vision* (Messages API) | [platform.claude.com/docs/en/build-with-claude/vision](https://platform.claude.com/docs/en/build-with-claude/vision) | `SEC` | 2026-11-26 | Standard tier max $1568\text{ px}$ lato lungo (frontier 4.7+ fino a $2576\text{ px}$); euristica $(w \cdot h)/750$ e patch $\lceil w/28\rceil \cdot \lceil h/28\rceil$; max 100 img/request; best practice `image-then-text`; assenza blocco audio raw WAV/PCM in Messages API standard |
| `MMAU` | Sakshi et al., *MMAU: A Massive Multi-Task Audio Understanding and Reasoning Benchmark* (ICLR 2025) | [arXiv:2410.19168](https://arxiv.org/abs/2410.19168) | `AM` | 2026-10-21 / 2026-11-26 | Accuratezza LLM audio $\approx 53\text{–}60\%$ su parlato, suoni e musica: inadatto come gate |
| `HALL` | Kuan, Huang, Lee, *Understanding Sounds, Missing the Questions: Object Hallucination in LALMs* | [arXiv:2406.08402](https://arxiv.org/abs/2406.08402) | `AM` | 2026-10-21 / 2026-11-26 | Alto tasso di allucinazione su domande discriminative binarie («questo suono è presente?») |
| `SPEC-FS` | Dixit, Heller, Donahue, *Vision Language Models Are Few-Shot Audio Spectrogram Classifiers* | [arXiv:2411.12058](https://arxiv.org/abs/2411.12058) | `AM` | 2026-10-21 / 2026-11-26 | I VLM classificano spettrogrammi efficacemente solo con *reference anchors* etichettati |
| `SPEC-NO` | Loakman, James, Lin, *Seeing isn't Hearing: Benchmarking VLMs at Interpreting Spectrograms* (IJCNLP-AACL 2025) | [arXiv:2511.13225](https://arxiv.org/abs/2511.13225) | `AM` | 2026-10-21 / 2026-11-26 | Zero-shot/fine-tuned senza conoscenza parametrica e ancore: prestazioni prossime al caso |
| `SOM` | Yang et al., *Set-of-Mark Prompting Unleashes Extraordinary Visual Grounding in GPT-4V* | [arXiv:2310.11441](https://arxiv.org/abs/2310.11441) | `SEC` | 2026-11-26 | Marker alfanumerici sovrapposti alle entità per eliminare ambiguità spaziali dei VLM |
| `VGQA` | *VideoGameQA-Bench: Evaluating Vision-Language Models on Video Game Quality Assurance* | [arXiv:2505.15952](https://arxiv.org/abs/2505.15952) | `SEC` | 2026-11-26 | Pattern di contact sheet temporali e diagnosi QA su frame di gioco |
| `MOTION` | Studi VLM temporali (*Chrono* / *MotionSight* / *TouchBench*) | Riferimento secondario da rassegna agente | `SEC` | 2026-11-26 | Mitigazione della *motion blindness* tramite strisce cronofotografiche e *motion trails* (bibliografia primaria da verificare prima di M3) |
| `WCAG-231` | W3C, *Understanding SC 2.3.1: Three Flashes or Below Threshold* | [w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold.html](https://www.w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold.html) | `SEC` | 2026-11-26 | Soglia $>3\text{ flash/s}$, area $0.006\text{ sr}$ ($\approx 341 \times 256\text{ px}$ a $10^\circ$ FOV), transizioni luminanza $\ge 0.10$ e rosso saturo (già citata in `DESIGN.md` §19.6) |
| `BT1702` | ITU-R BT.1702 / Harding Flash Guidelines | Riferimento normativo secondario | `SEC` | 2026-11-26 | Metodo di analisi flash per frame consecutivi su video a $50/60\text{ Hz}$ |
| `APCA` | Myndex, *Accessible Perceptual Contrast Algorithm (APCA $L_c$)* (WCAG 3 candidate) | Riferimento secondario | `SEC` | 2026-11-26 | Contrasto percettivo polarità-dipendente per layer semantici e leggibilità testo/HUD |
| `CVD` | Brettel et al. (1997) / Machado et al. (2009), matrici di simulazione daltonismo | Riferimento secondario | `SEC` | 2026-11-26 | Simulazione deterministica deuteranopia/protanopia/tritanopia per `DESIGN.md` §13.3 (fonti primarie da verificare prima di M7) |

---

## 1. Diagnosi Critica del CACP Attuale (`7d47a95`)

### 1.1 Punti di Forza dell'Infrastruttura Corrente

L'architettura CACP costruita tra M2.2 e M2.5.2 possiede basi ingegneristiche solide che il passaggio a CACP v2 deve preservare integralmente:

1. **Separazione deterministica dei domini (`model_agnostic_core`):** il tap PCM `AudioProbe` opera lock-free su coda SPSC preallocata senza allocazioni né lock in callback; le verifiche normative (`determinism_passed`, `event_chain`, `zero_clipping_passed`, `dsp_anomalies_passed`) restano al 100% in C++20 senza dipendenze LLM o Python.
2. **Isolamento blind/diagnostic/sealed (`evaluation_pack.h/.cpp`):** la tripartizione fisica `public_blind/`, `public_diagnostic/` e `sealed/` con impegno crittografico sul seed (`packSeedCommitment`) e controllo path (`validatePackDirectories`) impedisce il leakage diretto della ground truth.
3. **Statistica clusterizzata (`presence_stats_v1`):** l'introduzione del gruppo musicale come unità d'analisi con $n_{\text{eff}}$ di Kish e controlli `catch`, `altered`/`removal` e `duplicate` previene l'inflazione pseudo-replicata dei campioni.
4. **Leggibilità simbolica in `staff_view` (`staff_view.h/.cpp`):** l'estensione M2.5.1c (`procedural_v1`) ha introdotto etichette strumentali riconoscibili (`KICK / DRUMS`, `BASS + CHORDS`, `ARP SYNTH`, `LEAD SYNTH`), numeri di battuta, griglia `bar/beat/step` e legenda a piè di immagine, codificati tramite `png_writer.h/.cpp` in PNG RGB8 deterministico privo di chunk ancillari.
5. **Integrità JSON RFC 8259:** i manifest principali serializzano tramite `nlohmann::json` con escape nativo dei percorsi Windows.

### 1.2 Evidenze dall'Ispezione Diretta dei PNG Reali

L'ispezione multimodale diretta (`read_file`) e l'analisi dimensionale di cinque artefatti reali generati dalla baseline corrente evidenziano lacune strutturali critiche nella comunicazione verso gli agenti visivi:

| Artefatto ispezionato | Dimensioni (`px`) | Aspect Ratio | Osservazione diretta e limiti per VLM |
|---|---|---|---|
| `artifacts/cacp/procedural_v1/staff_p00.png` | $968 \times 350$ | $2.77:1$ | Layout a 4 corsie leggibile con header `PHRASE 0 A 120 BPM 4/4`, numeri di battuta `1..4`, griglia completa e legenda. **Limiti:** nessun pannello spettrale/acustico sincronizzato sotto al pentagramma; scala di altezza relativa per singola corsia (impossibile rilevare incroci di registro tra `CORPO` e `VETTORE`); assenza di delta numerico $\Delta t$ in ms tra `NOTE STARTED` e `DETECTED ONSET`; larghezza $968\text{ px}$ disallineata rispetto ai Mel ($1493\text{ px}$). |
| `artifacts/cacp/evaluation_pack_v3/public_diagnostic/p01_staff.png` | $968 \times 350$ | $2.77:1$ | Conferma `CACP-06` (`evaluation_pack.cpp:1027-1048`): la colonna di intestazione in alto a sinistra è vuota (`caption` omessa), i numeri di battuta ripartono da `1..4` invece del numero reale (`firstBarNumber` omesso) e mancano le linee intermedie di `beatFrames` e `stepFrames`. |
| `artifacts/cacp/evaluation_pack_v3/public_diagnostic/p00_mid.png` | $1493 \times 128$ | **$11.66:1$** | Striscia grayscale estrema senza assi tempo/battute, senza scala Hz/Mel e senza colorbar dBFS. Su Gemini ($768 \times 768$ tiling) forza due tile orizzontali alti appena $128\text{ px}$, privando il VLM di riferimenti quantitativi. |
| `artifacts/cacp/evaluation_pack_v3/public_diagnostic/p00_side.png` | $1493 \times 128$ | **$11.66:1$** | Visivamente quasi indistinguibile per intensità luminosa media da `p00_mid.png` nonostante una differenza energetica Side/Mid di $\approx 20\text{ dB}$, perché `melSpectrogramNormalized` (`mel.cpp:40-93`) normalizza ciascuna matrice indipendentemente sul proprio picco `maxAcc`. Anche senza `Trama`, il lieve pan fisso di `Corpo` ($1.0 / 0.85$, `voice_allocator.cpp:668-674`) e `Vettore` ($1.0 / 0.90$, `voice_allocator.cpp:726-732`) produce energia Side a $\approx -23.8\text{ dB}$ sotto il Mid che viene comunque espansa a `g = 255`. |
| `artifacts/cacp/evaluation_pack_v3/public_diagnostic/p01_trama_mid.png` | $1493 \times 128$ | **$11.66:1$** | Striscia interamente nera (`ExactSilence`). Corretta come assenza di segnale, ma priva di etichetta o stato integrato nell'immagine stessa. |
| `artifacts/cacp/evaluation_pack_v3/public_diagnostic/p10_trama_mid.png` (vs `p09_trama_mid.png`) | $1493 \times 128$ | **$11.66:1$** | Nonostante nella Frase 10 `Trama` non sia pianificata (`trama.planned = false`, `rms_dbfs = -67.50 dBFS`, stato `BELOW_THRESHOLD` in `procedural_v1_manifest.json:1591-1595` dovuto al solo residuo della delay line `11/17 ms` proveniente dalla Frase 9), `maxAcc > 1e-10` mappa quella coda sul margine sinistro a picchi a bianco pieno (`g = 255`), inducendo visivamente in errore su una finestra con ground truth negativa (`present == false`, `evaluation_pack.cpp:1338-1340`). |

**Riscontro diretto sul canale `audio/wav` (`artifacts/cacp/voice_probe_v1.wav`):** l'ascolto multimodale diretto tramite `read_file` conferma in prima persona sia la capacità sia il limite fisico del canale audio nativo. Nella clip di $2.5\text{ s}$ si distinguono nettamente l'intervallo iniziale di quinta ($220 + 330\text{ Hz}$), il passaggio all'intervallo di quarta ($330 + 440\text{ Hz}$) al voice stealing, il silenzio della pausa e la ripresa fino allo stop finale; tuttavia, alla velocità nominale $1\times$ con risoluzione temporale di $\approx 31\text{–}40\text{ ms/token}$, non è fisicamente possibile certificare a orecchio l'integrità della rampa de-click da $2\text{ ms}$ ($96$ campioni a $48\text{ kHz}$) senza ricorrere ad `Audio Microscope` (`--cacp-zoom`) o all'analisi del residuo LPC (`A1`).

### 1.3 Rilievi dell'Audit `7d47a95` che Impatto Diretto hanno su CACP e Misure

L'audit matematico-metodologico parallelo al commit `7d47a95` ha identificato difetti specifici che degradano l'affidabilità sia della validazione automatica sia dell'osservazione multimodale:

1. **Gaming e varchi di validazione in `claims_v0` (`CACP-01` HIGH, `CACP-03` HIGH):**
   - `CACP-01` (`evaluation_pack.cpp:1293-1299, 1343-1351, 1393-1445`): un valutatore che si astiene selettivamente (`claimed_value: null`) sulle finestre difficili o che omette finestre intere esclude tali osservazioni da `presenceObs` e da $J_L$ (`youdenLow`), trasformando un classificatore sotto baseline ($Se=0.70, Sp=0.70 \Rightarrow J_L = -0.2064$) in `above_trivial_baseline = true` ($J_L = +0.0202$, `MEASURED`). Inoltre, l'astensione su `catch` o `duplicate` aggira `catchTrialFailed` e `duplicatePairsCompared`, e `null` viene gestito prima di `methodNotAttributable`.
   - `CACP-03` (`evaluation_pack.cpp:1148-1288, 1330-1334`): `stereo_wider_than` con `method: "spectrogram"` viene accettato dichiarando il solo `_mid.png`; `access.code_execution: true` non invalida `blindQualified`; `seenClaims` non include `method` né simmetria `(A, B)/(B, A)`; il vincolo `1.0 / tokensPerS <= clickResolutionS` filtra solo `kind == "click"` escludendo `dropout`; infine `SHA256SUMS` e `pack.json` in `input_hashes` rendono ammissibile un risultato privo di veri artefatti percettivi.
2. **Spettrogrammi Mel e `staff_view` non calibrati per VLM (`CACP-05` MEDIUM, `CACP-06` MEDIUM):**
   - `CACP-05` (`mel.cpp:40-93`, `evaluation_pack.cpp:105-125`): normalizzazione indipendente per matrice (`maxAcc > 1e-10` mappa anche $-90\text{ dBFS}$ a bianco pieno `255`), scala lineare non gamma-compensata in sRGB ($g=128 \Rightarrow 0.220$ luminanza relativa) e assenza di colorbar/assi.
   - `CACP-06` (`staff_view.cpp:121-132, 175-178, 228-256`, `evaluation_pack.cpp:1027-1048`): `noteAreaHeight = 56 px` con `kNoteThickness = 4 px` quantizza a $1.44\text{ px/semitono}$ su $3$ ottave; `100 px/s` introduce quantizzazione fino a $10\text{ ms}$; marker `fillRect` opachi da $20\text{ ms}$ si sovrascrivono; `evaluation_pack_v2/v3` omette `firstBarNumber`, `caption`, `beatFrames` e `stepFrames`.
3. **Lacune spettrali, psicoacustiche e binaurali (`MEAS-01..12`):**
   - **STFT e Mel (`MEAS-01..03` MEDIUM/LOW):** `stft.cpp` usa Hann simmetrica senza opzione periodica, omette lo scaling 1-sided Parseval sui bin AC ($+3.01\text{ dB}$ potenza / $+54.18\text{ dB}$ su `mel.maxDb` per sinusoide $0\text{ dBFS}$), scarta frame sotto $2048$ campioni con `Status::Ok` (`MEAS-02`), e `melFilterbank` senza normalizzazione d'area Slaney presenta $4$ bande a singolo bin e un tilt di $+26.86\text{ dB}$ verso le alte frequenze (`MEAS-03`).
   - **Loudness e True Peak (`MEAS-04..06` MEDIUM/LOW):** `loudness.cpp` supporta solo $48\text{ kHz}$, accumula `prefix` con perdita di precisione su blocchi quieti e resetta i biquad ai confini di sezione; `audio_probe.cpp:301-352` applica zero-padding ai bordi degli slice causando overshoot Gibbs fino a $+0.986\text{ dBTP}$ (`MEAS-05`); l'esperimento di masking Pkg4b (`MEAS-06`) usa downmix mono $(L+R)/2$ e proxy sottrattivo su Bark anziché loudness parziale binaurale Moore–Glasberg.
   - **Binaurale ERB (`MEAS-07` HIGH, `MEAS-08..09` MEDIUM):** `binaural.cpp` non compensa il ritardo di gruppo del gammatone IIR del 4° ordine ($17.56\text{ ms}$ a $100\text{ Hz}$) nella finestra da $5\text{ ms}$ del primo fronte (`-34.71 dB` di attenuazione a $206\text{ Hz}$) e legge fino a $\pm 48$ campioni oltre finestra (`MEAS-07`); l'ITD intero a $48\text{ kHz}$ ha passo $20.83\ \mu\text{s}$ e presenta ULP flip a `-48` frame su sinusoide mono $2000\text{ Hz}$ (`MEAS-08`); `IACC` usa correlazione con segno invece di $|\rho|$, riportando `iacc = -0.8040` in controfase e `ildWeightedDb = 0.0` su hard-pan `R=0` (`MEAS-09`).
   - **Click, Timbro e Onset (`MEAS-10..12` MEDIUM):** `discontinuity.cpp` genera 2 falsi positivi sulle rampe lineari $C^0$ di W2 e satura l'AR(16) sulle onde a dente di sega (`MEAS-10`); `timbre_descriptors.cpp` quantizza `attack_ms` a $1\text{ ms}$ causando un ripple del $25\%$ tra $220$ e $440\text{ Hz}$, restituisce `odd_even_db = 0.0` se `even == 0` e applica `zscore` pre-LOO (`MEAS-11`); `acao02_calibration.cpp` etichetta gli attacchi molti-a-uno e classifica i rilasci rispetto a `centre` prima di determinare `offsetS` (`MEAS-12`).

**Conclusione diagnostica:** oggi CACP fornisce agli agenti *misure scalari parzialmente distorte* e *immagini spettrali prive di scala fisica*, chiedendo di giudicare fenomeni acustici (stereo, click $<10\text{ ms}$, bilanciamento di registro) che i canali multimodali standard dei modelli non possono fisicamente risolvere da file WAV grezzi o da strisce $1493 \times 128$.

---

## 2. Fisica dei Canali Multimodali a Confronto: Gemini vs Claude

La progettazione di CACP v2 deve partire dalla fisica e dai vincoli di tokenizzazione delle API multimodali, non dall'illusione che un modello «senta» o «veda» come un analizzatore hardware.

### 2.1 Tabella Comparativa Tecnica

| Dimensione del Canale | Gemini Multimodal API (`G-DOC` `FT`/`SEC`) | Anthropic Claude Vision API (`C-VIS` `SEC`) | Impatto Diretto su CYMATICA |
|---|---|---|---|
| **Ingestione audio nativa (raw WAV/PCM)** | Sì (`audio/wav`, ecc.), ma combinata in **mono** e ricampionata/compressa a **$16\text{ Kbps}$**. | **No** nella Messages API standard (nessun content block audio raw supportato). | Su Gemini lo stereo (`Trama` L/R) è fisicamente distrutto prima dell'inferenza; Claude richiede **Orecchie Visive** ad alta densità informativa. |
| **Risoluzione temporale audio** | $25\text{–}32\text{ tok/s}$ ($\approx 31.25\text{–}40.0\text{ ms/token}$), indipendente da `media_resolution`. | N/A su audio raw; dipende dalla larghezza temporale della rappresentazione grafica. | Su WAV a velocità $1\times$, Gemini è fisicamente cieco a discontinuità, steal fade ($2\text{ ms}$), sfasamenti e jitter sotto $\approx 31\text{–}40\text{ ms}$. |
| **Gestione immagini & tiling** | Base $\le 384 \times 384\text{ px}$ ($258\text{ tok}$); oltre applica **tiling $768 \times 768\text{ px}$**; `media_resolution` (`low=280`, `medium=560`, `high=1120`, `ultra_high=2240` tok/img). | Standard tier max **$1568\text{ px}$** lato lungo ($\approx 1600\text{ tok}$ max prima di auto-downscale; frontier 4.7+ fino a $2576\text{ px}$). Sweet spot $200\text{–}1568\text{ px}$. | Formato unificato **$1536 \times 1024\text{ px}$**: su Gemini genera esattamente $2 \times 2$ tile $768$ (con padding verticale minimo o crop pulito) ad alta densità; su Claude resta $\le 1568\text{ px}$ con **zero auto-downscaling**. |
| **Costo token immagini & grounding spaziale** | Fisso per `media_resolution` (`1120 tok` @ `high`). Grounding con `box_2d = [y_min, x_min, y_max, x_max]` normalizzato in $[0, 1000]$. | Euristica $(w \cdot h)/750$ e griglia patch $\lceil w/28\rceil \cdot \lceil h/28\rceil$ ($\approx 2035\text{–}2097\text{ tok}$ per $1536 \times 1024$). Fino a $100\text{ img/req}$, best practice `image-then-text`. | Il formato $1536 \times 1024$ massimizza la leggibilità di $R_{\text{hit}} = 3.0\text{ px}$ e dei micro-stem spettrali senza superare il tetto API di nessun provider. |
| **Ingestione video nativa** | Sì: default **$1\text{ FPS}$**, configurabile con **`fps` custom** ($\approx 70\text{ tok/frame}$ `low/medium`, $\approx 280\text{ tok/frame}$ `high` su ~1080p) + audio tok/s. | **No** (solo sequenze di immagini statiche / contact sheet). | A $1\text{ FPS}$, Gemini perde $119$ tick su $120$ del gameplay a $120\text{ Hz}$ (`8.333 ms/tick`). |
| **Modalità di fallimento dominanti** | Allucinazione su domande binarie (`HALL`, `MMAU`); attribuzione al proprio ascolto di dettagli stereo o sub-31 ms; *motion blindness* a $1\text{ FPS}$. | Cecità totale sugli spettrogrammi privi di ancore (`SPEC-NO`: $2/6$ nel test E2); perdita di dettagli sotto-pixel se lato lungo $> 1568\text{ px}$. | Entrambi richiedono **Reference Anchors**, **scale fisse** e **Contact Sheets / Audio Microscope**; nessuno dei due può fungere da gate normativo. |

### 2.2 Architettura a Profili Asimmetrici Negoziati (`cacp_agent_capability_v2`)

Per adattare i dati diagnostici alla fisica del consumatore senza contaminare il motore con dipendenze specifiche di modello, CACP v2 propone una negoziazione esplicita di capacità all'avvio della sessione diagnostica, articolata su tre profili:

1. **`model_agnostic_core` (Mandatory Gate C++20 — nessuna negoziazione):**
   - Eseguito interamente in C++20 offline in `engine/cacp/` (zero LLM, zero Python obbligatorio, zero network).
   - Emette manifest JSON RFC 8259, WAV PCM, PNG deterministici e tutti i verdetti `PASS/FAIL/MEASURED` (incluse future metriche `visual_metrics.*` in M3–M7).
2. **`gemini_multimodal_v2` (Supplementare):**
   - Dichiara `audio_channels = 1`, `audio_tokens_per_s = 25..32`, `max_image_tile = 768`, `video_custom_fps = true`, `slowdown_supported = true`.
   - Riceve: WAV $1\times$ (solo per macro-struttura armonica, timbro globale e forma musicale), **WAV `--cacp-zoom` a $4\times/8\times$ slowdown** (per ispezione uditiva di transitori e de-click), **CAIS $1536 \times 1024$** (`media_resolution = high`), **Delta-Pack (`delta_spec_db.png` + `delta_residual_amp.wav`)** e **Contact Sheets $4 \times 3$** (più eventuale clip video a `fps` custom per lo spike M6 `D-AO-06`).
3. **`claude_vision_acoustic_v2` (Supplementare):**
   - Dichiara `audio_channels = 0` (blocco audio raw non supportato), `max_image_long_edge = 1568`, `patch_px = 28`, `slowdown_supported = false` (sulla parte audio; ispeziona però il Transient Microscope PNG).
   - Riceve esclusivamente pacchetti visivi ad alta densità ottimizzati con `image-then-text` e larghezza $\le 1568\text{ px}$: **CAIS $1536 \times 1024$**, **Delta-Pack PNG $1536 \times 768$**, **Transient Microscope PNG $1536 \times 768$**, **Contact Sheets $1536 \times 1024$** e **Synesthesia Timeline Strip $1536 \times 512$**.

---

## 3. Dare Vere "Orecchie" agli Agenti (Audio M2.5 $\to$ M7)

Per consentire sia a Claude (puramente visivo) sia a Gemini (limitato a mono $16\text{ Kbps}$, $\ge 31\text{–}40\text{ ms}$) di ispezionare fenomeni acustici reali — bilanciamento tra ruoli, registro armonico, lateralizzazione stereo, mascheramento, precisione degli onset e integrità dei transienti di $2\text{ ms}$ — CACP v2 introduce tre artefatti coordinati generati in C++ deterministico.

### 3.1 CAIS — Composite Acoustic Inspection Sheet (`1536 x 1024` RGB PNG)

Il CAIS sostituisce le viste scollegate (`968 x 350` staff + strisce `1493 x 128` grayscale) con una tavola unificata composta da **6 pannelli sincronizzati** su un asse temporale rigorosamente identico (`x: 168..1392`, ampiezza utile $1224\text{ px}$), preceduto dalla colonna etichette (`x: 0..168`, coerente con `kStaffLabelWidth = 168` in `staff_view.h:58`) e affiancato dalla colonna destra di calibrazione (`x: 1392..1536`, $144\text{ px}$).

```text
x: 0..168        x: 168..1392 (1224 px asse X sincronizzato in beat/ms)      x: 1392..1536
+----------------+----------------------------------------------------------+--------------+
| Header (24 px): Scenario, Phrase, BPM, Meter, max_db, seed                |              |
+----------------+----------------------------------------------------------+              |
| P1 (120 px)    | Waveform Peak/RMS L(blu)+R(arancio) + Eventi + Click A1  |              |
+----------------+----------------------------------------------------------+ P6 (144 px): |
| P2 (240 px)    | CQT Armonico (24 bin/ott, C1-C8) LUT Inferno [-80,0]dBFS | Colorbar     |
+----------------+----------------------------------------------------------+ dBFS & ILD   |
| P3 (220 px)    | (a) Mel Mid [-80,0]dBFS  | (b) ERB ILD [-12,+12] + 1-IACC| + 3 Reference|
+----------------+----------------------------------------------------------+ Anchors      |
| P4 (160 px)    | Partial Loudness & Masking Loss ISO 532-1/2 (4 ruoli)    |              |
+----------------+----------------------------------------------------------+              |
| P5 (220 px)    | Piano-Roll MIDI condiviso + Micro-stem Onset Error (dt)  |              |
+----------------+----------------------------------------------------------+--------------+
| Footer (40 px): Legenda parametrica, tolleranze, unita', SHA-256 troncato                |
+------------------------------------------------------------------------------------------+
Altezza totale: 24 + 120 + 240 + 220 + 160 + 220 + 40 = 1024 px. Larghezza: 1536 px.
```

Specifiche dei 6 pannelli sincronizzati:

1. **Pannello 1 — Waveform + Eventi + Click LPC (`y: 24..144`, $120\text{ px}$):**
   - Inviluppo min/max e RMS separati per canale L (blu) e R (arancio) in scala lineare/dB esplicita.
   - Sovrapposizione degli eventi applicati (`AppliedEventRecord`: `NoteOn`, `NoteOff`, steal a $2\text{ ms}$) e dei picchi del residuo di predizione lineare autoregressivo (`A1` di `M2_5_Measurement_Gaps_Research.md` §7, con filtro per onde periodiche per evitare falsi positivi da dente di sega come da `MEAS-10`) più contatore visibile di `clipped_samples`.
2. **Pannello 2 — CQT Armonico (`y: 144..384`, $240\text{ px}$):**
   - Trasformata a Q costante (Constant-Q Transform) a $24\text{ bin/ottava}$ su $7$ ottave ($35\text{–}7040\text{ Hz}$, C1–C8), con griglia orizzontale allineata alle ottave/semitoni.
   - Risolve il limite critico della scala Mel / STFT lineare alle basse frequenze (`MEAS-03`), dove `Pulso` (kick) e `Corpo` (basso + triade) risultano compressi in pochissimi bin.
   - **Scala assoluta fissa `[-80, 0] dBFS` con LUT percettiva Inferno/Viridis 256** (mai auto-rinormalizzata sul picco della singola immagine), garantendo coerenza tra frasi silenziose, deboli e piene (`CACP-05`).
3. **Pannello 3 — Mel Mid + ERB Side/ILD/IACC (`y: 384..604`, $220\text{ px}$):**
   - **Metà superiore (`110 px`):** spettrogramma Mel Mid (`0.5*(L+R)`) calcolato su potenza $|X|^2$ con normalizzazione d'area Slaney (`MEAS-01`, `MEAS-03`) e scala assoluta fissa `[-80, 0] dBFS`.
   - **Metà inferiore (`110 px`):** analisi binaurale per banda critica Gammatone/ERB (`S-B1` di `M2_5_Measurement_Gaps_Research.md` §2, con compensazione del ritardo di gruppo $\tau_g(f_c)$ per la finestra d'attacco `MEAS-07`, tie-break ITD verso zero `MEAS-08` e $|\text{IACF}|$ senza segno `MEAS-09`): heatmap divergente di **ILD** in $[-12, +12]\text{ dB}$ (**Blu = Sinistra**, **Grigio neutro = Centro**, **Rosso = Destra**) con traccia sovrapposta continua di larghezza apparente $1 - \text{IACC}$. Elimina definitivamente il difetto osservato in `p00_side.png`.
4. **Pannello 4 — Partial Loudness & Masking ISO 532-1 / 532-2 (`y: 604..764`, $160\text{ px}$):**
   - Curve temporali della loudness specifica/parziale nel mix per i 4 ruoli (`Pulso`, `Corpo`, `Trama`, `Vettore`), usando i colori fissi `kStaffRoleColour` di `staff_view.h:67-72`.
   - Evidenziazione con area ombreggiata del *masking loss* (es. quando `Corpo` maschera `Trama`), superando i limiti del proxy sottrattivo mono documentato in `MEAS-06`.
5. **Pannello 5 — Piano-Roll / Staff Evoluto + Onset Error $\Delta t$ (`y: 764..984`, $220\text{ px}$):**
   - Evolve `staff_view.cpp` adottando un asse verticale MIDI/log-Hz condiviso tra ruoli (o sotto-bande tarate con scala di registro leggibile) per mostrare collisioni di registro tra `Corpo` e `Vettore`, popolando sempre `caption`, `firstBarNumber`, `beatFrames` e `stepFrames` (`CACP-06`).
   - Sotto-traccia dedicata all'errore temporale degli onset $\Delta t = t_{\text{onset}} - t_{\text{applied}}$ in $[-50, +50]\text{ ms}$ con micro-stem verticali attorno alla linea $0\text{ ms}$ e marker arancio espliciti sui rilasci (matching 1-a-1 attacco/rilascio `O1+O2`, smascherando immediatamente degenerazioni tipo offset a $95\text{ ms}$ rilevate in `MEAS-12`).
6. **Pannello 6 — Colonna Reference Anchors & Colorbar (`x: 1392..1536`, $144\text{ px}$):**
   - In applicazione diretta di `SPEC-FS` (`arXiv:2411.12058`) e `SPEC-NO` (`arXiv:2511.13225`), integra dentro ogni CAIS: (i) colorbar verticale assoluta `[-80, 0] dBFS`, (ii) colorbar divergente ILD `[-12, +12] dB`, e (iii) **3 micro-ancore di riferimento** renderizzate con la medesima pipeline CQT/Mel/ERB sullo stesso profilo del run (`Silenzio -inf`, `Clean Saw/FM Ref @ -18 dBFS`, `Impulso Click -20 dBFS`), consentendo al VLM calibrazione in-context a zero costi esterni.

### 3.2 Delta-Pack A/B (`--cacp-ab <manifestA> <manifestB>`)

Per confrontare varianti DSP (es. rampa de-click di $2\text{ ms}$ vs $15\text{ ms}$ in H-03, rapporto FM `1:1` vs `1.88`, attenuazione di bus `Corpo`/`Trama`), la generazione di artefatti separati costringe il VLM a stimare piccole differenze su due immagini lontane. Il Delta-Pack produce in modo deterministico (su finestre allineate al frame):

- **`delta_residual_amp.wav`:** segnale differenza $(PCM_B - PCM_A) \cdot G_{\text{amp}}$ con guadagno dichiarato ($+24\text{ dB}$ o $+40\text{ dB}$, soft-limited/clipped esplicitamente tracciato nel manifest), rendendo immediatamente udibile a Gemini e all'ascoltatore umano la firma residua della modifica.
- **`delta_spec_db.png` (`1536 x 768`):** spettrogramma differenziale $\Delta L(t, f) = \text{dB}(B) - \text{dB}(A)$ su scala divergente fissa $[-18, +18]\text{ dB}$ (Blu = riduzione energia in B, Grigio = invarianza, Rosso = incremento in B) + tracce sovrapposte $\Delta\text{ILD}$ e $\Delta\text{Loudness}$. Ideale per la pipeline multi-immagine `image-then-text` di Claude (`CAIS_A`, `CAIS_B`, `delta_spec_db.png`).

### 3.3 Audio Microscope (`--cacp-zoom <t_start_s> <dur_s> --slowdown <N>`)

Per colmare il limite fisico dei $31.25\text{–}40\text{ ms/token}$ dell'ingestione audio Gemini (`G-DOC`) e ispezionare fenomeni al di sotto del frame video:

- **WAV rallentato a fattore $N \in \{4, 8\}$ (`audio_microscope_Nx.wav`):** implementato mediante **resample temporale deterministico senza time-stretch a finestra** (niente phase vocoder o WSOLA, che sfumano e mascherano i transienti brevi). Il fattore $4\times$ sposta il pitch di $-2$ ottave ma espande linearmente la durata fisica di ogni discontinuità: una rampa di de-click da $2\text{ ms}$ ($96$ campioni @ $48\text{ kHz}$) diventa $8\text{ ms}$ a $4\times$ e $16\text{ ms}$ a $8\times$; un intervallo da $5\text{ ms}$ diventa $40\text{ ms}$ a $8\times$, superando la risoluzione temporale del tokenizer Gemini. Ogni utilizzo nel protocollo di valutazione deve dichiarare `method: "audio_microscope"` e `slowdown_factor`.
- **Transient Microscope PNG (`1536 x 768`):** zoom su finestra breve ($50\text{–}200\text{ ms}$) centrata su `t_event`, con disegno campione-per-campione dei canali L/R, curva del residuo LPC (`A1`), profilo teorico della rampa lineare di $2\text{ ms}$ ($N_{\text{tail}} = \lfloor 0.002 \cdot f_s \rfloor$) e residuo di voice stealing $S_{\text{ch}} = y_{\text{tail, ch}}[0] + y_{\text{voice, ch}}[0]$ (cfr. regola [`realtime_and_serialization.md`](../../.agents/rules/realtime_and_serialization.md) §3).

---

## 4. Dare Veri "Occhi" agli Agenti (`VisualProbe` M3 $\to$ M7)

A partire da Milestone 3 (`D-AO-03` / `AC-AO-03`), il gioco introduce arena, movimento continuo a $120\text{ Hz}$ ($dt \approx 8.333\text{ ms}$), Quantum Dash ($96\text{ px}$ in $6\text{ tick}$), hazard e telegraph. Come già documentato in `DESIGN.md` §17.4.1 e in [`agent_control_observability.md`](../../docs/agent_control_observability.md) §7, i normali flussi video o singoli screenshot falliscono su geometrie piccole ($R_{\text{hit}} = 3.0\text{ px}$) e dinamiche veloci.

### 4.1 Separazione Rigorosa `player` vs `debug` e Protocollo Two-Stage Blind Critic

- **Canale `player`:** cattura il framebuffer reale visto dal giocatore alla risoluzione di rendering, preservando integralmente il profilo di accessibilità attivo (`reduced_flashes`, assenza di shake, daltonismo, HUD esplicito/diegetico). Nessun testo o overlay diagnostico può entrare in questo buffer.
- **Canale `debug`:** acquisito sullo stesso `render_frame_id` e con medesimo fattore di interpolazione `alpha` dichiarati (`agent_control_observability.md` §7), arricchito da un layer vettoriale costruito esclusivamente dai dati autoritativi della simulazione:
  1. **Hitbox e Graze esatti:** cerchi concentrici $R_{\text{hit}} = 3.0\text{ px}$ e $R_{\text{graze}} = 12.0\text{ px}$ (`PlayerProfile_v1`) centrati sul Seme in coordinate logiche dell'arena $[-380, +380]$.
  2. **Swept-capsules:** segmento continuo $[\mathbf{p}(t-1), \mathbf{p}(t)]$ estruso del raggio dell'hazard o del Seme, necessario per l'ispezione delle collisioni swept di M4.
  3. **Archi Telegraph $\to$ Active:** barra o arco radiale attorno al generatore di hazard con countdown esplicito $t_{\text{active}} - t_{\text{first\_telegraph}}$ confrontato con `minReactionFrames`.
  4. **Set-of-Mark (SoM) IDs & Griglia Logica:** etichette alfanumeriche ad alto contrasto (`[P0]`, `[H14]`, `[T03]`, ispirate a `SOM`) mappate deterministicamente in `bundle_manifest.json` a `(EntityId, Generation)`, insieme alla griglia cartesiana $[-380, +380]$. In conformità a [`agent_control_observability.md`](../../docs/agent_control_observability.md) §13.2, gli ID non vengono mai dedotti dai pixel.
- **Two-Stage Blind Critic Protocol:** per qualsiasi test di leggibilità visiva (`AC-AO-03`, `AC-AO-07`, `DESIGN.md` §13.3), il valutatore riceve in **Stage 1** esclusivamente il canale `player` (producendo giudizi di salienza, gerarchia visiva e bounding box `box_2d` sui punti critici); solo dopo il congelamento dell'hash delle affermazioni Stage 1 il sistema sblocca in **Stage 2** il canale `debug` per la diagnosi causale. Entrambi gli stadi restano registrati separatamente nel manifest.

### 4.2 Event-Triggered Contact Sheets (`4 x 3`) e Chronophotography (`120 Hz`)

Per risolvere la *motion blindness* dei VLM e il divario temporale tra $120\text{ Hz}$ di simulazione e $1\text{ FPS}$ video senza esplosione di banda ($1280 \times 720$ RGBA8 raw a $60\text{ FPS} \approx 221.18\text{ MB/s}$, `agent_control_observability.md` §7):

- **Event-Triggered Contact Sheet (`1536 x 1024` RGB PNG, griglia $4 \times 3$):**
  - $12$ celle da $384 \times 341\text{ px}$ campionate attorno a trigger autoritativi del motore (`hit`, `graze_near_miss`, `quantum_dash`, `telegraph_to_active`, `safety_intervention`), disponibili sia in vista `player` sia in vista `debug`.
  - Passo configurabile $\Delta t \in \{1, 2, 4\}\text{ tick}$: a $\Delta t = 1\text{ tick}$ ($8.333\text{ ms}$), una singola immagine da $1536 \times 1024$ cattura una finestra continua di **$100\text{ ms}$ a risoluzione temporale completa $120\text{ Hz}$** (zero blind spot anche su un Quantum Dash da $6\text{ tick}$ / $50\text{ ms}$).
  - Ogni cella stampa una banda header compatta: `[cell_idx | tick | epoch | t_ms | beat | input | alpha]`.
- **Chronophotography / Motion Trail Overlay (`debug` / `motion_strip`):**
  - Sui frame chiave (es. picco di densità o ingresso in dash), composita le posizioni storiche dei $K = 8\text{ tick}$ precedenti del Seme e degli hazard circostanti con alpha decrescente e vettore velocità istantaneo, rendendo immediatamente leggibile la cinematica (`D_dash = 96 px` in $6\text{ tick}$) in un singolo frame statico.

### 4.3 Synesthesia Timeline Strip (`1536 x 512` RGB PNG)

Artefatto specifico per verificare l'identità audiovisiva di CYMATICA («un esperimento acustico osservato da vicino», `DESIGN.md` §13.0): allinea sullo stesso asse orizzontale (in beat e ms) tre bande sincronizzate:

1. **Banda Visiva (`slit-scan` + Luminanza):** campionamento centrale della Piastra nel tempo + curva della variazione di luminanza relativa $\Delta L$ + marcatori di stato giocatore (`Quantum Dash`, `Graze`, `Hit`).
2. **Banda Causalità Hazard:** intervalli di `telegraph` $\to$ `hazard_active` e interventi del safety guard (`M4+`).
3. **Banda Audio + Skew Dichiarato:** forma d'onda e onset dei 4 ruoli musicali con indicazione numerica esplicita dello **skew A/V** tra `audioSampleFrame` e `renderPresentationCursor` (Specifica §31.5, `agent_control_observability.md` §5).

### 4.4 Metriche Visive Oggettive in C++ (`engine/cacp/visual_metrics.*`, Gate `model_agnostic_core`)

In coerenza con il principio secondo cui i VLM restano valutatori supplementari e mai gate normativi, il nucleo `model_agnostic_core` calcola deterministicamente su buffer RGBA offline (o nel worker `VisualProbe` senza bloccare il thread di render) quattro famiglie di metriche visive oggettive:

1. **Gerarchia di Luminanza & Contrasto APCA ($L_c$) con Simulazione Daltonismo:**
   - Verifica automatica della tabella di luminanza relativa di `DESIGN.md` §13.3 (`Background <= 15%`, `Context <= 30%`, `Structure 30–50%`, `Telegraph 40–60%`, `Danger >= 80%`, `Seme 100%` unico nel proprio intorno locale).
   - Calcolo del contrasto percettivo polarità-dipendente **APCA ($L_c$)** (`APCA`, da confermare su specifica primaria prima del freeze M3/M7) tra coppie di layer semantici adiacenti e sull'HUD esplicito (`DESIGN.md` §17.5).
   - Esecuzione automatica dei medesimi controlli su buffer trasformati in **scala di grigi** e tramite **matrici di simulazione daltonismo** (protanopia, deuteranopia, tritanopia — modello Brettel/Machado `CVD`, da verificare su fonti primarie prima di M7), dando attuazione automatica al test definito in `DESIGN.md` §13.3.
2. **Harding / ITU-R BT.1702 / WCAG SC 2.3.1 Flash Delta:**
   - Su coppie di frame consecutivi a $60\text{ Hz}$, calcola la variazione di luminanza relativa $\Delta L$ su griglia spaziale, verificando l'**effetto combinato di più emitter sul frame completo** come prescritto da `DESIGN.md` §19.6.
   - Segnala violazioni quando l'area con $|\Delta L| \ge 0.10$ (con estremo più scuro $\le 0.80$) eccede **$0.006\text{ sr}$** ($\approx 25\%$ del campo visivo a $10^\circ$, $\approx 341 \times 256\text{ px}$ su viewport standard) con frequenza **$> 3\text{ flash/s}$** su finestra scorrevole di $1\text{ s}$, o in presenza di transizioni rosso saturo (`WCAG-231`, `BT1702`).
   - Costituisce la verifica quantitativa diretta per il profilo di accessibilità `reduced_flashes`.
3. **Occlusione & Invarianza del Seme:**
   - `occlusion_ratio`: frazione dei pixel entro $R_{\text{hit}} = 3.0\text{ px}$ dal centro del Seme coperta o alterata da VFX, particelle o bloom.
   - `seed_peak_uniqueness`: verifica che nessun pixel di VFX/background/danger nell'intorno locale del Seme raggiunga luminanza $\ge$ del nucleo del Seme (`DESIGN.md` §13.0 firma #5).
4. **Latenza Visiva del Telegraph:**
   - Differenza in frame e millisecondi tra il primo frame `VisualProbe` `player` in cui il telegraph supera la soglia di visibilità (`APCA |Lc| >= 15` proposta iniziale da calibrare) e il primo frame `hazard_active`, verificando il rispetto di `minReactionFrames` (Specifica §14 / §32).

---

## 5. Protocollo `evaluation_result_v2`, Budget Token e Server MCP Locale

### 5.1 Protocollo Anti-Allucinazione e Anti-Astensione (`evaluation_result_v2`)

Per chiudere le vulnerabilità critiche `CACP-01` e `CACP-03` emerse su `evaluation_result_v0` / `claims_v0` ed estendere la verifica al dominio visivo M3–M7, `evaluation_result_v2` introduce quattro estensioni nel checker offline `engine/cacp/evaluation_pack.cpp`:

1. **Metadati e Capacità Obbligatori:**
   - `agent_profile`: `"gemini_multimodal_v2"` | `"claude_vision_acoustic_v2"` | `"model_agnostic_core"`.
   - `capabilities_declared`: `{audio_channels, audio_tokens_per_s, max_image_px, visual_fps, slowdown_supported}`.
   - `artifacts_consumed`: array tipizzato `{filename, sha256, artifact_kind, view_mode}` — esclude la sola dichiarazione di `SHA256SUMS` o `pack.json` (`CACP-03` #5) e distingue rigorosamente `_mid.png` da `_side.png` o `cais.png` (`CACP-03` #1).
   - `two_stage_blind_audit`: `{player_claims_hash, debug_unlocked_after_player: bool}`.
2. **Regole Anti-Allucinazione (estensione di `checkEvaluation`):**
   - *Falsificazione modale e temporale preventiva:* eseguita **prima** di gestire `claimed_value: null` (`CACP-01`). Qualsiasi claim stereo con `audio_channels < 2` via `listening` o con solo `_mid.png` via `spectrogram` diventa `not_attributable`. Qualsiasi claim su click/dropout/transienti con `method: "listening"` ($1\times$) quando $1.0/\text{tokens\_per\_s} > \text{clickResolutionS}$ diventa `not_attributable` (ammesso solo via `audio_microscope` con `slowdown >= 4`, `cais_panel` o `transient_plot`).
   - *Chiusura varchi v0 (`CACP-03`):* `code_execution: true` toglie automaticamente `blindQualified`; `method: "descriptor"` richiede `code_execution: true`; `seenClaims` include `method` e chiave canonica simmetrica `(min(idA, idB), max(idA, idB))`.
   - *Grounding spaziale obbligatorio per claim visivi:* ogni claim su `VisualProbe` richiede `frame_or_cell_ref` insieme a un `som_id` presente in `bundle_manifest.json` oppure a `box_2d` $[0..1000]$ convertito nelle coordinate logiche dell'arena $[-380, +380]$. Un `som_id` inesistente o invocato in Stage 1 `player` marca il claim come `contradicted` / `inadmissible`.
3. **Regole Anti-Astensione (chiusura `CACP-01`):**
   - Rimane lecito `claimed_value: null` per casi realmente ambigui (`BelowThreshold`), ma ogni `evaluation_pack` integra **High-Evidence Sentinels** (es. silenzio esatto `ExactSilence`, impulso click iniettato a $-20\text{ dBFS}$, flash $> 3\text{ Hz}$ o Seme occluso al $100\%$).
   - Il checker calcola `omitted = expected - submitted` rispetto a `truth.blind`. Astensioni od omissioni su finestre `catch` attivano `catchTrialFailed = true`; su finestre `duplicate` riducono la copertura dichiarata senza falsare l'accordo.
   - Se `abstention_and_omission_rate > 0.30` sui positivi ad alta evidenza o se `sentinel_abstained > 0`, il checker imposta `evaluator_reliability = "DEGRADED_ABSTENTION"` (sempre separato dal gate di progetto) e incorpora le astensioni/omissioni come errori nel limite inferiore `worstCasePositiveRate` / `worstCaseNegativeRate` e in un `youden_worst_case` affiancato a $J_L$.

### 5.2 Stima Token e Latenza per Scenario Tipo

Scenario di riferimento: **4 frasi musicali ($\approx 30\text{ s}$ audio) + 1 sequenza bullet-hell critica** ($2$ trigger da $100\text{ ms}$ @ $120\text{ Hz}$).

| Artefatto consegnato | `gemini_multimodal_v2` | `claude_vision_acoustic_v2` |
|---|---|---|
| Audio $30\text{ s}$ ($1\times$) | $750\text{–}960\text{ tok}$ ($25\text{–}32\text{ tok/s}$) | $0\text{ tok}$ (non ingeribile via API standard) |
| $4 \times$ CAIS (`1536 x 1024`) | $4.480\text{ tok}$ (`high`: $1120\text{ tok/img}$, $2 \times 2$ tile $768$) | $\approx 8.140\text{–}8.388\text{ tok}$ ($(w \cdot h)/750$ o patch $28 \times 28$) |
| $2 \times$ Contact Sheet $4 \times 3$ (`1536 x 1024`) | $2.240\text{ tok}$ (`high`: $1120\text{ tok/img}$) | $\approx 4.070\text{–}4.194\text{ tok}$ |
| $1 \times$ Delta-Pack (`1536 x 768` + WAV diff $2\text{ s}$) | $1.120 + \approx 64\text{ tok}$ | $\approx 1.573\text{ tok}$ (solo PNG) |
| $1 \times$ Audio Microscope ($1\text{ s}$ @ $4\times = 4\text{ s}$ WAV + PNG `1536 x 768`) | $1.120 + 100\text{–}128\text{ tok}$ | $\approx 1.573\text{ tok}$ (solo PNG) |
| **Totale per scenario completo** | **$\approx 9.874\text{–}10.112\text{ tok}$** | **$\approx 15.356\text{–}15.728\text{ tok}$** ($8\text{–}10\text{ img}$ su max $100$) |
| *Confronto: video continuo $30\text{ s}$ (M6)* | $1\text{ FPS}$ `high` = $8.400\text{ tok}$ (cieco a $120\text{ Hz}$); $10\text{ FPS}$ `high` = $84.000\text{ tok}$ | Non supportato nativamente |

**Risultato quantitativo:** la combinazione **CAIS + Contact Sheet $4 \times 3$ + Audio Microscope** abbatte il costo token di **$4\times\text{–}8\times$** rispetto a uno stream video denso offrendo al contempo risoluzione temporale reale di **$8.33\text{ ms/cella}$** ($120\text{ Hz}$) anziché $1000\text{ ms}$ ($1\text{ FPS}$). Sul piano della latenza, la chiamata resta interamente offline/asincrona nel ciclo diagnostico (zero impatto sul budget realtime di $2.0\text{ ms}$ del motore).

### 5.3 Design del Server MCP Locale Opzionale (`tools/cacp_mcp/`)

In stretta aderenza alla Specifica §31.5–§31.6 e a [`agent_control_observability.md`](../../docs/agent_control_observability.md) §3 e §13.1:

- **Collocazione e isolamento:** implementato come tool standalone in `tools/cacp_mcp/` (es. wrapper Python MCP SDK su CLI `cymatica_game --cacp-*`), con **zero dipendenze** da `engine/core`, `engine/audio`, `engine/validation` o dall'eseguibile del gioco. Ogni scenario deve restare interamente eseguibile e verificabile via CLI senza MCP.
- **Separazione Control Plane / Data Plane:**
  - *Control Plane (bassa frequenza):*
    - `cacp_negotiate_profile(client_name, capabilities)` $\to$ seleziona `gemini_multimodal_v2` o `claude_vision_acoustic_v2` e verifica i limiti di payload.
    - `cacp_run_scenario(scenario, seed, profile, mode)` $\to$ lancia `cymatica_game --cacp-run ...` in modalità offline/bounded, restituendo `run_id` e SHA-256 del manifest.
    - `cacp_submit_evaluation(run_id, evaluation_result_v2_json)` $\to$ invoca `--cacp-check-evaluation` contro la directory `sealed/` isolata (mai leggibile dal server MCP lato data plane).
  - *Data Plane (bounded, on-demand, state-gated):*
    - `cacp_get_cais(run_id, phrase_idx)` $\to$ restituisce PNG ($\le 1568\text{ px}$ / multiplo $768\text{ px}$) + descrittori non-spoiler; omette il WAV se `audio_channels == 0`.
    - `cacp_get_audio_microscope(run_id, t_start_s, dur_s, slowdown)` $\to$ slice limitata (`dur_s <= 2.0 s`), restituisce Transient PNG (+ WAV rallentato solo se `audio_channels >= 1`).
    - `cacp_get_delta_pack(run_id_a, run_id_b, phrase_idx)` $\to$ restituisce `delta_spec_db.png` (+ `delta_residual_amp.wav` solo se `audio_channels >= 1`).
    - `cacp_get_contact_sheet(run_id, trigger_id, view_mode)` $\to$ **enforces Two-Stage Blind Protocol**: rifiuta `view_mode = "debug"` finché non risulta registrato l'hash della valutazione `player` per quello specifico `trigger_id`.
- **Vincoli di sicurezza:** whitelist rigorosa dei path in sola lettura su `artifacts/cacp/`, cap esplicito in megabyte per risposta, nessuna esecuzione shell arbitraria, nessun accesso a `artifacts/sealed/`, disabilitato nelle build di distribuzione normale.

---

## 6. Roadmap Incrementale M2.5 $\to$ M7, Rischi e Decisioni Aperte

### 6.1 Roadmap Incrementale Proposta

| Milestone / Gate | Deliverable CACP v2 | Dipendenza dal Motore / Normativa |
|---|---|---|
| **M2.5 (pre-M3) — "Orecchie" e Remediation Audit** | Chiusura bug-fix `CACP-01..06` e `MEAS-01..12` (`O1+O2`, `A1+A2`, `S-B1` compensato, `B1` partial loudness). Moduli C++ in `engine/cacp/`: `cqt.*`, `cais_render.*`, `delta_pack.*`, `audio_microscope.*` + LUT Inferno/Viridis + test determinismo PNG in CTest. | Nessuna dipendenza esterna in runtime; eventuale oracolo Python solo offline in `docs/research/experiments/` previa approvazione `docs/dependencies.md`. |
| **M3 (`D-AO-03` / `AC-AO-03`) — "Occhi" Sequenziali** | `VisualProbe` dual-buffer `player`/`debug` con SoM IDs e swept-capsules; Contact Sheet $4 \times 3$ (`1536 x 1024`); Chronophotography `K=8`; Synesthesia Strip `1536 x 512`; `visual_metrics.*` fase 1 (gerarchia luminanza, APCA $L_c$, latenza telegraph, occlusione Seme). | Richiede approvazione `D-AO-03` e benchmark readback GPU `OFF/ON` prima di attivare catture in sessioni interattive. |
| **M4 (`D-AO-04` / `AC-AO-04`) — Scenari, Replay & Accessibilità Dinamica** | Congelamento `evaluation_result_v2` (anti-allucinazione + sentinels anti-astensione + Two-Stage Blind); clip pre/post evento `.cymtest` su `hit`/`dash`/`fallback`; `visual_metrics.*` fase 2 (Harding / BT.1702 / WCAG SC 2.3.1 flash delta su composizioni dense e `reduced_flashes`). | Richiede approvazione `D-AO-04` e aggiornamento validator swept collision. |
| **M5–M7 (`D-AO-05..06` / `AC-AO-05..07`) — Live, MCP & Corpus Percettivo** | Server MCP opzionale `tools/cacp_mcp/` (fuori runtime); benchmark latenza live read-only (`D-AO-05`); spike M6 video custom `fps` Gemini vs Contact Sheets (`D-AO-06`); corpus M7 su tutti gli archetipi `DESIGN.md` §13.3 + matrici daltonismo Brettel/Machado + playtest umano obbligatorio. | Approvazioni esplicite `D-AO-05` e `D-AO-06`; nessuna sostituzione di playtest umano o misure hardware. |

### 6.2 Matrice dei Rischi e Mitigazioni

| Rischio | Impatto | Mitigazione Proposta |
|---|---|---|
| **Costruire un'infrastruttura più grande del gioco** (`agent_control_observability.md` §12) | Ritardo su M3–M4; complessità di manutenzione | `model_agnostic_core` resta modulare in C++20 senza dipendenze esterne né FFmpeg; nessun server MCP prima che la CLI `--cacp-*` sia stabile; priorità a CAIS e remediation `CACP-01/03/05/06`. |
| **Falsi positivi/negativi dei VLM su spettrogrammi e frame** | Diagnosi fuorvianti o fiducia mal riposta nei critic | Reference Anchors integrati in ogni CAIS (`SPEC-FS`), Two-Stage Blind Critic, High-Evidence Sentinels in `evaluation_result_v2` e regola ferrea: **i gate restano solo in C++**. |
| **Overhead da readback framebuffer in M3/M5** | Frame drop a $60/120\text{ Hz}$ e invalidazione `Pure Seed` | Benchmark comparativo `OFF/ON` obbligatorio in `D-AO-03`; readback asincrono bounded su worker separato; cattura `VisualProbe` disattivabile a costo zero. |
| **Uso di fonti secondarie non ancora verificate su testo primario** | Scelta di soglie APCA $L_c$, CVD o Harding imprecise | Tutte le metriche visive C++ vanno pre-registrate in M3/M4/M7 solo dopo lettura `FT` delle norme/articoli primari e calibrazione su controlli positivi/negativi sintetici. |

### 6.3 Decisioni Aperte da Sottoporre al Titolare

Nessuna decisione architetturale o contrattuale viene assunta autonomamente da questo studio. Per procedere all'implementazione incrementale occorre decisione esplicita del titolare su:

1. **Priorità di M2.5.5:** autorizzare il passaggio da PNG `968 x 350` + `1493 x 128` al formato unificato CAIS `1536 x 1024`, l'aggiunta di `--cacp-zoom` e `--cacp-ab`, e l'allineamento di `evaluation_pack_v4` / `evaluation_result_v2` (chiusura `CACP-01`, `CACP-03`, `CACP-05`, `CACP-06`).
2. **Oracoli offline in Python:** confermare l'eventuale creazione di un venv locale fissato con hash in `docs/dependencies.md` (già proposto in `M2_5_Measurement_Gaps_Research.md`) per validare CQT, ISO 532-1/2, APCA e CVD contro implementazioni indipendenti.
3. **Congelamento `D-AO-03` (ingresso M3):** approvare il contratto `VisualProbe` dual-buffer `player`/`debug`, SoM IDs, Contact Sheets $4 \times 3$ e Synesthesia Strip, insieme ai budget di memoria/readback.
4. **Congelamento `D-AO-04` (ingresso M4):** approvare lo schema `evaluation_result_v2` e le soglie delle metriche Harding/BT.1702 per `reduced_flashes`.
5. **Collocazione temporale del server MCP (`tools/cacp_mcp/`):** confermare se introdurre il wrapper standalone in M3/M4 o rinviarlo a M5 (`D-AO-05`) come adapter opzionale sopra la CLI consolidata.
