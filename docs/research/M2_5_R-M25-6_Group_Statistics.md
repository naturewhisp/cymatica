# R-M25-6 — Statistica per gruppi e permutazioni (H-05): dossier

- **Data:** 2026-12-02. **Milestone:** M2.5, CP-4, decisione K4 ([ingresso di CP-4](../M2_5_CP4_Entry.md)). Era prevista «prima di CP-4» (ADR-0007 §7) e si fa ora.
- **Natura:** dossier di ricerca **non normativo**. Propone come impostare H-05, cioè la statistica della sessione alla cieca. Decide il titolare a CP-4; le soglie si ratificano a CP-5.

## 1. Il problema

- **`presence_stats_v1`** ([presence_stats.h](../../engine/cacp/presence_stats.h)) misura le affermazioni di presenza di un ruolo fatte dal verificatore cieco contro la verità misurata.
  - **Unità d'indipendenza:** il gruppo musicale, cioè la stessa frase d'origine o la stessa impronta di contenuto.
  - **Dentro un gruppo** la correlazione è assunta 1. Per classe si calcola `n_eff = (Σ m)² / Σ m²` (Kish) e un intervallo di Wilson su `n_eff`.
  - **Fra gruppi** si assume l'indipendenza.
- **H-05** ([dossier delle evidenze](../m2_procedural_evidence.md) §4.1, CL-MM-10) chiede che cosa succede quando gruppi diversi sono **imparentati**: materiale derivato, gruppi condivisi fra sezioni. Allora l'indipendenza fra gruppi non vale, e `n_eff` sopravvaluta l'evidenza.
- **Il contenuto è cambiato da allora.**
  - Nel 2026-11 la fixture aveva 5 gruppi di test e il limite dichiarato era «n_eff ≤ 5» (ADR-0006, R-01).
  - Oggi le frasi della fixture sono 24 gruppi simbolici distinti. Il basso e T3 cambiano ogni frase; la stessa forma di T3 torna però in frasi diverse.
  - Le 24 frasi restano parenti per costruzione:
    - A′ riprende A;
    - le forme S, S′, V, F, C (Z in A′) si ripetono;
    - B è lo specchio di A;
    - il basso di A′ riprende le coppie di celle di A.

  24 gruppi non sono quindi 24 unità indipendenti.

## 2. Che cosa dice la letteratura (fonti consultate il 2026-12-02)

