# CYMATICA — Contratto minimo del giocatore per il validatore (M1)

Documento contrattuale richiesto da `CYMATICA_Specifica_Agentica_Sviluppo.md` §32 (Milestone 1) e `AGENTS.md` §1 per riconciliare `DESIGN.md` §6.2.1, §17.2 e §24.
- **Stato normativo:** accepted for implementation (profilo iniziale congelato per il validatore M4; non empiricamente validato fino a M5/M7).
- **Ultimo aggiornamento:** 2026-12-10 (aggiunta §6 per M3, [ADR-0011](adr/0011-m3-entry-decisions.md); §1–§5 invariati).

---

## 1. Scopo

Il validatore di raggiungibilità e fairness (Milestone 4) e la prima generazione di pattern giocabili (Milestone 3) richiedono un profilo cinematico e geometrico congelato del giocatore (**Seme**).
In conformità a `DESIGN.md §24` e `AGENTS.md §1.1`, le open question di design non autorizzano l'introduzione autonoma di risposte permanenti. Questo documento fissa tali parametri in M1 esclusivamente come **baseline contrattuale accettata per l'implementazione (PlayerProfile_v1)** necessaria a consentire la costruzione del validatore algoritmico.
Questi valori **non sono marcati come validated**, in quanto la validazione empirica avverrà attraverso playtest umano e rifinitura in Milestone 5 (game feel) e Milestone 7 (visual balance). L'implementazione completa del movimento appartiene a M3; M4 validerà i pattern rispetto a questa baseline.

---

## 2. Geometria e Hitbox (DESIGN §17.2, §13.0)

- **Forma hitbox:** Cerchio bidimensionale centrato sulla posizione del Seme $(x, y)$.
- **Raggio hitbox autoritativo ($R_{hit}$):** $3.0\text{ px}$ (in coordinate logiche dell'arena $800 \times 800$).
- **Regola percettiva vincolante:** il nucleo visibile del Seme deve coincidere esattamente con l'hitbox. L'hitbox non eccede mai il raggio del nucleo visibile a luminanza 100%.
- **Area di Graze ($R_{graze}$):** Cerchio concentrico con raggio $12.0\text{ px}$ ($4 \times R_{hit}$). Un hazard che interseca $R_{graze}$ senza toccare $R_{hit}$ genera evento di Graze autoritativo.

---

## 3. Cinematica del movimento continuo (DESIGN §6.1)

- **Frequenza di aggiornamento autoritativa:** 120 Hz ($dt = 1/120\text{ s} \approx 8.333\text{ ms}$).
- **Velocità lineare massima ($V_{max}$):** $240.0\text{ px/s}$ ($2.0\text{ px/tick}$).
- **Spazio di accelerazione / frenata:** per il modello del validatore M4, il Seme è considerato a risposta lineare immediata o con inerzia trascurabile entro 2 tick ($16.6\text{ ms}$).
- **Bound dell'arena:** coordinate interne logiche comprese in $[-380.0, +380.0]$ su entrambi gli assi, con collisione perimetrale rigida al bordo della Piastra.

---

## 4. Quantum Dash (DESIGN §6.2, §6.2.1, §15.5)

- **Modello cinematico:** Shift di fase quasi-istantaneo (distanza fissa lungo la direzione di input o direzione corrente).
- **Distanza di dash ($D_{dash}$):** $96.0\text{ px}$ ($48\text{ tick}$ di moto lineare nominale).
- **Durata del dash ($T_{dash}$):** $6\text{ tick}$ ($50\text{ ms}$ a 120 Hz).
- **Invulnerabilità durante il dash ($T_{invuln}$):** attiva per l'intera durata del dash ($6\text{ tick}$).
- **Cooldown autoritativo ($C_{dash}$):** $60\text{ tick}$ ($0.5\text{ s}$ a 120 Hz). Durante il cooldown un nuovo comando di dash è rifiutato.
- **Risoluzione rispetto al beat (Open Question 3):** il dash viene eseguito immediatamente al tick di ricezione dell'input; la quantizzazione ritmica interviene sul punteggio di risonanza/coerenza, non ritardando la collisione o la risposta di emergenza.

---

## 5. Riconciliazione e stabilità (Spec §32, AGENTS §1)

Questi parametri costituiscono il profilo `PlayerProfile_v1`. Eventuali modifiche durante la rifinitura di M5 dovranno essere retro-compatibili o accompagnate da riesecuzione completa dei test del validatore M4 per escludere regressioni di fairness.

---

## 6. Completamento per M3 (D-M3-05; ADR-0011, 2026-12-10)

Riempie le voci che §1–§5 lasciavano aperte (DESIGN §6.2.1), **senza cambiare nessun valore**: il profilo resta `PlayerProfile_v1`. Stato: `accepted for implementation`, non `validated`. Motivi e alternative: [proposta d'ingresso](M3_Entry_Proposal.md) §8.2. Le semplificazioni si riaprono in M4 e M5 ([`deferred_decisions.md`](deferred_decisions.md), SEM-01..07 e SEM-30). Qui «u» è l'unità mondo, cioè il «px» di §2–§4.

| Voce | Regola | Valore iniziale |
|---|---|---|
| Velocità | Uguale in ogni direzione, diagonale compresa, e da ogni sorgente; nessuna inerzia | al massimo 2 u/tick |
| Levetta | Zona morta radiale; poi velocità proporzionale all'inclinazione | 0 fino a 0,20; massima da 0,95 |
| Tastiera | WASD o frecce; tasti opposti si annullano. Con la levetta insieme, vale l'ampiezza maggiore | — |
| Tasto del dash | Spazio; sul gamepad il pulsante in basso. Solo pressione breve | — |
| Partenza del dash | Alla pressione, nel passo che riceve il comando; nessun annullamento | il primo passo dopo la pressione |
| Direzione del dash | Quella del comando. Da fermo, quella dell'ultimo comando di movimento non nullo; a inizio partita, verso l'alto dello schermo. Si fissa alla partenza | — |
| Moto durante il dash | Solo il dash, a velocità costante; gli assi valgono di nuovo dal tick seguente | 96 u in 6 tick, 16 u/tick |
| Ricarica | Contata dalla partenza. Una pressione in anticipo è rifiutata e non memorizzata; il Seme mostra che il dash non è pronto | 60 tick |
| Cosa si attraversa col dash | Proiettili e ogni altro pericolo. I muri e il bordo mai | per 6 tick |
| Dash contro un muro o il bordo | Il moto si ferma al contatto, con lo sweep; il dash dura comunque tutti i suoi tick, e il Seme resta invulnerabile | 6 tick |
| Camminare contro un muro o il bordo | Il Seme scivola lungo la superficie | — |
| Bordo | Il centro arriva a ±380 u, quindi il Seme tocca a ±383 u, dove comincia il bordo disegnato | ±380 u |
| Colpi durante l'invulnerabilità | Non contano e non consumano il colpo della minaccia | — |
| Dash obbligatorio | Mai in M3 | — |
| Anteprima, distanza variabile, mouse, aiuto all'atterraggio | Non in M3 | — |
| Graze | In M3 il raggio esiste ma non genera eventi (M5) | 12 u |
