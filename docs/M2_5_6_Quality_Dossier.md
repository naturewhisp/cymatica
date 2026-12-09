# M2.5.6 — Dossier di qualità e regola di chiusura (D-M2-20)

- **Data:** 2026-12-09. **Stato:** proposta dell'agente, verificata dalla review indipendente iterativa (AGENTS §5.1.1: round 2 OK). **Decisione del titolare (2026-12-09): «Sì, chiudi M2.5»**, riga 3 di D-M2-20.
- **Build finale:**
  - **Runtime:** `6ac2a11`, qualificato sul device.
  - **Strumentazione:** i commit successivi aggiungono solo strumentazione CACP offline e documentazione (`37223a6`). Runtime invariato: golden PCM della fixture PASS, `full_m2_suite` PASS, 355/355 in Release e Debug `/WX`.
- **Regola:** M2.5.6 ripete tutte le verifiche (ADR-0007 §3); nessun esito delle fasi precedenti vale per la build finale.
- **Riferimenti:**
  - criteri della specifica §32, riga M2.5;
  - [ADR-0007](adr/0007-m2-5-entry-decisions.md) D-M2-20, con i livelli e la tabella di chiusura della [proposta](research/M2_5_Entry_Music_Quality_Proposal.md) §3 e §5;
  - [dossier delle evidenze di M2](m2_procedural_evidence.md);
  - [ingresso di M2.5.6](M2_5_6_Entry.md);
  - le voci di M2.5.6 in [progress.md](progress.md).

## 1. Livello 1 — correttezza tecnica (gate normativo)

