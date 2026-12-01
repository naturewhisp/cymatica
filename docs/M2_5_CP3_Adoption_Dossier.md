# M2.5 CP-3 — Dossier delle adozioni

- **Stato:** **approvato** dal titolare il 2026-12-01: opzione **c** per A1, opzione **ii** per A2, D1 prima di CP-4 in un solo ciclo, precisazioni del §6. Gli ADR di A1–A3 sono in [ADR-0008](adr/0008-m2-5-cp3-adoptions.md); nulla è implementato prima dell'ADR.
- **Regola (titolare, 2026-11-23):** prima tutte le indagini, poi le adozioni insieme. Lettura secondo D-M2-52 (difetto, mestiere, gusto); ruolo dell'ascoltatore agente secondo D-M2-55.
- **Fonti:** [piano di CP-3](M2_5_CP3_Expert_Plan.md) §5; ascolti dell'esperto del [2026-11-23](m2_5_cp3_expert_listening_2026-11-23.md), [2026-11-25](m2_5_cp3_expert_listening_2026-11-25.md) e [2026-11-30](m2_5_cp3_expert_listening_2026-11-30.md); ADR-0007 §8.1.
- **Distinzione chiesta dal titolare:** il §1 è ciò che si adotta ora; il §2 ciò che va al gate dell'esperto; il §3 ciò che ha un'altra destinazione e non entra in CP-3.

## 1. Da adottare ora (ognuna con il suo ADR)

| # | Candidato | Evidenza | Contratto toccato | Proposta |
|---|---|---|---|---|
| A1 | **Melodia T3**: motivo N2 di 4 battute con il suo sviluppo (forme S, S′, V, F, C/Z; cellule x, y, z; inizi sviluppati; respiro pieno nella F; B2 specchiato in B) | Terzo ascolto: J1–J5 confermate con B0 superati (ripetitività 2, «frase con inizio e fine», V riscritta preferita due volte); Gemini concorde in cieco; titolare (I9 septies) | D-M2-45 e K4: oggi il planner genera un motivo di **una** battuta e lo sviluppa per catena | Vedi §1.1 |
| A2 | **Basso**: linea propria **dentro Corpo** (opzione ii, §6.1) su una voce libera, livello −3 LU rispetto a Corpo | Esperto: «UN BASSO» (2026-11-23), livello «giusto» e distinto dalla cassa (2026-11-30); I3 bis; regola di I3 soddisfatta | D-M2-26 (riassegnazione delle voci libere), D-M2-03 (budget di 8 voci, invariato), bus di Corpo | ADR di riassegnazione delle voci, che emenda D-M2-26. **Nota:** la regola congiunta I1–I3 era fallita per 0,73 LU fra V1 e V2m; la scelta di −3 LU (I3 bis) l'ha superata, ma il criterio va riletto nell'ADR |
| A3 | **Kick ad altezza fissa Do2, click +3 dB** | I1–I2 «proponibile» (margine stretto su Q100, 0,004 in A); esperto «è giusto» in tre ascolti; «non ho gradito il cambio di nota» (2026-11-19) | Deroga alla regola «Pulso sulla tonica della sezione» | ADR con la deroga e il margine dichiarato |

### 1.1 Come portare T3 nel motore (A1): la scelta principale

| Opzione | Che cosa significa | Pro | Contro |
|---|---|---|---|
| **a** | T3 entra come **materiale d'autore della fixture**: tabella chiusa e versionata, come le alternative di D-M2-47; il planner la legge invece di generare il motivo di A, B e A′ | Riproduce esattamente ciò che l'esperto ha confermato; perimetro di M2.5; golden e misure aggiornati con motivo | La fixture smette di mostrare lo sviluppo generato dal planner; la generalizzazione resta da fare |
| **b** | Il planner impara a generare motivi di 4 battute e a svilupparli con le stesse operazioni (forme di frase, cellule ritmiche, inizi variati, respiro), e la fixture ne è un'istanza | È il percorso procedurale autentico (memoria del titolare: niente varietà fittizia) | Molto più ampio; tocca F5 e la misura 6; rischia di non riprodurre T3 e richiede un nuovo ascolto |
| **c** | **a** ora, **b** come obiettivo dichiarato di M6 (F5, generazione dei motivi) con T3 come riferimento d'ascolto | Chiude CP-3 su materiale confermato; mantiene il traguardo procedurale | Due passi |

**Proposta: c.** Le operazioni di T3 sono poche e nominate, quindi la generalizzazione in M6 ha un bersaglio misurabile; D-M2-47 aveva già scelto «il seed sceglie fra alternative d'autore» per la fixture.

## 2. Al gate dell'esperto di CP-3

