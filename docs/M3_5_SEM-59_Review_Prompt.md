# Revisione: SEM-59, dissolvenza delle ultime note

Per Gemini, sessione nuova, nella cartella `m3-core`, sotto il blocco «Revisore» di [M3_2_Start_Prompts.md](M3_2_Start_Prompts.md). Autore: Claude. Non sostituisce la revisione finale di M3.

```text
Revisione di una modifica al suono, branch m3/gate, codice in bef5949 e de82762. Leggi:
  git diff b87e40c de82762 -- engine apps tests
  docs/adr/0011-m3-entry-decisions.md, P-13
  docs/M3_5_Dossier.md §9, «Finale tagliato»

La scelta del titolare (dissolvenza di 3 s) non è in discussione. Controlla come è fatta:
1. Tempo reale: nel callback nessuna allocazione, attesa o ciclo nuovo. Il flag viaggia nell'evento: c'è un solo produttore e nessun dato condiviso senza protezione?
2. Quali note sfumano: solo quelle che arrivano alla fine della forma, mai il basso, mai durante il brano. Anche dopo requestTempoMap, che sposta la fine? Il voice stealing e la nota seguente sulla stessa voce restano corretti?
3. Stop 3 s dopo la fine: voci già spente in quel momento? Pausa chiesta appena prima o durante la dissolvenza? Cambio di tempo?
4. Fine della partita: `over()` al posto di `stopped()` in game_app, jukebox_app e level_window. Una partita può risultare intera senza esserlo, o il contrario? La finestra resta ferma mentre il suono sfuma?
5. Partite registrate, note e minacce sono davvero identiche? M2 e la sonda di M3.2e non cambiano?
6. Il confronto dei WAV in test_jukebox.cpp è cambiato: è ancora capace di trovare una differenza nella musica, o è stato indebolito?
7. Test di DIF-M35-01: l'anello aggiunto chiude la tua osservazione?

Test, oltre a quelli del blocco:
  ctest --test-dir build\x64-release -L gpu --output-on-failure
  cymatica_game.exe --check-replay sulle partite in artifacts/plays

Difetti: DIF-M35-NN da 02 in poi, con gravità, file:riga, prova e correzione. OK solo con zero difetti aperti.
```
