# Proposta D-M2-55 — Gemini come ascoltatore agente e ripartizione del lavoro

- **Stato:** **approvata** dal titolare il 2026-12-01. Applicata: AGENTS §5.4, P-M25-03 §1, ADR-0007 D-M2-55.
- **Origine:** idea del titolare (2026-12-01) dopo il terzo ascolto: usare Gemini per prendere le decisioni musicali su ciò che sente, così da arrivare all'esperto con un lavoro completo e un gate finale; da M3 la parte musicale a Gemini e quella grafica a Claude, intercambiabili altrove e revisori l'uno dell'altro.
- **Evidenza:** [terzo ascolto](m2_5_cp3_expert_listening_2026-11-30.md), §5 e §7. Una sessione: 16 risposte chiuse su 17 uguali a quelle dell'esperto, coppie identiche nei verdetti, controlli B0 superati; altezze e armonia riconosciute bene, registro e istanti meno affidabili (circa 1 s); sottostima della stanchezza (2 contro 4) e dell'interplay fra kick e accenti, che Gemini stesso ha indicato come limiti.
- **Cecità della sessione del 2026-11-26:** verificata dal titolare sul ragionamento e sul log d'accesso ai file: Gemini ha usato solo lo zip e la pagina, senza leggere chiave, ipotesi o registro.
- **Regole toccate:** D-M2-51 e D-M2-52 (peso dell'esperto, classi delle indicazioni), D-M2-53 (Gemini non usato come ascoltatore), D-M2-30, P-M25-03, AGENTS §5.1 (l'evidenza umana richiesta non si sostituisce), §5.1.1 (revisione indipendente), D-M2-54 (verificatore).

## 1. Ruolo

Gemini diventa **ascoltatore agente**: il primo giudice di ciò che può sentire. L'esperto resta il **gate** a ogni checkpoint e il giudice dei punti che Gemini non copre o su cui dichiara dubbio. Emenda D-M2-53 nella parte «Gemini non è usato come ascoltatore».

## 2. Regole

| # | Regola |
|---|---|
| R1 | **Cieco per costruzione.** Ogni ascolto si fa in una sessione nuova con il solo pacchetto (zip e pagina), senza accesso al repository, a chiavi, ipotesi o registro. L'accesso si dichiara con i campi del verificatore (`repository`, `sealed`, `diagnostic_pack`, `code_execution`); il titolare conserva il log. La sessione che ascolta non è quella che ha scritto il materiale |
| R2 | **Stesso protocollo degli umani.** Pre-registrazione con hash, controlli B0 (coppia identica, duplicato), risposte trascritte prima di aprire la chiave, lettura secondo D-M2-52 |
| R3 | **Onestà.** «Non so» è sempre ammesso; si separa ciò che si sente da ciò che si deduce; nessuna nota, istante o causa inventati per sembrare precisi; si dichiara ogni strumento usato; si riportano i propri limiti. Il pacchetto lo chiede esplicitamente |
| R4 | **Due esecuzioni.** Ogni ascolto si ripete in due sessioni nuove. Le voci che non coincidono sono dubbie |
| R5 | **Ambito delle decisioni.** Gemini decide da solo scelte intermedie e reversibili fra candidati: forma, frasi, melodia, altezze, armonia, ripetitività, passaggi. Esito: `accepted for implementation`, mai `validated` |
| R6 | **Fuori ambito**, all'esperto o aperto: stanchezza e sensazione d'insieme, interplay ritmico e groove, registro e timbro, istanti più precisi di 1 s, click e transitori brevi, ogni voce dichiarata dubbia o non coincidente in R4 |
| R7 | **Gate dell'esperto.** A ogni checkpoint l'esperto ascolta il risultato con il protocollo P-M25-03. Una sua indicazione contraria riapre la decisione; vale D-M2-52 |
| R8 | **Taratura.** A ogni gate si confrontano voce per voce Gemini e l'esperto. Se la concordanza sulle voci chiuse scende sotto l'80 % in un gate, l'ambito di R5 si riduce alle voci concordanti fino al gate successivo |
| R9 | **Nessuno giudica da solo il proprio lavoro.** Il materiale scritto da Gemini è valutato da un'altra sessione cieca e dall'esperto al gate; lo stesso vale per Claude sulla grafica |
| R10 | **Riservatezza.** Mai inviare la produzione dell'esperto, chiavi, nomi o materiale non nostro; solo pacchetti generati dal repository |
| R11 | **Evidenza umana.** Dove specifica, DESIGN o AGENTS chiedono un ascolto o un playtest umano, l'ascolto agente non lo sostituisce |