- **Effetto del disegno.**
  - Con grappoli uguali vale `1 + (m − 1)ρ`: dividere il campione per questo fattore dà il numero di osservazioni indipendenti equivalenti ([protocollo NET-Works](https://cdn.clinicaltrials.gov/large-docs/91/NCT01606891/Prot_000.pdf); [PMC4521133](https://pmc.ncbi.nlm.nih.gov/articles/PMC4521133)).
  - Con grappoli di dimensione variabile il fattore dipende anche dalla distribuzione delle dimensioni ([PMC12261973](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC12261973/)).
  - Il nostro `n_eff` con ρ = 1 dentro il gruppo è il caso limite di questa formula. **Non tratta** la correlazione fra gruppi.
- **Test di permutazione nei disegni a grappoli.**
  - Nei trial randomizzati per grappoli il test di permutazione **a livello di grappolo** mantiene la dimensione nominale anche con il modello sbagliato. Una statistica pesata può battere quella non pesata quando i grappoli variano molto ([PMC5507602](https://pmc.ncbi.nlm.nih.gov/articles/PMC5507602)).
  - Permutare le singole osservazioni ignorando il grappolo dà p-value irragionevoli ([arXiv 1712.04845](https://ar5iv.arxiv.org/html/1712.04845)).
- **Prestazioni di un classificatore.**
  - [Ojala e Garriga (JMLR 11, 2010)](https://www.jmlr.org/papers/v11/ojala10a.html), letto nel testo, §2–§3.1, pp. 1835–1841, usano due test.
    - **Test 1:** permuta le etichette di tutte le osservazioni, con ipotesi nulla `p(X, y) = p(X) p(y)`; p-value `(|{D′ : e(f, D′) ≤ e(f, D)}| + 1) / (k + 1)` (Definizione 1).
    - **Test 2:** permuta le **colonne delle caratteristiche dentro ciascuna classe**, per vedere se il classificatore sfrutta la dipendenza fra le caratteristiche.
    - **Correzione:** la prima versione di questo dossier descriveva il Test 2 come una permutazione delle etichette dentro blocchi. Era sbagliato. Il Test 2 non è un modello per la nostra permutazione dentro le celle.
    - Nelle pagine lette il lavoro non tratta dati raggruppati o dipendenti fra osservazioni: assume implicitamente osservazioni scambiabili.
  - Il verificatore cieco è un classificatore delle affermazioni di presenza: la domanda del Test 1, «fa meglio del caso?», è quella che ci serve. Il Test 2 riguarda le caratteristiche e non si applica qui.

Nessuna fonte tratta direttamente il nostro caso: affermazioni di un agente su finestre musicali imparentate. Le scelte qui sotto sono adattamenti dichiarati.

**Livello di verifica delle fonti (precisione di Gemini, 2026-12-02; aggiornato dopo la lettura).**

| Fonte | Livello |
|---|---|
| Protocollo NET-Works, PMC4521133, PMC12261973, arXiv 1712.04845 | solo il riassunto della ricerca |
| **Wang e De Gruttola, *Statistics in Medicine* 36(18):2831–2843, 2017** (PMC5507602) | **testo letto fino al §2.3 compreso** (disegni paralleli); il §3 (stepped-wedge) e il §4 solo in sintesi |
| **Ojala e Garriga, JMLR 11:1833–1863, 2010** | **testo letto, pp. 1835–1841** (introduzione, §2, §3.1); gli esperimenti non letti |

**Wang e De Gruttola, punti letti nel testo:**
- nei disegni paralleli si permutano **grappoli interi**, cioè l'assegnazione delle comunità ai bracci (§2, §2.3);
- la validità viene dalla randomizzazione, e il test resta valido anche con osservazioni correlate dentro il grappolo (§1, §2.2);
- per grappoli di dimensione diversa citano Hayes e Moulton, che raccomandano la statistica **non pesata** per robustezza. Nelle loro simulazioni la statistica pesata vince solo con poca variabilità fra grappoli (§2, §2.1);
- p-value `(1 + conteggio) / (1 + m)`;
- nessun avvertimento esplicito sulla permutazione dentro i grappoli.

## 3. Opzioni

| | Opzione | Pro | Contro |
|---|---|---|---|
| A | Tenere `presence_stats_v1` com'è (gruppi = impronte di contenuto) | Già implementata e testata | Sopravvaluta l'evidenza con gruppi imparentati, che oggi sono la norma |
| B | **Super-gruppi di parentela** come unità di `n_eff`: si fondono i gruppi legati da ripresa (A′ di A), forma di T3 e specchio di B | Prudente, semplice; riusa il codice | Con le 6 forme di T3 le unità scendono a circa 6: `n_eff` piccolo, intervalli larghi; sui seed con il generatore le forme non esistono e serve un'altra parentela |
| C | **Test di permutazione a livello di unità** (disegno II, §4.2): unità collassate (super-gruppo, ruolo, verità), con le verità permutate fra unità dentro ciascun ruolo e il numero di unità positive e negative del ruolo conservato; statistica l'accuratezza bilanciata non pesata. Il p-value dice se il verificatore fa meglio del caso. La prima formulazione, dentro le celle (§4.1), è superata | Permuta unità intere, come Wang e De Gruttola; collassa i duplicati; usa anche le unità a una sola classe | Validità per scambiabilità dichiarata, non per randomizzazione; il confondente delle rimozioni resta |
| D | Modello gerarchico con effetti casuali | Usa tutta la struttura | Dipendenze nuove, adattamento instabile con pochi gruppi; fuori proporzione per M2.5 |

## 4. Proposta per H-05

**B più C, con A tenuta come descrittiva.**

1. **Unità:** super-gruppi di parentela, dichiarati prima della sessione e calcolati dal piano, non dall'audio.
   - Seed con T3: forma della frase × sezione (A e A′ insieme, B a parte).
   - Seed con il generatore: radice della catena di derivazione (D-M2-45).
   - Varianti duplicate e di rimozione restano nel super-gruppo della frase d'origine, come oggi.
2. **Statistica principale (C):** accuratezza bilanciata e test di permutazione **fra unità collassate dentro ciascun ruolo**, definito nel §4.2 (la prima formulazione, dentro le celle, è al §4.1 ed è superata). Si fanno 10 000 permutazioni con un seed fisso nel manifest e si dichiara il numero di permutazioni distinte possibili. Se quel numero è sotto 1000, il test è **esatto**: si enumerano tutte.
3. **`presence_stats_v1` (A)** resta come **descrittiva**, con `n_eff` calcolato sui super-gruppi (B) accanto a quello sui gruppi. Si vede così quanto pesa la parentela.
4. **Esiti:**
   - `MEASURED` con p-value e intervallo;
   - `INSUFFICIENT_DATA` per un ruolo sotto 4 unità per classe, positive o negative (soglia del §4.2). Non è un fallimento (ADR-0007, K6).
5. **Versione:** `presence_stats_v2`, nuova accanto a v1, con test su casi costruiti a mano:
   - verità e affermazioni indipendenti, dove p deve essere uniforme su molte ripetizioni;
   - verificatore perfetto, con il p minimo possibile;
   - gruppi duplicati fra sezioni, dove v1 restringe l'intervallo e v2 non deve farlo.

### 4.1 Definizione formale del test (precisioni di Gemini, 2026-12-02)

**Perché non si permuta fra super-gruppi.** La prima versione permutava le etichette fra super-gruppi dentro gli strati ruolo × sezione. Gemini ha notato due problemi.
- Se A e A′ stanno nello stesso super-gruppo, lo strato «sezione» spezza il super-gruppo.
- Uno strato per sezione avrebbe circa 5 super-gruppi, quindi un p-value minimo di 0,10–0,20.

In più, permutare intere etichette fra super-gruppi di composizione diversa non è ben definito: numero di finestre diverso, positivi e negativi diversi, clip di rimozione accanto alle originali. La sua proposta di stratificare solo per ruolo risolve il primo problema, non l'ultimo.

**Definizione adottata nella proposta.**
1. **Osservazioni:** coppie (finestra, ruolo) con un'affermazione booleana `c` (presente o assente) e una verità misurata `t`. Restano escluse quelle senza affermazione e le astensioni (D-M2-54).
2. **Celle:** k = (super-gruppo, ruolo). Ogni cella ha `P_k` positivi e `N_k` negativi; le clip di rimozione e i duplicati stanno nella cella della frase d'origine.
3. **Ipotesi nulla H0:** dentro una cella, l'assegnazione delle verità alle osservazioni è scambiabile rispetto alle affermazioni. Il verificatore, cioè, non ne trae informazione.
4. **Permutazione:** in ogni cella le affermazioni `c` restano fisse e le verità `t` si rimescolano fra le osservazioni della cella, conservando esattamente `P_k` e `N_k`. Le celle si permutano indipendentemente l'una dall'altra.
5. **Statistica:** accuratezza bilanciata su tutte le celle, `BA = ½ (TP / P + TN / N)` con `P = Σ P_k` e `N = Σ N_k`. Poiché P e N restano costanti in ogni permutazione, BA è sempre definita.
6. **p-value:** `(1 + #{BA_perm ≥ BA_oss}) / (1 + B)` con B permutazioni casuali, oppure esatto per enumerazione.
7. **Celle informative:** sono quelle con `P_k ≥ 1` e `N_k ≥ 1`; le altre restano costanti sotto H0. Si dichiarano:
   - il numero di celle informative;
   - le permutazioni distinte `Π_k C(P_k + N_k, P_k)`;
   - il p-value minimo ottenibile.

   Con meno di 4 celle informative, o con un p minimo sopra 0,01, l'esito è `INSUFFICIENT_DATA`. Non è un fallimento.
8. **Controllo prima della sessione:** a M2.5.5, sul pacchetto reale e prima di ogni risposta, si calcolano dalla sola struttura del pacchetto (`P_k`, `N_k`) le celle informative e il p minimo. Se non bastano, si rivede il pacchetto prima di consegnarlo, non dopo.

**Che cosa protegge e che cosa no.** Le affermazioni osservate restano fisse, quindi la dipendenza fra celle che c'è nelle risposte del verificatore resta tutta nella distribuzione nulla: il test non la ignora. Non protegge invece da un confondente dentro la cella. Per esempio, la clip di rimozione può differire dall'originale in qualcosa che il verificatore sente oltre la presenza del ruolo. È lo stesso limite dichiarato dei negativi «removal», che continuano a essere riportati a parte (v1).

### 4.2 Confronto dei due disegni sul pacchetto reale (revisione di Gemini, 2026-12-02)

**Rilievo di Gemini, verificato.** La permutazione dentro le celle (§4.1, disegno I) ha due problemi.
- Tratta come scambiabili le singole finestre di un grappolo, compresi i duplicati della stessa frase. Wang e De Gruttola permutano invece grappoli interi.
- Lascia informative soprattutto le celle con clip di rimozione.

Gemini propone un disegno II: **unità collassate** (super-gruppo, ruolo, verità), ciascuna con il suo tasso medio di affermazioni «presente», e verità permutate **fra unità dentro ciascun ruolo**.

**Struttura di `evaluation_pack_v3`**, calcolata dalla sola verità sigillata, senza risposte ([script e dati](experiments/m25_r_m25_6/)): 44 finestre cieche (21 di test, 21 di rimozione, 1 duplicato, 1 di controllo esclusa), 172 osservazioni, 9 super-gruppi.

| | Disegno I (dentro la cella) | Disegno II (unità collassate, per ruolo) |
|---|---|---|
| Unità che portano informazione | 20 celle su 36; le 16 a una sola classe sono escluse | tutte: 13–15 unità per ruolo, comprese quelle a una sola classe |
| Celle o unità con negativi **solo** da rimozione | **15 su 20** | Corpo 4 su 4, Vettore 4 su 4, Pulso 5 su 6, Trama 2 su 7 |
| Duplicato (frase 18) | due osservazioni distinte e scambiabili | collassato nella sua unità |
| Permutazioni distinte, p minimo | ≈ 1,0·10¹⁷, p minimo ≈ 1·10⁻¹⁷ | 715 · 5005 · 6435 · 715 ≈ 1,6·10¹³, p minimo ≈ 6·10⁻¹⁴ |

**Lettura.**
- Il disegno II rispetta il principio della fonte, cioè permutare unità intere. Non spezza grappoli e non conta due volte un duplicato. Usa anche le unità a una sola classe, che il disegno I scarta.
- La potenza non è un problema in nessuno dei due: il p minimo è in entrambi molto sotto ogni soglia.
- **Il confondente delle rimozioni non dipende dal disegno**, ma dal pacchetto. Per Corpo e Vettore tutti i negativi sono clip di rimozione, perché quei ruoli suonano in tutte le frasi. Nessun test può separare «sente la presenza» da «sente la manipolazione» con questi negativi. Il limite si dichiara per ruolo, e i negativi naturali e quelli di rimozione si riportano a parte.
- **Assunzione del disegno II:** sotto H0 le unità di un ruolo sono scambiabili rispetto alla verità. Qui la verità non è randomizzata, a differenza dei trial di Wang e De Gruttola, ma fissata dal disegno del pacchetto. La validità si appoggia quindi a questa scambiabilità dichiarata, non alla randomizzazione. È un adattamento, e va scritto nell'ADR.

**Proposta aggiornata: il disegno II sostituisce il disegno I.**
- **Unità:** (super-gruppo, ruolo, verità).
- **Valore dell'unità:** la quota di affermazioni «presente» fra le sue osservazioni (astensioni escluse).
- **Statistica non pesata** (Hayes e Moulton, in Wang e De Gruttola): `BA_u = ½ (media sulle unità positive + media sulle unità negative di (1 − valore))`, calcolata per ruolo e poi media dei ruoli.
- **Permutazione:** dentro ciascun ruolo, con il numero di unità positive e negative del ruolo conservato.
- **p-value:** `(1 + conteggio) / (1 + B)` con B = 10 000, oppure esatto per enumerazione se le assegnazioni distinte sono meno di 1000.
- **Prima della sessione, sul pacchetto reale:** p minimo e numero di unità per ruolo. Sotto 4 unità per classe in un ruolo, quel ruolo è `INSUFFICIENT_DATA`.
- **Due livelli di p-value** (precisione di Gemini, 2026-12-02):
  - **per ruolo:** esatto se le assegnazioni distinte del ruolo sono meno di 1000, altrimenti Monte Carlo con B = 10 000. In `evaluation_pack_v3`, Corpo e Vettore (715 assegnazioni, p minimo ≈ 0,0014) sarebbero esatti, Pulso (5005) e Trama (6435) Monte Carlo;
  - **globale:** `BA_u` media sui ruoli `MEASURED`, con le permutazioni indipendenti per ruolo e B = 10 000. I ruoli `INSUFFICIENT_DATA` restano fuori dalla media e si riportano.
- **Rimozioni:** il confondente si dichiara per ruolo.

Il §4.1 resta come storia della proposta.

## 5. Che cosa resta da decidere

- **A CP-4 (titolare):** opzione B + C con il **disegno II del §4.2**, oppure un'alternativa; la definizione dei super-gruppi.
- **A CP-5:** le soglie (H-01, H-02) e il livello del test.
- **Limite dichiarato:** forma, fixture e timbri sono comuni a tutti i seed, quindi una parte della dipendenza resta fuori da qualunque unità. È lo stesso limite del piano dei dati (K5).
