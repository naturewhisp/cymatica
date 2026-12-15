# NT-13, ascolto cieco di `LevelFormM3_v1` — risultati

- **Pre-registrazione:** [documento](M3_2e_Listening_Preregistration.md), SHA-256 (LF) `03d631ea…c934`.
- **Stato:** sessione 1 letta il 2026-12-15; **serve la sessione 2**, come prevede la regola.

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
