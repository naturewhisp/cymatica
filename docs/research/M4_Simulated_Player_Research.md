# Giocatore simulato per le prove dei livelli

- **Data:** 2026-12-25, durante M3.5. **Autore:** Claude, su richiesta del titolare.
- **Stato:** **proposta** per l'ingresso di M4 ([SEM-60](../deferred_decisions.md)). Nessun valore è accettato o validato, nessun codice è scritto.
- **Domanda:** conviene un programma che gioca i livelli da solo, per provare in fretta scenari e alternative? Come va fatto, e quanto ci si può fidare?

## 1. Risposta breve

**Sì, conviene**, con tre condizioni:

1. Serve a **confrontare** («A è più dura di B»), non a dire quante persone ce la faranno.
2. Vede solo ciò che è già comparso sullo schermo, reagisce in ritardo e sbaglia un po'. Un giocatore perfetto non serve: quello c'è già, sono le vie d'uscita.
3. Prima di usarlo per decidere, passa le prove del §6. Se non le passa, non si usa.

Non sostituisce mai la prova di una persona (`DESIGN.md` §23) né il validatore: «la sopravvivenza di un bot non dimostra fairness umana; il suo fallimento non dimostra impossibilità» ([controllo agente](../agent_control_observability.md)).

## 2. Cosa c'è già nel progetto

| | |
|---|---|
| Nella specifica | §18.5: sette «personas» (principiante, sopravvissuto, esperto di ritmo…), in **M8**. Dice già che non servono agenti addestrati: bastano ricerca, regole di movimento e parametri. §12.4: più profili di controllo, perché non sia un solo bot a decidere. M4 chiede la simulazione senza grafica e almeno 1.000 seed |
| Comandi | `LevelPlay` accetta i comandi di un agente (`submitAgentBatch`) e gira senza finestra né audio. `demonstrationGame` lo fa già, ma con mosse fisse, senza guardare le minacce |
| Ciò che si vede | `SimulationView`: posizione, dash, minacce in campo, preavvisi compresi |
| Registrazioni | Ogni partita si rilegge identica: anche quelle del giocatore simulato si potrebbero guardare e ascoltare |
| Costo | Pianificare un livello intero: 12,8 ms di mediana. Un tick con il giocatore: 0,0007 ms di mediana ([appunti di M3.4](../m3/game.md)). Quindi una partita costa pochi centesimi di secondo **più le decisioni del giocatore simulato, che non sono misurate** |
| Vie d'uscita | Il programma di M3.5 conosce tutto il livello in anticipo e dice se una strada esiste. Circa un minuto per livello |
| Tempi umani | Nota sui tempi di reazione di M3.5 (`M3_5_Reaction_Time.md`, oggi sul branch `m3/gate`), con SEM-57 |

## 3. Cosa dicono gli studi

