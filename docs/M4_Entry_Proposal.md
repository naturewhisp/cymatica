# M4 — Proposta d'ingresso: fairness validator e headless simulation

- **Data:** 2027-01-01. **Stato:** **approvata dal titolare il 2027-01-01**, nel testo del commit `6268902`. D-M4-08..18 sono `accepted for implementation`, con i limiti dichiarati; nessun valore è `validated`. Le sette decisioni del titolare sono in §2.1.
- **Dopo l'approvazione** cambia solo questa intestazione. Dove il testo dice «proposta», «da approvare» o «in M4.0», descrive il momento in cui è stato scritto. Riassunto, precisazioni e limiti approvati: [ADR-0012](adr/0012-m4-entry-decisions.md).
- **Autore:** Claude. **Revisore:** Gemini, **OK al giro 4** ([prompt ed esiti](M4_Entry_Review_Prompt.md), AGENTS §6.2).
- **Regola sui numeri:** ogni numero ha una misura o una fonte. Ciò che non è misurato è dichiarato. I valori iniziali sono sperimentali, non `validated`.

## 1. Cosa chiede M4

Fonte: specifica §32, Milestone 4, e §12. Obiettivo: «rifiutare violazioni di raggiungibilità nel modello dichiarato e misurare i suoi limiti».

### 1.1 Deliverable

| Deliverable | C'è già | Manca | Come si verifica |
|---|---|---|---|
| Occupancy forecast | `PlannedHazard` e `poseAt` danno la posizione di ogni minaccia in ogni tick, in forma chiusa. `PlanScheduler::occupancy()` conta i posti, non lo spazio | quali punti dell'arena sono pericolosi, tick per tick, con tutte le minacce insieme | confronto punto per punto con `touchesPlayer` |
| Reachability grid | solo fuori dal gioco: [`escape_routes`](../tools/escape_routes/README.md), circa un minuto e 12 thread per livello, conosce tutto il livello | una versione nel motore, con le sole minacce annunciate e un costo limitato | scene con risposta nota (§4.2) e confronto con `escape_routes` |
| Movement/dash envelope | `stepPlayer`, `touchesPlayer`, `PlayerProfile_v1` | i profili di controllo di §12.4: a piedi, col dash, con la ricarica, solo tastiera | percorsi testimone rigiocati con `stepPlayer` |
| Hard constraint gate | il generatore controlla budget e capacità. `validateGeneratedLevel` conta famiglie, copertura e muri: **non controlla se si schiva** | esito `accepted`, `rejected` o `unknown` per ogni candidato, col motivo | ogni esito `unknown` iniettato è rifiutato |
| Fairness metrics | niente | `FairnessMetrics` (§12.6) | valori noti su scene semplici |
| Runtime safety guard | la gestione del pattern in ritardo (`planner_deadline_miss`, pausa) | controllo prima del segno; neutralizzazione visibile dopo un guasto | guasti iniettati |
| Headless simulation | `LevelPlay` e `LevelRehearsal` giocano un livello senza finestra né audio | batch di 1.000 seed con rapporto; step e run-until; scenari | batch e AC-AO-04 |
| Property tests | test unitari di M3 | casi casuali con risposta nota (S-M3-19) | §4.2 |

### 1.2 Criteri di accettazione

| ID | Criterio (specifica §32) | Prova prevista |
|---|---|---|
| A-1 | Zero violazioni nelle fixture approvate e nei test del modello, inclusi movimento fra campioni e composizione | fixture di §4.1, casi di §4.2 e regressioni minime di §12.3. Zero livelli accettati che violano D-M4-01..03 |
| A-2 | Candidati invalidi spiegati | ogni rifiuto riporta regola, istante, zona e minaccia che l'ha causato; un test rilegge il motivo su scene costruite |
| A-3 | Il safety guard non blocca il frame | tempo per tick nella build Release con guard attivo e guasti iniettati: p95 sotto 4 ms (§27.1), zero attese |
| A-4 | Fallback attivabile e musicale | attivazione forzata (D-M4-07); misura degli accenti; ascolto e visione secondo AGENTS §5.4 |
| A-5 | Almeno 1.000 seed senza crash | 1.000 seed per ognuno dei tre preset, in Release |
| A-6 | AC-AO-04: hash coerenti | la stessa partita, riletta e a passi, dà gli stessi hash a parità di input e decisioni accettate |
| A-7 | AC-AO-04: comandi in ritardo, di un'altra epoch o oltre la capacità rifiutati | un test per ciascuno |
| A-8 | AC-AO-04: cattura spenta e accesa a confronto; clip incompleta segnalata | la stessa partita riletta senza finestra con l'esportazione delle clip spenta e accesa: stessi hash a ogni tick. Una prova in cui l'esportazione altera apposta lo stato deve far fallire il confronto. Un buco iniettato compare nel manifest |
| A-9 | `unknown` non passa mai | tempo di calcolo finito, previsione incompleta e limiti assenti: tre test |
| A-10 | D-AO-04 congelata | D-M4-16 approvata prima del lavoro che ne dipende |

I criteri A-1 e A-5 non dimostrano che un livello sia divertente o che una persona lo superi: «una via esistente non garantisce che un essere umano la legga» (§12.3).

## 2. Decisioni

### 2.1 Decisioni del titolare

| ID | Decisione | Stato |
|---|---|---|
| D-M4-01 | Uscita da qualunque punto, anche col dash in ricarica | **decisa** dal titolare, 2027-01-01: sì, sempre |
| D-M4-02 | Da quale difficoltà si può richiedere il dash | **decisa** dal titolare, 2027-01-01: solo sopra Standard |
| D-M4-03 | Scala di difficoltà e tempo di reazione | **decisa** dal titolare, 2027-01-01: regola per 11 livelli, tre preset in M4 |
| D-M4-04 | Contenuti nuovi in M4, o solo controllo di quelli di oggi | **decisa** dal titolare, 2027-01-01: solo varianti gentili dei dieci pattern |
| D-M4-05 | Muri, barre e gabbie | **decisa** dal titolare, 2027-01-01: pronti ma non usati nei livelli. Il dash attraverserà solo i muri segnati, da M5 |
| D-M4-06 | Giocatore simulato piccolo già in M4 | **decisa** dal titolare, 2027-01-01: prova breve, poi si vede |
| D-M4-07 | Cosa si vede e si sente quando il gioco toglie un pattern non sicuro | **decisa** dal titolare, 2027-01-01: un pattern più semplice; pausa solo come ultima scelta |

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
- **Deduzione, non misura:** la ricarica dura 0,50 s dalla partenza del dash. Chi lo ha usato prima del segno lo riavrà prima che l'ultima uscita si chiuda, con un margine di circa 0,04 s. Vale per i casi campionati da `--reaction`: un punto ogni 16 u, giocatore fermo, passi di 4 tick. **Non copre** chi deve usare il dash dopo il segno per una minaccia già annunciata: per questo D-M4-08 controlla ogni valore di ricarica.
- **Non misurato:** la regola così com'è scritta, cioè con le sole minacce già annunciate e con il dash in ricarica. È il primo controllo da fare con il validatore.

**Alternative scartate:**
- *solo col dash pronto:* un pericolo può costringere al dash, e un segno comparso subito dopo può chiudere chi non poteva saperlo. È il caso che S-M3-06 esclude;
- *in ricarica solo alle difficoltà basse:* lo stesso difetto, in alto.

**Conseguenze:**
- il validatore tiene insieme posizione e ricarica del dash, senza attribuire a un posto la ricarica migliore (specifica §12.3, punto 2);
- un candidato che viola la regola è scartato. Il seed 102, com'è oggi, probabilmente non passerebbe: è una previsione, perché la misura di allora conosceva tutto il livello;
- quanto la ricarica renda la regola più severa non è misurato: si controlla per ogni valore di ricarica, non solo per il dash appena usato.

**Testo proposto per DESIGN §6.2.1**, da inserire dopo l'approvazione:

> «Nessun pattern di M3 richiede il dash» vuol dire che in ogni livello esiste un percorso intero a piedi, non che si esca a piedi da ogni punto. Da M4 vale D-M4-01: un segno nuovo non toglie mai l'ultima uscita a chi ne aveva ancora una, anche mentre il dash si ricarica. In Assistito e Standard quell'uscita è sempre a piedi (D-M4-02).

**Verifica:** scene costruite con risposta nota, con il dash pronto e in ricarica; due chiusure consecutive prima e dopo la ricarica; seed 102, tick 1600–1680.

#### D-M4-02 — Da quale difficoltà si può richiedere il dash

**Risposta del titolare, 2027-01-01:** «Solo sopra Standard. In Assistito e Standard si esce sempre a piedi; il dash serve da Intenso». Origine: S-M3-06, S-M3-15, SEM-02; risponde alla open question 7 della specifica per la parte di M4.

**Regola:**

| Preset | L'uscita di D-M4-01 |
|---|---|
| Assistito, Standard | a piedi, sempre. Il dash aiuta, ma non è mai indispensabile |
| Intenso | a piedi o col dash, con la ricarica vera |

Il livello esatto della scala lo fissa D-M4-03. Pure Seed e Training seguono il livello su cui sono fissati.

**Misure**, seed 1–3, ricontate dalle uscite già salvate in [`analisi/uscite/onde_*.txt`](research/experiments/m3_5_playtest/analisi/uscite/). Posti già persi a piedi nell'istante in cui compare il segno di un'ondata:

| Ondate | Quante | Con più dell'1 % dei posti persi | Caso peggiore |
|---|---|---|---|
| C, cioè anelli con un'apertura (`ring.*`) | 23 | 23 | 82,3 % (livello 2, 50,72 s) |
| Altre, con una C in campo | 33 | 23 | 67,8 % (livello 3, 37,23 s) |
| Altre, senza C in campo | 103 | 4 | 11,9 % (livello 3, 32,83 s), 1,2 s prima del segno di una C |

- **Il problema a piedi è quasi tutto delle C**, soprattutto se ravvicinate. All'inizio dei tre livelli, al segno della prima è perso l'1,4–2,2 % dei posti; al segno della seconda, circa 0,9 s dopo, il 21,4–30,0 %.
- **Limiti:** tre livelli; il calcolo conosce tutto il livello e non conta il tempo di reazione. Con il tempo di reazione la regola è più severa.

**Alternative scartate:**
- *da Standard in su:* meno lavoro, ma chi non padroneggia il dash dovrebbe scendere ad Assistito;
- *mai:* toglie situazioni che al titolare piacciono (S-M3-15).