| # | Che cosa | Perché |
|---|---|---|
| G1 | **W contro K4** (scarico di kick e Trama nell'ultima frase di B), 40 s di contesto, con coppia identica e duplicato | 2→3 «brusco» in sei sessioni su sei; K4 «naturale» in una sola sessione cieca di Gemini su due (I10 bis): dubbio per R4. Se l'esperto preferisce K4 e sente il passaggio naturale, K4 diventa candidata, con una maschera di Pulso sulla frase 15 (D-M2-44) |
| G2 | **Brano intero** con A1–A3 e, se G1 lo conferma, K4 | Verifica che le adozioni insieme reggano; scale confrontabili con il 2026-11-30 |

Prima del gate: due sessioni cieche di Gemini sullo stesso pacchetto (D-M2-55), che decidono solo nel loro ambito; generatore della pagina con domanda d'onestà e campi d'accesso (obbligo registrato).

## 3. Con un'altra destinazione (non entrano in CP-3)

| # | Voce | Destinazione proposta | Motivo |
|---|---|---|---|
| D1 | **Kick non «incollato» agli accenti, groove del basso** (I8; *Funky Drummer*) | Indagine d'insieme dopo la chiusura di CP-3 e **prima di CP-4**, con il direttore d'insieme (R-M25-7) | Difetto percepito, terzo rilievo; ma cambia ruoli e pattern: mescolarlo ora confonderebbe la conferma di A1–A3. Prima di CP-4 perché il congelamento del contenuto (M2.5.5) lo renderebbe più costoso. **Alternativa:** M6. Da decidere |
| D2 | Strati percussivi, batteria campionata | R-M25-9 e M7 (D-M2-53; indicazione del titolare: non anticipare) | Timbri e palette |
| D3 | LFO, saturazione, supersaw, effetti | M7; riesame a CP-4 (D-M2-53, condizione soddisfatta) | — |
| D4 | Rilascio della Trama a 80 ms, A/B di Corpo (H-03) | CP-4 | Già deciso |
| D5 | `binaural_v2` (MEAS-07) e misure della review | Prima di CP-4 | Già deciso |

## 4. Da chiudere senza adozione

| # | Voce | Esito proposto |
|---|---|---|
| C1 | Rampa di tempo (I5, I5e) | **Chiusa:** non dimostrata (4 su 6), nessun ADR su `MusicClock`. Riapertura solo se G1 fallisce e il difetto resta attribuito al tempo |
| C2 | c, motivo di 2 battute (I4+I6) | **Superata** da A1 |
| C3 | x, ritorno di registro in A′ (I5d) | **Superata:** con B2 il salto B→A′ è di 5 semitoni (era 19) |
| C4 | Casa ridotta (I9 ter), Wa, Wb, K2 (I10, I10 bis) | **Scartate** dalle loro regole |
| C5 | Accenti come scelta d'autore (I8 prototipo) | Confluisce in D1 |

## 5. Ordine proposto

1. Approvazione di questo dossier (voce per voce).
2. ADR di A1 (opzione scelta), A2 e A3; implementazione con test e golden aggiornati con motivo; misure di controllo (D-M2-30).
3. Pacchetto del gate (G1, G2): prima Gemini, poi l'esperto.
4. Chiusura di CP-3 nel registro, con l'esito del gate; poi D1 prima di CP-4.

## 6. Precisazioni dalla revisione di Gemini (2026-12-01)

Gemini approva l'impianto, l'opzione **c** per A1 e D1 prima di CP-4, con quattro precisazioni. Le ho verificate sui documenti: sono fondate.

| # | Precisazione | Verifica e conseguenza |
|---|---|---|
| P1 | **A2 tocca i quattro ruoli** di specifica (§7.1, §16, §32) e DESIGN (§8, §21.4), il budget di 8 voci (ADR-0007, «non modifica… il budget di 8 voci»), il gain staging per 2 voci per ruolo e i quattro ruoli del verificatore cieco | Vero. In più **D-M2-26** dice che la riassegnazione delle voci libere richiede un ADR dedicato **fuori da M2.5**. A2 non si adotta con un ADR ordinario: serve una scelta, vedi §6.1 |
| P2 | **A1, opzione c:** T3 entra come percorso di riferimento della tabella d'autore, **senza disattivare** il generatore a una battuta e la catena sugli altri seed (misure di lignaggio, pacchetto di diversità di M2.5.5); la specifica §32 non elenca per M6 la generazione di motivi di 4 battute | Vero: la riga M6 parla di adattamento delle frasi e del CIE. **Accolta:** l'ADR di A1 dirà che T3 è una dimensione di `fixture-variants` (alternativa d'autore), e l'obiettivo di M6 si registra con un emendamento della specifica §32, come per F5 |
| P3 | **G1:** un nuovo dubbio di Gemini su W contro K4 è atteso e **non blocca** l'invio all'esperto; le due sessioni di Gemini servono soprattutto come controllo di non regressione su G2 | **Accolta** |
| P4 | **A3:** il margine su Q100 va rimisurato con il basso attivo nella versione integrata in C++, con picco e limiter (D-M2-10) | **Accolta** come criterio dell'ADR di A3 |
| D1 | Indagine d'insieme **prima di CP-4, limitata a un solo ciclo pre-registrato**: se una griglia d'accenti condivisa non risolve al primo giro, il resto va a M6. Groove e interplay sono fuori dall'ambito di Gemini (R6): decide l'esperto | **Accolta** come destinazione di D1 |

### 6.1 Come portare il basso nel motore (A2): scelta da fare

| Opzione | Che cosa significa | Contratti |
|---|---|---|
| **i** | Quinto `MusicRole` pubblico | Emendamenti di specifica e DESIGN (ruoli), budget di voci da 8 a 10, gain staging, verificatore e AC-AO-02 a cinque ruoli |
| **ii** | **Voce di basso dentro Corpo:** sul piano del gioco resta Corpo (DESIGN §21.4, «Corpo segue il basso continuo»); nell'audio è una linea propria su una delle voci libere (oggi 3 su 8 non sono usate), con il suo bus e il suo livello | ADR dedicato di riassegnazione delle voci, che **emenda D-M2-26** («fuori da M2.5»); budget di 8 voci invariato; specifica e DESIGN invariati |

**Proposta: ii.** Mantiene i quattro ruoli e le 8 voci, e corrisponde a ciò che l'esperto ha sentito (una linea propria sotto Corpo). La voce bassa attuale della diade di Corpo **resta com'è** (titolare, 2026-12-01): c'era nel brano W confermato dall'esperto. Nell'ADR: uno slot monofonico dedicato al basso, che non ruba mai le voci della diade; il sotto-bus del basso conserva il comportamento di W (senza ducking) prima di sommarsi a Corpo; margine pre-master verificato con diade e basso attivi insieme.
