# CP-3, D1: kick incollato agli accenti dell'arrangiamento e groove del basso — pre-registrazione

- **Data:** 2026-12-01. **Milestone:** M2.5, dopo le adozioni di CP-3 ([ADR-0008](../adr/0008-m2-5-cp3-adoptions.md)), prima del pacchetto del gate.
- **Mandato:** [dossier delle adozioni](../M2_5_CP3_Adoption_Dossier.md), voce D1: **un solo ciclo pre-registrato**. Se non risolve al primo giro, il resto va a M6. Groove e intreccio ritmico sono fuori dall'ambito dell'ascoltatore agente (D-M2-55, R5): **decide l'esperto**.
- **Ordine cambiato:** il dossier metteva D1 dopo il gate. Su proposta di Gemini, accolta dal titolare il 2026-12-01, D1 entra **nello stesso pacchetto del gate**, così l'esperto non riascolta il brano del 30/11 da solo (D-M2-30).
- **Materiale di partenza:** produzione al commit `ee42c23`: kick Do2 con click +3 dB, basso `bass-v2-v1`, melodia T3, seed 1337.

## 1. Che cosa dice l'esperto, e che cosa sappiamo

- **«Il kick e il resto dell'arrangiamento non sono incollati, a volte sembra che il kick vada per conto suo»** (2026-11-30). È il terzo rilievo sul rapporto fra batteria e resto: **difetto percepito** (D-M2-52). Come riferimento indica *Funky Drummer*, per come la batteria ascolta gli accenti della band.
- **«Gradirei un po' più di groove sul basso»:** è **gusto** (D-M2-52), non un difetto.
- **Fonti lette (2026-12-01, analisi pubblicate, nessun campione del brano):**
  - [Roland, *Behind the beat: Funky Drummer*](https://articles.roland.com/behind-the-beat-funky-drummer-by-james-brown/) e [J. Payne, *Modern Drummer*, dicembre 2009](https://www.moderndrummer.com/wp-content/uploads/Payne_December-2009.pdf);
  - il groove è un charleston in sedicesimi, con rullante accentato su 2 e 4 e *ghost notes* sui sedicesimi deboli, più una cassa sincopata che gira sotto le mani;
  - **charleston, rullante e ghost notes richiedono percussioni che il modello non ha.** Sono l'indagine separata delle percussioni (ruoli e voci, ADR; D-M2-53, M7) e qui non entrano.
  - D1 tocca solo ciò che il modello ha: **la cassa e il basso, e il loro rapporto con gli accenti della melodia e dell'armonia.**
- **I8 (2026-11-24):**
  - il basso dell'esperto incontra il kick 17,7 punti sopra il caso, il nostro 4;
  - i nostri kick e basso sono molto più sincopati (kick 0,87 contro 0,40 per attacco, basso 0,74 contro 0,50);
  - il prototipo con maschere astratte legava troppo (+43 punti);
  - l'ascolto era inutilizzabile perché il basso era troppo debole. Ora il basso è al livello adottato (−3 LU sotto Corpo).

## 2. Versioni (solo offline, render del piano con `warped_plan_render_v1`)

| Versione | Kick | Basso |
|---|---|---|
| **G0** | la produzione | la produzione |
| **G1**, la batteria ascolta la banda | in ogni battuta suona sull'**uno** e sugli **accenti della banda** sulla griglia degli ottavi, al più 4 per battuta. Accento della banda: un attacco di T3 lungo almeno un quarto, oppure un attacco della diade di Corpo. Se nella battuta resta solo l'uno, si aggiunge il terzo quarto. Velocità: quella del kick dell'uno nella battuta di produzione. Restano come oggi le frasi 12–13 spostate (D-M2-40), la frase 22 senza kick (D-M2-44) e le battute senza kick | `bass-v2-v1` con le coppie di celle riscelte sui nuovi kick, con la stessa regola (0,36) |
| **G2**, G1 più groove del basso | come G1 | come G1, più un **sedicesimo d'anticipo** prima di ogni kick che non cade sull'uno, se in quel sedicesimo e in quello prima non suona già il basso. L'anticipo ha l'ottava della fondamentale della battuta, velocità ×0,6 e durata 0,8 sedicesimi. Niente anticipi nelle frasi a pedale |

Diade, Trama e Vettore restano identici in tutte e tre le versioni.

## 3. Misure e predizioni (prima dell'ascolto)

Coincidenza, sincope e loudness si misurano con le stesse implementazioni di I8 e I1–I3.

| ID | Misura | Predizione |
|---|---|---|
| D-a | Accenti della banda con un kick, meno la quota di ottavi con un kick nelle stesse battute (oltre il caso) | G1 e G2 **≥ +20 punti**; G0 riportato |
| D-b | Kick con basso oltre il caso (A1 di I8) | G1 e G2 fra **+10 e +30 punti**: legati come l'esperto (+17,7), non quanto il prototipo di I8 (+43) |
| D-c | Sincope Longuet-Higgins e Lee per attacco | kick ≤ 0,60 in G1 e G2; basso ≤ 0,70 in G1, ≤ 0,80 in G2 |
| D-d | Margini del kick (I1–I3, ADR-0008) | P_body ≥ 6 dB e R ≥ 6 dB per sezione; Q100 ≥ 0,75; P_click riportato (J5 già mancato in G0 con T3) |
| D-e | Invarianza | diade, Trama e Vettore identici; frasi 12–13 e 22 come in G0; ruoli e voci invariati |
| D-f | Render | MEASURED, limiter 0, picco ≤ −1 dBFS, estratti entro 0,1 LU |

Se manca D-e o D-f non si ascolta. Una mancata fra D-a e D-d si riporta e non si corregge dopo; l'ascolto si fa comunque.

## 4. Ascolto (nel pacchetto del gate, solo esperto)

- **Estratto:** 0:32–1:32 di ciascuna versione, cioè A, frasi 4–7, e B, frasi 8–11. Livelli allineati e dissolvenze di 10 ms. Una versione a caso è duplicata; ordine e duplicato vengono da un seed salvato nella chiave.
- **Domande, senza gergo:**
  1. «Quanto la cassa suona insieme al resto, come una band che si ascolta?» (1–7)
  2. «Quanto ti piace il movimento del basso?» (1–7)
  3. «Quale preferisci, e perché?»
  4. Note libere.
- **Controllo B0:** le risposte al duplicato distano al più 1 punto su entrambe le scale; altrimenti i giudizi sono deboli.

## 5. Regola di decisione (un solo ciclo)

- **Adozione:** G1 o G2 si adotta, con un ADR e nel motore, se l'esperto:
  - lo preferisce a G0,
  - gli dà sulla domanda 1 almeno 2 punti più di G0,
  - e supera il controllo B0.

  Fra G1 e G2 vale la sua preferenza. La domanda 2 decide solo fra G1 e G2.
- **Altrimenti D1 si chiude e il resto va a M6:** indagine delle percussioni, pattern generati dagli accenti. Non si fa un secondo ciclo prima di CP-4.

## 6. Che cosa non si cambia dopo

Versioni, soglie, estratto e regola non cambiano dopo aver visto i numeri o le risposte. Gli errori si annotano in `docs/progress.md` e nei risultati.
