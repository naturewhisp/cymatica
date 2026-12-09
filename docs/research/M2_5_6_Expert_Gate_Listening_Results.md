# M2.5.6, §2.5 — Ascolto dell'esperto al gate: risultati

- **Pre-registrazione:** [M2_5_6_Expert_Gate_Listening_Preregistration.md](M2_5_6_Expert_Gate_Listening_Preregistration.md), SHA-256 (LF) `147af169…9686a`, firmata il 2026-12-03 prima di generare il pacchetto.
- **Pacchetto:** `cymatica_ascolto_gate_2026-12-03.zip`, SHA-256 `0386ab74…0e868`, inviato dal titolare all'esperto.
- **Risposte:** incollate dal titolare il 2026-12-09. [Trascritte verbatim](experiments/m25_6_gate_listening/risposte_esperto.txt), SHA-256 (LF) `a2ecbb1e…507c4`, **prima di aprire la chiave**.
- **Chiave:** aperta dopo la trascrizione, SHA-256 `4b17ff97…bfa1a3`:
  - coppia 1: il confronto di Corpo, con B1 = X;
  - coppia 2: il controllo B0.

## 1. Esito per regola

| ID | Risposta | Predizione | Esito della regola |
|---|---|---|---|
| E1 | Domanda 1: «No» | Nessun artefatto: **confermata** | **U1 (HyperX Cloud III) qualificata** (D-M2-22): con le tre corse, il controllo positivo e questo ascolto, tutti i criteri di P2 sono soddisfatti |
| E2 | Domanda 2: **7**; domanda 3: nessun difetto della cassa, del basso o delle note della melodia | A1–A3 a `validated`: **confermata** | **A3** (kick Do2, D-M2-58), **A2** (basso dentro Corpo, D-M2-57) e **A1** (melodia T3, D-M2-56) passano a **`validated`** sul seed 1337. I margini stretti del kick e J5 si chiudono: «pieno e chiaro» |
| E3 | Domanda 3: «forse le lead sono un po' faticose da ascoltare su 3 minuti. Gusto e potenziale problema» | Nessun difetto: **confermata**, con la lettura del §2 | Non è indicato come difetto, quindi D-M2-53 non si riapre. La voce entra nel registro ADR-0007 §8.1, destinazione M7 |
| E4 | Coppia 1, il confronto di Corpo: «sembrano uguali». Coppia 2, il controllo B0: «non sento differenze particolari» | «Uguali» o differenza debole: **confermata** | B0 superato. Il confronto vero è «uguali», quindi **la diade di Corpo resta a 2 ms e la voce si chiude** (D-M2-59, H-03) |
| E5 | Domanda 5: «Frase che si sviluppa» | Nessuna predizione | **Chiusa come confermata:** la voce dubbia del seed 34 (Gemini discordante fra «figura» e «frase») è risolta per «frase» |

## 2. Casi limite, con la lettura dichiarata

- **«Lead faticose» (E3):**
  - **Lettura:** l'esperto lo classifica come «gusto e potenziale problema», non come difetto, e la regola E3 riapre D-M2-53 solo per un difetto.
  - **Perché non tocca A1:** la parola «lead» indica il suono principale (Vettore), cioè il timbro, non le note. Le note della melodia sono giudicate «frase che si sviluppa». Per questo A1, che riguarda le note di T3, passa a `validated`.
  - **Dove va:** la fatica d'ascolto è fuori dall'ambito dell'ascoltatore agente (D-M2-55 punto 5) e va con il timbro a M7, dove sono già le voci sospese di D-M2-53.
- **Coppia 1 «uguali»:** l'esperto nota che senza editor audio il confronto è difficile. Era previsto: la differenza è −29,5 dB RMS, concentrata ai tagli degli accordi, 7 dei quali segnalati da H-03. La regola chiude la voce comunque; un'eventuale ripresa richiederebbe un motivo nuovo.

## 3. Osservazioni libere

- **Cambi di tempo:** «un po' bruschi» quando si passa da un tempo più veloce a uno più lento. L'esperto propone una curva di BPM o modulazioni ritmiche verso il BPM di arrivo. È un suggerimento nuovo, entrato nel registro ADR-0007 §8.1 (destinazione M6), ed è nel suo ambito: i cambi di tempo sono esclusi dall'ascoltatore agente (D-M2-55 punto 5).
- **«Bellissime le armonie col basso! Veramente ineccepibili»,** su `melodia.wav`, cioè la fine di A e la sezione B del seed 34, con l'armonia 2 e il Fa♯.
  - È il primo ascolto umano del basso nelle alternative armoniche di B, una voce aperta da D-M2-57 («mai ascoltato lì»).
  - Le misure restano quelle di D-M2-57; l'ascolto non mostra difetti in questa alternativa.
  - Le alternative 0 e 1 non sono state ascoltate.

## 4. Limiti

- Un solo ascoltatore, con il suo impianto e la sua cuffia.
- La qualificazione di U1 copre il percorso software fino al mixer di Windows; il tratto USB e il convertitore delle cuffie sono coperti dagli ascolti diretti del titolare (pre-registrazione, §5).
- `validated` vale per il seed 1337 e per ciò che l'ascolto ha coperto. La varietà fra seed resta al gate di M7.
