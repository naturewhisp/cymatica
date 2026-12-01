# CP-3, D-M2-56: melodia T3 nel motore — risultati

- **Decisione e verifiche:** [ADR-0008](../adr/0008-m2-5-cp3-adoptions.md) D-M2-56, riga «Verifica» approvata prima del codice.
- **Dati:** [margini del kick con T3](experiments/m25_cp3_bass_integration/kick_with_t3.json); confronto con `k3_T3.csv` di I9 septies (`artifacts/cacp/tempo_ramp_v1_i9g`) e scenario `harmony_alternatives`.

## Che cosa fa il motore

- **Variante:** `fixture-variants-v1` ha una dimensione nuova, `melody`.
  - Alternativa 0 è il generatore. Alternativa 1 è la tabella d'autore `t3-melody-v1`, ed è quella della fixture di riferimento.
  - La dimensione si estrae dal seed per ultima (`kVariantDecisionBase + 6`), quindi le dimensioni 0–5 di ogni seed non cambiano.
- **Tabella:** 24 frasi (3 sezioni × 8) con inizio, durata in sedicesimi e grado. È generata da `incipit.py`, `phrase(sec, p, 'T3')`, con il motivo N2, le forme, le cellule, gli inizi sviluppati e la risposta della F; i gradi di B sono già specchiati.
- **Planner:** la scelta del vincitore, i punteggi, la diade, Pulso, Trama, il basso e la memoria dei motivi restano quelli del generatore. Dopo le riparazioni, la tabella sostituisce il Vettore del vincitore, come faceva il prototipo:
  - velocità e timbro vengono dalla prima nota del generatore nella frase;
  - le altezze partono dalla tonica un'ottava sopra la radice della sezione;
  - se una nota forma un intervallo di classe 1, 6 o 11 con una nota della diade che suona 24 frame dopo l'attacco (pad della frase precedente compreso), si sposta di −1, +1, −2 o +2 gradi.

  La trace registra l'origine della melodia, le note spostate e un eventuale rifiuto per un vincolo rigido. L'hash canonico passa al formato 8, con i campi presenti solo se la frase chiede la tabella.

## Verifiche dell'ADR

| Verifica | Esito |
|---|---|
| Piano della fixture uguale nota per nota a `k3_T3.csv` sul Vettore | **Confermata:** 259 note su 259, stessi frame, durate, altezze, velocità e timbri |
| Fuori dal Vettore invariato | **Confermata:** 1123 eventi identici (diade, kick, Trama, basso) |
| Alternativa 0 invariata | **Confermata:** con `melody = 0` il piano della fixture ha l'hash di D-M2-57 (`0xaee83875d65aa8b4`); la selezione, i vincitori e le dimensioni 0–5 restano gli stessi su ogni seed |
| Render integrato | **Confermata:** MEASURED, limiter a 0, −18,32 LUFS, picco −5,2 dBFS; golden PCM aggiornato |

**Deviazione dal prototipo, una nota:** l'ultima nota di A′ (la Z, 16 sedicesimi) finisce 400 frame (8 ms) prima della fine. Così rispetta il rilascio prima dello Stop richiesto dalla fixture (D-M2-08); il prototipo offline non ne teneva conto. Senza questa correzione, un test della catena O3 segnalava un NoteOff scartato.

## Rilievi

- **Click del kick con T3: criterio J5 mancato.** P_click scende sotto 0 in A (−0,62 dB) e in A′ (−0,11 dB): la melodia T3 ha più energia fra 2 e 5 kHz del generatore. P_body (6,30 / 6,76 / 7,19 dB) e Q100 (0,754 / 0,761 / 0,759) restano sopra le soglie.
  - J5 è una soglia ragionata, non validata. Non la modifico a posteriori.
  - L'esperto ha già ascoltato questa stessa combinazione (W di I9 septies: T3, basso, kick Do2 con click +3 dB) e ha detto «è giusto». Al gate l'esperto decide; il rilievo resta aperto.
- **Alternativa armonica 2 di B (corretta il 2026-12-01, vedi sotto):** con T3, 384 false relazioni su 64 seed. In B la melodia usa il Fa naturale dell'eolio, mentre l'accordo di V ha Fa♯. Nelle alternative 0 e 1 sono zero, e zero sono anche gli scontri di T3 con la diade. Come per il basso, si aggiunge alla voce aperta per il gate.
- **Misure del generatore:** H-* di `harmony_alternatives`, il punto di contratto 2 e i test della catena si misurano sull'alternativa 0 della melodia, perché sono contratti del generatore. I gruppi simbolici della fixture passano da 23 a 24.
- **Seed procedurali:** circa metà dei seed estrae ora T3. Le misure di diversità e lignaggio su quei seed cambiano per costruzione; la suite resta PASS.

## Correzione della sensibile (2026-12-01)

Su proposta di Gemini (revisione dei tre passi), basso e T3 non suonano più la classe naturale di una terza alterata nelle battute del suo accordo: la nota sale alla terza alterata, cioè Fa♮ → Fa♯ sotto il Re maggiore di Sol eolio, prima del controllo dei conflitti con la diade. È la stessa regola H-FR di D-M2-49.

Esito, verifiche dichiarate in `docs/progress.md`:
- false relazioni 0 per il basso (erano 320) e per T3 (erano 384);
- alternative 0 e 1 identiche;
- golden della fixture invariati;
- T3 contro il basso invariato (61 scontri nell'alternativa 2).

Questa variante non è mai stata ascoltata.