| Fonte | Cosa hanno fatto | Cosa ne ricaviamo | Letta |
|---|---|---|---|
| [Khalifa e altri 2018, Talakat](https://arxiv.org/abs/1806.04718) | Livelli bullet hell generati e valutati da un agente con ricerca A*. Due manopole: **strategia** (40, 60 o 80 ms di calcolo per immagine) e **destrezza** (azioni ripetute per un numero casuale di immagini, deviazione 10, 6 o 2) | È il caso più vicino al nostro. La strategia non ha effetti visibili nelle loro statistiche. **Nessuna prova con persone** | sì |
| [Isaksen e Nealen 2015](https://cdn.aaai.org/ojs/12846/12846-52-16362-1-2-20201228.pdf) | Giocatore simulato che pianifica bene ma preme con un errore di tempo casuale: più errore, meno abilità. Studiano a che punto della partita si perde | Un solo numero basta per creare livelli di abilità. Guardare **dove** si viene colpiti, non solo quante volte | parti sul modello e sui dati |
| [Isaksen e altri 2017](https://gfx.cs.princeton.edu/pubs/Isaksen_2017_SSA/isaksen-cig17.pdf) | Tetris e Puzzle Bobble: errori di scelta ed errori di mano separati. Errore di mira misurato su **sei persone** del laboratorio | Tenere separate le due cose. Per una prima taratura bastano poche persone, ma sul gesto giusto | parti sul modello e sulla taratura |
| [Roohi e altri 2021](https://arxiv.org/abs/2107.12061) | Agenti addestrati contro 95.266 giocatori, 168 livelli di un gioco a rompicapo | Percentuale di successo di agenti e persone: correlazione di rango **0,80**, su 1000 partite per livello | abstract, metodo, tabelle citate |
| [Kristensen e altri 2023](https://arxiv.org/abs/2306.14626) | Altro rompicapo, 120 livelli, circa 900.000 giocatori | In assoluto l'agente **non** gioca come le persone, ma le differenze fra livelli si somigliano. L'agente meno bravo prevede meglio di quello più allenato | sì |
| [Chou e altri 2026](https://cogtoolslab.github.io/pdf/chou_cogsci_2026.pdf) | Gioco tipo Flappy Bird. Tre agenti con vista e mano disturbate, 1000 partite ciascuno; 864 persone giudicano dei video | Difficoltà calcolata e percepita: correlazione **0,64**; pericolo: **0,79**. Sono giudizi di chi **guarda**, non di chi gioca | parti su metodo, risultati e limiti |
| [Holmgård e altri 2018](https://arxiv.org/abs/1802.06881) | «Personas» con obiettivi diversi in un gioco a turni | Stili diversi si ottengono cambiando l'obiettivo. Nel testo letto non c'è confronto con persone | in parte |
| [Świechowski e Ślęzak 2025](https://arxiv.org/abs/2505.20011) | Rassegna: perché gli agenti non sembrano persone | Vista perfetta, reazione illimitata ed errori ripetuti uguali sono i difetti tipici. Non dà valori in millisecondi | in parte |

**Cosa non ho trovato:** uno studio che confronti un giocatore simulato con persone vere in un bullet hell. Non dimostra che non esista: è una ricerca mirata, non sistematica. Le correlazioni della tabella vengono da giochi diversi dal nostro e **non sono una previsione** di quanto andrà bene qui.

## 4. Le alternative

| | Pro | Contro | Giudizio |
|---|---|---|---|
| **A. Solo vie d'uscita** | c'è già, risposta netta | conosce il futuro: non distingue un livello facile da uno appena possibile | resta, come termine di paragone |
| **B. Regole semplici** («allontanati dal pericolo») | poche righe, velocissimo | si chiude negli angoli: i colpi direbbero più del bot che del livello | utile come paragone minimo |
| **C. Ricerca breve con vista limitata** | usa le regole vere del gioco; abilità regolabile; nessun dato; spiegabile e ripetibile | va tarata; il costo va misurato | **proposta** |
| **D. Rete addestrata a giocare** | può scoprire strategie impreviste | addestramento, dipendenze nuove, da rifare a ogni cambio di regole | non ora |
| **E. Rete che imita le persone** | la più umana, in teoria | servono molte partite; ne abbiamo poche, di una persona | non ora |
| **F. Un modello linguistico che gioca** | nessun codice di gioco | troppo lento per scelte in decimi di secondo, non ripetibile | no. Resta utile per guardare i video |

## 5. La proposta: ricerca breve con vista limitata

A ogni decisione il giocatore simulato prova alcune mosse (otto direzioni, fermo, dash), le segue per un tratto breve con le collisioni del gioco e sceglie la migliore.

**Che cosa sa**
- Le minacce già in campo, preavvisi compresi, ma **viste in ritardo**. Mai il piano dei pattern futuri, il seed o le vie d'uscita.
- La propria posizione e se il dash è pronto.
- Il momento di accensione con un errore: nei dati è esatto al tick, per una persona no.

**Le manopole.** Valori iniziali **sperimentali**, da provare. I ritardi riprendono la nota sui tempi di reazione; per gli errori di mano non ho trovato un valore adatto a questo gioco.

| | Principiante | Medio | Esperto |
|---|---|---|---|
| Ritardo nel vedere un preavviso nuovo | 0,70 s | 0,55 s | 0,35 s |
| Errore casuale sul tempo delle mosse | grande | medio | piccolo |
| Quanto guarda avanti | poco | medio | tutto il preavviso |
| Uso del dash | solo se colpito altrimenti | se conviene | se conviene |

**Regole**
- Limiti contati in **passi di calcolo, non in millisecondi** (diverso da Talakat): stesso seed, stessa partita, su ogni PC (specifica §18.6).
- Il caso ha un proprio flusso, separato da quello del livello.
- Il programma sta fuori dal gioco, come le vie d'uscita. Non tocca generatore né validatore.
- **Seed:** 100–199 per costruirlo, altri per controllarlo. Mai 1, 2 e 3, né 4, 5 e 6, tenuti per un'eventuale ripetizione della prova.

**Che cosa misura**
- Colpi per partita e per ondata, con la distribuzione e non solo la media.
- In quali istanti e con quali pattern si viene colpiti.
- Uso del dash; margine rimasto prima di ogni schivata.
- Confronto fra due versioni **sugli stessi seed e con lo stesso caso**, con l'incertezza accanto al numero.

## 6. Le prove prima di fidarsi

Da fissare in una pre-registrazione, prima di vedere i risultati.

| | Prova | Se fallisce |
|---|---|---|
| **P1** | Senza ritardo né errori, sui seed 100–109 (tutti attraversabili a piedi) prende pochi colpi, e ognuno si spiega | difetto del programma: si corregge |
| **P2** | Principiante ≥ medio ≥ esperto, nei colpi | le manopole non misurano l'abilità |
| **P3** | Livelli resi più facili apposta (preavvisi più lunghi, meno minacce) danno meno colpi, a ogni abilità | non serve a confrontare: **ci si ferma** |
| **P4** | L'ordine di difficoltà somiglia a quello di partite vere, su livelli non usati per tararlo | si usa solo per trovare difetti, non per la difficoltà |

**P4 oggi non si può fare.** Ci sono tre partite intere del titolare, tutte sul seed 100 (15, 12 e 13 colpi): non dicono nulla sull'ordine fra livelli. La prova di M3.5 ne aggiunge altri tre. Propongo almeno dieci livelli diversi, meglio con più persone, in M5. **Fino ad allora il giocatore simulato è «controllato internamente», non «validato».**

## 7. A cosa serve, e a cosa no

| Buono per | Non dice nulla su |
|---|---|
| confrontare due regole o due valori, per esempio il preavviso o la scala di SEM-57 | divertimento e fatica |
| scegliere quali livelli far provare a una persona | se i segni **si vedono**: legge i dati, non l'immagine. Un preavviso coperto (SEM-58) per lui è visibile |
| accorgersi che una modifica ha cambiato la difficoltà | se il livello va d'accordo con la musica |
| trovare livelli anomali fra migliaia | se un livello è impossibile: lo dicono vie d'uscita e validatore |
| prove brevi di un'idea, prima di svilupparla | quante persone supereranno un livello |

**Rischio principale:** ritoccare il generatore finché piace al bot, invece che a chi gioca. Per questo le sue misure non entrano mai da sole in una decisione sul gioco, e una parte dei seed resta da parte per il controllo finale.

## 8. Come procedere

| Passo | Quando | Esito |
|---|---|---|
| **0.** Decidere se anticipare da M8 una parte di §18.5 | ingresso di M4 | decisione del titolare: cambia l'ordine della roadmap |
| **1.** Prova breve: profilo medio, più il paragone B, seed 100–109; costo misurato; P1 e P3 | inizio di M4 | si continua o ci si ferma |
| **2.** Tre profili, P2, confronto fra versioni sui 1.000 seed già previsti | M4, dopo il validatore | strumento per le scelte di M4 |
| **3.** P4 con partite di persone; valori rivisti | M5 | si sa quanto vale sulla difficoltà |
| **4.** Altri stili (chi cerca il rischio, chi segue il ritmo) e ricerca di pattern nuovi | M8, come oggi | |

Il passo 1 non dipende dal validatore. Il passo 2 non deve ritardarlo: se il tempo non basta, il validatore viene prima.

## 9. Limiti di questa ricerca

- Ricerca mirata del 2026-12-25: otto fonti, alcune lette solo nelle parti che servono (§3). Restano fuori due lavori su reti addestrate a giocare bullet hell, visti solo nei risultati di ricerca.
- Il costo delle decisioni e la qualità del giocatore simulato non sono misurati: li dirà il passo 1.
- I tempi di reazione vengono da compiti semplici in laboratorio o dal browser, non da questo gioco.

## 10. Aggiornamento del 2026-12-31: l'alternativa C provata in Dreamforge

Su richiesta del titolare lo schema del §5 è stato scritto e provato in Dreamforge, su un gioco di salti ([ricerca 006](https://github.com/naturewhisp/dreamforge-engine/blob/21eab4705b79483366603f2a3e2a1d2f14e5ea94/docs/ricerche/006_un_giocatore_che_vede.md), [codice](https://github.com/naturewhisp/dreamforge-engine/blob/21eab4705b79483366603f2a3e2a1d2f14e5ea94/engine-core/web/src/play/player.ts)). **Qui non cambia niente:** la proposta resta per l'ingresso di M4 (SEM-60) e la decide il titolare. Si riprende il metodo, non il codice, che è in TypeScript.

| Prova | Esito in Dreamforge | Che cosa dice per CYMATICA |
|---|---|---|
| P1 | senza limiti finisce ogni livello senza cadere | la ricerca breve basta, senza addestrare niente |
| P2 | 0 / 0,21 / 1,21 / 28,8 cadute a partita, da perfetto a principiante | le manopole del §5 misurano l'abilità |
| P3 | livello reso più facile: 0,75 cadute invece di 1,40 | serve a confrontare |
| P4 | su sette partite di **una** persona, tempo e cadute somigliano (55 s e 1,40 contro 49 s e 1,33 sul livello più difficile); dove si cade: 1,8 a 1 a favore, troppo poco per dirlo | P4 si può preparare anche con poche partite, se di ogni passaggio si misura **quanto** è andato bene, e non solo se è riuscito |

**P4 non è una prova indipendente:** i limiti del giocatore simulato sono stati tarati su quelle stesse sette partite, come dichiara la ricerca 006; la conferma arriverà con partite nuove. Inoltre quel giocatore conosce la strada, cioè sa qual è la prossima meta, e il profilo «principiante» è inventato, non misurato.

Le stesse P1, P2 e P3 passano su un piccolo gioco di schivate con preavvisi, scritto solo per le prove. **Non è CYMATICA:** niente musica, dash, forme o generatore, e i suoi numeri non parlano di questo gioco.

**Che cosa si è imparato scrivendolo**

1. **La prudenza ha un prezzo.** Chi si tiene lontano da ogni minaccia si fa chiudere in un angolo: senza errori conviene azzerarla.
2. **Ogni piano, anche stare fermi, va immaginato almeno fino al ripensamento successivo.** Altrimenti sembra gratis e il giocatore si blocca.
3. **Dopo un colpo che cambia la situazione, ciò che si era visto prima non vale più.** Altrimenti si ripetono le stesse mosse.
4. **Chi esita troppo deve prima o poi rischiare, ma solo se c'è qualcosa da guadagnare.** Dove si tratta di sopravvivere, no.
5. **L'immaginazione può essere approssimata,** se a decidere com'è andata è il gioco vero: là è settanta volte più veloce della simulazione. Qui il tick costa molto meno (§2) e forse non serve.
6. **Trova difetti che le persone non trovano.** Il primo giorno: una morte senza fine e quattro livelli scartati per errore dal verificatore.

**Costo misurato là:** circa 5 s di calcolo per 45 s di partita. Il costo qui resta da misurare al passo 1.