**Conseguenze:**
- i livelli di oggi non sono Standard: a piedi nessuno dei 13 misurati rispetta la regola;
- il generatore deve avere C più gentili per Assistito e Standard: più distanziate, più lente o con un'apertura più larga. Le C di oggi restano per Intenso;
- nei JSON `requires_dash` resta un'etichetta: se serve il dash lo dice il validatore sulla scena composta, non il file.

**Condizione di riapertura:** si misura quanti pattern restano validi a piedi, **dopo aver allungato il preavviso quanto serve, fino a 16 sedicesimi**. Un pattern che così passa aveva solo il preavviso corto: si corregge e non riapre la decisione. Contano i pattern che non passano con nessun preavviso, cioè i rifiuti per uscita persa. Se così Standard risulta povero o pieno di pause, si torna dal titolare con i numeri prima di andare avanti, cioè prima di scrivere le varianti gentili. La misura è M4.2f: si fa con il validatore già controllato, non prima (§5.2).

**Verifica:** su ogni livello Assistito e Standard accettato, zero violazioni con il dash tolto al giocatore.

#### D-M4-03 — Scala di difficoltà e tempo di reazione

**Risposta del titolare, 2027-01-01:** «Scala e tre preset. Regola per 11 livelli; in M4 genero e provo solo i tre preset». Origine: S-M3-08, S-M3-16, SEM-57, SEM-12.

**Regola:** dal segno, l'uscita di D-M4-01 deve restare aperta per almeno **R** secondi, da ogni punto in cui c'era. Il movimento per uscire è già dentro l'uscita, non dentro R.

`R = 2 s × 2^(−livello / 4)`, livelli da 0 a 10 ([nota](research/M3_5_Reaction_Time.md) §5). Valori iniziali **sperimentali**, `accepted for implementation` con l'approvazione di questa proposta, mai `validated` prima di M5.

| Preset | Livello | R | Uscita | I 13 livelli di oggi |
|---|---|---|---|---|
| Assistito | 4 | 1,00 s | a piedi | casi con meno di 1,0 s: 30,3–51,3 % |
| Standard | 6 | 0,71 s | a piedi | casi con meno di 0,7 s: 10,6–35,9 % |
| Intenso | 8 | 0,50 s | a piedi o col dash | casi con meno di 0,5 s: 0 col dash pronto; minimo 0,54 s |

**Misure:** `escape_routes --reaction`, seed 100–109 ([nota](research/M3_5_Reaction_Time.md) §3) e 1–3 ([`level_*.txt`](research/experiments/m3_5_playtest/analisi/uscite/)). Un «caso» è un punto, uno ogni 16 u, e una minaccia che colpirebbe chi resta fermo. Le misure conoscono tutto il livello; la regola usa le sole minacce già annunciate: i numeri vanno rifatti col validatore.

**Gli estremi:**
- livelli 9 e 10, 0,42 e 0,35 s: sotto il tempo medio di una scelta fra due risposte, 0,55 s in laboratorio ([nota](research/M3_5_Reaction_Time.md) §2). Anche Intenso sta appena sotto;
- livelli 0 e 1, 2,00 e 1,68 s: il preavviso massimo è di 16 sedicesimi, cioè 1,6 s a 150 BPM. A quel tempo la regola non si può rispettare per una minaccia che colpisce appena si accende;
- tempi musicali molto alti: a 300 BPM 16 sedicesimi durano 0,80 s, meno del tempo di Assistito. Da circa 225 BPM in su Assistito può dare solo pause (conto, con `F` di D-M4-08 arrotondato a 128 tick). I livelli di oggi arrivano a 150 BPM: il caso riguarda i test, dove la pausa è l'esito atteso.

**Divisione fra le milestone:**

| M4 | M5 | M6 |
|---|---|---|
| la regola nel validatore, con il livello come parametro; il generatore sui tre preset; il livello scritto nella partita e controllato alla rilettura (con SEM-55) | tempi provati con persone; posizione dei preset; livelli 0–3, 9 e 10 | quanto in fretta la difficoltà può salire |

**Alternative scartate:**
- *solo tre tempi fissi:* la scala chiesta in S-M3-08 costringerebbe a ritoccare il validatore in M5;
- *generare tutti gli 11 livelli in M4:* molto lavoro su valori che nessuno ha provato.

**Conseguenze:**
- con R di almeno 0,5 s si ricarica entro R solo un dash usato **prima** del segno. Chi lo usa durante R è ancora in ricarica alla fine: lo copre D-M4-08;
- le meccaniche che si imparano rigiocando (S-M3-16) restano possibili nei livelli fissi, ma dentro D-M4-01;
- il preavviso può allungarsi con la difficoltà, mai sotto il minimo di oggi, 0,6 s.

**Verifica:** scene con risposta nota appena sopra e appena sotto R; lo stesso livello mai accettato a un R più grande e rifiutato a uno più piccolo.

#### D-M4-04 — Contenuti nuovi in M4

**Risposta del titolare, 2027-01-01:** «Solo varianti gentili. I dieci pattern di oggi, più versioni adatte ad Assistito e Standard». Origine: SEM-09, SEM-10, SEM-33.

**Cosa entra:** le cinque famiglie e i dieci pattern di M3, con versioni o intervalli di parametri adatti ad Assistito e Standard, soprattutto per le C (D-M4-02). Un pattern per slot, come oggi.

**Cosa non entra, e dove va:**

| Contenuto | Destinazione proposta |
|---|---|
| Due pattern di ruoli diversi nello stesso slot (SEM-33) | M5, insieme a barre e gabbie come complicazione di altri pattern (SEM-61) |
| `VectorPursuit` e pattern orientati sul giocatore (SEM-09) | M5: dipendono da dove si trova il giocatore e si validano in un altro modo |
| `FractureBurst`, `DriftField`, `PolymetricOverlay` (SEM-10) | M7, con gli archetipi |

**Misura:** i pattern si accavallano già. Nei seed 1–3, in 14 passaggi su 16 per livello il pattern nuovo comincia mentre il precedente è ancora in campo; l'accavallamento medio è 1,63, 1,55 e 1,86 s, il massimo 3,93 s. Calcolato dalle righe `SLOT` di [`onde_*.txt`](research/experiments/m3_5_playtest/analisi/uscite/), preavvisi compresi.

**Perché:** il problema misurato è avere livelli giusti in Assistito e Standard, dove servono situazioni più semplici. Contenuti e regola nuovi insieme renderebbero difficile capire da dove viene un difetto.

**Alternative scartate:** due pattern insieme in Intenso (la leggibilità la giudica solo una persona); famiglie nuove (molto più lavoro).

**Conseguenze:**
- il validatore controlla comunque la scena composta, code comprese, e si prova su scene costruite con due pattern insieme;
- supera la destinazione «M4» che la [proposta musicale di M3](M3_0_Music_Decisions_Proposal.md) dava a più pattern nello stesso slot;
- i livelli continueranno probabilmente a cominciare in modo simile: SEM-48 resta in M5.

**Verifica:** ogni pattern nuovo o cambiato passa i controlli del catalogo e ha un livello di difficoltà minimo misurato, non scritto a mano. In M4 è il più basso dei tre preset in cui il pattern passa; si misura con lo stesso programma di M4.2f (§5.2).

#### D-M4-05 — Muri, barre e gabbie

**Risposta del titolare, 2027-01-01:** «opzione A, però approfondiamo il fatto che i muri non siano attraversabili dal dash e valutiamo se cambiare la regola, se necessario facciamo un ricerca». L'opzione A era: «Muri controllati solo nei test; barre e gabbie restano come oggi fino a M5». Origine: SEM-40, SEM-44, SEM-45, SEM-61; la regola del dash è SEM-01.

**Cosa vale in M4:**
- **Muri:** il validatore li sa controllare e si prova su scene costruite. I livelli generati non ne hanno.
- **Minacce e muri:** nei test le minacce attraversano i muri, come oggi. La regola definitiva si sceglie quando i muri entrano nei livelli, da M5.
- **Barre e gabbie:** `nodal.*` restano come oggi. In M5 si dà un motivo per avvicinarsi (SEM-61).

**Misure e fatti:**
- nella prova D-M3-10 `nodal.*` ha fatto 0 colpi su 48 ([prova](research/experiments/m3_5_playtest/README.md) §7);
- nei seed 1–3, al segno di 29 ondate `nodal.*` su 34, a piedi è perso al massimo l'1 % dei posti. Il caso peggiore, 15,9 %, è con una C in campo (livello 2, 22,15 s);
- le partite registrate non salvano i muri (`engine/replay/play_record.h`): va aggiunto prima di usarli in un livello;
- quanto i muri tolgano vie d'uscita **non è misurato**.

**Alternative scartate:** muri in Intenso già in M4 (contenuto nuovo, contro D-M4-04); meno barre e gabbie (toglie ad Assistito e Standard pattern già adatti).

##### Il dash contro i muri (SEM-01)

**Perché oggi sono solidi.** D-M3-05 scelse la regola più semplice da validare: con i muri attraversabili «ogni muro diventerebbe superabile, con un level design e un validatore più complessi» ([proposta di M3](M3_Entry_Proposal.md) §8.2). Era una semplificazione da riaprire, non una scelta di gioco. DESIGN va nell'altra direzione: il Seme «cambia fase e attraversa determinate strutture» (§6.2) e «può dashare attraverso il punto di rottura» (§21.3).

**Altri giochi** (fonti lette il 2027-01-01; nessuna riguarda un gioco con le stesse regole):

