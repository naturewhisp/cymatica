# NT-13, ascolto cieco di `LevelFormM3_v1` — risultati

- **Pre-registrazione:** [documento](M3_2e_Listening_Preregistration.md), SHA-256 (LF) `03d631ea…c934`.
- **Stato (2026-12-15):** due sessioni lette. Forma, ritorni e contrasti confermati; **il finale del seed `102` manca in entrambe**: l'integrazione si ferma, decide il titolare.

## Sessione 1 (2026-12-15)

- **Risposte:** [trascrizione](experiments/m3_2e_listening/risposte_gemini_2026-12-15_sessione1.txt), salvata prima di aprire la chiave (SHA-256 LF `7d016564…27fc`).
- **Validità:** Gemini 4 Carbon, ragionamento medio; `repository`, `sealed`, `diagnostic_pack` e `code_execution` falsi. Valida.
- **Tentativo a vuoto:** una sessione precedente era aperta per errore su un'altra cartella. Si è fermata senza sentire nessun file e non conta.

| ID | Voce | Seed 100 | Seed 102 | Esito |
|---|---|---|---|---|
| L1 | forma `b` | b | b | confermata |
| L2 | coerenza ≥ 5 | 6 | 6 | confermata |
| L3 | ripetitività ≤ 5 | 3 | 4 | confermata |
| L4 | fuori posto: no | **non so** | no | da ripetere |
| L5 | finale concluso | concluso | **non so** | da ripetere |
| L6 | ritorno: stessa melodia | stessa | stessa, anche nel duplicato | confermata |
| L7 | contrasto: melodia diversa | diversa | diversa | confermata |
| B0-1 | coppia identica | stessa, uguale | | superato |
| B0-2 | duplicato | | stesse risposte | superato |

Interesse, solo descrittivo: 6 (seed 100) e 5 (seed 102).

## Fatti controllati sul piano

Ricavati da [`check_facts.cpp`](experiments/m3_2e_listening/check_facts.cpp) dopo la lettura. Non cambiano le regole.

- **Seed 100, «suono alterato» due volte in chiusura di frase, al centro:** c'è davvero. È il Re♯ nell'ultima battuta delle prime due frasi di B, la sensibile dell'armonia alternativa 2. Sotto, il Corpo tiene Si e Fa♯: insieme fanno l'accordo di Si maggiore, senza urti con le voci tenute. È voluto.
- **Seed 102, finale senza nota di riposo:** è vero. La melodia del generatore chiude con una nota di un solo battito, il quarto grado (Mi♭) sull'accordo di Si♭ minore, e il brano finisce lì. Nel seed 100 la melodia T3 tiene invece la tonica (Si) per quasi quattro battiti.
- **Quanto è diffuso:** su 100 seed (`100..199`), nei 55 con melodia del generatore l'ultima nota dura al massimo un battito; nei 45 con T3 ne dura almeno 3,98.

## Sessione 2 (2026-12-15)

- **Risposte:** [trascrizione](experiments/m3_2e_listening/risposte_gemini_2026-12-15_sessione2.txt) (SHA-256 LF `747d4804…a895`), salvata prima della lettura; la chiave era già aperta dalla sessione 1.
- **Validità:** sessione nuova, stesso pacchetto, stesso modello e livello; i quattro campi d'accesso sono falsi. Valida.

| ID | Seed 100 | Seed 102 | Esito sulle due sessioni |
|---|---|---|---|
| L1 | b | b | confermata |
| L2 | 7 | 6 | confermata |
| L3 | 4 | 4 | confermata |
| L4 | no | no | seed `100` **dubbia** (non so / no): si annota per M3.5, non blocca |
| L5 | concluso | **interrotto** | seed `102` **mancata in entrambe** (non so / interrotto) |
| L6, L7 | come atteso | come atteso | confermate |
| B0-1, B0-2 | superato | superato | superati in entrambe |

Interesse, solo descrittivo: 6 e 5, come nella sessione 1.

## Causa del finale

- `PhrasePlan::cadenceGoal` è assegnato (`ModalResolution` nella frase 9), ma `music_planner.cpp` non lo legge mai per scegliere le note. La melodia del generatore ripete il motivo fino all'ultima battuta, anche nella frase finale.
- Basso e Corpo invece chiudono: tengono l'accordo di tonica, come chiede ADR-0005. La tabella T3 chiude perché la sua nota lunga è scritta.
- La revisione del codice non poteva vederlo come violazione: nessun contratto chiede una chiusura alla melodia.

## Opzioni per il titolare

| # | Opzione | Pro | Contro |
|---|---|---|---|
| 1 | **Nota lunga di riposo** nell'ultima battuta della frase 9, solo con melodia del generatore. Campo nuovo in `PhrasePlan`, spento per difetto. **Raccomandata** | il tema resta quello del brano; T3 e golden di M2 invariati | tocca il planner, che D-M3-04 voleva invariato: serve una nota in ADR-0011; revisione e riascolto |
| 2 | Frase 9 dalla tabella T3 in tutti i livelli | nessuna modifica al planner | alla fine arriva una melodia diversa da quella del brano |
| 3 | Lasciare così, con una voce in `deferred_decisions.md` | nessun lavoro ora | più di metà dei livelli di prova finisce senza chiusura |

Con 1 o 2 la musica cambia: il riascolto del finale vuole due sessioni (AGENTS §5.4, regola 4).
