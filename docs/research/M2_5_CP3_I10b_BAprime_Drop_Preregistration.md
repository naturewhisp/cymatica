# M2.5 CP-3 — I10 bis, scarico prima del passaggio 2→3. Pre-registrazione

- **Stato:** scritto il 2026-12-01, **prima** di codice, render e ascolti. L'hash SHA-256 (LF) è registrato in `progress.md`. Dopo l'hash non si modifica.
- **Origine:** [I10](M2_5_CP3_I10_BAprime_Texture_Results.md): la sola Trama per 4 s è sotto la soglia dell'ascoltatore agente; il titolare chiede una leva più forte, sulla causa: il confine passa da 140 BPM pieni a 120 BPM spogli, senza preparazione.
- **Base:** W (T3), seed 1337; solo offline, nulla adottato. Ambito D-M2-55: passaggi; l'esperto conferma al gate.

## 1. Fatti dal piano

- A 2→3 il tempo passa da 140 a 120 BPM e la Trama sparisce; il kick continua.
- **Correzione di una premessa ricevuta:** il passaggio 1→2 non è preceduto da uno scarico della batteria: il kick suona fino alla fine di A (ultimo colpo a 63,5 s). A 1→2 la differenza con 2→3 è la Trama che continua, e il tempo che accelera invece di rallentare.

## 2. Versioni (una variabile: quanto dura lo scarico prima del confine)

| Versione | Ultime battute di B |
|---|---|
| **W** | come oggi |
| **K2** | kick (Pulso) e Trama tacciono nelle battute 62–63 (circa 3,4 s) |
| **K4** | kick e Trama tacciono nelle battute 60–63, l'intera ultima frase di B (circa 6,9 s) |

Corpo, basso e melodia invariati. La frase 15 non è `Spostato` (D-M2-40), quindi togliere Pulso è ammesso; un taglio di mezza frase non esiste nel contratto delle maschere (D-M2-44, per frase): un'adozione di K2 richiederebbe di estenderlo.

## 3. Criteri

| ID | Criterio |
|---|---|
| F1 | W uguale a T3 (CSV e render di I10); fuori da Pulso e Trama nelle battute 60–63 tutto identico |
| F2 | K2: nessun attacco di Pulso o Trama nelle battute 62–63; K4: nelle battute 60–63 |
| F3 | Render MEASURED, limiter 0 dB, nessuno scarto, picco ≤ −1 dBFS; estratti entro 0,1 LU |

F1 ed F3 bloccano la consegna.

## 4. Ascolto: Gemini, due sessioni cieche fuori dal progetto (D-M2-55 §7)

- **Estratti di 40 s**, da 94,86 a 134,86 s: 24 s prima del confine (tre frasi di B, per sentire il 140 BPM come regime) e 16 s dopo; confine a 0:24. W, K2, K4 e un duplicato di uno dei tre, scelto a caso; ordine casuale, loudness alla più debole.
- **Messaggio d'apertura** fornito al titolare: nomi dei file elencati, nessun uso del terminale.
- **Domande:** come in I10 (passaggio naturale, un po' forzato o brusco; perché; ordine di preferenza), più: «il tempo cambia al passaggio? se sì, accelera o rallenta?».

| ID | Previsione |
|---|---|
| H1 | W «brusco» o «un po' forzato» in entrambe le sessioni |
| H2 | K2 o K4 «naturale» in entrambe le sessioni |
| H3 | Duplicato con lo stesso giudizio dell'originale in ogni sessione |
| H4 | Il rallentamento è riconosciuto in almeno una sessione (controllo dell'ascolto, non della leva) |

**Regola**
1. **H1 mancata:** prova non informativa; nessuna candidata.
2. **H3 mancata in una sessione:** quella sessione è debole; serve l'altra coerente.
3. **Candidata** la versione «naturale» in entrambe le sessioni; se lo sono tutte e due, la meglio ordinata; a parità **K2**, che toglie meno.
4. **H4 mancata:** l'esito vale, ma si riporta che l'ascoltatore non ha colto il cambio di tempo.
5. Esito `accepted for implementation`; conferma dell'esperto al gate (R7). Un'adozione tocca D-M2-44 e richiede la sua riga nell'ADR.

## 5. Limiti

- Lo scarico toglie anche la Trama: si prova la combinazione, non i singoli ruoli.
- Il rallentamento resta; se il difetto è soprattutto quello, servirà una rampa (I5, non dimostrata).
- Un seed, timbri provvisori.
