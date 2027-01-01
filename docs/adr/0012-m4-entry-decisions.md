# ADR-0012 — Decisioni d'ingresso di M4 (D-M4-01..18)

- **Stato:**
  - D-M4-01..07: decise dal titolare il 2027-01-01.
  - D-M4-08..18: `accepted for implementation`, approvate dal titolare il 2027-01-01 con i limiti dichiarati (§3).
  - Nessun valore è `validated`. Le precisazioni di §2 sono di chi scrive, salvo dove è indicato il titolare.
  - Revisione della proposta: **OK di Gemini al giro 4**, sul commit `6268902` ([prompt ed esiti](../M4_Entry_Review_Prompt.md)). Revisione di questo ADR: [prompt](../M4_0_Review_Prompt.md).
- **Data:** 2027-01-01. **Milestone:** M4, sotto-fase M4.0. **Autore:** Claude.
- **Relazioni:**
  - riassume la [proposta d'ingresso](../M4_Entry_Proposal.md), senza copiarne i dettagli;
  - risponde alle open question 5, 6 e 7 della specifica per la parte di M4;
  - chiude D-AO-04 ([controllo agente](../agent_control_observability.md) §12);
  - non cambia [`PlayerProfile_v1`](../player_contract_m1.md), i contratti di M2, gli ABI audio né i golden.

**Come leggerlo.** Fa fede la [proposta](../M4_Entry_Proposal.md) nel testo approvato, commit `6268902`: lì stanno valori, unità, misure e alternative. Se questo riassunto e la proposta non coincidono, vale la proposta. Fa eccezione §2, che vale sulla proposta.

## 1. Le decisioni

### 1.1 Del titolare

| ID | Scelta | Perché |
|---|---|---|
| **D-M4-01** | Un segno nuovo non toglie mai l'ultima uscita a chi ne aveva ancora una. Vale da ogni punto libero, anche con il dash in ricarica, a ogni difficoltà | Chi non conosce il livello non sa cosa arriva |
| **D-M4-02** | In Assistito e Standard l'uscita è sempre a piedi; il dash può servire solo da Intenso | Chi non padroneggia il dash deve poter giocare Standard |
| **D-M4-03** | Tempo di reazione `R = 2 s × 2^(−livello/4)`, livelli 0–10. In M4 tre preset: Assistito 4 (1,00 s), Standard 6 (0,71 s), Intenso 8 (0,50 s) | Una scala larga, da salire un po' alla volta |
| **D-M4-04** | Solo varianti gentili dei dieci pattern di oggi, uno per slot | Regola e contenuti nuovi insieme nasconderebbero l'origine dei difetti |
| **D-M4-05** | Muri controllati solo nei test. Da M5 il dash attraverserà solo i muri segnati | Resta aperta la possibilità di percorsi alternativi |
| **D-M4-06** | Giocatore simulato: una prova breve, poi si vede | Prova in fretta molte alternative e scova difetti. Non giudica il gioco da solo |
| **D-M4-07** | Al posto di un pattern non sicuro, uno più semplice sugli stessi accenti; la pausa è l'ultima scelta | L'arena non si svuota mentre la musica continua |

### 1.2 Tecniche

| ID | Scelta | Perché |
|---|---|---|
| **D-M4-08** | La regola si controlla a ogni segno, per ogni valore di ricarica, fino a `F = R + 7 tick`. Chi si accende entro `F` dal proprio segno è rifiutato | Ogni ondata ha il suo segno; chi ha appena usato il dash non è sempre il caso peggiore |
| **D-M4-09** | Ricerca all'indietro su griglia da 2 o 4 u, a passi di 4 o 8 tick. In M4.1 si misura il costo, a fine M4.2a si sceglie | Una sola ricerca risponde per tutti i punti |
| **D-M4-10** | Spostamenti controllati su tutto il tratto, minacce allargate di mezza diagonale di cella, garanzia con margini dichiarati di spazio e di tempo | Ciò che la griglia non vede va dichiarato e contato |
| **D-M4-11** | Si controlla la scena intera, e si ricontrollano tutti i segni dal primo del candidato in poi | Due pattern validi da soli possono non esserlo insieme |
| **D-M4-12** | Lavoro a porzioni sul thread che già pianifica: 0,5 ms per tick, contati in operazioni. Limite raggiunto = `unknown` = rifiutato | Stesso seed, stesso esito su ogni PC |
| **D-M4-13** | Vince il primo candidato accettato; dopo 4 rifiuti la scorta, poi la pausa. Catalogo con schema 2, a intervalli per preset | Il punteggio non fa mai passare un rifiutato |
| **D-M4-14** | Guard prima di ogni segno, con impronta della scena. Dopo il segno la minaccia si dissolve solo per guasto tecnico | Il guard non salva da un errore di gioco |
| **D-M4-15** | Scorta con le famiglie di oggi, agganciata a un ruolo musicale adatto | Il ruolo che guida un pattern può tacere |
| **D-M4-16** | D-AO-04: scenari `.cymtest`, clip rifatte dalla partita registrata, al massimo 8 per partita e 256 MB l'una, nessuna maschera di collisione | Le clip non toccano il gioco mentre si gioca |
| **D-M4-17** | `FairnessMetrics` e spiegazione di ogni rifiuto. `min_safe_area` diventa una misura | Un rifiuto senza motivo non si può correggere |
| **D-M4-18** | Versioni e difficoltà nella partita registrata; versione diversa o campo sconosciuto = rifiutata. Le partite di M3 si rileggono con `e659a9b` | Una rilettura riuscita per caso non prova niente |

### 1.3 Contratti, verifica e sotto-fase

| ID | Contratti toccati | Come si verifica | Dove |
|---|---|---|---|
| D-M4-01, D-M4-02 | DESIGN §6.2.1; esito del validatore | Scene con risposta nota, dash pronto e in ricarica; zero violazioni sui livelli accettati, entro la garanzia di D-M4-10 | M4.2a, M4.2b, M4.4 |
| D-M4-03 | Livello nella configurazione e in `RunRecord` | Scene appena sopra e sotto R; mai accettato a un R più grande e rifiutato a uno più piccolo | M4.2b, M4.3 |
| D-M4-04 | `data/patterns/` | Controlli del catalogo; livello minimo misurato | M4.2d |
| D-M4-05 | — (muri dei test) | Scene costruite con muri fermi e solidi | M4.2b |
| D-M4-06 | — (programma separato) | Prove P1 e P3, con soglie scritte prima | M4.2c, M4.4 |
| D-M4-07, D-M4-15 | Schema 2 del catalogo, emettitore | Rifiuto forzato: arriva la scorta, poi la pausa; ascolto e visione (AGENTS §5.4) | M4.1, M4.2d, M4.3 |
| D-M4-08, D-M4-10, D-M4-11 | Modulo nuovo `engine/fairness/` | Casi di §4.2 della proposta; riferimento a 0,5 u e 1 tick | M4.2a, M4.2b |
| D-M4-09 | — | Costo delle quattro combinazioni; poi confronto col riferimento fine | M4.1, M4.2a |
| D-M4-12 | Specifica §27.1 | p50, p95, p99 e massimo per decisione e per tick, a 40, 150 e 300 BPM | M4.1, M4.3 |
| D-M4-13 | `schema_version` 2 dei pattern | File sbagliati rifiutati col motivo; i dieci pattern passano allo schema 2 senza cambiare valori | M4.1, M4.3 |
| D-M4-14 | `SafetyIntervention` nella partita registrata | Guasti iniettati; tempo per tick | M4.3 |
| D-M4-16 | `.cymtest`, manifest delle clip | AC-AO-04: hash coerenti, rifiuti, esportazione spenta e accesa, buchi dichiarati | M4.2e, che aggiorna anche la skill `cacp-testing` |
| D-M4-17 | `FairnessMetrics` | Valori noti su scene semplici; un rifiuto riletto col motivo | M4.2a |
| D-M4-18 | `RunRecord` | Versione diversa e campo sconosciuto rifiutati | M4.1 |

Criteri di accettazione A-1..A-10: proposta §1.2. Ordine delle sotto-fasi, autori e revisori: §5.1. File condivisi: §5.3.

## 2. Precisazioni

La numerazione continua quella di ADR-0011 §2.

| ID | Punto | Cosa vale | Perché |
|---|---|---|---|
| **P-14** | Misura dei composti in M4.2f: un pattern che non passa da solo nemmeno a 16 sedicesimi non ha un preavviso di partenza | Resta contato come **uscita persa** già da solo e **non entra** nella misura dei composti. Il rapporto dice quanti sono. **M4.2f non si chiude senza averlo verificato** | Osservazione di Gemini al giro 4, portata qui su richiesta del titolare |
| **P-15** | La specifica §12.4 elenca cinque profili di controllo; la proposta ne usa altri nomi | I profili principiante, standard ed esperto diventano i tre preset: cambiano R e l'uso del dash. «Senza dash» vale per Assistito e Standard, «con la ricarica vera» per Intenso. Le mosse sono solo quelle possibili anche da tastiera | Evita due scale di abilità diverse |
| **P-16** | La proposta parla al futuro di ciò che M4.0 scrive, per esempio in §3 e §6.2 | Il testo approvato resta com'è: cambia solo l'intestazione | Si deve poter confrontare con ciò che è stato rivisto |
| **P-17** | Inizio dei lavori | M4.1 e M4.2c cominciano solo con M4.0 su `main`. Le cartelle (proposta §5.4) si rinominano dopo l'unione, a chat ferme | Titolare, 2027-01-01 |

## 3. Limiti approvati

Sono parte dell'approvazione: chi lavora a M4 li dichiara nei risultati e non li nasconde.

1. **D-M4-01 ha un limite tecnico.** Il validatore non garantisce l'uscita a chi può salvarsi solo:
   - in un passaggio più stretto dei margini: in un corridoio dritto fra minacce ferme, sotto circa 11,7 u con la griglia da 2 u o 17,3 u con quella da 4 u;
   - con un tempismo più preciso di 0,07 s, o 0,13 s con il passo di 8 tick;
   - con un dash che finisce contro il bordo o lo sfiora.

   Questi casi si contano a parte e si portano al titolare.
2. **Il costo non è misurato.** 0,5 ms per tick e i totali per slot sono conti. Superano i limiti del generatore in §27.1, per scelta.
3. **I preavvisi di oggi sono spesso troppo corti:** tutti in Assistito, la maggior parte in Standard, alcuni in Intenso ai tempi più veloci.
4. **Sono sperimentali** R, i margini, le soglie di ritardo del segno, i limiti delle clip, i 4 candidati per slot. Due conseguenze pratiche:
   - un segno in ritardo fino a 15 tick non ferma la partita, e in Intenso toglie fino a un quarto del tempo di reazione (D-M4-14, SEM-64);
   - le clip rifatte dalla partita registrata non mostrano i ritardi e le immagini saltate dello schermo (D-M4-16, SEM-63).
5. **Un livello accettato non è per questo leggibile o divertente:** lo giudica chi gioca.

**Si torna dal titolare:** dopo M4.1, se il costo non ci sta; alla fine di M4.2a, se serve la griglia da 4 u; **sempre** dopo M4.2f, con i numeri su Standard. M4.2d non comincia prima della sua risposta. D-M4-02 si riapre solo per le uscite perse, mai per un preavviso corto.

## 4. Open question

| Domanda | Risposta in M4 | Cosa resta |
|---|---|---|
| Specifica §36.5, commit horizon | D-M4-12: l'anticipo di D-M3-07 resta; il margine di 200 ms si ricalibra col costo misurato | Valore nuovo in M4.3 |
| Specifica §36.6, griglia di raggiungibilità | D-M4-09: 2 o 4 u, 4 o 8 tick | Scelta a fine M4.2a |
| Specifica §36.7, dash obbligatorio per preset | D-M4-02: solo da Intenso | Taratura in M5 |
| D-AO-04, scenari e clip | D-M4-16 | Cattura durante il gioco in M5 (SEM-63) |

## 5. Alternative considerate

Sono nella proposta, accanto a ogni decisione. Quelle scartate **solo per semplificare** stanno in [`deferred_decisions.md`](../deferred_decisions.md): le tre nuove sono SEM-63..65.

Per questo documento vale la scelta di ADR-0011 §5: un solo ADR, che non copia i valori.

## 6. Registro dei suggerimenti degli esperti

**Da M4 i suggerimenti nuovi entrano qui** (AGENTS §5.3), con la sigla `S-M4-NN`. Le voci di M3 restano in [ADR-0011](0011-m3-entry-decisions.md) §6, con il loro esito.

| Voce | Da chi | Suggerimento | Destinazione | Esito |
|---|---|---|---|---|
| — | — | nessuno finora | — | — |
