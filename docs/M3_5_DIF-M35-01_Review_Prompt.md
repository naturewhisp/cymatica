# Revisione: DIF-M35-01, preavvisi coperti

Per Gemini, sessione nuova, nella cartella `m3-core`, sotto il blocco «Revisore» di [M3_2_Start_Prompts.md](M3_2_Start_Prompts.md). Autore: Claude. Non sostituisce la revisione finale di M3.

```text
Revisione di una correzione al disegno, branch m3/gate, commit b87e40c. Leggi:
  git show b87e40c
  docs/M3_5_Dossier.md §9, «Preavvisi coperti»
  docs/M3_D-M3-01_Proposal.md, DESIGN.md §13.3

Il difetto: un preavviso sotto una minaccia ancora accesa non si vedeva. La correzione: contorno e raggi disegnati per ultimi, con lo scuro fra i tratti; il riempimento resta sotto.

Controlla:
1. Il difetto è chiuso per tutte le forme (disco, barra, anello, arco) e non solo per quelle del test? Il test può fallire per la ragione giusta?
2. La correzione rompe qualcosa? Guarda: preavvisi non coperti, preavvisi che si incrociano, preavvisi sopra bordo e muri, Seme, vista debug, bande di luminosità di NT-08, lampi di NT-11.
3. Un pericolo acceso resta chiaramente un pericolo anche con il contorno sopra?
4. È vero che cambia solo il disegno? Livelli, suono, collisioni e partite registrate devono restare identici.
5. I limiti scritti nel dossier sono onesti e completi?

Guarda immagini vere: rifalle con
  build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 100
  build\x64-release\apps\cymatica_game\cymatica_game.exe --cacp-run jukebox_v1 --jukebox-seed 125 --jukebox-from-tick 4400
Lanciale da una cartella vuota sotto artifacts/. Tick utili: 2399 e 2400 per il seed 100, 4720 per il 125. Di' quali immagini hai davvero guardato.

Test, oltre a quelli del blocco:
  ctest --test-dir build\x64-release -L gpu --output-on-failure

Difetti: DIF-M35-NN da 02 in poi, con gravità, file:riga, prova e correzione. OK solo con zero difetti aperti.
```