| Gioco | Regola | Fonte e affidabilità |
|---|---|---|
| Hades | Il dash attraversa un muro che chiude il passaggio. Alcuni si sono creduti bloccati | [Discussione Steam](https://steamcommunity.com/app/1145360/discussions/0/3124866757508296954): lo sviluppatore lo conferma per quel muro; che valga in tutto il gioco lo dice un giocatore |
| Celeste | Solo blocchi speciali, scuri, riconoscibili. Se si sbatte contro un muro prima di uscire, si muore; uscendo si riottiene il dash | [Documento di level design](https://liammib.github.io/assets/files/CastleWalls.pdf) di una persona esterna allo studio; non verificato sul gioco |
| Un progetto Godot | L'autore voleva il passaggio solo se il dash basta ad attraversare tutto il muro | [Forum Godot](https://forum.godotengine.org/t/predicting-ending-location-of-movement/13786): richiesta di uno sviluppatore, non una regola affermata |

Non trovato: cosa succede in Hades se il dash finirebbe dentro il muro; la regola di *Just Shapes & Beats*, Enter the Gungeon, Furi e Hyper Light Drifter.

**Conti sul nostro dash** (96 u, raggio del Seme 3 u; calcolo geometrico, non prova di gioco). Spessore massimo che si attraversa uscendo del tutto:

| Direzione rispetto al muro | Partendo a contatto | Da 20 u, misurati perpendicolarmente al muro | Da 40 u, idem |
|---|---|---|---|
| di fronte | 90,0 u | 70,0 u | 50,0 u |
| a 45° | 61,9 u | 41,9 u | 21,9 u |
| a 60° | 42,0 u | 22,0 u | 2,0 u |

**Effetti sul validatore** (dedotti dal codice, non misurati):
- in Assistito e Standard le garanzie non cambiano: lì l'uscita è a piedi (D-M4-02), e a piedi il muro resta solido;
- in Intenso un muro attraversabile può solo aggiungere uscite col dash;
- la direzione del dash è fissa dalla partenza (P-06) e i muri sono fermi: se si uscirà dall'altra parte si sa già alla partenza. Con muri mobili (SEM-08) non sarebbe più così.

**Opzioni:**
- **A. Solo i muri segnati** (consigliata): i muri normali restano solidi; un secondo tipo, con un segno proprio, si attraversa col dash se il dash basta a uscire del tutto. Altrimenti il Seme si ferma al contatto, come oggi. Il bordo resta sempre solido.
- **B. Tutti i muri**, con la stessa condizione.
- **C. Nessuno**, come oggi.

**Risposta del titolare, 2027-01-01:** «mi piace A, tenere la versatilità di scegliere muri attraversabili o meno ci tiene aperta la possibilità di creare scenari particolari e percorsi alternativi».

**Regola decisa**, da costruire in M5 insieme ai muri nei livelli:
1. ogni muro è **solido** oppure **attraversabile**; di base è solido. Il bordo è sempre solido;
2. a piedi, entrambi bloccano;
3. il dash attraversa un muro attraversabile solo se alla fine dei 6 tick il Seme ne è uscito del tutto. Lo si decide alla partenza; altrimenti si ferma al contatto, come oggi;
4. i due tipi hanno segni diversi, riconoscibili senza il colore.

**Alternative scartate:** tutti i muri (contano meno per chi ha il dash pronto); nessuno (rinuncia al cambio di fase del DESIGN).

**Conseguenze:**
- **in M4 non cambia nulla nel gioco:** `PlayerProfile_v1` §6 resta com'è e i muri dei test sono solidi. Il validatore usa il movimento del gioco, non una copia, così la regola nuova non va scritta due volte;
- **in M5:** revisione del profilo, `dash_passable` nel muro (P-11), muri nelle partite registrate, regressioni del validatore, segno provato con il titolare;
- un percorso alternativo che richiede il dash è un di più in Assistito e Standard, dove l'uscita a piedi deve esserci comunque (D-M4-02).

**Da definire in M5:** più muri vicini sullo stesso dash; muri mobili (SEM-08); se le minacce si fermano contro i muri.

**Verifica in M5:** muro appena più sottile e appena più spesso del limite, di fronte e in diagonale; due muri in fila; muro vicino al bordo; mai il Seme dentro un muro a fine dash.

#### D-M4-06 — Giocatore simulato

**Risposta del titolare, 2027-01-01:** «Propendo per A, se analizzando più a fondo DreamForge noti qualcosa che posta la decisione fammi sapere». L'opzione A era: un solo profilo a inizio M4, gli altri due dopo il validatore e solo se supera le prove. L'analisi non sposta la scelta. Origine: SEM-60, S-M3-21.

**Precisazione del titolare, 2027-01-01:** «è utile in questa fase soprattutto per valutare una meccanica e scovare difetti o problemi da risolvere, un giocatore umano ci metterebbe troppo tempo a testare migliaia di possibili alternative». Lo scopo principale in M4 è quindi provare in fretta meccaniche e alternative e trovare difetti; la stima della difficoltà per le persone viene dopo, in M5.

**Letto in Dreamforge** (commit `406566c`, sola lettura: [ricerca 006](https://github.com/naturewhisp/dreamforge-engine/blob/406566c/docs/ricerche/006_un_giocatore_che_vede.md), [ricerca 003](https://github.com/naturewhisp/dreamforge-engine/blob/406566c/docs/ricerche/003_il_metodo_alla_prova.md), ADR-044, codice e prove del giocatore):

| Fatto | Che cosa ne ricaviamo |
|---|---|
| Il loro primo giocatore simulato valeva il 30 % del voto di un livello, poi le partite vere l'hanno smentito: su dove si cade, 1.013 a 1 contro. Era un programma diverso, che conosceva già tutto | il giocatore simulato non entra mai nel punteggio del generatore né nel validatore |
| Il nuovo, che è la nostra alternativa C, è 1,8 a 1 a favore con otto cadute: non confermato | conferma di provare prima di impegnarsi; il confronto con persone resta a M5 |
| Senza limiti ha finito quattro livelli su quattro che il loro verificatore aveva scartato per errore | usarlo anche per cercare rifiuti sbagliati del nostro validatore |
| Nella prova P3 ogni abilità usa un livello che la mette in difficoltà: chi non viene mai colpito non può migliorare | P3 si fa su scene dove il profilo medio viene colpito, scelte prima |

**Costo:** le prove già scritte del loro gioco di schivate, rieseguite il 2027-01-01 su questo PC (Node 22.23.2, 8 su 8 passate), richiedono circa 15–40 ms per una partita di 31 s. I circa 5 s per partita della ricerca 006 riguardano il gioco di salti. CYMATICA ha più minacce, forme diverse e il doppio dei tick al secondo: **il costo qui resta non misurato**.

**Cosa si fa in M4:**
1. **Prova breve, a inizio M4,** seed 100–109: lo stesso programma senza limiti e con i limiti del profilo medio, più il paragone che scappa senza immaginare. Si misura il costo. Prove P1 e P3 della [ricerca](research/M4_Simulated_Player_Research.md) §6, con soglie scritte prima di vedere i risultati.
2. **Se passa, dopo il validatore:** gli altri due profili e P2; confronti fra versioni e fra i tre preset.
3. **Controllo incrociato col validatore:** se il validatore dice «da questo punto non si esce» e il giocatore senza limiti esce, la partita registrata dimostra l'errore. Il contrario non vale: se non esce, non dimostra niente. Una partita prova un solo punto di partenza, non la regola di D-M4-01.

**Se non passa,** ci si ferma e resta per M8. Il validatore ha sempre la precedenza.

**Regole:** programma separato dal gioco; sa solo ciò che è già comparso; limiti contati in passi; caso con un proprio flusso; nessuna decisione sul gioco presa solo con i suoi numeri. Si riprende il metodo, non il codice.

**Alternative scartate:** tre profili già promessi (impegno prima di sapere se qui funziona); niente in M4 (i preset si confronterebbero solo con le vie d'uscita e le partite del titolare).

#### D-M4-07 — Al posto di un pattern non sicuro

**Risposta del titolare, 2027-01-01:** «Scelgo A», cioè un pattern più semplice nello stesso momento musicale; pausa solo se nemmeno quello è sicuro. Origine: specifica §12.5, §14.5 e §14.6.

**Regola:**
1. il controllo avviene prima che il segno compaia: il pattern scartato non si vede mai e la musica continua;
2. al suo posto, un pattern da una piccola scorta di pattern semplici, sugli stessi accenti musicali, **ricontrollato nella scena vera**: essere nella scorta non basta;
3. se nessuno passa, una pausa senza minacce nuove;
4. a segno già comparso, solo per un guasto tecnico: la minaccia si dissolve in modo visibile e non ferisce (specifica §12.5). Mai perché il giocatore sta per essere colpito;
5. ogni caso si registra con il motivo.

**Perché:** nei seed 1–3 ci sono già tre pause per livello (righe `SLOT … pause` di [`onde_*.txt`](research/experiments/m3_5_playtest/analisi/uscite/)), e l'arena vuota mentre la musica va avanti era già stata segnalata nella revisione dei video (S-M3-07).

**Alternative scartate:** sempre una pausa (l'arena si svuota); pausa con un segno proprio (grafica e suono nuovi, più adatti a M5 o M7).

**Verifica:** scene in cui il pattern scelto è rifiutato apposta; la scorta entra sugli stessi accenti; con anche la scorta rifiutata arriva la pausa; il ciclo di gioco e l'audio non si fermano; ascolto e visione secondo AGENTS §5.4.

### 2.2 Decisioni tecniche

Proposte di Claude, reversibili. Con l'approvazione del titolare e la revisione di Gemini diventano `accepted for implementation`; nessuna è `validated`. Dove serve una misura, la decisione dice quale e quando.

| ID | Decisione | Serve da |
|---|---|---|
| D-M4-08 | Modello: la regola applicata a ogni segno | M4.1 |
| D-M4-09 | Griglia e passo di tempo (open question 6) | M4.1 per il costo, M4.2a per la scelta |
| D-M4-10 | Movimento fra i campioni e margini | M4.1 |
| D-M4-11 | Composizione delle minacce | M4.1 |
| D-M4-12 | Costo, anticipo e dove gira il calcolo (open question 5, SEM-34) | M4.1, con misura |
| D-M4-13 | Dal generatore al preset | M4.3 |
| D-M4-14 | Runtime safety guard | M4.3 |
| D-M4-15 | Scorta di pattern semplici | M4.2 |
| D-M4-16 | D-AO-04: scenari, clip, risultati | M4.1 |
| D-M4-17 | Metriche e spiegazioni | M4.2 |
| D-M4-18 | Versioni e partite registrate | M4.1 |

#### D-M4-08 — Modello: la regola applicata a ogni segno

**Scelta:** la regola di D-M4-01 si controlla **a ogni segno, non una volta per pattern**. Un pattern ha più ondate, ognuna col suo segno: nei seed 1–3 sono 159 ondate per 51 pattern (stesse uscite di D-M4-02).

Per ogni tick `T` in cui compare almeno un segno nuovo:
1. **prima** = minacce con il segno comparso prima di `T`; **dopo** = le stesse più quelle annunciate in `T`;
2. uno stato è una posizione più il tempo che manca al dash. Ha un'uscita se esiste un percorso senza colpi fino alla fine dell'ultima minaccia di quell'insieme: oltre, l'arena è libera e la continuazione è sicura;
3. per ogni istante da `T` a `T + F`, ogni stato che ha un'uscita **prima** deve averla **dopo**;
4. **ogni valore di ricarica** si controlla per conto suo, in ogni istante. Non basta il caso «dash appena usato»: chi è in quello stato può non avere già più un'uscita, e allora il controllo lo salta, mentre il segno nuovo la toglie a chi ha la ricarica quasi finita. In Assistito e Standard si contano solo le uscite a piedi (D-M4-02);
5. un candidato con una minaccia che si accende entro `F` dal proprio segno è rifiutato: chi si trovava lì sotto non avrebbe avuto il tempo promesso.

**Fino a quando si controlla:** `F = R + 7 tick`, arrotondato in avanti al passo della griglia. Gli istanti controllati si contano dal segno.

| Aggiunta | Perché |
|---|---|
| 2 tick | un'immagine a 60 al secondo: il segno si può vedere con quel ritardo (D-M4-14). Valore sperimentale |
| 5 tick | un dash cominciato nell'ultimo tick prima di reagire non si può fermare: parte al tick `T + R + 1` e atterra al tick `T + R + 7`, cioè 5 dopo `T + R + 2` |

| Preset | R | F, prima dell'arrotondamento |
|---|---|---|
| Assistito | 120 tick | 127 tick, 1,06 s |
| Standard | 85 tick | 92 tick, 0,77 s |
| Intenso | 60 tick | 67 tick, 0,56 s |

Con il passo di 8 tick, in Intenso `F` sale a 72 tick, cioè proprio al preavviso minimo di 0,6 s: i pattern con quel preavviso sarebbero rifiutati dal punto 5. Con 4 tick `F` è 68 e il punto 5 è superato, ma non basta per uscire (vedi sotto). Conta nella scelta di D-M4-09.

**Il dash già in corso** al momento del segno non ha uno stato suo: durante i 6 tick non si può essere colpiti, e conta dove e quando si atterra. L'atterraggio cade entro `F`, con 54 tick di ricarica ancora da fare: uno degli stati già controllati.

**Perché «ogni istante fino a `T + F`»** e non «il giocatore resta fermo per R»: chi sta fermo può essere colpito da una minaccia già annunciata, e il caso resterebbe senza risposta. Così la regola copre qualunque cosa il giocatore stesse facendo. Ne segue che un livello accettato con un R lo è anche con ogni R più piccolo.

**Un vantaggio:** la regola vale per tutti i punti, quindi il validatore non ha bisogno della posizione del giocatore e il suo esito non scade quando il giocatore si muove.

**Conseguenza per i preavvisi di oggi.** I dieci pattern hanno 6 o 7 sedicesimi, allungati quando serve ad almeno 0,6 s. Si contano in **tick interi** fra segno e accensione, come fa `frameToTick`: lo stesso preavviso può valere un tick in più o in meno secondo il sedicesimo da cui parte. Il solo punto 5 dà questo esito, sui sette tempi musicali dei livelli (da 112 a 150 BPM):

| Preset | Con il passo di 4 tick | Con il passo di 8 tick |
|---|---|---|
| Assistito | nessuno dei dieci lo supera, a nessun tempo | uguale |
| Standard | lo superano 22 coppie pattern-tempo su 70: tutti a 112 BPM, i quattro da 7 sedicesimi fino a 132, nessuno da 140 in su | da 12 a 18 su 70, secondo il sedicesimo di partenza |
| Intenso | lo superano tutti | 64 su 70: a 150 BPM cadono i sei pattern da 6 sedicesimi, che durano 0,6 s esatti |

Conto sui dati dei pattern, non una prova del validatore. Per passare il punto 5, con il passo di 4 tick, servono da 9 a 11 sedicesimi in Assistito e da 6 a 8 in Standard, secondo il tempo.

**Superare il punto 5 non basta.** Chi a `T + F` è al centro di una minaccia, con il dash in ricarica, deve ancora uscirne a piedi: `2(n − F) > r + 3`, dove `n` è il preavviso in tick e `r` il raggio, o il mezzo spessore. Nei dieci pattern `r` va da 10 a 12 u, quindi servono 13–15 u, cioè almeno **7–8 tick dopo `F`**, più il margine di D-M4-10. Tre pattern (`arc.orbit`, `radial.spiral`, `ring.pulse`) possono anche cambiare grandezza, da 0,75 a 1,25 volte: per loro servono da 6 a 10 tick.

| Dove il minimo che supera `F` non basta (passo di 4 tick) | Tick che restano dopo `F` |
|---|---|
| Standard a 112, 132 e 150 BPM | 4, 3 e 4 |
| Assistito a 150 BPM; a 120 BPM è al limite | 4; 7 |
| Intenso a 150 BPM, con 6 sedicesimi, cioè 0,6 s; a 144 BPM è al limite | 4; 7 |

Per avere anche 10 tick dopo `F` basta al massimo un sedicesimo in più: fino a 12 in Assistito e 9 in Standard, sotto il massimo di 16. È una condizione necessaria, non sufficiente: le minacce che si muovono e quelle composte possono chiedere di più.

Quindi **0,6 s non basta in nessun preset** ai pattern di oggi: in Intenso, con il passo di 4 tick, a grandezza normale servono almeno 75–76 tick, circa 0,63 s. A 150 BPM i sei pattern da 6 sedicesimi devono salire a 7.

**Alternative:** una volta per pattern (le ondate successive sfuggono); tutto il livello noto, come `escape_routes` (risponde a un'altra domanda: se esiste una strada per chi sa già tutto).

#### D-M4-09 — Griglia e passo di tempo

**Scelta:** ricerca all'indietro su una griglia, con un bit per stato, da scegliere fra 2 u e 4 u e fra 4 e 8 tick, **in due tempi**:
1. **M4.1, solo il costo:** un prototipo misura il tempo delle quattro combinazioni sulle scene salvate. Fa il lavoro vero, cioè due ricerche per ogni segno con tutti i livelli di ricarica, non un solo passaggio sul livello. Non è ancora controllato, quindi i suoi esiti «passa» o «non passa» non si usano e non si portano al titolare;
2. **fine di M4.2a, la scelta:** il validatore si confronta con i casi e con il riferimento fine di M4.2b.

| Griglia | Punti | Passo di 4 tick: 16 livelli di ricarica | Passo di 8 tick: 9 livelli |
|---|---|---|---|
| 2 u (come `escape_routes`) | 381 × 381 = 145.161 | 290 kB per istante | 163 kB |
| 4 u | 191 × 191 = 36.481 | 73 kB | 41 kB |

Conti geometrici, non misure. I 60 tick di ricarica non sono un multiplo di 8, e i 6 del dash non lo sono né di 4 né di 8: si arrotonda sempre in avanti. 8 u è esclusa: su una griglia centrata nell'origine non cade sul bordo, a ±380 u.

**Criterio di scelta, in quest'ordine:** zero scene accettate per errore rispetto al riferimento fine, entro la garanzia di D-M4-10; costo; meno perdite fuori garanzia e meno rifiuti sbagliati. **Riferimento:** ricerca a 0,5 u e 1 tick sulle scene piccole, con la stessa regola di D-M4-08 e scritta da chi non scrive il validatore (M4.2b). `escape_routes --verify` usa lo stesso passo, ma conosce tutto il livello.

**Se alla fine serve la griglia da 4 u,** si torna dal titolare prima di adottarla, con le larghezze di D-M4-10: la garanzia vale solo in passaggi più larghi.

**Direzione della ricerca:** §12.3 la descrive in avanti, da dove si trova il giocatore. All'indietro, dalla fine, una sola ricerca risponde per tutti i punti, che è ciò che chiede D-M4-01.

**Alternative:** 64 × 36 celle a 10–30 campioni al secondo, che la specifica ammette solo come prova di costo; tentativi a caso, veloci ma incapaci di dire qualcosa di «ogni punto»; il programma `escape_routes` così com'è, troppo lento.

**Rischio principale di M4:** `escape_routes` usa circa un minuto e 12 thread per livello; il budget della specifica è 4 ms in media per decisione. Nessuna misura dice ancora che ci si arrivi: per questo la prova viene per prima, e D-M4-12 prevede un'alternativa.

#### D-M4-10 — Movimento fra i campioni e margini

**Scelta:**
1. ogni spostamento si controlla su **tutto il tratto e tutto l'intervallo**, con `touchesPlayer` o con un limite che non sbaglia mai a favore;
2. le minacce si allargano di mezza diagonale di cella, `m`: 1,42 u sulla griglia da 2 u, 2,83 u su quella da 4 u. È quanto un punto qualsiasi può distare dal più vicino della griglia. Camminando con gli stessi comandi la distanza fra i due non cresce, nemmeno lungo il bordo;
3. **dash contro il bordo:** lì mezza diagonale non basta. Il dash si ferma al contatto, e due punti della stessa cella possono atterrare lontani: 2,0 u a 45°, fino a 96 u con un angolo radente (conto). Nel modello un dash vale solo se **tutta la cella** atterra entro `m` dallo stesso punto; altrimenti non è una mossa disponibile;
4. **muri** (solo nei test): si allargano anche loro di `m`, e una mossa che tocca un muro allargato non si usa;
5. **tempo:** le minacce si controllano a ogni tick, con la posizione vera, quindi non serve allargarle nel tempo. Si arrotonda sempre contro il giocatore: ricarica, atterraggio e `F` in avanti al passo della griglia. **Fra due istanti controllati qualcosa può sfuggire:** un dash dura 6 tick, può partire in un tick non controllato, scavalcare l'ultimo istante controllato e atterrare dove la minaccia nuova si è appena accesa. Per questo la garanzia ha anche un margine di tempo;
6. le mosse della griglia sono solo mosse che il gioco permette, anche con la tastiera;
7. per ogni candidato accettato si conserva almeno un percorso testimone, rigiocato tick per tick con `stepPlayer`;
8. **prima** e **dopo** usano le stesse regole e lo stesso margine.

**Che cosa si garantisce:** chi aveva un'uscita **non troppo stretta** continua ad averla. «Non troppo stretta» vuol dire che regge anche con le minacce allargate di `M`, con la ricarica più lunga di un passo e senza dash che arrivano a meno di `M` dal bordo. Nei test con i muri, anche i muri si allargano di `M` e non contano i dash che arrivano a meno di `M` da un muro. Infine deve reggere con un **margine di tempo**: ogni minaccia vale anche nei due passi prima e nei due dopo, in tutte le posizioni che occupa in quel tempo.

| Margine | Valore iniziale | Perché due volte |
|---|---|---|
| spazio, `M = 2m` | 2,83 u con la griglia da 2 u; 5,66 u con quella da 4 u | una per il punto, una per il percorso arrotondato alla griglia |
| tempo, 2 passi | 8 tick, 0,07 s, con il passo di 4; 16 tick, 0,13 s, con il passo di 8 | una per l'istante di partenza, una per i dash partiti fra due istanti |

Sono valori sperimentali, non dimostrati.

**In parole semplici:** il Seme è largo 6 u. In un corridoio dritto fra due minacce ferme la garanzia vale se il corridoio è largo almeno circa **11,7 u** con la griglia da 2 u, o **17,3 u** con quella da 4 u (conto: `6 + 4m`); fra minacce che si muovono serve più spazio, per il margine di tempo. E vale se per salvarsi non serve un tempismo più preciso di 0,07 o 0,13 s.

**È un limite vero alla regola di D-M4-01:** chi poteva salvarsi solo in un passaggio più stretto, solo con un tempismo più preciso, o solo con un dash che finisce contro il bordo o lo sfiora, non è coperto.

**Come si controlla, col riferimento fine:**
- «prima» si calcola con tutte queste restrizioni; «dopo» con le minacce vere e tutte le mosse. Su questi stati gli errori devono essere **zero**;
- le perdite fuori garanzia, cioè quelle che si vedono solo togliendo a «prima» le restrizioni, si contano a parte e si portano al titolare con i numeri di M4.2f;
- i due margini si fissano prima del confronto. Se gli errori non sono zero si correggono griglia, passo o mosse; nessun margine si alza senza dirlo al titolare.

**Alternativa scartata:** margini diversi, con le minacce vere «prima» e allargate «dopo». È più prudente, ma lungo il bordo di ogni minaccia già in campo segnalerebbe violazioni anche quando il segno nuovo non c'entra.

#### D-M4-11 — Composizione delle minacce

**Scelta:** si controlla sempre la scena intera: minacce accese, annunciate, già pianificate e del candidato, code comprese. Aggiungere un candidato obbliga a ricontrollare **tutti i segni dal suo primo in poi**, anche quelli di pattern già pianificati, perché il candidato cambia ciò che si sa in quel momento.

**Perché:** nei seed 1–3 in 14 passaggi su 16 due pattern si accavallano (D-M4-04). L'unica chiusura trovata anche col dash pronto, nel seed 102, nasce dalla coda di `crossfire.grid` sommata a `ring.pulse` ([appunti](m3/game.md) §3.5).

**Alternativa scartata:** certificare ogni pattern da solo. Non basta (AGENTS §3); può servire solo per scartare presto un candidato che fallisce già da solo.

#### D-M4-12 — Costo, anticipo e dove gira il calcolo

**Scelta:** il validatore lavora **a porzioni sul thread che già pianifica**, lo stesso del gioco, un po' a ogni tick. La specifica (§27.1) parla di tempo di un worker: è una differenza voluta per cominciare, da confermare con la misura. Il limite è in **operazioni contate, non in millisecondi**: stesso seed, stesso esito su ogni PC. Limite raggiunto = `unknown` = candidato rifiutato.

**Tempo di calcolo mentre si gioca.** Limite iniziale, sperimentale: **0,5 ms per tick**, scelta prudente contro i 4 ms di p95 per tick di §27.1. Una frase si pianifica almeno una sua durata prima di diventare fissa (D-M3-07, `shouldPlanPhrase`) e contiene due slot. Quindi, in media, ogni slot ha a disposizione la propria durata:

| Tempo musicale, 4/4 | Durata di uno slot | Calcolo disponibile per slot |
|---|---|---|
| 40 BPM | 1.440 tick | 720 ms |
| 150 BPM, il massimo dei livelli di oggi | 384 tick | 192 ms |
| 300 BPM | 192 tick | 96 ms |

Conti, non misure. Il tempo è **per tutto lo slot**: fino a 4 candidati (D-M4-13) più la scorta.

**Differenza dalla specifica, dichiarata:** §27.1 chiede in media 4 ms per decisione e al massimo 8. Qui una decisione può costarne molti di più, divisi su molti tick. Quei limiti restano al generatore; in M4.0 §27.1 riceve una riga a parte per il validatore, con 0,5 ms per tick e il totale per slot di questa tabella, da confermare con la misura.

**I due casi in cui il tempo manca:**
- **avvio:** le prime frasi si pianificano in blocco prima che la partita cominci, fuori dal limite per tick. Si misura l'attesa;
- **cambio di tempo musicale** (`requestTempoMap`, che oggi usano solo i test): i pattern non ancora fissi si rifanno tutti nello stesso tick, e il primo può diventare fisso subito, cioè con **zero tick** disponibili. Regola: uno slot rifatto uguale, nella stessa scena, conserva il suo certificato; gli altri si validano in ordine di scadenza; chi non fa in tempo diventa una pausa, registrata. Mai un pattern non validato. In M4.3 il ciclo che oggi rifà tutto in un tick diventa una coda a porzioni, ordinata per scadenza; lì si misura anche quante pause costa.

**Inoltre:**
- **Il margine di 200 ms (SEM-34)** resta com'è finché non c'è la misura; si ricalibra in M4.3.
- **Da misurare:** p50, p95, p99 e massimo per decisione e per tick, a 40, 150 e 300 BPM, dopo un cambio di tempo e con i pool pieni. In M4.1 col prototipo, per sapere se la strada è possibile; in M4.3 col validatore vero, ed è questa la misura che vale.
- **Se non basta:** prima la griglia da 4 u, poi meno candidati per slot, poi un worker separato. Il worker aggiunge uno scambio fra thread e si decide solo con i numeri. Si riduce il numero di candidati, mai il preavviso o la regola.

**Alternative:** worker subito (più complesso, senza sapere se serve); validare i livelli prima di giocarli (più semplice, ma M6 genera mentre si gioca).

#### D-M4-13 — Dal generatore al preset

**Scelta:**
1. il livello della scala entra nella configurazione e nella partita registrata, con i tre preset di D-M4-03;
2. il generatore costruisce i candidati come oggi, li ordina per punteggio e li fa validare in quell'ordine: vince il **primo accettato**;
3. dopo 4 candidati rifiutati (valore iniziale sperimentale) si passa alla scorta (D-M4-15), poi alla pausa;
4. le versioni gentili sono intervalli di parametri per preset nei dati, non codice. Oggi il catalogo rifiuta ogni campo che non conosce: in **M4.1** lo schema passa alla versione 2, con intervalli per preset e indicazione di scorta, e accetta `requires_dash` vero come semplice etichetta (D-M4-02).

**Prima di scrivere le varianti gentili:** si misura quanti dei dieci pattern passano a piedi con R di Standard, da soli e composti, con il preavviso di oggi e con quello allungato quanto serve. È la condizione di riapertura di D-M4-02. Programma, controlli e valore dei numeri sono in §5.2.

**Ricerca automatica dei parametri** (cricchetto, S-M3-19): si usa solo se i valori scelti a mano non bastano. I vincoli vengono prima del voto, e il risultato si rimisura su seed mai usati nella ricerca.

#### D-M4-14 — Runtime safety guard

**Scelta:** subito prima di ogni segno, un controllo breve: epoch e revisione giuste, capacità, scena identica a quella certificata (impronta delle minacce), segno non in ritardo. Dopo il segno, si controlla che sia stato davvero mostrato.

| Momento | Cosa succede se qualcosa non torna |
|---|---|
| Prima del segno | il pattern si toglie e si passa a D-M4-07 |
| Dopo il segno, solo per guasto tecnico | la minaccia si dissolve, non ferisce più e si registra `SafetyIntervention` |
| Nessuna continuazione certificata | nessuna minaccia nuova |

**Il segno è stato mostrato?** (§12.5) Per ogni minaccia si registra il tick della prima immagine che la contiene. È una stima: dice che l'immagine è stata disegnata, non che il giocatore l'ha vista.
- fino a 2 tick di ritardo: è già compreso nella regola (D-M4-08);
- da 3 a 15 tick: la partita continua, il ritardo si registra e si conta nel rapporto. R si è accorciato di altrettanto, fino a un quarto in Intenso: limite dichiarato, e in M5 la soglia potrà dipendere dal preset. Questi ritardi stanno solo nel rapporto e non cambiano gli hash della rilettura;
- da 16 tick in su, la soglia che oggi fa già scattare la sospensione tecnica: è un guasto, la minaccia si dissolve.

Le soglie sono sperimentali. Il ritardo vero dello schermo non è misurato e resta a M5 (SEM-20), come il modo di riprendere dopo una sospensione (SEM-52). Un intervento dovuto alle immagini entra nella partita registrata come decisione, e la rilettura lo ripete senza ricalcolarlo. Senza finestra il segno vale come mostrato al suo tick.

Il guard non rifà la ricerca sulla griglia: confronta un'impronta, quindi il suo lavoro è limitato. Dopo un intervento la partita non è più confrontabile come Pure Seed (§12.5). L'aspetto della dissolvenza lo disegna Claude e si prova su immagini e video.

#### D-M4-15 — Scorta di pattern semplici

**Scelta:** la scorta usa le famiglie di oggi, con parametri ridotti, e copre i cinque ruoli di §14.5:

| Ruolo (§14.5) | Proposta |
|---|---|
| Neutral sustain | nessuna minaccia: l'ultima scelta di D-M4-07 |
| Safe pulse | `radial.*` leggero |
| Recovery corridor | `nodal.*` |
| Low-density transition | `crossfire.*` con poche minacce |
| Resolution pattern | una figura aperta e a bassa pressione, `radial.*` rado o `nodal.*`. Non `ring.*`: è la famiglia peggiore a piedi (D-M4-02) |

**Gli accenti.** Oggi ogni famiglia segue un solo ruolo musicale (`kLeadRole`) e quel ruolo può tacere: la Trama, che guida `crossfire.*`, è muta nelle frasi 0, 4 e 7; il Pulso, che guida `radial.*` e `ring.*`, in alcuni seed è muto nella frase 8 (`level_form_m3.cpp`, frasi contate da 0). Un pattern di scorta deve quindi potersi agganciare a un altro ruolo. Che quel ruolo suoni non basta: il Corpo attacca un quarto dopo nelle frasi 3 e 7, e il Pulso è spostato nella frase 4. L'ordine è:
1. il ruolo del pattern sostituito, se suona in quello slot: sono gli stessi accenti di D-M4-07;
2. gli altri ruoli, secondo un **ordine musicale per ciascun ruolo di scorta**, che evita quelli ritardati o spostati per i pattern pulsati. Lo scrive Gemini entro M4.1;
3. se nessuno ha accenti regolari, la griglia regolare di battuta e quarto, che l'emettitore usa già quando non trova un accento (`beginWave`);
4. la pausa, se nello slot non suona nessun ruolo.

Il contratto entra in M4.1.

Una sola scorta, per lo stile provvisorio di M3: quelle per archetipo arrivano in M7. La scelta del ruolo dalla musica e gli accenti li propone Gemini. I numeri dei parametri si fissano dopo la prima misura (D-M4-13).

#### D-M4-16 — D-AO-04: scenari, clip e risultati

| Voce | Scelta iniziale |
|---|---|
| Scenario | file JSON versionato `.cymtest`: seed o elenco di minacce, livello, comandi, tick finale, esito atteso. Campi sconosciuti rifiutati |
| Step e run-until | solo senza finestra e senza audio dal vivo |
| Clip | rifatta **dalla partita registrata**, non catturata mentre si gioca: da 3 s prima a 2 s dopo l'evento |
| Eventi che fanno una clip | intervento tecnico, colpo, uso della scorta, dash, in quest'ordine di precedenza |
| Frequenza | al massimo 8 clip per partita; eventi a meno di 5 s stanno nella stessa clip. Quelli esclusi si elencano nel manifest |
| Quota | 256 MB per clip. Oltre, la clip si ferma e si dichiara incompleta |
| Buchi | elencati nel manifest con inizio, fine e motivo; mai riempiti |
| Replay e overflow | una partita non rileggibile non produce clip; coda piena = errore dichiarato |
| Maschere di collisione (SEM-15) | **no.** Al loro posto, le zone trovate dal validatore come dati e disegnate nella vista debug |
| Risultato di valutazione | solo il rapporto del validatore in M4; lo schema per i critici si decide in M7, dove si usa |
| Episodi di sviluppo | rinviati a M8 |

**Semplificazione, da registrare in M4.0:** il [documento del controllo agente](agent_control_observability.md) §7 prevede per M4 un buffer circolare durante il gioco. Qui non c'è: la partita registrata basta a rifare le stesse immagini e lo stesso audio calcolati dal gioco, senza toccare il gioco mentre si gioca. **Cosa si perde:** ciò che lo schermo ha mostrato davvero, con ritardi e immagini saltate. Torna in M5 con SEM-20.

Secondi, frequenza e quota sono valori iniziali, non misurati. Per confronto: 5 s di audio stereo a 48 kHz in virgola mobile a 32 bit occupano 1,92 MB (conto); quanto occupino le immagini non è misurato.

#### D-M4-17 — Metriche e spiegazioni

- **`FairnessMetrics`** (§12.6): area minima e media con un'uscita, larghezza minima del passaggio, tempo minimo di reazione, quota di stati che escono solo col dash, numero minimo di uscite separate. Il rischio inevitabile vale zero solo per un esito `accepted`; per `unknown` è assente, non zero.
- **Spiegazione di un rifiuto:** regola violata, tick del segno, punto peggiore, quota di stati persi, minacce coinvolte.
- **`min_safe_area`** (SEM-43) diventa una misura del validatore sulla scena, non un campo scritto a mano nei pattern.
- Le metriche descrivono e aiutano a scegliere fra candidati già accettati. Non fanno passare un rifiutato.

#### D-M4-18 — Versioni e partite registrate

**Scelta, prima di toccare generatore o pianificatore musicale:**
1. la partita registrata porta versione del pianificatore musicale, del validatore e livello di difficoltà. Alla rilettura una versione diversa o un campo sconosciuto fanno rifiutare la partita, con il motivo (SEM-55);
2. le minacce dei casi di §4.1 si salvano come scenari con il programma di oggi: dopo, gli stessi seed daranno livelli diversi;
3. le partite di M3 si rileggono con la build di M3 (`e659a9b`). Nella build nuova sono rifiutate col motivo, e una partita vera di M3 diventa il caso di prova del rifiuto. Il test `game_folder_names` (`tests/check_game_folder_names.cmake`), che oggi rilegge la partita del seed 100, passa a una partita nuova;
4. si chiudono i tre punti di SEM-62.

**Alternativa scartata:** tenere nel gioco anche il generatore di M3 per rileggere le vecchie partite: due generatori da mantenere per otto partite di prova.

## 3. Esito proposto per le 27 voci M4 di `deferred_decisions.md`

`deferred_decisions.md` non è ancora modificato: questi esiti vi entrano in M4.0, dopo l'approvazione.

### 3.1 Dinamiche del giocatore, una per una (promemoria del titolare, 2026-12-09)

| ID | Oggi | Esito proposto | Motivo |
|---|---|---|---|
| SEM-01 | I muri non si attraversano col dash | **cambiata** (D-M4-05) | si attraverseranno solo i muri segnati; si costruisce in M5 con i muri nei livelli. In M4 il gioco non cambia |
| SEM-02 | Dash mai obbligatorio | **cambiata** (D-M4-01, D-M4-02) | può servire solo sopra Standard; l'uscita vale da ogni punto e anche in ricarica |
| SEM-03 | Da fermo, dash nell'ultima direzione; nessun segno | **rinviata a M5** | un segno sul Seme riguarda la leggibilità, non il validatore, che considera ogni direzione |
| SEM-04 | Pressione persa durante la ricarica | **rinviata a M5** | è sensazione di gioco, da provare con i suoni del dash (SEM-54). Cambia quando parte il dash: servirà rifare le regressioni del validatore |
| SEM-05 | Solo pressione breve a distanza fissa | **rinviata a M5** | anteprima, distanza variabile e mouse richiedono la revisione di `PlayerProfile_v1`. Validare ora un dash che cambierà sarebbe lavoro perso |
| SEM-06 | Nessun aiuto all'atterraggio | **rinviata a M5** | sposterebbe il punto d'arrivo; senza aiuto il validatore è più severo, non meno |
| SEM-07 | Nessuna inerzia | **confermata per M4, rinviata a M7** | il movimento per archetipo ha senso quando ci sono gli archetipi. Con l'inerzia il validatore avrà bisogno anche della velocità nello stato |

### 3.2 Le altre venti

| ID | Tema | Esito proposto | Motivo |
|---|---|---|---|
| SEM-08 | Muri che compaiono o si muovono | **rinviata a M7** | i muri fissi entrano nei livelli da M5; quelli mobili dopo, con gli archetipi |
| SEM-09 | Pattern che seguono il giocatore | **rinviata a M5** (D-M4-04) | dipendono da dove si trova il giocatore: l'esito non varrebbe più per tutti i punti con una sola scena |
| SEM-10 | `FractureBurst`, `DriftField`, `PolymetricOverlay` | **rinviata a M7** (D-M4-04) | servono a distinguere gli archetipi |
| SEM-11 | Inversione e altre trasformazioni | **rinviata a M5** | sono contenuti nuovi, esclusi da D-M4-04 |
| SEM-12 | Preavviso minimo 0,6 s, massimo 16 sedicesimi | **cambiata** (D-M4-03, D-M4-08) | 0,6 s resta il minimo tecnico, ma non basta ai pattern di oggi in nessun preset: in Intenso servono almeno circa 0,63 s. Il preavviso che serve davvero lo decidono R del livello e la grandezza della minaccia. Il massimo resta: a tempi musicali molto alti non basta per Assistito (D-M4-03). Valori finali in M5 |
| SEM-13 | Segno «nodo sicuro» non usato | **rinviata a M5** | il validatore potrà dimostrare un punto sicuro, ma il segno si confonde con la sabbia e va prima ridisegnato, con SEM-21 |
| SEM-14 | 256 dischi e 64 forme estese insieme | **confermata** | D-M4-04 non aggiunge minacce. M4 misura il costo del validatore con i pool pieni |
| SEM-15 | Nessuna maschera di collisione | **confermata** (D-M4-16) | bastano i dati del validatore e la vista debug; un'immagine non fa da prova di sicurezza |
| SEM-29 | Solo griglia dei sedicesimi | **rinviata a M6** | terzine e poliritmi vanno con la forma aperta e i metri nuovi (SEM-36) |
| SEM-30 | Ricarica dalla partenza; invulnerabile contro un muro per 6 tick | **confermata** | il modello le usa come sono nel gioco. L'effetto contro i muri si riprova in M5, quando ci saranno |
| SEM-33 | Un pattern per slot | **confermata per M4, rinviata a M5** (D-M4-04) | il validatore si prova comunque su due pattern insieme |
| SEM-34 | 40–300 BPM e margine di 200 ms | **cambiata** (D-M4-12) | i limiti di tempo restano; il margine si ricalibra in M4.3 col costo misurato. Il valore nuovo si scrive lì |
| SEM-40 | Nessun muro nei livelli | **confermata per M4, rinviata a M5** (D-M4-05) | tolgono spazio di fuga; prima i livelli devono rispettare la regola senza |
| SEM-43 | `min_safe_area` fuori dallo schema | **cambiata** (D-M4-17) | diventa una misura del validatore, non un campo dei pattern |
| SEM-44 | Centro sempre libero in `NodalCorridor` | **confermata per M4, rinviata a M5** | si decide con il motivo per avvicinarsi (SEM-61) |
| SEM-45 | Barre lungo il bordo | **confermata per M4, rinviata a M5** | come SEM-44 |
| SEM-55 | La partita non dice la versione del pianificatore musicale | **cambiata** (D-M4-18) | si fa in M4.1, prima di toccare generatore e pianificatore |
| SEM-57 | Una sola difficoltà | **cambiata** (D-M4-03) | regola per 11 livelli, tre preset in M4; valori in M5, salita in M6 |
| SEM-60 | I livelli li prova solo una persona | **cambiata** (D-M4-06) | prova breve a inizio M4; il resto solo se passa |
| SEM-62 | Tre punti della revisione finale di M3 | **cambiata** (D-M4-18) | si correggono in M4.1, prima di toccare il pianificatore |

**Conteggio: 27 voci su 27.**

| Esito | Quante | Voci SEM |
|---|---|---|
| cambiata | 9 | 01, 02, 12, 34, 43, 55, 57, 60, 62 |
| confermata | 3 | 14, 15, 30 |
| confermata per M4, poi rinviata | 5 | 07, 33, 40, 44, 45 |
| rinviata | 10 | 03, 04, 05, 06, 08, 09, 10, 11, 13, 29 |

### 3.3 Semplificazioni nuove di M4

Entrano in `deferred_decisions.md` in M4.0 (AGENTS §1.2), con un numero nuovo:

| Oggi, in M4 | Da riaprire | Quando |
|---|---|---|
| Clip solo dalla partita registrata (D-M4-16) | cattura durante il gioco, con SEM-20 | M5 |
| Ritardo del segno solo stimato e con soglie provvisorie (D-M4-14) | soglie dal ritardo misurato, con SEM-20 e SEM-52 | M5 |
| Passaggi più stretti e tempismi più precisi dei margini non coperti dalla garanzia (D-M4-10) | griglia o passo più fini, margini più piccoli, secondo quante perdite si contano | M5 |

## 4. Casi di prova

### 4.1 Scene vere, con risposta già misurata

Si salvano come scenari con il programma di oggi, prima di cambiare il generatore (D-M4-18).

| Caso | Cosa si sa già | Cosa deve dire il validatore |
|---|---|---|
| Seed 100, tick 4040–4580 | quattro anelli, uno ogni 0,8 s. A piedi è perso fino al 91 % dei posti liberi; col dash pronto nessuno; col dash appena usato al massimo il 14 % ([appunti](m3/game.md) §3.5) | rifiutata in Assistito e Standard. In Intenso lo decide la regola: **esito non ancora noto** |
| Seed 102, tick 1600–1680 | ai tick 1618–1621 una zona di circa 8 × 6 u è chiusa anche col dash pronto: 0,007 % dei posti | quella zona va trovata. Se il segno che la chiude viola la regola lo dirà il validatore: **esito non ancora noto**, perché la misura vecchia conosceva tutto il livello |
| Le C della prova D-M3-10, seed 1, 2 e 3 | a piedi è perso fino al 58,6, 83,4 e 77,8 % ([prova](research/experiments/m3_5_playtest/README.md) §4); col dash pronto mai | rifiutate in Assistito e Standard |
| Barre e gabbie, seed 1–3 | 29 ondate `nodal.*` su 34 tolgono al massimo l'1 % dei posti a piedi (D-M4-05) | con il preavviso allungato, buona parte dovrebbe passare anche a piedi: **previsione, non misura** |

**Confronto con `escape_routes` (NT-36).** Le due domande sono diverse: il programma conosce tutto il livello, il validatore solo ciò che è annunciato. Si confrontano quindi sulla **stessa domanda**: date le stesse minacce, quali posti hanno un'uscita. Ogni differenza oltre i margini di D-M4-10 si spiega o è un difetto. `escape_routes` non fa da giudice: davanti a una differenza decide il riferimento a 0,5 u e 1 tick.

### 4.2 Casi casuali con risposta nota (S-M3-19)

| Tipo | Come si costruisce | Risposta nota perché |
|---|---|---|
| Disco attorno al giocatore, a piedi | raggio `r`, si accende `n` tick dopo il segno, lontano dai bordi | **uscita:** dal centro si esce solo se `2n > r + 3`; al contatto esatto è colpo. **Regola a piedi:** la scena è accettata solo se `2(n − F) > r + 3` |
| Lo stesso, col dash | come sopra, acceso per `D` tick, dash pronto dopo `c` tick | in quest'ordine: con `c > n` vale la riga a piedi, `2n > r + 3`; con `c ≤ n` e `D ≤ 6` si passa con qualunque `r`, partendo al tick `n`; con `c ≤ n` e `D > 6` si esce solo se `2n + 96 + 84 × ⌊(n − c) / 60⌋ > r + 3`. Ogni dash in più, fatto prima, vale 84 u: 96 meno i 12 che si sarebbero camminati |
| Arena coperta | tutta coperta per 6 tick esatti, una o due volte | si passa solo partendo col dash nel primo tick; la seconda volta solo se comincia almeno 60 tick dopo la prima. Con 7 tick non si passa |
| Strada garantita | prima un percorso fatto con `stepPlayer`, poi minacce casuali che non lo toccano mai | quel percorso esiste. **Dimostra un solo punto di partenza**, non la regola intera |
| Strada chiusa | una scena con uscita, più una minaccia che copre tutto il raggiungibile | nessuna uscita da quei punti |
| Trasformazioni | specchio, rotazione di 90°, spostamento nel tempo di un multiplo del passo | la risposta non cambia |
| R più grande | la stessa scena con un R maggiore | un rifiutato non può diventare accettato |
| Minaccia in più, ricerca dell'uscita | una minaccia aggiunta a un insieme fisso | un'uscita non può comparire |
| Minaccia in più, regola | aggiunta con il segno **insieme o dopo** quello violato | il rifiuto resta. Con il segno **prima** può sparire: il posto era già perso, e il segno nuovo non toglie più niente |

Si provano valori sopra e sotto ogni soglia, a distanza maggiore del margine di D-M4-10. Dentro il margine la ricerca dell'uscita può solo sbagliare dicendo «non si esce». **Chi scrive questi casi non scrive il validatore.**

A questi si aggiungono le regressioni minime di §12.3: minaccia che attraversa una cella fra due campioni; diagonale che taglia un angolo; due dash prima della ricarica; pattern validi da soli ma non insieme; pezzo valido senza uscita alla fine; scena scaduta. Si aggiunge la scena di `DIF-M40-11`: un dash che scavalca l'ultimo istante controllato. Il riferimento deve vederla come perdita fuori garanzia, non come errore. E i muri: fermi, solidi, sulle scene costruite (D-M4-05).

### 4.3 Seed

| Seed | Uso |
|---|---|
| 1, 2, 3 | solo per rileggere la prova D-M3-10 e salvarne le scene |
| 4, 5, 6 | **mai**: tenuti per un'eventuale ripetizione della prova |
| 100–199 | sviluppo, tarature, regressioni; 100–109 per la prova breve del giocatore simulato |
| 200–299 | controllo del giocatore simulato: non si usano per tararlo |
| 1000–1999 | il batch di 1.000 seed, per ognuno dei tre preset |
| 2000–2099 | **riservati** alla chiusura: si aprono una volta sola, a codice fermo |

I casi casuali di §4.2 usano un flusso proprio, separato da quello dei livelli. Se un seed riservato trova un difetto, lo si corregge e il controllo si ripete su altri cento seed mai usati.

## 5. Sotto-fasi, dipendenze e ruoli

### 5.1 Sotto-fasi

| Sotto-fase | Contenuto | Dipende da | Scrive | Rivede |
|---|---|---|---|---|
| **M4.0** Ingresso | ADR-0012 con D-M4-01..18; specifica (§27.1 compresa), DESIGN §6.2.1, AGENTS §5 e §6.3, [`ci.md`](ci.md) §1.2, [controllo agente](agent_control_observability.md) §7, `deferred_decisions.md` con §3.3; esiti di S-M3-19 e S-M3-21 in ADR-0011 §6 | approvazione | Claude | Gemini |
| **M4.1** Contratti e prova di costo | interfacce del validatore e degli scenari; salvataggio delle scene di §4.1; versioni nelle partite (SEM-55); SEM-62; schema 2 del catalogo e scelta del ruolo musicale nell'emettitore (D-M4-13, D-M4-15); costo delle griglie con un prototipo (D-M4-09, D-M4-12). L'ordine musicale dei ruoli lo scrive Gemini | M4.0 | Claude | Gemini |
| **M4.2a** Validatore | D-M4-08..11, D-M4-17; un programma che lo usa fuori dal gioco; scelta della griglia, a casi di M4.2b pronti | M4.1; per finire, M4.2b | Claude | Gemini |
| **M4.2b** Casi con risposta nota e riferimento fine | §4.2, ricerca a 0,5 u, confronto con `escape_routes` | M4.1 | Gemini | Claude |
| **M4.2c** Giocatore simulato, prova breve | D-M4-06 punto 1 | M4.0 | Gemini | Claude |
| **M4.2d** Varianti gentili e scorta musicale | dati dei tre preset, D-M4-15; livello minimo di ogni pattern misurato (D-M4-04) | M4.2f e risposta del titolare sui numeri | Gemini | Claude |
| **M4.2e** Scenari, step, clip | D-M4-16, AC-AO-04 | M4.1 | Claude | Gemini |
| **M4.2f** Quanti pattern passano oggi | i dieci pattern, da soli e composti, a piedi e col dash, con i tre R, **due volte**: preavviso di oggi e preavviso allungato quanto serve (§5.2); numeri al titolare (D-M4-02) | M4.2a e M4.2b chiuse | Claude | Gemini |
| **M4.3** Integrazione | validatore nel generatore, preset, guard, fallback; margine ricalibrato | M4.2d | Claude | Gemini |
| **M4.4** Batch e confronti | 1.000 seed per preset; giocatore simulato, punti 2 e 3 di D-M4-06, solo se ha passato la prova | M4.3, M4.2c, M4.2e | Gemini | Claude |
| **M4.5** Chiusura | dossier, seed riservati, revisione finale, verifiche di §6 | M4.4 | Claude | Gemini le parti di Claude, Claude quelle di Gemini; poi una sessione nuova, che in M4 non ha scritto niente, rivede l'insieme (AGENTS §5.1.1) |

Le lettere non indicano l'ordine: lo dice la colonna «Dipende da».

- **Percorso critico:** M4.0 → M4.1 → M4.2a e M4.2b insieme → M4.2f → M4.2d → M4.3 → M4.4 → M4.5. M4.2c e M4.2e stanno fuori: servono solo a M4.4.
- **Punti di controllo col titolare:** dopo M4.1, se il costo non ci sta; alla fine di M4.2a, se serve la griglia da 4 u; dopo M4.2f, sempre, con i numeri su Standard. M4.2d non comincia prima della risposta.
- **Regola di AGENTS §5.4:** chi scrive il validatore non scrive i casi che lo giudicano. Claude rivede i casi di Gemini, ma un caso non si cambia perché il validatore lo sbaglia: serve la prova che la risposta nota era sbagliata.
- **Mai più di un lavoro aperto per persona,** salvo una terza cartella quando serve davvero. L'ordine proposto:
  - **Claude:** M4.1, M4.2a, M4.2f, M4.2e, M4.3. Se i casi di Gemini non sono pronti, o mentre si aspetta la risposta su Standard, si anticipa M4.2e;
  - **Gemini:** M4.2c mentre Claude fa M4.1, poi M4.2b, M4.2d, M4.4. Quando M4.1 è chiusa, M4.2b ha la precedenza su ciò che resta di M4.2c.

### 5.2 Con quale programma si misurano i pattern

**Scelta:** la misura dei pattern (M4.2f) viene **dopo** il validatore e i suoi casi, e usa quel validatore fuori dal gioco. Lo stesso programma misura il livello minimo delle varianti in M4.2d.

**Motivo:**
- il validatore e i casi servono qualunque sia il risultato, perché la regola a piedi e quella col dash ci vogliono entrambe. Solo le varianti, i preset e l'integrazione dipendono dai numeri, e vengono dopo;
- quei numeri possono riaprire una decisione del titolare: devono venire da uno strumento già controllato;
- uno strumento solo evita di rifare la misura e di spiegare le differenze fra due programmi.

**Alternativa scartata:** un prototipo della regola in M4.1, controllato su alcuni casi. Darebbe i numeri prima, ma controllati meno, e andrebbero rifatti col validatore vero. `escape_routes` non è adatto: conosce tutto il livello.

**Prezzo:** i numeri su Standard arrivano più tardi, dopo M4.2a e M4.2b.

**Ogni pattern si misura due volte:**
1. **com'è oggi;**
2. **con il solo preavviso allungato**, un sedicesimo alla volta: si parte dal minimo che supera `F` del preset, in tick interi, e ci si ferma al primo con cui il pattern passa, oppure a 16. Tutto il resto non cambia.

Si fa prima da soli, poi composti partendo dai preavvisi trovati da soli. Nei composti un preavviso più lungo può anche peggiorare, perché il segno si accavalla con altri: per questo si provano tutti i valori e non solo il più lungo.

Altrimenti i numeri direbbero poco: il solo preavviso corto rifiuta tutti i pattern in Assistito e 48 coppie pattern-tempo su 70 in Standard. E fermarsi al minimo che supera `F` lascerebbe in più casi 3 o 4 tick per uscire, quando ne servono almeno 7–8: sembrerebbero uscite perse (D-M4-08).

| Si riporta a parte | A cosa serve |
|---|---|
| rifiuti per preavviso corto: oggi no, ma passa con un preavviso entro 16 | lavoro per le varianti di M4.2d. Non riaprono niente |
| preavviso minimo con cui ogni pattern passa, per preset e tempo | dato di partenza per le varianti |
| rifiuti per uscita persa: non passa con nessun preavviso entro 16 | **solo questi** possono riaprire D-M4-02. Accanto si scrivono i tick rimasti dopo `F` a 16 sedicesimi |
| segni presenti insieme, prima e dopo l'allungamento: media e massimo | dice se la scena si riempie di segni |
| pause per livello, prima e dopo | dice se Standard resta vuoto. Conta il numero dopo l'allungamento |

**Controlli da superare prima di M4.2f:**

| Cosa | Chi lo scrive | Soglia |
|---|---|---|
| Casi con risposta nota e regressioni minime (§4.2) | Gemini | nessun errore |
| Riferimento a 0,5 u e 1 tick sulle scene piccole | Gemini | zero scene accettate per errore, entro la garanzia di D-M4-10; le perdite fuori garanzia e i rifiuti sbagliati si contano a parte |
| Scene di §4.1 con risposta nota, stessa domanda di `escape_routes` | Gemini | ogni differenza oltre il margine è spiegata |

**Quanto valgono i numeri portati al titolare:**
- bastano per decidere se riaprire D-M4-02, ma valgono per il modello dichiarato, per i seed 100–199 e per i tre R sperimentali. Non dicono se una persona ce la fa o si diverte;
- il validatore può rifiutare scene buone per via del margine. Accanto a «quanti passano» si scrive quindi quanti rifiuti il riferimento fine giudica sbagliati e quante perdite restano fuori dalla garanzia (D-M4-10), su un campione scelto prima di vedere i risultati;
- superare i casi non dimostra che il validatore sia senza errori. Se dopo M4.2f cambiano la griglia, il margine o la regola, la misura si ripete.

### 5.3 File condivisi

| File | Owner |
|---|---|
| `CMakeLists.txt` della radice | Claude |
| `tests/CMakeLists.txt` e i `CMakeLists.txt` dei moduli | **nessun owner unico:** ognuno aggiunge solo i propri file, come in M3; i conflitti li risolve la torre di controllo. È un'eccezione ad AGENTS §6.3, che in M4.0 la riporta |
| `engine/generation/*` (catalogo, emettitore e generatore compresi), `engine/session/*`, `engine/replay/*`, `apps/cymatica_game/*` | Claude |
| `engine/core/*`, `engine/gameplay/*`, `engine/graphics/*`, `engine/cacp/*` | Claude |
| `engine/fairness/` (modulo nuovo, dipende da `core` e `gameplay`) | Claude |
| `data/patterns/` | Claude in M4.1, solo per passare i dieci file allo schema 2 senza cambiarne i valori; poi Gemini |
| `engine/audio/` | Gemini. I punti di SEM-62 e SEM-55 che lo toccano li fa Claude in M4.1, prima che Gemini ci lavori |
| `tools/simulated_player/`, casi casuali e riferimento fine | Gemini |
| `docs/progress.md` | torre di controllo, sul checkout principale |

Il generatore oggi non dipende da `gameplay` e deve restare così: riceve il controllo da fuori, attraverso un'interfaccia. Gli appunti stanno in `docs/m4/<lavoro>.md`.

### 5.4 Cartelle

Le cartelle hanno ancora i nomi delle piste di M3, ma dal 2026-12-16 la regola è una cartella per sviluppatore. Proposta:

| Oggi | Nome nuovo | Uso |
|---|---|---|
| `cymatica-wt\m3-core` | `cymatica-wt\claude` | lavori di Claude |
| `cymatica-wt\m3-music` | `cymatica-wt\gemini` | lavori di Gemini |
| `cymatica-wt\m3-visual` | `cymatica-wt\terza` | vuota di lavoro; solo se serve una terza cartella |

I nomi non cambieranno a ogni milestone. Si rinomina con `git worktree move`, a cartelle ferme e senza sessioni aperte. Le cartelle `build/` vanno rifatte, perché CMake ci scrive i percorsi completi. `artifacts/plays/` e gli altri file non versionati si spostano con la cartella: **prima si controlla che ci siano tutti, poi si lavora**. Lo fa il titolare, o un agente con la sua autorizzazione.

I branch: `m4/contratti`, `m4/validatore`, `m4/casi`, `m4/giocatore-simulato`, `m4/varianti`, `m4/scenari`, `m4/integrazione`, `m4/batch`, `m4/chiusura`.

## 6. Verifiche

### 6.1 A ogni PR
- La CI normale di GitHub, verde, e la revisione incrociata OK.
- Dopo il merge, su `main`: build Release da zero con tutti i test, `[gpu]` compresi (AGENTS §6.3). Debug locale solo se l'albero è diverso da quello provato dalla CI.

### 6.2 Alla chiusura
**Regola del titolare, 2027-01-01:** il giro completo si fa **sul PC**, senza aspettare la CI completa di GitHub. Quella gira di notte; **se fallisce è un difetto da correggere**. Motivo: aggiunge solo i test lunghi in Debug, già eseguiti sul PC. In M4.0 la regola entra in AGENTS §5 e §6.3 e in [`ci.md`](ci.md) §1.2, che oggi chiede ancora l'avvio manuale della CI completa prima di chiudere una fase.

| # | Verifica |
|---|---|
| 1 | Release e Debug da zero, headless, zero avvisi |
| 2 | `gpu`, `device`, `perf` e avvio con finestra |
| 3 | Criteri A-1..A-10 (§1.2), ognuno con commit, comando, numeri e dove sta la prova |
| 4 | Batch: 1.000 seed per preset, poi i 100 riservati una volta sola |
| 5 | Zero violazioni sui livelli accettati, entro la garanzia di D-M4-10, ricontrollati dal riferimento fine su un campione dichiarato prima. Le perdite fuori garanzia si contano e si dichiarano |
| 6 | Ascolto e visione di scorta e dissolvenza (AGENTS §5.4) |
| 7 | Il titolare gioca almeno un livello per preset: informativo, non un criterio di §32. I tempi R restano sperimentali |
| 8 | Esito di ogni voce destinata a M4 e di ogni suggerimento con questa scadenza |
| 9 | Revisione finale indipendente, OK con zero difetti (AGENTS §5.1.1) |

## 7. Rischi e limiti

### 7.1 Rischi

| Rischio | Segnale | Risposta |
|---|---|---|
| Il validatore costa troppo | prototipo di M4.1, poi misura vera in M4.3 | griglia da 4 u, meno candidati, worker (D-M4-12). Mai una regola più debole |
| Standard a piedi povero o pieno di pause | rifiuti per uscita persa in M4.2f, con ogni preavviso entro 16 sedicesimi; pause per livello | numeri al titolare e D-M4-02 si riapre |
| I numeri su Standard arrivano tardi | M4.2a o M4.2b in ritardo | M4.2b ha la precedenza per Gemini; intanto Claude fa M4.2e. Non si misura con uno strumento non controllato |
| In Assistito e Standard i preavvisi lunghi si accavallano e la scena si riempie | segni presenti insieme, contati in M4.2f | pattern più radi; se non basta, numeri al titolare |
| Il validatore rifiuta scene buone | confronto col riferimento fine; giocatore senza limiti che esce da un punto dato per chiuso | si corregge il margine o la griglia, non la regola |
| Il validatore accetta scene cattive | casi con risposta nota; riferimento fine | blocca la chiusura |
| Troppe perdite fuori dalla garanzia: passaggi stretti, tempismi precisi, vicino al bordo | conteggio a parte col riferimento fine | griglia più fine o più direzioni; i numeri vanno al titolare con quelli di M4.2f |
| Un cambio di tempo musicale produce molte pause | misura in M4.3 | certificati conservati, poi worker; mai un pattern non validato |
| Livelli tutti simili, perché passano sempre gli stessi pattern | famiglie e aperture per livello, confrontate con M3 | si registra per SEM-48; nessuna regola più debole |
| Si tara il gioco sul giocatore simulato | decisioni motivate solo dai suoi numeri | vietato da D-M4-06; seed di controllo separati |
| Le partite di M3 non si rileggono più nella build nuova | previsto (D-M4-18) | scene salvate prima; build di M3 per rileggerle |
| Rinominando le cartelle si perdono file non versionati | elenco prima e dopo | si controlla prima di lavorare |

### 7.2 Cosa M4 non farà
- Muri nei livelli, muri attraversabili, pattern che seguono il giocatore, famiglie nuove, due pattern nello stesso slot.
- Cambi al movimento o al dash: `PlayerProfile_v1` resta com'è.
- Difficoltà che cambia durante la partita (M6) e livelli della scala diversi dai tre preset.
- Valori `validated`: R, preset e parametri restano sperimentali fino a M5.
- Dire che un livello è divertente, leggibile o superabile da una persona.
- Suoni, effetti e materiali nuovi, salvo la dissolvenza di D-M4-14.
- Dipendenze nuove, reti addestrate, build Linux.
