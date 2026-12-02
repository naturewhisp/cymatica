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
  - [Ojala e Garriga (JMLR 11, 2010)](https://www.jmlr.org/papers/v11/ojala10a.html) usano due test. Il primo permuta le etichette, per vedere se il classificatore ha colto una struttura reale. Il secondo, ristretto, permuta solo dentro blocchi, per isolare una dipendenza.
  - Il verificatore cieco è un classificatore delle affermazioni di presenza: il primo test risponde alla domanda «fa meglio del caso?», il secondo, ristretto per strati, ne controlla i confondenti.

Nessuna fonte tratta direttamente il nostro caso: affermazioni di un agente su finestre musicali imparentate. Le scelte qui sotto sono adattamenti dichiarati.

**Livello di verifica delle fonti (precisione di Gemini, 2026-12-02).** Di tutte e sei ho letto **solo il riassunto restituito dalla ricerca** (titolo, sintesi, dati bibliografici), **non il testo completo**: protocollo NET-Works, PMC4521133, PMC12261973, PMC5507602, arXiv 1712.04845, Ojala e Garriga 2010 (bibliografia confermata su più indici). Le affermazioni del §2 vanno quindi lette come «secondo il riassunto». Prima dell'ADR di H-05 si leggono per intero almeno PMC5507602 (test a livello di grappolo) e Ojala e Garriga 2010 (permutazione ristretta), su cui poggia la proposta.

## 3. Opzioni

| | Opzione | Pro | Contro |
|---|---|---|---|
| A | Tenere `presence_stats_v1` com'è (gruppi = impronte di contenuto) | Già implementata e testata | Sopravvaluta l'evidenza con gruppi imparentati, che oggi sono la norma |
| B | **Super-gruppi di parentela** come unità di `n_eff`: si fondono i gruppi legati da ripresa (A′ di A), forma di T3 e specchio di B | Prudente, semplice; riusa il codice | Con le 6 forme di T3 le unità scendono a circa 6: `n_eff` piccolo, intervalli larghi; sui seed con il generatore le forme non esistono e serve un'altra parentela |
| C | **Test di permutazione ristretto, dentro le celle super-gruppo × ruolo** (definizione chiusa al §4.1): le affermazioni restano dove sono, le etichette di verità si rimescolano fra le finestre della stessa cella, con i conteggi di positivi e negativi della cella invariati; statistica l'accuratezza bilanciata. Il p-value dice se il verificatore fa meglio del caso | Ben definito anche con celle di numerosità diversa o miste; conserva esattamente i margini; non assume l'indipendenza fra celle, perché le affermazioni osservate restano fisse | Le celle con una sola classe non portano informazione; serve un controllo di p_min sul pacchetto reale |
| D | Modello gerarchico con effetti casuali | Usa tutta la struttura | Dipendenze nuove, adattamento instabile con pochi gruppi; fuori proporzione per M2.5 |

## 4. Proposta per H-05

**B più C, con A tenuta come descrittiva.**

1. **Unità:** super-gruppi di parentela, dichiarati prima della sessione e calcolati dal piano, non dall'audio.
   - Seed con T3: forma della frase × sezione (A e A′ insieme, B a parte).
   - Seed con il generatore: radice della catena di derivazione (D-M2-45).
   - Varianti duplicate e di rimozione restano nel super-gruppo della frase d'origine, come oggi.
2. **Statistica principale (C):** accuratezza bilanciata e test di permutazione ristretto **dentro le celle super-gruppo × ruolo**, con la definizione del §4.1. Si fanno 10 000 permutazioni con un seed fisso nel manifest e si dichiara il numero di permutazioni distinte possibili. Se quel numero è sotto 1000, il test è **esatto**: si enumerano tutte.
3. **`presence_stats_v1` (A)** resta come **descrittiva**, con `n_eff` calcolato sui super-gruppi (B) accanto a quello sui gruppi. Si vede così quanto pesa la parentela.
4. **Esiti:**
   - `MEASURED` con p-value e intervallo;
   - `INSUFFICIENT_DATA` sotto 4 super-gruppi per strato con affermazioni. Non è un fallimento (ADR-0007, K6).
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

## 5. Che cosa resta da decidere

- **A CP-4 (titolare):** opzione B + C con la definizione del §4.1, oppure un'alternativa; la definizione dei super-gruppi.
- **A CP-5:** le soglie (H-01, H-02) e il livello del test.
- **Limite dichiarato:** forma, fixture e timbri sono comuni a tutti i seed, quindi una parte della dipendenza resta fuori da qualunque unità. È lo stesso limite del piano dei dati (K5).
