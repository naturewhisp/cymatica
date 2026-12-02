# CP-3, controllo della scala: brano del seed 1337 all'ascoltatore agente — pre-registrazione

- **Data:** 2026-12-02. **Origine:** [risultati del controllo cieco](M2_5_CP3_Gemini_Check_Results.md).
  - Sul seed 34 la regola N2 è mancata in entrambe le sessioni: ripetitività 5 e 5 contro ≤ 4.
  - Il riferimento (3) viene da una sola sessione del 26/11, su un altro brano e con un'altra pagina.
  - Il titolare ha dato il via libera al controllo il 2026-12-02, sulla revisione di Gemini.
- **Domanda:** il 5 dipende dal seed 34 o dal modo in cui Gemini usa la scala con questo timbro e questa pagina?

## 1. Materiale e procedura

- **`brano.wav`:** il brano intero del seed 1337 di produzione al commit `889a7a6`, cioè W nel motore: kick Do2, basso, T3, golden PCM PASS. Reso con lo stesso scenario (`cp3_check_piece_v1`, versione per il seed di riferimento), con gli stessi controlli: MEASURED, limiter 0, picco ≤ −1 dBFS.
- **Pagina:** `LEGGIMI.txt` identico byte per byte a quello del seed 34 (`a6eaba30…`). Il file ha lo stesso nome, quindi le sessioni non sanno che si tratta di un controllo.
- **Due sessioni nuove** di Gemini 4 Carbon, **entrambe con ragionamento medio**, aperte solo sulla cartella estratta fuori dal progetto, con lo stesso prompt d'apertura. Le risposte si trascrivono prima della lettura.
- Una sessione con `repository` o `code_execution` veri non è valida e si ripete.

## 2. Regola

Sia `r1`, `r2` la ripetitività data al seed 1337 nelle due sessioni (le risposte del seed 34 erano 5 e 5).

| Caso | Condizione | Conseguenza |
|---|---|---|
| C1 | `r1 ≥ 4` e `r2 ≥ 4` (entro 1 punto dal seed 34) | La mancata N2 si attribuisce alla scala non tarata, non al seed 34. Il riferimento della ripetitività per i controlli agente diventa la media di `r1` e `r2`. **CP-3 si chiude** e si apre CP-4 |
| C2 | `r1 ≤ 3` e `r2 ≤ 3` | Il seed 34 è più ripetitivo del brano approvato. Prima di decidere se tocca CP-4, misuro le cause candidate: Trama dalla frase 6, giro armonico di B, spostamento più tardi |
| C3 | Altri casi (le sessioni non concordano) | La regressione non è provata (R4): è una voce dubbia da annotare per il gate di M2.5.6. **CP-3 si chiude** |

Coerenza, melodia e voce «fuori posto» del seed 1337 si riportano accanto a quelle del seed 34. Servono come taratura descrittiva, non decidono.

## 3. Livello di ragionamento (D-M2-55)

Da questo controllo in poi, le due sessioni di ogni ascolto agente usano lo **stesso livello di ragionamento, medio**, e il livello si registra.

**Motivo:** nella coppia del 2026-12-02 la sessione a ragionamento basso ha dato quattro istanti sbagliati con sicurezza (R3), mentre quella a ragionamento medio ha dichiarato «non so». Con due livelli diversi, inoltre, la concordanza confronta due strumenti diversi.

Una coppia sola non prova che il medio sia migliore. Il livello si riesamina alla taratura del gate successivo (R8).

## 4. Che cosa non si cambia dopo

Materiale, pagina, livello e regola non cambiano dopo le risposte.
