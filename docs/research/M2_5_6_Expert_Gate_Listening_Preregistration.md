# M2.5.6, §2.5 — Ascolto dell'esperto al gate: pre-registrazione

- **Data:** 2026-12-03. **Stato:** bozza, da firmare in `progress.md` prima di generare il pacchetto.
- **Revisione di Gemini sulla prima bozza:** NON OK, con DIF-GATE-01..04. Tutti corretti in questa versione (§6).
- **Riferimenti:**
  - [ingresso di M2.5.6](../M2_5_6_Entry.md) §2.5 e le attenzioni della revisione: circa 15 minuti, un brano intero più al massimo uno o due confronti;
  - [ADR-0008](../adr/0008-m2-5-cp3-adoptions.md): A1–A3 diventano `validated` solo a questo ascolto;
  - [ADR-0010](../adr/0010-m2-5-cp5-decisions.md) D-M2-70;
  - [protocollo P-M25-03](../m2_5_listening_protocol_P-M25-03.md), con i controlli B0;
  - D-M2-52, classificazione in difetto, mestiere o gusto;
  - [pre-registrazione del device](M2_5_6_P2_Device_Qualification_Preregistration.md) §2.9.
- **Regola:** dopo la firma il documento non si modifica. Le risposte si trascrivono prima di aprire la chiave.

## 1. Cosa decide questo ascolto

| # | Voce in coda | Come entra | Che cosa decide |
|---|---|---|---|
| V1 | Ascolto della corsa sul device (D-M2-22, P2 §2.9) | Brano intero: la registrazione di ritorno (loopback) della corsa 1 | Qualificazione di U1 (E1) |
| V2 | Click, saturazione e interruzioni annotati in E5 | Assorbiti da V1: P3 non ha trovato anomalie nel segnale | Nessuna domanda a parte |
| V3 | Adozioni A1 (melodia T3), A2 (basso dentro Corpo) e A3 (kick Do2), più i margini stretti del kick e J5 mancato con T3 | Domande 2 e 3 sul brano intero, domanda 5 sulla melodia | Il passaggio di ciascuna adozione a `validated` (E2) |
| V4 | Timbro, riesame di D-M2-53 | Domanda 3 sul brano intero | Si riapre D-M2-53 solo per un suono indicato come difetto (E3) |
| V5 | A/B di Corpo, rilascio (D-M2-59) | **Confronto 1**, con una coppia identica di controllo | Se entra nel registro §8.1 con destinazione M6 (E4). Il contenuto resta congelato (D-M2-61) |
| V6 | Melodia del seed 34, discordante fra «figura» e «frase» nelle due sessioni di Gemini | **Confronto 2:** un estratto di fine A e sezione B intera | La chiusura della voce dubbia (D-M2-55 punto 5) (E5) |

**Restano fuori:**
- K4 e D1 vanno a M6 con il loro ascolto: farebbero superare i 15 minuti.
- Le tre voci dubbie di Trama hanno una verità oggettiva (D-M2-67).
- Le 5 finestre di P3 non hanno anomalie.

## 2. Il pacchetto

| Traccia | Contenuto | Durata |
|---|---|---|
| `1_brano.wav` | Loopback della corsa 1 (build `6ac2a11`, HyperX), intero, convertito da float a WAV a 24 bit senza altre modifiche | circa 3 min |
| `coppia_1_X.wav`, `coppia_1_Y.wav`, `coppia_2_X.wav`, `coppia_2_Y.wav` | Una coppia è il confronto di Corpo, l'altra il controllo B0. Quale coppia è quale, e l'ordine X/Y nel confronto, si estraggono da un seed e restano nella chiave sigillata | 4 × 13 s |
| `melodia.wav` | Seed 34 con T3 (`cp3_check_piece_v1`), da 48,0 s a 118,9 s: le ultime due frasi di A, con l'ingresso della Trama, e tutta la sezione B (armonia 2 con Fa♯) | circa 71 s |