## 3. Ripartizione del lavoro (da M3)

| Area | Responsabile | Revisore |
|---|---|---|
| Musica: composizione, forma, timbri, ascolti agente | Gemini | Claude (misure, contratti, codice) ed esperto al gate |
| Grafica: VisualProbe, fotogrammi, accessibilità visiva | Claude | Gemini |
| Altro (runtime, misure, CACP, documenti) | intercambiabili | l'altro agente |

Valgono per entrambi AGENTS, la specifica e DESIGN; ogni passaggio di consegne è un documento nel repository. La revisione indipendente di AGENTS §5.1.1 si fa con l'altro agente.

## 4. Che cosa cambia

- **AGENTS.md:** nuovo §5.4 «Ascoltatore agente» (R1–R11) e la ripartizione del §3 come riferimento.
- **P-M25-03:** partecipanti (ascoltatore agente accanto all'esperto e al secondo ascoltatore), domanda d'onestà nella pagina, campi d'accesso nel modulo.
- **ADR-0007:** riga D-M2-55; emenda D-M2-53 e precisa D-M2-51/52.
- **Fino a M3:** Gemini è ascoltatore agente; la ripartizione del lavoro parte da M3.

## 5. Alternative scartate

- **Gemini solo descrittivo** (com'era): spreca un canale che sente ciò che Claude non sente.
- **Gemini al posto dell'esperto:** contrario ad AGENTS §5.1 e ai limiti misurati (stanchezza, interplay).
- **Un solo ascolto per prova:** un modello può rispondere diversamente a ogni esecuzione (R4).

## 6. Precisazioni dopo la revisione di Gemini del commit 2535a5c (2026-12-01)

| # | Rilievo di Gemini | Esito |
|---|---|---|
| P1 | Una sessione aperta sul workspace del repository carica `AGENTS.md` e lascia il repository leggibile: la cecità sarebbe solo per disciplina | **Applicata a R1:** lo zip si estrae in una cartella **fuori dal repository**, e la sessione d'ascolto si apre **solo su quella cartella**. Una sessione aperta sul repository non vale come ascolto cieco |
| P2 | Il §4 prevede la domanda d'onestà nella pagina e i campi d'accesso nel modulo, ma il commit ha aggiornato solo l'elenco dei partecipanti | **Corretto:** P-M25-03 §1 ora li descrive; il generatore della pagina li riceve **prima del prossimo pacchetto** (obbligo di consegna: senza, il pacchetto non parte) |
| P3 | R8: sulle scale 1–7 uno scarto di un punto dallo stesso lato della soglia è accordo, non disaccordo | **Approvata dal titolare (2026-12-01), vale per R8:** una scala concorda se le due risposte stanno dallo stesso lato della soglia pre-registrata; senza soglia, se distano al massimo 1 punto. Le voci categoriche concordano solo se uguali. Ricalcolato sul terzo ascolto: 17 voci su 17 con soglia (ripetitività 2 e 3 entrambe ≤ 4; interesse 5 e 6 entrambi ≥ 5), stanchezza 4 contro 2 discordante |
| P4 | Brano intero più coppie brevi da 16–20 s ha dato risultati netti; cinque brani lunghi quasi uguali appiattivano le differenze | **Pratica registrata in P-M25-03:** per forma e ripetitività il brano intero, per i dettagli locali coppie brevi. Indicazione di metodo, non una regola |

Gemini dice anche che il «simile ma diversa» del terzo ascolto viene da un effetto memoria della stessa conversazione: è un motivo in più per R4 (sessioni nuove).

## 7. Prima applicazione (I10, 2026-12-01)

- **Apertura della sessione cieca:** il messaggio d'apertura elenca i nomi dei file e chiede di leggerli senza usare il terminale; altrimenti un semplice elenco della cartella fa dichiarare `code_execution: true`.
- **R4:** entrambe le sessioni devono essere fuori dal progetto. Una sessione nel progetto non conta, nemmeno come seconda.
- **Risoluzione:** differenze limitate alla Trama per pochi secondi sono rimaste sotto soglia; Gemini ha detto «non so» invece di inventarle (R3). Per varianti così sottili l'ascoltatore agente non decide.

## 8. Taratura in corso (I10 bis, 2026-12-01)

Prime due sessioni cieche valide sullo stesso pacchetto: una accurata su ogni fatto verificabile, l'altra con due errori di fatto (pausa inesistente, accelerazione al posto di un rallentamento). La regola R4 ha funzionato: il giudizio non coincidente non è diventato una decisione. Il cambio di tempo, in tre sessioni su tre, non è stato colto. **Approvato dal titolare (2026-12-01):** i cambi di tempo sono fuori ambito (R6) finché un ascolto cieco non dimostri il contrario.

## 9. Livello di ragionamento (2026-12-02)

Nel controllo cieco di chiusura di CP-3 ([risultati](research/M2_5_CP3_Gemini_Check_Results.md)) la sessione a ragionamento basso ha dato quattro istanti sbagliati con sicurezza (R3); quella a ragionamento medio ha dichiarato «non so». Con livelli diversi, inoltre, la concordanza di R4 e R8 confronta due strumenti diversi. **Da allora le due sessioni usano lo stesso livello, medio**, e il livello si registra con le risposte. Su proposta di Gemini, con il via libera del titolare. Una coppia sola non prova che il medio sia migliore: si riesamina alla taratura del gate successivo.

## 10. Una sola sessione per i controlli (2026-12-10)

**Approvata dal titolare, modifica R4.** Basta una sessione quando l'ascolto è un controllo, non sceglie fra versioni, e dopo è già previsto un ascolto umano. La seconda si fa solo se la prima segnala un problema o risponde «non so» su una voce pre-registrata. Se l'ascolto decide o può cambiare la musica, le sessioni restano due. Prima applicazione: NT-13.

Motivo: le sessioni costano tempo, e in E5 la concordanza è stata di 173 voci su 176. Limite: E5 misurava la presenza dei ruoli su un brano; sulla forma, in I10 bis (§8), una sessione su due aveva sbagliato due fatti. Con una sola sessione un difetto non notato emerge più tardi, all'ascolto umano: per NT-13, M3.5 e il gate dell'esperto in M6. Il resto di D-M2-55 non cambia.

## 11. Una risposta vince su un «non so» (2026-12-16)

**Regola del titolare, precisa R4.** Con due sessioni valide:

| Sessione A | Sessione B | Vale |
|---|---|---|
| una risposta | la stessa | la risposta |
| una risposta | «non so» | la risposta, **favorevole o contraria** |
| una risposta | una risposta diversa | dubbia |
| «non so» | «non so» | dubbia |

Vale per tutte le voci chiuse, controlli B0 compresi: una coppia identica detta «uguali» da una sessione e «non so» dall'altra è superata. Non cambia la regola di §10: con una sola sessione, un «non so» su una voce pre-registrata chiede ancora la seconda.

Motivo: «non so» è un'astensione onesta (R3), non un parere contrario. Limite: il risultato poggia su una sessione sola, quindi nei risultati si scrive quale delle due si è astenuta. Prima applicazione: [NT-13, secondo ascolto](research/M3_2e_Listening2_Results.md).
