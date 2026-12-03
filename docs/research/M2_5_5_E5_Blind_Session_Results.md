# M2.5.5, E5: sessione alla cieca del verificatore (Gemini) — risultati

- **Pre-registrazione:** [documento](M2_5_5_E5_Blind_Session_Preregistration.md), SHA-256 (LF) `74148bfd…6371`.
- **Sessioni:** due, nuove, Gemini 4 Carbon a ragionamento medio (confermato dal titolare per entrambe), circa 30 minuti ciascuna, aperte sulla cartella estratta fuori dal repository.
- **Risposte,** salvate dal titolare byte per byte **prima** del checker (progress, 2026-12-03):
  - [sessione_1.json](experiments/m25_5_e5/sessione_1.json) `48f9c3ef…1f88`;
  - [sessione_2.json](experiments/m25_5_e5/sessione_2.json) `8c160c4f…a556`.
- **Checker:** `cymatica_game --cacp-check-evaluation` su `artifacts/sealed/evaluation_pack_v4`, build `68b079c` più il codice dell'analisi v2 non committato. Rapporti: [sessione_1_check.json](experiments/m25_5_e5/sessione_1_check.json), [sessione_2_check.json](experiments/m25_5_e5/sessione_2_check.json).
- **Livello e soglie:** si fissano a CP-5. Qui si riporta; non c'è un esito «superato».

## 1. Validità

| Voce | Sessione 1 | Sessione 2 |
|---|---|---|
| JSON leggibile, 176 affermazioni su 44 finestre | sì | sì |
| Accessi (repository, sigillato, diagnostico) | tutti falsi | tutti falsi |
| `code_execution` | falso | falso |
| Ammissibile, qualificata cieca | sì, sì | sì, sì |
| Astensioni, omissioni | 0, 0 | 0, 0 |
| Metodi | 145 ascolto, 31 spettrogramma | 141 ascolto, 35 spettrogramma |
| Impronte dichiarate | 144, tutte del pacchetto | 145 (una ripetuta), tutte del pacchetto |
| Catch trial (finestra muta) | superato: tutti «assente» | superato: tutti «assente» |
| Coppia duplicata | 4 su 4 uguali | 4 su 4 uguali |

Entrambe le sessioni hanno dichiarato i riferimenti degli spettrogrammi: il rischio annotato prima delle risposte non si è verificato. Mancano dalle impronte solo `LEGGIMI.txt`, `PROMPT.txt` e `SHA256SUMS`, che non sono dati del pacchetto.

## 2. `presence_stats_v2` (lettura principale)

Seed delle permutazioni 20261203; 172 osservazioni per sessione (43 finestre con super-gruppo, il catch escluso).

| Ruolo | Unità (pos/neg) | p minimo | S1 `BA_u` | S1 p | S2 `BA_u` | S2 p |
|---|---|---|---|---|---|---|
| Pulso | 9/6 | 1·10⁻⁴ | 1,000 | 2·10⁻⁴ | 1,000 | 2·10⁻⁴ |
| Corpo | 9/6 | 1·10⁻⁴ | 1,000 | 3·10⁻⁴ | 1,000 | 3·10⁻⁴ |
| Trama | 5/7 | 0,0013 (esatto) | 1,000 | 0,0013 | **0,913** | **0,0076** |
| Vettore | 9/6 | 1·10⁻⁴ | 1,000 | 3·10⁻⁴ | 1,000 | 3·10⁻⁴ |
| **Globale** (4 ruoli `MEASURED`) | | | **1,000** | 1·10⁻⁴ | **0,978** | 1·10⁻⁴ |

Monte Carlo con B = 10 000 per Pulso, Corpo e Vettore; esatto (792 assegnazioni) per Trama. Con `BA_u` = 1 il p coincide con il minimo raggiungibile, a meno della variabilità Monte Carlo.

## 3. `presence_stats_v1` descrittiva

| Voce | Sessione 1 | Sessione 2 |
|---|---|---|
| Sensibilità (117 affermazioni) | 117/117 | 117/117 |
| Specificità (51) | 51/51 | 48/51 |
| Negativi **naturali** (30, tutti di Trama) | 30/30 | 28/30 |
| Negativi **di rimozione** (21) | 21/21 | 20/21 |
| Accuratezza bilanciata | 1,000 | 0,971 |
| Youden, limite inferiore | 0,670 | 0,583 |
| Finestre tutte giuste | 42/42 | 39/42 |

**Confondente dichiarato (D-M2-64).** Per Pulso, Corpo e Vettore tutti i negativi vengono da clip di rimozione. Per questi tre ruoli la prova misura «si accorge quando la parte viene tolta», non «distingue una frase in cui la parte tace per scelta musicale».

## 4. Gli errori (solo sessione 2)

Tre falsi «presente», tutti per Trama, tutti con metodo «spectrogram», tutti su finestre dove la Trama è silenzio esatto:

| Finestra | Tipo | Frase | Negativo | Che cosa ha scritto Gemini, in breve |
|---|---|---|---|---|
| `w15b2e560` | test | 0 | naturale | parziali ripetute nello spettrogramma mid |
| `wf93a7a8a` | rimozione (Vettore tolto) | 0 | naturale | 6 parziali ripetute nello spettrogramma mid |
| `w263fac10` | rimozione (Trama tolta) | 7 | rimozione | parziali ripetute nello spettrogramma mid |

