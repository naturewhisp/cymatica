# M4 — Proposta d'ingresso: fairness validator e headless simulation

- **Data:** 2027-01-01. **Stato:** **in lavorazione**. Le decisioni del titolare si registrano qui una alla volta (§2.1). M4 non è autorizzata: comincia quando il titolare approva la proposta completa.
- **Autore:** Claude. **Revisore:** Gemini (AGENTS §6.2), a proposta completa.
- **Regola sui numeri:** ogni numero ha una misura o una fonte. Ciò che non è misurato è dichiarato. I valori iniziali sono sperimentali, non `validated`.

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

**Condizione di riapertura:** all'inizio di M4 si misura quanti pattern restano validi a piedi. Se Standard risulta povero o pieno di pause, si torna dal titolare con i numeri prima di andare avanti.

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
- livelli 0 e 1, 2,00 e 1,68 s: il preavviso massimo è di 16 sedicesimi, cioè 1,6 s a 150 BPM. A quel tempo la regola non si può rispettare per una minaccia che colpisce appena si accende.

**Divisione fra le milestone:**

| M4 | M5 | M6 |
|---|---|---|
| la regola nel validatore, con il livello come parametro; il generatore sui tre preset; il livello scritto nella partita e controllato alla rilettura (con SEM-55) | tempi provati con persone; posizione dei preset; livelli 0–3, 9 e 10 | quanto in fretta la difficoltà può salire |

**Alternative scartate:**
- *solo tre tempi fissi:* la scala chiesta in S-M3-08 costringerebbe a ritoccare il validatore in M5;
- *generare tutti gli 11 livelli in M4:* molto lavoro su valori che nessuno ha provato.

**Conseguenze:**
- con R di almeno 0,5 s il tempo di reazione copre la ricarica del dash, che dura 0,5 s (D-M4-01);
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

**Verifica:** ogni pattern nuovo o cambiato passa i controlli del catalogo e ha un livello di difficoltà minimo misurato, non scritto a mano.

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

| Direzione rispetto al muro | Partendo a contatto | Da 20 u | Da 40 u |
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
