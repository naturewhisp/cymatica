# M4 — Proposta d'ingresso: fairness validator e headless simulation

- **Data:** 2027-01-01. **Stato:** **in lavorazione**. Le decisioni del titolare si registrano qui una alla volta (§2.1). M4 non è autorizzata: comincia quando il titolare approva la proposta completa.
- **Autore:** Claude. **Revisore:** Gemini (AGENTS §6.2), a proposta completa.
- **Regola sui numeri:** ogni numero ha una misura o una fonte. Ciò che non è misurato è dichiarato. I valori iniziali sono sperimentali, non `validated`.

## 2. Decisioni

### 2.1 Decisioni del titolare

| ID | Decisione | Stato |
|---|---|---|
| D-M4-01 | Uscita da qualunque punto, anche col dash in ricarica | **decisa** dal titolare, 2027-01-01: sì, sempre |
| D-M4-02 | Da quale difficoltà si può richiedere il dash | aperta |
| D-M4-03 | Scala di difficoltà e tempo di reazione | aperta |
| D-M4-04 | Contenuti nuovi in M4, o solo controllo di quelli di oggi | aperta |
| D-M4-05 | Muri, barre e gabbie | aperta |
| D-M4-06 | Giocatore simulato piccolo già in M4 | aperta |
| D-M4-07 | Cosa si vede e si sente quando il gioco toglie un pattern non sicuro | aperta |

#### D-M4-01 — Uscita da qualunque punto, anche col dash in ricarica

**Risposta del titolare, 2027-01-01:** «Sì, sempre. L'uscita resta a tutti, anche in ricarica, a ogni difficoltà». Origine: S-M3-14, S-M3-06, SEM-02, SEM-57.

**Regola:**

> Quando compare un segno nuovo, chi aveva ancora un'uscita deve continuare ad averla. Vale per ogni punto libero dell'arena e per ogni stato del dash, ricarica compresa, a ogni difficoltà.

- **«Aveva ancora un'uscita»** si calcola con le sole minacce già annunciate. Chi è già davanti a una minaccia annunciata può non avere scampo: è una conseguenza delle sue scelte, non del segno nuovo.
- **L'uscita** è un percorso fino a una continuazione sicura, con la ricarica vera del dash. Se servono due dash, il secondo parte solo quando è pronto.
- **Se l'uscita possa usare il dash** lo decide D-M4-02. **Quanto tempo deve restare** lo decide D-M4-03.

**Misure** (`escape_routes`, punti di una griglia di 2 u; [gate.md](m3/gate.md) §1, [prova D-M3-10](research/experiments/m3_5_playtest/README.md) §3 e §5, [tempi di reazione](research/M3_5_Reaction_Time.md) §3):

| | Seed 1–3 | Seed 100–109 |
|---|---|---|
| Posti chiusi col dash pronto, istante peggiore | 0 | 0 in nove; 0,007 % nel seed 102 |
| Posti chiusi col dash appena usato, istante peggiore | 5,1–6,2 % | 4,2–19,4 % |
| Col dash pronto, tempo minimo fra il segno e l'ultima uscita | 0,54–0,57 s | 0,54–0,62 s |

- La seconda riga conta ogni istante, quindi anche chi usa il dash **dopo** aver visto il segno: non è la misura della regola.
- **Deduzione, non misura:** la ricarica dura 0,50 s dalla partenza del dash. Chi lo ha usato prima del segno lo riavrà prima che l'ultima uscita si chiuda, con un margine di circa 0,04 s. Vale per i casi campionati da `--reaction`: un punto ogni 16 u, giocatore fermo, passi di 4 tick.
- **Non misurato:** la regola così com'è scritta, cioè con le sole minacce già annunciate e con il dash in ricarica. È il primo controllo da fare con il validatore.

**Alternative scartate:**
- *solo col dash pronto:* un pericolo può costringere al dash, e un segno comparso subito dopo può chiudere chi non poteva saperlo. È il caso che S-M3-06 esclude;
- *in ricarica solo alle difficoltà basse:* lo stesso difetto, in alto.

**Conseguenze:**
- il validatore tiene insieme posizione e ricarica del dash, senza attribuire a un posto la ricarica migliore (specifica §12.3, punto 2);
- un candidato che viola la regola è scartato. Il seed 102, com'è oggi, non passerebbe;
- il tempo di reazione e la ricarica scorrono insieme: con almeno 0,5 s di reazione la ricarica non dovrebbe aggiungere quasi nulla. Da misurare.

**Testo proposto per DESIGN §6.2.1**, da inserire dopo l'approvazione:

> «Nessun pattern di M3 richiede il dash» vuol dire che in ogni livello esiste un percorso intero a piedi, non che si esca a piedi da ogni punto. Da M4 vale D-M4-01: un segno nuovo non toglie mai l'ultima uscita a chi ne aveva ancora una, anche mentre il dash si ricarica.

**Verifica:** scene costruite con risposta nota, con il dash pronto e in ricarica; due chiusure consecutive prima e dopo la ricarica; seed 102, tick 1600–1680.