- **Confronto di Corpo:**
  - lo stesso passaggio del brano di riferimento, da 92 a 105 s, dove cadono 7 degli 11 accordi segnalati da H-03;
  - produzione (rilascio di 2 ms, con i tagli dell'accordo) contro B1 a 30 ms (accordi senza tagli, come nella parte B di H-03).
- **Controllo B0:** la versione di produzione dello stesso passaggio, due volte.
- **Deroga a P-M25-03 §4:** nessun duplicato nascosto. Con un solo confronto la coppia identica basta come controllo, e il duplicato allungherebbe la sessione oltre il limite di D-M2-70.
- **Livelli:** nessuna normalizzazione fra X e Y. La differenza attesa di loudness è +0,014 LU (H-03, R 30 ms).
- **Bordi:** tutti gli estratti hanno dissolvenze di 10 ms all'inizio e alla fine, identiche in X e Y, perché il taglio non crei un click.
- **Controllo della conversione di `1_brano.wav`, prima dello zip:**
  - 0 campioni a fondo scala;
  - scarto dal float entro la quantizzazione a 24 bit, cioè al più 1 LSB, circa −138 dBFS;
  - durata uguale alla cattura intera della corsa 1;
  - nessun cambio di guadagno.
- **Strumento per B1:**
  - **Cosa fa:** uno scenario offline nuovo nel CACP scrive il mix con lo stem di Corpo di B1 al posto di quello di produzione, poi gli estratti. È strumentazione per il pacchetto.
  - **Invarianza:** nessun file di `engine/audio`, `engine/core` o del gioco cambia rispetto a `6ac2a11`, salvo la riga che espone lo scenario in `--cacp-run` di `apps/cymatica_game`.
  - **Commit:** `6ac2a11` resta il commit della build finale qualificata sul device; il commit nuovo aggiunge solo lo strumento e la documentazione.
  - **Verifiche:** golden PCM della fixture invariato, `full_m2_suite` PASS, test superati in Release e Debug `/WX`.

## 3. Le domande, in parole semplici

**Brano intero (`1_brano.wav`):**
1. Hai sentito click, piccoli buchi, gracchii o distorsioni? Se sì, a che minuto, più o meno.
2. Il colpo di cassa, il suono più basso e ritmato, si sente pieno e distinto o si confonde con gli altri suoni? Rispondi su una scala da 1, «si perde», a 7, «pieno e chiaro»; anche «non so» va bene.
3. C'è un suono che ti sembra sbagliato o che stanca, per esempio il basso, la melodia o la cassa? Quale? Secondo te è un vero problema da correggere o una tua preferenza di gusto?

**Coppie (1 e 2):**

4. Per ciascuna coppia: X e Y sono uguali o diversi? Se diversi, quale preferisci e perché, in una riga. «Non so» va bene.

   Per brevità (D-M2-70) la domanda unisce i tre costrutti di P-M25-03 §4: rilevazione, preferenza e motivo.

**Melodia (`melodia.wav`):**

5. La melodia ti sembra più una figura breve che si ripete o una frase che va da qualche parte? Oppure «non so».

## 4. Predizioni e regole di lettura

| ID | Predizione | Regola |
|---|---|---|
| E1 | Domanda 1: nessun artefatto | U1 è qualificata con «nessun artefatto», oppure con un artefatto attribuito per misura a una causa esterna e dichiarato. Se l'esperto indica un istante, si controlla quel punto sul PCM della corsa 1, dove gli altri rilevatori dicono zero; un artefatto confermato o non spiegato lascia U1 non qualificata |
| E2 | A1, A2 e A3 a `validated` | Ogni adozione ha la sua regola:<br>• **A3, kick:** `validated` se la domanda 2 dà 5 o più e la domanda 3 non indica un difetto della cassa. Altrimenti, compreso «non so», resta `accepted for implementation` e i margini passano a M6 con le misure. La soglia 5 è il primo gradino sopra il punto neutro 4 della scala 1–7, la stessa usata per gli altri giudizi positivi del protocollo.<br>• **A2, basso:** `validated` se la domanda 3 non indica un difetto attribuibile al basso (livello, confusione, scontri). Altrimenti resta `accepted for implementation` e la voce si riapre per M6.<br>• **A1, melodia T3, sul riferimento:** `validated` se la domanda 3 non indica un difetto della melodia. La domanda 5 non decide A1, che è adottata sul seed 1337: si annota per M6 se esce «figura» o «non so» |
| E3 | Domanda 3: nessun difetto | Un difetto riapre D-M2-53 per quel suono, oltre all'effetto su E2. Una preferenza di gusto va al registro §8.1, classificata secondo D-M2-52 |
| E4 | Corpo: «uguali» o differenza debole | La voce entra nel registro §8.1, destinazione M6 (ADR sulle voci, D-M2-03), **solo se** B0 dà «uguali» **e** nella coppia di Corpo l'esperto dice «diversi» preferendo B1. In ogni altro caso la diade resta a 2 ms e la voce si chiude: B0 «diversi» o «non so», preferenza per la produzione, «uguali» o «non so». Con B0 fallito, un'eventuale osservazione si annota come debole |
| E5 | Melodia: nessuna predizione, perché Gemini è discordante | La risposta chiude la voce dubbia:<br>• «frase»: chiusa come confermata;<br>• «figura»: passa a M6, con la generazione dei motivi (specifica §32);<br>• «non so»: registrata come inconcludente sul seed 34 e passata a M6 come riferimento aperto, senza riaprire M2.5 |

## 5. Limiti

- Un solo ascoltatore, in cuffia, con il suo impianto. La riproduzione non è controllata.
- **Perimetro fisico di V1:**
  - **Cosa copre:** il loopback è identico al golden (guadagno 1, scarto zero), quindi verifica il percorso software della corsa 1 fino all'uscita del mixer di Windows.
  - **Cosa non copre:** il tratto finale, cioè il trasporto USB e il convertitore delle HyperX.
  - **Chi lo copre:** solo gli ascolti diretti del titolare sullo stesso endpoint (prova SPACE del 2026-12-03, nessun artefatto) e il controllo positivo `glitchcal`.
- Il passaggio a `validated` di A1 riguarda il seed 1337. La varietà fra seed resta al gate di M7.

## 6. Correzioni dopo la revisione di Gemini

| Difetto | Correzione |
|---|---|
| DIF-GATE-01 (alto): la regola validava A1–A3 guardando solo il kick | E2 ha una regola per ciascuna adozione; V3 le nomina tutte |
| DIF-GATE-02 (medio): soglia ≥ 5 non motivata, rami «non so» e B0 fallito non chiusi, costrutti uniti non dichiarati | Motivazione della soglia in E2; casi chiusi in E2, E4 ed E5; nota sui costrutti nella domanda 4; domanda 3 riformulata |
| DIF-GATE-03 (medio): perimetro del loopback e conversione non controllati; estratto della melodia uguale all'inizio del brano 1 e senza B | Controllo della conversione in §2; perimetro in §5; estratto spostato su 48,0–118,9 s, fine di A e B intera |
| DIF-GATE-04 (basso): nomi delle coppie rivelatori, nessuna dissolvenza, deroga al duplicato nascosto e invarianza del runtime non dichiarate | Nomi neutri estratti dal seed; dissolvenze di 10 ms; deroga dichiarata; clausola di invarianza rispetto a `6ac2a11` |
