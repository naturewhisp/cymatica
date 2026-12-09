# D-M3-01 — Tavola delle firme visive

- **Data:** 2026-12-09. **Stato:** `accepted for implementation`, approvata dal titolare il 2026-12-09 («ok per opportunità tenue»). Riportata in DESIGN §13.3; ADR-0011 la richiamerà. La leggibilità si valida in M7 (DESIGN §23).
- **Autore:** Claude (grafica). **Revisore:** Gemini, con la review incrociata di ADR-0011.
- **Tavola:** [`tavola.html`](M3_visual_invariants/tavola.html), animata, da aprire nel browser; immagini ferme [a colori](M3_visual_invariants/img/scena_colori.png), [in bianco e nero](M3_visual_invariants/img/scena_bianco_e_nero.png) e [intera](M3_visual_invariants/img/tavola.png).
- **Fonti:** DESIGN §13.0, §13.2, §13.3, §14, §17.2, §19, §23; specifica §32 (M3); [`PlayerProfile_v1`](player_contract_m1.md); D-M3-05 ([proposta d'ingresso](M3_Entry_Proposal.md) §8.2).

## 1. Cosa decide

Il gate di DESIGN §23 chiede, prima di M3, una tavola di sei segni rispettata anche dai segnaposto. La proposta fissa per ciascuno forma, luce e movimento (`VisualInvariants_v1`). Non fissa i colori degli archetipi, che restano a M7: M3 usa solo una palette Sintetico provvisoria.

Le misure sono in unità mondo (u), arena 800×800.

| Segno | Forma | Luce (L*) | Movimento |
|---|---|---|---|
| **Seme** | Punto bianco di raggio 3 u, uguale alla hitbox; anello a 12 u, cioè il raggio di Graze; alone scuro di 22 u, sopra il campo e sotto le minacce | 100, unico | Un'onda per battito; l'anello si ricarica in 60 tick dalla partenza del dash |
| **Pericolo** | Chiusa e piena, centro chiaro e bordo saturo di 2 u; raggio minimo 6 u; il bordo esterno è il limite della collisione; nessun bagliore fuori | 84–92 | Quello autoritativo |
| **Preavviso** | La stessa forma, tratteggiata; si riempie dal centro da 0 a 100 % entro l'attivazione | 56–60 | Riempimento lineare sui tick, senza lampeggio |
| **Opportunità** | Rombo aperto agli angoli | 48–52 | Pulsa in levare |
| **Nodo sicuro** | Mucchietto ordinato di grani fermi, senza contorno | 41–45 | Respira ogni due battiti |
| **Struttura** | Massa opaca e compatta, grano finissimo appena percettibile, senza bagliore | 32–38 | Ferma |
| *Campo e grani* | Grani di raggio massimo 1 u | 14–26 | Libero, a bassa salienza |
| *Sfondo* | — | 0–10 | — |

Le fasce valgono per il centro o il contorno del segno. Il bordo del pericolo, l'anello del Seme e il riempimento del preavviso hanno una luce propria, e il test di M3.2d li tratta a parte.

**Passaggi:** all'attivazione il contorno si chiude e il centro si accende nello stesso tick. Quando la collisione finisce, il segno si spezza nello stesso tick.

**Regole che ne seguono:**
- Un muro blocca e non ferisce. Una barriera che ferisce si disegna come pericolo. D-M3-03 lo riporta nello schema dei pattern.
- Il nodo sicuro si disegna solo se deriva dai dati pianificati delle minacce. Fino al validatore di M4 nessuno certifica che un punto sia sicuro, quindi **in M3 il segno è definito ma i livelli non lo usano**. Lo stesso vale per l'opportunità, che prende senso con Graze e Risonanza (M5).
- Il bordo della piastra è disegnato fra 383 e 400 u: il lato interno è il punto in cui il Seme si ferma davvero, e non si muove.
- I colori della vista `debug` non compaiono mai nella vista `player`.

## 2. Problemi trovati in DESIGN e correzioni proposte

1. **La scala di luce non dice la misura (§13.3).** «Luminanza relativa» in senso tecnico è Y lineare: lo sfondo al 15 % sarebbe un grigio medio (L* 46), e il ciano elettrico (Y 64 %) o l'arancione incandescente (circa 32 %) non arriverebbero all'80 % chiesto al pericolo. In L* gli stessi numeri funzionano. *Correzione (applicata):* dichiarare L* e aggiungere opportunità e nodo sicuro, che nella tabella mancano.
2. **L'anello ha quattro significati:** orbita del Seme, nodo sicuro, opportunità (§13.3) e preavviso di un'onda (§14.2). I primi tre sono amici, l'ultimo no. *Correzione:* l'anello resta al Seme e alle onde di pericolo.
3. **«Anello di grani fermi» somiglia a una raffica in preavviso.** L'ho visto in bianco e nero nella prima bozza della tavola, che lo usava. *Correzione:* mucchietto di grani.
4. **I grani in migrazione come preavviso (§13.3, §14.2)** restano ammessi come aggiunta, ma non bastano da soli: il contorno tratteggiato c'è sempre.

## 3. Scelta del titolare: quanto brilla l'opportunità

**Deciso: A, tenue.** Il titolare ha anche trovato la struttura «troppo pixellata»: la tavola ora disegna un grano rotondo e finissimo, alla risoluzione vera dello schermo.

| Opzione | Pro | Contro |
|---|---|---|
| **A, tenue** (L* 48–52), scelta | Nel dubbio vince l'avviso; resta sotto il preavviso, come vuole §13.2 | Il giallo acido diventa oliva |
| **B, viva** (L* 66–70) | Invita di più, colore più fedele | Più luminosa del preavviso, contro l'ordine di §13.2 |

Il pulsante «Opportunità viva» della tavola mostra la B.

## 4. Verifica

Comando: `tools/pyenv/.venv/Scripts/python.exe -I -B docs/M3_visual_invariants/check_tavola.py --images`. Dati: [`tavola_check.json`](M3_visual_invariants/tavola_check.json). Esito: **PASS**.

| Controllo | Risultato |
|---|---|
| Ogni colore nella sua fascia, fasce senza sovrapposizioni | sì |
| Ordine di luce conservato con le tre forme di daltonismo simulate | sì; gradino minimo 6,0 L* |
| Bianco solo nel Seme, nella scena | 0 pixel sopra la fascia del pericolo fuori dal Seme |
| Controlli negativi (pericolo bianco; preavviso scuro come un muro) | falliscono, come devono |

**Limiti:**
- misura la tavola, non il gioco: le stesse fasce diventano un test del runtime in M3.2d;
- **lettura alla cieca di Gemini**, prima di conoscere i segni: Seme, pericoli, muri e preavvisi distinti subito, anche in bianco e nero; il nodo sicuro si confonde con la sabbia dello sfondo e l'opportunità richiede attenzione. Nessuno dei due si usa in M3; le voci SEM-13 e SEM-21 di [`deferred_decisions.md`](deferred_decisions.md) lo riportano. Manca un osservatore umano che non conosca i segni (M7);
- a 1280×720 il punto del Seme misura circa 5 px e il tratteggio dei proiettili piccoli si legge poco: lì il preavviso si distingue soprattutto per la luce. Da riguardare in M3.2d;
- i lampi combinati di più minacce (§19.6) si misurano sul gioco, non qui.

**Stato del codice:** la piastra di M1 viola già la tavola. Le linee nodali, cioè la quiete, sono ciano a L* 80, quasi come un pericolo; riempie la finestra senza bordo; il testo è quasi bianco. La corregge M3.2d.

## 5. Seguito

1. DESIGN §13.3 (misura L*, fasce, forme) e §24 Q10: **fatto**, DESIGN 0.3.2; dopo la revisione di Gemini anche §13.0, §13.2 e §14.2, per coerenza.
2. ADR-0011: D-M3-01 con `VisualInvariants_v1`.
3. M3.2d: segni sui segnaposto, test delle fasce sui frame di `VisualProbe`.
