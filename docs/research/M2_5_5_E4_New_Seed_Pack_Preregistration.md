# M2.5.5, E4: pacchetto con il seed nuovo — pre-registrazione

- **Data:** 2026-12-03. **Milestone:** M2.5.5, lavoro E4 ([ingresso](../M2_5_5_Entry.md), approvato).
- **Decisioni:**
  - D-M2-62: misura finale su un pacchetto con un seed nuovo, fuori da 1–64, estratto ora e mai usato prima;
  - D-M2-64: statistica `presence_stats_v2`, con unità e p minimo per ruolo calcolati prima della sessione;
  - D-M2-61: contenuto congelato;
  - decisione 3 del titolare all'ingresso: E4 chiude AG-ADR-03 e OSS-5e.2-R2-01.
- **Che cosa produce:** il pacchetto pubblico per la sessione cieca di E5 (Gemini) e la sua parte sigillata. Nessuna risposta, nessun ascolto.

## 1. Versione nuova: `evaluation_pack_v4`

v1, v2 e v3 restano generabili e identici byte per byte; la suite continua a generarli. v4 è v3 con queste differenze:

| # | Differenza | Motivo |
|---|---|---|
| 1 | **Brano:** la fixture con il seed nuovo `S_f` e la sua variante estratta (`drawFixtureVariant`), con la dimensione `melody` posta a 1 (T3) | La melodia del contenuto congelato è T3. I super-gruppi di D-M2-64 per T3 sono definiti e implementati (`t3SuperGroup`); quelli per il generatore (radice della catena) non lo sono. È la stessa deviazione dichiarata di `cp3_check_piece_v1`. Le altre dimensioni restano quelle estratte |
| 2 | **Profilo degli onset:** `stem_onset_profile_v2` (E2) | v3 usa v1, superato dal contenuto congelato |
| 3 | **Super-gruppo** di ogni finestra nella verità sigillata (`t3SuperGroup` della frase d'origine; rimozioni e duplicati nel super-gruppo della frase d'origine) | Unità di D-M2-64 dichiarate dal piano prima della sessione |
| 4 | **Impegni con separazione di dominio per versione** (AG-ADR-03): `SHA-256("evaluation_pack_v4|selection_seed|" ‖ decimale(S_p))` e `SHA-256("evaluation_pack_v4|fixture_seed|" ‖ decimale(S_f))` | Chiude AG-ADR-03 per i pacchetti nuovi. v1–v3 tengono il prefisso storico `evaluation_pack_v1`: cambiarlo romperebbe la verifica dei pacchetti già sigillati. È una chiusura esplicita, non una correzione retroattiva |
| 5 | **Nome della sorgente** nel pacchetto pubblico senza il seed: `fixture_probe_v1 (seed committed)` | Il seed sta solo nel sigillato, come `S_p` |
| 6 | **Struttura per ruolo** nel manifest sigillato: unità positive e negative, unità di negativi solo da rimozione, assegnazioni distinte `C(n, k)` e p minimo, calcolate dalla sola verità | Controllo di D-M2-64 prima della sessione |

## 2. Staging delle scritture (OSS-5e.2-R2-01), per tutte le versioni

Oggi le tre directory (pubblica cieca, pubblica diagnostica, sigillata) si scrivono una dopo l'altra. Un errore di I/O a metà può lasciare una parte nuova accanto a una vecchia.

**Procedura nuova:**
1. Ogni directory si scrive prima in `<dir>.staging` e si verifica su disco, come oggi.
2. Solo dopo che tutte e tre sono pronte, si scambiano: la vecchia diventa `<dir>.previous`, la staging diventa `<dir>`.
3. Se uno scambio fallisce, quelli già fatti si annullano e il pacchetto vecchio torna intero. Poi si cancellano le `.previous`, che contengono solo file del generatore.
4. Una `.staging` o `.previous` rimasta da un crash si sostituisce solo se è una directory intatta del generatore, come vale oggi per le directory del pacchetto.

**Byte dei pacchetti:** invariati.

**Test:**
- successo;
- errore iniettato a ogni passo: le tre directory restano tutte vecchie o tutte nuove;
- staging residua intatta e staging estranea.

## 3. Seed

- **`S_f` (brano)** e **`S_p` (selezione delle finestre)** si estraggono **una sola volta**, dopo che il codice di v4 è finito e testato, dal generatore casuale del sistema operativo.
  - `S_f` sta in [65, 2³²) e deve essere diverso da 1337.
  - `S_p` è un intero a 64 bit.
- **Prima di generare**, in `progress.md`:
  - si registrano i due impegni SHA-256 del §1, punto 4;
  - si dichiara che il numero non compare nel repository. Se compare, si estrae di nuovo e lo si dichiara.
- **I seed in chiaro** stanno solo fuori dal repository, nella parte sigillata e in un file locale accanto, fino alla fine di E5.
- **Limite dichiarato:** l'impegno prova che il seed non cambia dopo la sessione. Non prova che sia stato estratto una sola volta: lo dichiaro io, che non sono cieco.

## 4. Controlli del generatore (tutti obbligatori)

1. Probe del brano superato.
2. Cattura valida.
3. T3 su tutte le 24 frasi, nessuna rifiutata.
4. Limitatore mai in riduzione.
5. Nessuna voce persa.
6. Due generazioni indipendenti identiche byte per byte.
7. Pacchetto `GENERATED`.
8. **Struttura (D-M2-64):** per ogni ruolo, almeno 4 unità per classe e **p minimo ≤ 0,01**.

**Se il controllo 8 fallisce** per un ruolo, il pacchetto non si consegna. Si torna dal titolare con i numeri, e la revisione (per esempio più finestre per gruppo) si pre-registra di nuovo. **Non si estrae un altro seed** per far passare il controllo.

**I controlli 1–7** che falliscono per un difetto del codice si correggono, e si rigenera **con gli stessi seed**.

## 5. Predizioni

| ID | Predizione |
|---|---|
| P1 | Controlli 1–7 superati |
| P2 | Struttura simile a v3 su 1337: 9–12 super-gruppi, 12–16 unità per ruolo, p minimo per ruolo ≤ 0,002 |
| P3 | Corpo e Vettore con negativi solo da rimozione (suonano in tutte le frasi): il confondente si dichiara per ruolo |
| P4 | Test di staging: tutti verdi; v1–v3 della suite identici byte per byte a prima |

## 6. Che cosa non si cambia dopo

Una volta estratti i seed, non cambiano: §1, i controlli e le predizioni.

Non è ammesso nessun ritocco del pacchetto dopo averne visto la struttura, salvo la via del §4, punto 8.