| Criterio | Evidenza sulla build finale | Comando, ambiente, posizione | Esito |
|---|---|---|---|
| **AC-AO-01A** (mandatory): tono via runner e via input fisico, 220 → 440 → 220 Hz, manifest, gap e overflow, sicurezza realtime, prova SPACE dell'OS | `tone_test` PASS in `full_m2_suite` su `6ac2a11`. Prova fisica SPACE del titolare: tono che sale e scende a ogni pressione, nessun artefatto | `full_m2_suite --pack-seed 987654321`, Release; avvio interattivo di `cymatica_game.exe`, HyperX. `progress.md` §2.1 e §2.2 | **PASS**. Al primo avvio una sospensione tecnica (stallo di circa 133 ms del thread principale, risposta prevista dalla §20.3, causa non diagnosticata); il secondo avvio è pulito |
| **AC-AO-01B** (supplementare, non un gate) | Evidenza storica di M2.2; non ripetuta sulla build finale | — | **Non eseguita.** Non è mandatory (specifica §32 e M2.2) |
| **Tre minuti di musica continua senza crackle** | `procedural_v1` PASS. Tre corse WASAPI da 182,8 s: PCM uguale al golden, 0 sospetti underrun, loopback con scarto zero e senza slittamenti, raffiche o silenzi. Ascolto dell'esperto della corsa 1: nessun click, buco o distorsione | `device_probe_v1 … --device-capture-pcm --device-loopback`, U1. [`m25_6_device/`](research/experiments/m25_6_device/), [risultati dell'ascolto](research/M2_5_6_Expert_Gate_Listening_Results.md) | **PASS** |
| **Due sezioni distinguibili con transizione di tempo nel contenuto** | Forma A–B–A′ con tempo 120 → 140 → 120 BPM nel piano (golden di piano in `fixture_test` PASS). Le sezioni sono giudicate distinguibili dall'esperto il [2026-11-03](m2_4_human_listening_2026-11-03.md); il contenuto attuale ha la stessa forma e lo stesso tempo, congelato da D-M2-61. Le sessioni di controllo di Gemini del 2026-12-02 sul seed 1337 descrivono la forma correttamente. All'ascolto del gate l'esperto ha percepito i cambi di tempo, giudicandoli «un po' bruschi» da veloce a lento | `fixture_test` in `full_m2_suite`; ascolti citati | **PASS**, con il limite artistico sui cambi di tempo (livello 2) |
| **Cambio di metro qualificato da scenario tecnico** (0.8.5, D-M2-21) | `meter_change_v1` PASS | `full_m2_suite` | **PASS** |
| **Sincronismo intent/audio** | Catena O3 esatta in `fixture_test`. **AC-AO-02, misura finale (D-M2-68) PASS** su S_f con le soglie di CP-5 nel codice: Pulso 0,998 / 1 / 1, Corpo 0,917 / 0,955 / 1, Trama 1 / 1 / 1, Vettore 0,996 / 0,985 / 1. Su 1337: `acao02_threshold_check_v1` PASS in suite | `acao02_threshold_check_v1 --fixture-seed 387776355`. [Manifest](research/experiments/m25_6_final/acao02_threshold_check_v1_387776355_manifest.json) | **PASS** |
| **AC-AO-02, cattura bounded e overflow** | Device: `dropped_frames` 0, `overflow_frames` 0 nelle tre corse; offline: catena O3 e registro senza overflow | Manifest delle corse; `fixture_test` | **PASS** |
| **AC-AO-02, l'adapter dichiara capacità e limiti** | `adapter_evidence_v1` rieseguito sulla build attuale: PASS. Casi C1–C11 e sessioni E5 ammissibili e qualificate | `adapter_evidence_v1 --handoff-dir <cartella di E5>`. [Manifest](research/experiments/m25_6_final/adapter_evidence_v1_manifest.json), SHA-256 `ada905b3…dd0e` | **PASS** |
| **Trace deterministico** | Golden di trace, piano e PCM in `fixture_test`; `procedural_v1`; riproducibilità di E3 dopo il riordino del codice (manifest identico) | `full_m2_suite`; `threshold_verification_v1` | **PASS**, per la toolchain fissata (ADR-0001) |
| **Callback che esegue soltanto** | `profile_test` PASS; test di zero allocazioni fra i 355. Sul device: callback massima 0,20–0,45 ms, intervallo massimo 17,3–17,6 ms, MMCSS attivo | `full_m2_suite`; manifest delle corse | **PASS**. Default MMCSS invariato; R-M25-10 rinviata a M5 (P4) |
| **Device (D-M2-22)** | Uscita U1, HyperX Cloud III, qualificata: `glitchcal` superato; tre corse con S1 0,81 ≥ 0,70 e S2 65 ms ≤ 200 ms; 0 salti oltre 5 ms; ascolto senza artefatti | [Pre-registrazione P2](research/M2_5_6_P2_Device_Qualification_Preregistration.md); `progress.md` §2.4 | **PASS** su U1. Una sola uscita dichiarata |
| **Build, configurazioni e CI** (le quattro configurazioni di AGENTS §5.1.1) | **Clean Release** e **Debug** da zero, `/W4 /WX`, 0 warning, 355/355; **Headless:** gli stessi test con il preset `-headless`, senza i test `device`; **smoke run interattivo** su Release (`aae5e70`, runtime identico a `6ac2a11`): 4,01 s, finestra e audio OK, `suspensions=0`, `pure_seed=ELIGIBLE`. Windows CI su `6ac2a11` e Windows CI (full) su `37223a6`: success | `scripts/build.ps1 -Clean -Test -Headless -WarningsAsErrors` (Release e Debug); `scripts/build.ps1 -Run -SmokeSeconds 4 -WarningsAsErrors`; [CI su `6ac2a11`](https://github.com/naturewhisp/cymatica/actions/runs/47209355976), [CI (full) su `37223a6`](https://github.com/naturewhisp/cymatica/actions/runs/48333215869) | **PASS** |
| **Review indipendente iterativa** (AGENTS §5.1.1) | Round 1 su `cfbde87`: NON OK (0 HIGH, 2 MED, 6 LOW, solo documenti e hardening offline). Round 2 su `365f955`: **OK, 0 difetti aperti**; DIF-M256-08 rinviato a M3 con motivo | Verifiche del revisore: Release e Debug da zero `/W4 /WX`, 0 warning, 358/358; smoke e `full_m2_suite` al round 1; AC-AO-02 finale PASS; `progress.md` §2.7 | **PASS** |

### 1.1 Dossier di qualità dell'addendum (ADR-0007 §8)

Dati da `procedural_v1` in `full_m2_suite`, build `a8a28b9` con runtime identico a `6ac2a11`, e dalle corse sul device.

| Voce | Valore | Evidenza | Esito |
|---|---|---|---|
| **Clipping** | 0 campioni tagliati; picco 0,548; true peak −5,21 dBTP (prova −1 dBTP); sul device PCM uguale al golden | `procedural_v1` (`zero_clipping` PASS, `true_peak_engineering_check` PASS); corse U1 | **0** |
| **Aliasing e limiter** | Guadagno ridotto dal limiter 0 dB; oscillatori PolyBLEP e indice FM limitato da Carson (ADR-0004 §2), coperti dal test «alias bounds» fra i 355; nessuna saturazione in produzione (D-M2-53, M7) | `procedural_v1` (`max_gain_reduction_db` 0); `test_synth_dsp.cpp` | **limiter 0**; aliasing entro i limiti di progetto, senza una misura sul brano |
| **Voice stealing** | 0 voci rubate (`voice_drop_count`), 0 note orfane, 0 eventi persi. I 190 tagli di rilascio degli accordi di Corpo sono del progetto (due voci per accordo): l'A/B senza tagli è giudicato «uguale» al gate | `procedural_v1`; [risultati dell'ascolto](research/M2_5_6_Expert_Gate_Listening_Results.md) E4 | **0** |
| **Budget** | 8 voci (slot statici, una coda di furto per slot); callback massima 0,45 ms su un periodo di 10 ms sul device | `voice_allocator.h`; manifest delle corse | entro il budget |
| **Ascolto** | Ascolto formale dell'esperto: nessun artefatto, cassa 7/7, melodia «frase», armonie «ineccepibili»; lead un po' faticose e cambi di tempo bruschi (livello 2) | [risultati dell'ascolto](research/M2_5_6_Expert_Gate_Listening_Results.md) | **eseguito** |

**Limiti dichiarati del livello 1:**
- **Device:** tre corse su un'uscita non stimano gli eventi rari.
- **Manifest:** quelli di `device_probe_v1` e di `acao02_threshold_check_v1` non riportano rispettivamente il nome dell'endpoint e il `build_id`. Sono documentati in `progress.md`. **Destinazione: M3**, al primo cambiamento del runtime dopo `6ac2a11`, con un test che ne verifica la presenza.
- **Loopback:** copre il percorso fino al mixer di Windows; il tratto USB fino alle cuffie è coperto dagli ascolti diretti del titolare.

### 1.2 Stato dei profili (ADR-0007 §5, «stato dei profili non validati»)

| Profilo o tabella | Stato al gate |
|---|---|
| A1 `t3-melody-v1` (D-M2-56), A2 `bass-v2-v1` (D-M2-57), A3 kick Do2 (D-M2-58) | **`validated`** all'ascolto del gate, sulla fixture del seed 1337 (e sul seed 34 per la forma della melodia). Non si estende ad altri seed o contenuti |
| `planner-scoring-v2-experimental` | `accepted for implementation`, **non `validated`** |
| `stem_onset_profile_v2`, soglie di D-M2-65 e D-M2-66 | `accepted for implementation`: verificate sui seed 1–64 (E3) e sulla misura finale, **non `validated`** come profilo percettivo |
| `presence_profile_v1`, `presence_stats_v2` | `accepted for implementation`, **non `validated`** |
| `fixture-variants-v1` e le altre tabelle d'autore della fixture | `accepted for implementation`, **non `validated`** oltre le alternative ascoltate |
| `descriptors_v1` (D-M2-60) | `accepted for implementation`, **non `validated`** |
| `PlayerProfile_v1` | `accepted for implementation` (M1); taratura e validazione a M5/M7, fuori da M2.5 |

## 2. Livello 2 — credibilità musicale (obiettivo, non vincolante)

| Elemento | Evidenza | Lettura |
|---|---|---|
| Un ritmo riconoscibile | Cassa 7/7 «pieno e chiaro» (gate) | raggiunto |
| Ruoli timbrici diversi | E5: sensibilità 117/117 nelle due sessioni cieche; ascolti precedenti | raggiunto |
| Forma A–B–A′ | Sezioni distinguibili (ascolti citati al §1) | raggiunto |
| Un motivo che ritorna trasformato | T3: «frase che si sviluppa» (gate, sul seed 34); riferimento confermato a CP-3 | raggiunto sul riferimento |
| Il mix non affatica | «Le lead un po' faticose da ascoltare su 3 minuti», «gusto e potenziale problema» | **in parte:** voce nel registro §8.1, destinazione M7 |
| Transizioni comprensibili | Cambi di tempo «un po' bruschi» da veloce a lento | **in parte:** voce nel registro §8.1, destinazione M6 |
| Nessun difetto evidente dietro un PASS | P3: nessuna anomalia nel segnale; l'esperto non sente artefatti; A/B di Corpo «uguali» | raggiunto |

**Inoltre:** «armonie col basso ineccepibili» nella sezione B del seed 34, con l'armonia 2 e il Fa♯.

## 3. Livello 3 — eccellenza artistica (ambizione, M6–M8)

Non è valutato in M2.5. Restano aperti per le milestone successive:
- **M6:** varietà fra seed, forma e sviluppo (voce «ogni 8 battute»), K4 e D1, generazione dei motivi di quattro battute, cambi di tempo;
- **M7:** timbri, cioè le lead e le voci sospese di D-M2-53, e il gate di diversità.

## 4. Applicazione della regola di chiusura (proposta §5)

| Riga della tabella | Si applica? |
|---|---|
| Un gate tecnico obbligatorio fallito, non eseguito o bloccato → NON OK | **No:** ogni criterio del livello 1 è PASS, compresa la review indipendente (round 2 OK, 2026-12-09) |
| Audio corretto, ma sezioni non distinguibili o crackle udibili → NON OK | No: sezioni distinguibili, nessun crackle sentito né misurato |
| Audio corretto e struttura distinguibile, ma ripetitività alta o timbri migliorabili → chiudibile sul piano tecnico, con limiti registrati e interventi pianificati | **Sì, è la riga proposta.** Lead faticose (M7) e cambi di tempo bruschi (M6) sono registrati con la loro destinazione |
| Audio corretto, struttura convincente, mix equilibrato, ascolto coinvolgente → OK pieno | Non ancora: la fatica delle lead e i cambi di tempo lo escludono, senza essere difetti |

**Proposta:**
- **Aggiornamento (2026-12-09):** la review §5.1.1 si è chiusa OK al round 2, senza difetti aperti.
- **Quindi:** M2.5 è **chiudibile sul piano tecnico**, con i limiti artistici della riga 3 registrati e pianificati. È la baseline v1 per M3. La decisione finale è del titolare.
