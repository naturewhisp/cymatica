# M4.0 — Revisione dei documenti d'ingresso (per Gemini)

## Giro 1

Sei il revisore indipendente di **M4.0** di CYMATICA: i documenti che registrano le decisioni d'ingresso di M4. Sola lettura: **non modificare file, niente commit né push, niente build**. Rispondi in italiano, con parole semplici.

- **Cartella e branch:** `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, `m4/entry`. Leggi l'ultimo commit del branch e annotalo con `git rev-parse HEAD`.
- **Cosa è cambiato:** `git diff 33b2231..HEAD`. Solo documenti. Devono comparire soltanto:
  - nuovi: [`docs/adr/0012-m4-entry-decisions.md`](adr/0012-m4-entry-decisions.md) e questo prompt;
  - modificati: specifica, `DESIGN.md`, `AGENTS.md`, [`ci.md`](ci.md), [controllo agente](agent_control_observability.md), [`deferred_decisions.md`](deferred_decisions.md), [ADR-0011](adr/0011-m3-entry-decisions.md), intestazione della [proposta](M4_Entry_Proposal.md), ultima riga del [prompt della proposta](M4_Entry_Review_Prompt.md).
- **Fonte:** la proposta approvata dal titolare, testo del commit `6268902`. L'hai già rivista: qui si controlla che sia stata **riportata bene**.
- **Non aprire:** `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`, seed 4, 5 e 6.
- **Eseguito dall'autore:** controllo di collegamenti, colonne delle tabelle e conteggio delle voci. **Non eseguito:** build e test, non applicabili a soli documenti.

**Non è in discussione:** le decisioni D-M4-01..18, approvate dal titolare con i limiti dichiarati; la regola di chiusura sul PC; l'eccezione sui `CMakeLists.txt`. Se credi che una sia sbagliata, scrivilo nelle osservazioni, non fra i difetti.

**Cosa verificare:**
1. **Fedeltà di ADR-0012.** Ogni riga di §1 e ogni numero di §3 dicono la stessa cosa della proposta? I limiti approvati ci sono tutti?
2. **Precisazioni P-14..P-17.** Le ha scritte l'autore:
   - P-14 riporta bene la tua osservazione del giro 4?
   - P-15 fa corrispondere i profili di §12.4 ai tre preset, cosa che la proposta non diceva: è giusto?
3. **Specifica.** §11.1, §12.3–§12.6, §14.5, §27.1, §31.6, §32 M4 e §36: le note di M4 contraddicono il testo che hanno intorno? In particolare:
   - §12.3, punti 2 e 4: ricerca all'indietro e minacce non allargate nel tempo;
   - §27.1: è chiaro quale limite vale per il generatore e quale per il validatore?
4. **DESIGN §6.2 e §6.2.1.** Il testo proposto è riportato alla lettera? Le altre frasi, scritte ora, promettono più di ciò che è stato approvato?
5. **AGENTS e `ci.md`.** La regola di chiusura è la stessa nei due documenti? Resta da qualche parte l'obbligo di avviare la CI completa prima di chiudere?
6. **Controllo agente.** §7, §10, §12 e §13 dicono la stessa cosa di D-M4-16?
7. **`deferred_decisions.md`.** I 27 esiti sono quelli di §3 della proposta? Le voci rinviate compaiono nella milestone giusta, sotto «Arrivano anche»? SEM-63..65 corrispondono a §3.3?
8. **ADR-0011 §6.** Oltre a S-M3-19 e S-M3-21, previsti dalla proposta, hanno un esito anche S-M3-06, 08, 14, 15, 16 e 17, che avevano M4 fra le destinazioni (AGENTS §5.3). Gli esiti sono giusti?
9. **Frasi rimaste vecchie:** altri documenti normativi dicono ancora che una di queste scelte è aperta, o il contrario di ciò che è stato deciso?

**Risposta:**
- commit letto, modello, livello di ragionamento, comandi eseguiti, cosa non hai verificato;
- esito di ogni punto, separando ciò che hai verificato da ciò che deduci;
- difetti con sigla `DIF-M40D-NN`, gravità (HIGH, MED, LOW), `file:riga`, prova e correzione proposta;
- osservazioni non bloccanti a parte;
- verdetto **OK** solo con zero difetti aperti, altrimenti **NON OK**.

## Esito del giro 1

Commit letto: `cc6fadd`. Verdetto di Gemini, ragionamento medio: **NON OK**, un difetto. Gli altri otto punti sono OK.

| Voce | Esito | Cosa è cambiato |
|---|---|---|
| `DIF-M40D-01` (MED) | **confermato** | ADR-0012, riga D-M4-10: «mezza diagonale di cella», come nella proposta. Con mezza cella non tornerebbero nemmeno gli 11,7 u di §3. L'errore era solo lì |
| Osservazione 1, changelog di DESIGN | accolta | D-M4-04 tolta dall'elenco: DESIGN non la cita |
| Osservazione 2, limiti in ADR-0012 §3 | accolta | punto 4: ritardo del segno e clip, con il rimando a SEM-64 e SEM-63. SEM-65 riguarda il punto 1 |
| Osservazione 3, controllo agente §12 e §13.5 | accolta | le due frasi dicono ora cosa è deciso, dove, e cosa resta rinviato |
| Osservazione 4, tabella di M5 | accolta | la colonna si chiama «Oggi» |

## Giro 2

Sei il revisore indipendente di **M4.0** di CYMATICA, secondo giro. Sola lettura: **non modificare file, niente commit né push, niente build**. Rispondi in italiano, con parole semplici.

- **Cartella e branch:** `C:\Users\dendo\Documents\GitHub\cymatica-wt\m3-core`, `m4/entry`. Leggi l'ultimo commit del branch e annotalo con `git rev-parse HEAD`.
- **Cosa è cambiato:** `git diff cc6fadd..HEAD`. Devono comparire solo ADR-0012, `DESIGN.md`, il [controllo agente](agent_control_observability.md), [`deferred_decisions.md`](deferred_decisions.md) e questo prompt.
- Valgono ancora la fonte, i divieti e «Non è in discussione» del giro 1.
- **Eseguito dall'autore:** controllo di collegamenti, tabelle e conteggio delle voci. **Non eseguito:** build e test, non applicabili.

**Cosa verificare:**
1. **`DIF-M40D-01`:** chiuso o aperto, con `file:riga`.
2. **Le quattro osservazioni:** sono scritte come le intendevi?
3. **Controllo agente §12:** ora dice che D-AO-01 e D-AO-02 sono decise in ADR-0003. È vero? È stata tolta la frase «i valori del tono sono proposed», e le decisioni prese sono dette `accepted for implementation`: è giusto?
4. **Difetti nuovi** portati dalle correzioni.

**Risposta:** come nel giro 1. I difetti nuovi partono da `DIF-M40D-02`. Verdetto **OK** solo con zero difetti aperti.

## Esito del giro 2

Commit letto: `36a742b`. Verdetto di Gemini, ragionamento medio: **OK**, zero difetti aperti e nessuna osservazione nuova. `DIF-M40D-01` è chiuso.

La revisione di M4.0 è finita. Dopo questo verdetto è cambiato solo questo file. M4.1 comincia solo con M4.0 su `main`.
