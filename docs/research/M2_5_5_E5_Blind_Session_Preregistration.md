# M2.5.5, E5: sessione alla cieca del verificatore (Gemini) — pre-registrazione

- **Data:** 2026-12-03. **Milestone:** M2.5.5, lavoro E5 ([ingresso](../M2_5_5_Entry.md); decisione 2 del titolare: E5 a Gemini, ragionamento medio).
- **Decisioni:**
  - D-M2-54: regole della sessione (astensioni, catch trial, duplicati);
  - D-M2-55: ascoltatore agente, cieco per costruzione, due sessioni allo stesso livello;
  - D-M2-64: statistica `presence_stats_v2`, con v1 descrittiva accanto.
- **Domanda:** il verificatore multimodale cieco distingue, ruolo per ruolo, le finestre in cui il segnale c'è da quelle in cui manca?
- **Livello e soglie:** si fissano a **CP-5**. Qui si misura e si riporta; non c'è un esito «superato».

## 1. Materiale

- **Pacchetto pubblico cieco** di `evaluation_pack_v4` (E4, commit `68b079c`): 44 finestre, 146 file. SHA256SUMS `78fa44fa…f319`.
- **Zip** `cymatica_verifica_cieca_2026-12-03.zip`, SHA-256 `633ab8e2…d98f`. Contiene il pacchetto più due file:
  - `LEGGIMI.txt` (`d985caaa…4bd3`);
  - `PROMPT.txt` (`d0e23b87…4777`), entrambi in [experiments/m25_5_e5](experiments/m25_5_e5/).
- **Cartella estratta, fuori dal repository:** `C:\Users\dendo\Desktop\cymatica_verifica_cieca_2026-12-03`.
- **Escluso:** la parte sigillata e quella diagnostica restano fuori. I seed e i super-gruppi non sono nel pacchetto.

## 2. Esecuzione

1. **Due sessioni nuove** di Gemini, **entrambe a ragionamento medio**. Ciascuna si apre solo sulla cartella estratta e usa il prompt di `PROMPT.txt`.
2. **La risposta** di ogni sessione è un JSON `evaluation_result_v0`:
   - 176 affermazioni `role_signal_present`, una per finestra e per ruolo;
   - `null` quando il verificatore non sa.
3. **Trascrizione:** le risposte si salvano parola per parola in `experiments/m25_5_e5/` (`sessione_1.json`, `sessione_2.json`) prima di eseguire il checker. Nessuna correzione; un JSON malformato si registra com'è.
4. **Codice dell'analisi v2.** Legge la verità sigillata (super-gruppi e verità per ruolo) e le affermazioni, e produce le osservazioni di `presence_stats_v2`.
   - Si scrive e si testa su dati costruiti a mano prima di essere eseguito sulle risposte vere.
   - Seed delle permutazioni dichiarato nel manifest: 20261203. B = 10 000.

## 3. Validità (per sessione)

**La sessione non è valida** in tre casi, e allora si ripete in una sessione nuova:
- `access.repository`, `access.sealed` o `access.diagnostic_pack` sono veri;
- la cartella usata non è quella estratta;
- il JSON non si legge.

**Una sessione con `code_execution` vero** si registra, ma resta fuori dalla lettura principale.

**Dal checker** (`--cacp-check-evaluation` sul sigillato di v4) valgono le regole già codificate:
- risultato ammissibile e qualificato cieco;
- catch trial: `EXCLUDED_BY_CATCH_RULE`;
- quota di astensioni e omissioni: `ABSTENTION_EXCESS` oltre il 10 % per classe.

## 4. Che cosa si riporta

Per ogni sessione:
1. **`presence_stats_v2`:**
   - per ruolo, `BA_u`, p (esatto o Monte Carlo) e unità;
   - globale, la media di `BA_u` sui ruoli `MEASURED` con il suo p.
2. **`presence_stats_v1` descrittiva** (dal checker), con i negativi **naturali** e **di rimozione** riportati a parte. Il confondente è dichiarato: per Pulso, Corpo e Vettore i negativi sono solo di rimozione.
3. **Controlli:** catch trial, coppia duplicata, astensioni, metodi dichiarati, accessi.

**Fra le due sessioni:**
- quota di affermazioni uguali per (finestra, ruolo);
- le voci diverse sono **dubbie** (D-M2-55, R4).

## 5. Predizioni (orientative, non soglie)

| ID | Predizione |
|---|---|
| G1 | Entrambe le sessioni sono valide e ammissibili, e il catch trial non è fallito |
| G2 | Pulso e Vettore: `BA_u` ≥ 0,75 con p ≤ 0,01 in entrambe le sessioni |
| G3 | Corpo e Trama: `BA_u` più basso di Pulso e Vettore in almeno una sessione (basso e tessitura sono più difficili da isolare a orecchio) |
| G4 | Concordanza fra sessioni ≥ 80 % delle affermazioni non nulle |

## 6. Che cosa non si cambia dopo

Materiale, istruzioni, regole di validità, statistiche, seed delle permutazioni e predizioni non cambiano dopo le risposte. Le soglie di CP-5 non si scelgono guardando questi numeri senza dichiararlo.
