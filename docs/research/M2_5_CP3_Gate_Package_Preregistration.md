# CP-3, pacchetto unico del gate (G1, G2, D1) — pre-registrazione

- **Data:** 2026-12-01. **Stato:** firmata in `progress.md`; da rivedere (Gemini) prima di generare gli zip.
- **Riferimenti:**
  - [dossier delle adozioni](../M2_5_CP3_Adoption_Dossier.md), §2: G1 W contro K4, G2 brano intero;
  - [D1 bis](M2_5_CP3_D1_Kick_Accents_Preregistration_bis.md): domande e regola di D1 restano quelle;
  - [ADR-0008](../adr/0008-m2-5-cp3-adoptions.md): A1–A3 diventano `validated` solo dopo il gate;
  - [D-M2-55](../M2_5_D-M2-55_Proposal.md): ascoltatore agente;
  - [protocollo P-M25-03](../m2_5_listening_protocol_P-M25-03.md).
- **Volontà del titolare (2026-12-01):** **un solo ascolto dell'esperto** che riunisce gate e D1 (D-M2-30). Nessun ascolto dell'esperto prima di M2.5.6, salvo nuove decisioni.

## 1. Che cosa cambia rispetto al dossier

- **G2 su un brano fresco.** Il brano intero del seed 1337 con A1–A3 è uguale al W ascoltato il 30/11: melodia identica nota per nota, basso entro 10⁻⁵ LU, kick identico byte per byte. È già verificato senza ascolto (D-M2-30), e riascoltarlo non aggiunge niente.
  - G2 diventa quindi il **seed 34**, il secondo percorso del 19/11 secondo la regola di `secondListeningSeed`: armonia di B alternativa 2 con Fa♯ (corretta in `ee42c23`), Trama dalla frase 6, spostamento di B diverso.
  - Lo si ascolta **con la melodia T3** (dimensione `melody = 1`), mentre l'estrazione del seed darebbe la melodia del generatore. Scostamento dichiarato: T3 è la melodia adottata, e quella del generatore l'esperto l'ha già giudicata più debole (CP-3, I9).
  - Così il brano verifica le adozioni insieme su musica che l'esperto non ha mai sentito con T3.
- **D1 entra nel pacchetto** (D1 bis).
- **Le scale di G2 non sono confrontabili alla pari con il 30/11:** cambia il seed. Il confronto con il 30/11 resta descrittivo.

## 2. Materiale

Tutto si costruisce dal commit `28958eb` (produzione: kick Do2 con click +3 dB, basso, T3, Fa♯), solo offline.

| Parte | File per l'esperto | Contenuto | Durata |
|---|---|---|---|
| P1 = G2 | `brano.wav` | seed 34, variante estratta con `melody = 1`, brano intero dal motore (via `runFixtureProbeV1Offline` con override di variante; i golden non si applicano) | ≈ 3 min |
| P2 = G1 | `passaggio_1..3.wav` | seed 1337, 40 s attorno al passaggio 2→3 (stessa finestra di I10 bis), W = produzione, K4 = produzione con kick e Trama tolti nelle battute 60–63 (come in I10 bis, ricostruito sul piano di `28958eb`); 3 estratti: W, K4, più un duplicato a caso | 2 min |
| P3 = D1 | `groove_1..4.wav` | seed 1337, 0:40–1:18 di G0, G1 e G2 (D1 bis), più un duplicato a caso | 2,5 min |

Livelli: ogni gruppo di estratti è allineato in loudness entro 0,1 LU, con dissolvenze di 10 ms; picco ≤ −1 dBFS; render MEASURED con limiter 0. Ordine e duplicati vengono da un seed salvato nella chiave (`CHIAVE_…_NON_APRIRE.txt`), mai inviata.

## 3. Domande all'esperto (senza gergo; pagina come il 30/11)

- **P1, brano:** le stesse voci del 30/11, con le stesse scale.
  - coerenza, interesse, ripetitività, stanchezza;
  - la melodia è una frase o una figura;
  - kick, livello del basso;
  - passaggi 1→2 e 2→3;
  - qualcosa fuori posto, e dove;
  - osservazioni.
- **P2, passaggio 2→3:** per ciascun estratto, il passaggio a metà è naturale, un po' forzato o brusco? Che cosa lo rende così? Poi l'ordine di preferenza.
- **P3, groove:** le domande di D1 bis (§4).
- **Fine:** affaticamento e durata dell'ascolto.

## 4. Ipotesi e regole di decisione

| ID | Domanda | Regola |
|---|---|---|
| H-G2 | Le adozioni reggono insieme su un brano fresco | A1–A3 diventano `validated` se in P1 l'esperto non indica contro una di esse: kick «giusto», basso «giusto» e distinto, melodia una frase, nessuna nota fuori posto attribuibile a T3, al basso o al Fa♯. Un'indicazione contraria **riapre** la voce (ADR-0008). Riferimento: coerenza ≥ 5 e ripetitività ≤ 3 come il 30/11 (6 e 2); se scendono sotto, si riporta e si discute, ma non basta da solo a riaprire |
| H-G1 | K4 rende naturale il 2→3 | K4 diventa candidata, con un ADR, se l'esperto **preferisce K4 a W** e lo giudica «naturale» o «un po' forzato» mentre W è «brusco» o peggiore di K4, con il duplicato coerente (stesso giudizio). Altrimenti il 2→3 resta aperto a CP-4 |
| H-D1 | Kick sugli accenti e spinta del basso | regola di D1 bis §5 |
| B0 | Duplicati | P2: stesso giudizio sul duplicato. P3: entro 1 punto. Una B0 mancata rende deboli i giudizi della sua parte |

Nessuna regola si cambia dopo le risposte. Le risposte si trascrivono parola per parola **prima** di aprire la chiave.

## 5. Gemini, ascoltatore agente (prima dell'esperto, non bloccante)

- **Pacchetto separato, cieco:** solo `brano.wav` (P1) e la sua pagina, in due sessioni nuove fuori dal progetto. Prompt d'apertura con i nomi dei file, divieto del terminale, domanda d'onestà e campi d'accesso (R1–R4).
- **Ambito (R5):** forma, frase, melodia, ripetitività, note fuori posto.
- **Fuori ambito:**
  - P2, perché il passaggio 2→3 include un cambio di tempo (R6);
  - P3, groove e intreccio ritmico (R5);
  - kick, livello del basso e stanchezza.
- Le sue risposte decidono solo voci intermedie nel suo ambito. Non sostituiscono l'esperto, che resta il gate (R7).

## 6. Prima di generare gli zip

- Revisione di questa pre-registrazione (Gemini) e via libera del titolare.
- Controlli automatici del generatore: nomi neutri, nessun nome di versione nei file o nei metadati, chiave separata, hash di zip e chiave in `progress.md`.
