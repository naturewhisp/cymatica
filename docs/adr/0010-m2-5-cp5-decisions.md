# ADR-0010 — Decisioni di CP-5 (M2.5): soglie di AC-AO-02, lettura della sessione alla cieca, seed, pacchetti futuri

- **Stato:**
  - D-M2-65..70 `accepted for implementation`: approvate dal titolare con l'[ingresso di CP-5](../M2_5_CP5_Entry.md) il 2026-12-03, sulla revisione di Gemini, con due precisioni integrate (D-M2-68, D-M2-70).
  - Nessuna voce è `validated` prima del gate di M2.5.6.
- **Data:** 2026-12-03. **Milestone:** M2.5, CP-5.
- **Relazioni:**
  - decide le voci di CP-5 di ADR-0007 §4 e §5: H-01, H-02 e il passaggio alla build finale;
  - legge l'esito di E5 secondo D-M2-64 e D-M2-55;
  - non cambia contenuto, ruoli, budget di voci, ABI né piano.

| ID | Decisione | Contenuto | Verifica |
|---|---|---|---|
| **D-M2-65** (L1, H-01) | **Soglie di richiamo e precisione per ruolo** | Tolleranza ±50 ms, profilo `stem_onset_profile_v2`. Richiamo / precisione:<br>• Pulso 0,90 / 0,95;<br>• Corpo 0,75 / 0,50;<br>• **Trama 0,90 / 0,95**, invece di 0,70 / 0,40;<br>• Vettore 0,90 / 0,45.<br>La Trama prende la soglia più stretta che la regola di M2.4 dà sul contenuto congelato (E2). La soglia larga rispecchiava il rilascio di 2 ms, superato da D-M2-59 | E3, seed 1–64 diversi dal 1337: tutte reggono (minimi 0,997/1,000, 0,862/0,944, 1,000/1,000, 0,933/0,764). Misura finale in D-M2-68 |
| **D-M2-66** (L2, H-02) | **Precisione senza le rilevazioni sui rilasci** | 0,95 per ruolo | E3: 1,000 in ogni ruolo e seed |
| **D-M2-67** (L3) | **Livello della sessione alla cieca e lettura a consenso** | **Livello per ruolo, in ogni sessione valida:** `BA_u` ≥ 0,75 e p ≤ 0,01 (`presence_stats_v2`). Viene dalla predizione G2 di E5, scritta prima delle risposte; è stato esteso a tutti i ruoli dopo averne visto i numeri, e lo si dichiara.<br>**Lettura a consenso** (R4 di D-M2-55, come regola): con due sessioni, le voci uguali si decidono e quelle diverse sono dubbie.<br>**Le voci dubbie con una verità oggettiva nel sigillato** non vanno all'ascolto dell'esperto: lo stem dice già se il segnale c'è. All'esperto vanno solo le voci dubbie senza una verità misurabile. Precisazione di Gemini, approvata dal titolare | **E5:** livello superato in entrambe le sessioni per tutti i ruoli, compresa la Trama della sessione 2 (0,913, p 0,0076). Nessuna deroga.<br>Le tre voci dubbie di Trama hanno silenzio esatto nello stem: restano registrate come errori del verificatore, letti sullo spettrogramma mid |
| **D-M2-68** (L5) | **Misura finale di AC-AO-02 con soglie congelate** | A M2.5.6, sulla build finale. **Configurazione:** la stessa di E4, cioè la fixture di `S_f` con la variante estratta e `melody` = 1 (T3). La melodia del generatore è già misurata su 33 seed in E3. Stesso profilo v2 e stessa tolleranza.<br>**Esito per ruolo:** `PASS` o `FAIL` contro D-M2-65 e D-M2-66, calcolato dal codice. Le soglie entrano nel codice di `acao02_v1` prima della misura, con test; nessun ritocco dopo | Manifest della misura finale; test delle soglie nel codice |
| **D-M2-69** (L4) | **Seed di E4 pubblici** | `S_f` = 387776355, `S_p` = 6357574856178228993. Gli impegni registrati prima della generazione sono verificati qui sotto. `evaluation_pack_v4` resta rigenerabile e verificabile, ma **non si riusa per sessioni cieche** | `SHA-256("evaluation_pack_v4|fixture_seed|387776355")` = `34a8a3c1…1fe6`; `SHA-256("evaluation_pack_v4|selection_seed|6357574856178228993")` = `429f4b46…0580`, uguali a `progress.md` e al sigillato |
| **D-M2-70** (L6) | **Dimensionamento dei pacchetti ciechi e coda dell'esperto** | **Pacchetti:** il minimo che basta alla domanda. Per `presence_stats_v2` servono almeno 4 unità per classe e p minimo ≤ 0,01 (per esempio 4 + 5 unità per ruolo, p minimo 0,008). Finestre e costo atteso si dichiarano prima della sessione.<br>**Ascolto dell'esperto:** resta snello. Ciò che ha una verità oggettiva si controlla prima per misura; le note fuori ambito di una sessione agente (click, saturazione, interruzioni) passano all'esperto solo se la misura sul PCM trova un'anomalia. Altrimenti le assorbe la domanda generale su click e disturbi dell'ascolto su device (D-M2-22). Precisazione di Gemini, approvata dal titolare | E5: 145 file e due sessioni da circa 30 minuti; ingresso di M2.5.6 |

**L7, passaggio a M2.5.6: approvato.** Il contenuto è nell'[ingresso di M2.5.6](../M2_5_6_Entry.md).

## Registro dei suggerimenti (ADR-0007 §8.1)

- Nessuna voce aveva scadenza CP-5.
- La voce dell'ascoltatore A del 2026-11-19 («cambiare qualcosa ogni 8 battute») è **rinviata a M6**, con la forma e lo sviluppo: il contenuto è congelato da D-M2-61.

## Alternative considerate

- **Trama a 0,70 / 0,40 (H-01 originale).** Scartata: è lasca senza motivo dopo D-M2-59.
- **Livello stabilito solo da G2 (Pulso e Vettore).** Scartato: lasciava Corpo e Trama senza criterio.
- **Tre voci dubbie all'esperto.** Scartato: la verità è già nello stem, e l'ascolto le appesantirebbe senza informazione nuova.
- **Misurare anche la variante naturale di `S_f`.** Non necessario: la melodia del generatore è coperta da E3, e la configurazione di E4 è quella del pacchetto cieco.