**Che cosa si vede, senza dedurre cause.**
- Due errori su tre cadono sulla frase 0. Proprio su quelle due finestre la sessione 1 aveva annotato che il grave del Corpo si attenua nel mid e resta netto nel side.
- In tutti e tre i casi la sessione 2 ha letto qualcosa nello spettrogramma **mid**. Nelle 11 risposte «Trama presente» corrette di ciascuna sessione la prova citata è invece lo spettrogramma **side** o l'ascolto; il mid compare da solo in nessuna.
- Un'ipotesi plausibile è che le note ripetute del Corpo o del Vettore nel mid siano state prese per Trama. È un'ipotesi: non la verifico qui e non cambio nulla per questo.

## 5. Concordanza fra sessioni (D-M2-55, R4)

- Affermazioni uguali: **173 su 176 (98,3 %)**, tutte non nulle.
- **Dubbie:** le tre voci di Trama della tabella sopra. Vanno all'esperto.
- Il metodo dichiarato differisce in 8 voci, senza cambiare la risposta.

**Lettura a consenso delle due sessioni.** È la regola R4 di D-M2-55 applicata al risultato: le voci uguali si decidono, quelle diverse vanno all'esperto. È calcolata dopo la chiave, ma non introduce nessuna regola nuova.
- **Voci decise:** 173 su 176, **tutte corrette (173/173)**.
- **Voci all'esperto:** 3, quelle di Trama del §4.
- **Che cosa mostra:** la seconda sessione filtra il rumore residuo. Le sole differenze erano proprio gli errori, quindi il giudizio combinato delle due sessioni è affidabile e già calibrato.
- **Il titolare** legge l'accordo del 98,3 % come indice di affidabilità del verificatore (2026-12-03).

## 6. Predizioni

| ID | Esito |
|---|---|
| G1 Entrambe valide e ammissibili, catch superato | **confermata** |
| G2 Pulso e Vettore `BA_u` ≥ 0,75 con p ≤ 0,01 in entrambe | **confermata** (1,000; p ≤ 3·10⁻⁴) |
| G3 Corpo e Trama più bassi di Pulso e Vettore in almeno una sessione | **confermata per Trama** (0,913 nella sessione 2); **non per Corpo**, che è a 1,000 in entrambe come Pulso e Vettore. La predizione era prudente: per Corpo il risultato è migliore del previsto |
| G4 Concordanza ≥ 80 % | **confermata** (98,3 %) |

Nessuna regola, soglia o statistica è stata cambiata dopo aver visto questi numeri.

## 7. Osservazioni fuori ambito (D-M2-55, R5), all'esperto

La sessione 2 ha annotato, fuori dalla domanda, possibili difetti del suono. Click, transitori e timbro non sono nell'ambito dell'ascoltatore agente; le riporto all'esperto senza considerarle verificate:
- «lieve saturazione» in `w5379da20` e `we7db4c11`. Il sigillato registra 0 campioni tagliati in entrambe; `w5379da20` è il duplicato di `w0ccf008b`, dove la stessa sessione non l'ha annotata;
- «brevissima interruzione a metà finestra» in `w62dd54a2` e `we833bc72`;
- «click isolato verso la fine» in `wbd7fcd07`.

La sessione 1 non ha annotato nulla di simile.

## 8. Costo e lezione per le prossime sessioni

- **Costo:** due sessioni da circa 30 minuti di ragionamento, con un consumo di token alto. Il materiale era molto: 44 finestre, 145 file.
- **Valore:** è servito a stabilire l'affidabilità del verificatore e la sua coerenza fra sessioni. Questo non va rifatto ogni volta.
- **Indicazione del titolare (2026-12-03):** in futuro meno materiale, se non strettamente necessario.
- **Proposta per le prossime pre-registrazioni:**
  - dimensionare il pacchetto al minimo che basta alla domanda;
  - per `presence_stats_v2`, il minimo è dato da almeno 4 unità per classe e p minimo ≤ 0,01. Con 4 positive e 5 negative le assegnazioni sono C(9,4) = 126, quindi p minimo 0,008; qui i ruoli avevano 12–15 unità;
  - dichiarare il numero di finestre e il costo atteso prima della sessione.

## 9. Lettura e limiti

- **Il risultato è forte.** Su 44 finestre e 352 risposte, due sessioni cieche da circa 30 minuti ciascuna:
  - Pulso, Corpo e Vettore senza nessun errore in entrambe;
  - Trama senza errori nella sessione 1; 3 errori su 43 nella sessione 2, tutti dello stesso tipo, ben delimitati (spettrogramma mid, falso «presente»);
  - concordanza 98,3 %.
- **Peso dei tre errori.** Sono un caso limite, non un difetto generale del verificatore: stesso ruolo, stesso metodo, stessa direzione, due sulla stessa frase. La regola D-M2-55 li manda comunque all'esperto come voci dubbie; propongo a CP-5 di valutarli come trascurabili per la lettura complessiva, decidendolo lì in modo esplicito.
- **Limiti:**
  - un solo brano: il risultato vale per questo contenuto, e la conferma su altri brani arriverà con l'uso;
  - per tre ruoli i negativi sono solo di rimozione (§3);
  - con `BA_u` al massimo il p è al minimo che il piano consente: è già molto piccolo, ma non può scendere oltre;
  - **le due sessioni sono indipendenti:** nessuna memoria condivisa, nessun collegamento. Essendo lo stesso modello, possono però condividere le stesse tendenze. Per questo la concordanza dice soprattutto che il giudizio è riproducibile; la correttezza la dice il confronto con la verità (§2–3);
  - la verità è un modello del segnale (`model_based_unverified`), non un giudizio umano: dove serve evidenza umana l'ascolto agente non la sostituisce (D-M2-55, R7).
- **Decisioni:** il livello e le soglie si fissano a CP-5. Le tre voci dubbie e le osservazioni del §7 vanno al gate dell'esperto.
