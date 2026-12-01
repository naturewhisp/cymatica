# CP-3, D1 bis: kick incollato agli accenti e groove del basso — pre-registrazione corretta

- **Stato:** scritta il 2026-12-01 e firmata in `progress.md`. **Sostituisce** la [prima versione](M2_5_CP3_D1_Kick_Accents_Preregistration.md), firmata `4284b0a7…c939` e lasciata invariata.
- **Perché:** la prima versione è stata ritirata **prima di qualunque codice, render o misura**, dopo la revisione di Gemini del 2026-12-01. Delle quattro correzioni proposte le ho verificate e accolte tutte; quella sugli accenti l'ho controllata sulla tabella `t3-melody-v1`:
  1. **Accenti della banda.** La regola «attacco di T3 lungo almeno un quarto» accetta tutti i quarti delle battute in quarti (frasi S′ e V, per esempio `{0,4} {4,4} {8,4} {12,4}`): il kick diventerebbe una cassa dritta 1-2-3-4 all'unisono con la melodia. Scarta invece lo strappo sincopato della terza battuta (`{54,2}`, il levare del secondo movimento). La regola andava contro lo scopo.
  2. **Anticipo del basso in G2.** Le note del basso sul quarto precedente durano ancora nel sedicesimo prima del kick: la condizione «nessun basso che suona» avrebbe bloccato quasi tutti gli anticipi. Inoltre un sedicesimo all'ottava alta, subito prima della fondamentale, suona come uno scatto più che come una spinta.
  3. **Effetto soffitto** nella regola dei +2 punti: con G0 già a 5 su 7 («problemino»), un +1 netto con preferenza esplicita verrebbe bocciato per la sola compressione della scala.
  4. **Durata dell'estratto:** 60 s per versione su un pacchetto unico già lungo sullo stesso seed.
- **Mandato e ordine:** invariati rispetto alla prima versione. È **un solo ciclo**; groove e intreccio ritmico sono dell'esperto (D-M2-55, R5); D1 è **nello stesso pacchetto d'ascolto del gate**, per volontà del titolare (2026-12-01, D-M2-30). Il materiale di partenza è la produzione a `ee42c23`, seed 1337. Il §1 della prima versione (rilievi dell'esperto, fonti su *Funky Drummer*, esiti di I8) resta valido e non si ripete.

## 2. Versioni (solo offline, render del piano con `warped_plan_render_v1`)

| Versione | Kick | Basso |
|---|---|---|
| **G0** | la produzione | la produzione |
| **G1**, la batteria ascolta la banda | suona sull'**uno** e sugli **accenti della banda** della battuta, sulla griglia degli ottavi, al più 4 per battuta. Se resta solo l'uno, si aggiunge il terzo quarto. Velocità: quella del kick dell'uno nella battuta di produzione. Restano come oggi le frasi 12–13 spostate (D-M2-40), la frase 22 senza kick (D-M2-44) e le battute senza kick | `bass-v2-v1` con le coppie di celle riscelte sui nuovi kick, con la stessa regola (0,36) |
| **G2**, G1 più spinta del basso | come G1 | come G1, più un **sedicesimo d'anticipo** prima di ogni kick che non cade sull'uno (dettagli sotto); niente anticipi nelle frasi a pedale |

**Accento della banda:** un attacco in un ottavo della battuta (sedicesimo pari) che sia almeno una di queste cose.

| Priorità | Tipo di accento |
|---|---|
| 1 | l'uno |
| 2 | un attacco della diade di Corpo (cambio d'accordo, o attacco ritardato di un quarto) |
| 3 | un attacco **sincopato** di T3 sul levare dell'ottavo (sedicesimo `s` con `s mod 4 = 2`) |
| 4 | un attacco di T3 **lungo**, almeno 6 sedicesimi (un quarto col punto) |

Oltre 4 colpi si tengono quelli di priorità più alta e, a pari priorità, i più vicini all'inizio della battuta.

**Anticipo di G2:** sedicesimo `k − 1` prima di un kick in `k`, con `k` diverso dall'uno.
- Si aggiunge se in `k − 1` e in `k` non comincia già una nota di basso.
- Una nota di basso precedente che suonerebbe ancora in `k − 1` si accorcia fino a `k − 1`.
- Altezza: la nota del basso che attacca in `k`, oppure la fondamentale della battuta se in `k` non attacca nulla (doppio colpo sulla stessa nota).
- Velocità ×0,6, durata 0,8 sedicesimi.

Diade, Trama e Vettore restano identici in tutte e tre le versioni.

## 3. Misure e predizioni (prima dell'ascolto)

Coincidenza, sincope e loudness si misurano con le stesse implementazioni di I8 e I1–I3.

| ID | Misura | Predizione |
|---|---|---|
| D-a | Accenti della banda con un kick, meno la quota di ottavi con un kick nelle stesse battute (oltre il caso) | G1 e G2 **≥ +20 punti**; G0 riportato |
| D-b | Kick con basso oltre il caso (A1 di I8) | G1 e G2 fra **+10 e +30 punti** |
| D-c | Sincope Longuet-Higgins e Lee per attacco | kick ≤ 0,60 in G1 e G2; basso ≤ 0,70 in G1, ≤ 0,80 in G2 |
| D-d | Margini del kick (I1–I3, ADR-0008) | P_body ≥ 6 dB e R ≥ 6 dB per sezione; Q100 ≥ 0,75; P_click riportato (J5 già mancato in G0 con T3) |
| D-e | Invarianza | diade, Trama e Vettore identici; frasi 12–13 e 22 come in G0; ruoli e voci invariati |
| D-f | Render | MEASURED, limiter 0, picco ≤ −1 dBFS, estratti entro 0,1 LU |

Se manca D-e o D-f non si ascolta. Una mancata fra D-a e D-d si riporta e non si corregge dopo.

## 4. Ascolto (nel pacchetto unico del gate, solo esperto)

- **Estratto:** **0:40–1:18** (38 s) di ciascuna versione: la fine di A (frasi 5–7) e l'inizio di B (frasi 8–9). Livelli allineati e dissolvenze di 10 ms. Una versione a caso è duplicata; ordine e duplicato vengono da un seed salvato nella chiave.
- **Domande, senza gergo:**
  1. «Quanto la cassa suona insieme al resto, come una band che si ascolta?» (1–7)
  2. «Quanto ti piace il movimento del basso?» (1–7)
  3. «Quale preferisci, e perché?»
  4. Note libere.
- **Controllo B0:** il duplicato dista al più 1 punto su entrambe le scale.
- La composizione del resto del pacchetto del gate (brano intero, W contro K4, eventuale estratto con l'armonia 2) si decide nel suo documento, non qui.

## 5. Regola di decisione (un solo ciclo)

- **Adozione:** G1 o G2 si adotta, con un ADR e nel motore, se l'esperto:
  - **lo preferisce esplicitamente a G0** (domanda 3);
  - gli dà sulla domanda 1 **almeno 1 punto più di G0**, oppure almeno 2 se G0 ha 4 o meno;
  - e supera il controllo B0.

  Fra G1 e G2 decide la sua preferenza, con la domanda 2 come spareggio.
- **Altrimenti D1 si chiude e passa a M6.**
- **Dopo un'adozione:** il motore deve riprodurre il vincitore nota per nota come la clip approvata, con le stesse verifiche oggettive di T3 e del basso. Non serve un nuovo ascolto (D-M2-30).

## 6. Che cosa non si cambia dopo

Versioni, regole, soglie, estratto e regola di decisione non cambiano dopo aver visto i numeri o le risposte. Gli errori si annotano in `docs/progress.md` e nei risultati.
