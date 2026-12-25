# Revisione: SEM-58, segno su una minaccia che si riaccende

Per Gemini, sessione nuova, nella cartella `m3-core`, sotto il blocco «Revisore» di [M3_2_Start_Prompts.md](M3_2_Start_Prompts.md). Autore: Claude. Non sostituisce la revisione finale di M3.

```text
Revisione di una modifica al disegno e di una riga di log, branch m3/gate, codice in 27793cc e af4dc3d. Leggi:
  git diff b6cc5e0 af4dc3d -- engine apps tests DESIGN.md
  docs/m3/gate.md §7.2, §7.3 e §7.4
  docs/deferred_decisions.md, SEM-58

La scelta del titolare (linea scura dal centro, fino a metà) non è in discussione. Controlla come è fatta:
1. samePlace: riconosce tutte e sole le forme uguali nello stesso posto? Barre viste dall'altro capo, anelli chiusi e con apertura, archi, dischi, angoli vicini a ±180°. Le tolleranze sono ragionevoli?
2. Il pericolo acceso resta riconoscibile come pericolo per tutto il preavviso? Il limite a metà regge anche con forme molto sottili?
3. Una minaccia in movimento può far comparire il segno per un'immagine sola, e dare un lampo?
4. Costo: il confronto è fra ogni preavviso e ogni minaccia viva. È limitato anche con le riserve piene (512 dischi e 128 forme estese)?
5. I test falliscono davvero se il segno manca, supera la metà o compare su una forma diversa? In DIF-M35-01 la soglia del nucleo è scesa da 1000 a 500 pixel perché la zona misurata è più stretta: il test è stato indebolito?
6. DESIGN §13.3 e il codice dicono la stessa cosa? Collisioni, livelli e partite registrate sono invariati?
7. Riga di log (tua osservazione su SEM-59): printReport ora dice finished=yes solo se anche LevelPlay::reachedEnd è vero, la stessa condizione della partita salvata. È chiusa? La validità della prova è invariata?

Test, oltre a quelli del blocco:
  ctest --test-dir build\x64-release -L gpu --output-on-failure
  cymatica_game.exe --check-replay sulle partite in artifacts/plays

Difetti: DIF-M35-NN da 02 in poi, con gravità, file:riga, prova e correzione. OK solo con zero difetti aperti.
```
