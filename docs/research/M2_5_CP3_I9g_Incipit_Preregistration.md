# M2.5 CP-3 — I9 septies, l'inizio delle frasi. Pre-registrazione

- **Stato:** scritto il 2026-11-26, **prima** di codice, render e misure. L'hash SHA-256 (LF) è registrato in `progress.md`. Dopo l'hash non si modifica.
- **Origine:** [I9 sexies](M2_5_CP3_I9f_Rhythm_Results.md): in tutte le versioni «una figura che si ripete», perché ogni frase riparte ogni 8 s «dallo stesso identico incipit ascendente» (titolare). Era il limite dichiarato di I9 sexies. Solo offline, seed 1337; stesso kick, basso e tempo; nulla adottato.
- **Classe (D-M2-52):** difetto percepito.
- **Principio:** l'inizio resta riconoscibile dove il tema **ritorna** (frasi 1, 5, 8) e nella frase F; nelle altre quattro si **sviluppa** con operazioni semplici sulla stessa cellula, non con incipit nuovi.

## 1. Versioni

Base **T2** di I9 sexies. Battuta 1 di N2: (0,8,0)(8,4,2)(12,4,3). Formato (sedicesimo, durata, grado).

| Frase | T2 | **T3** | Operazione |
|---|---|---|---|
| 1, S | originale | originale | ritorno |
| 2, S′ | originale | (0,4,1)(4,4,0)(8,4,2)(12,4,3) | nota di volta prima del tema |
| 3, V | originale | (4,4,0)(8,4,2)(12,4,3) | partenza ritardata di un quarto |
| 4, S′ | originale | (0,8,2)(8,4,3)(12,4,4) | progressione: la cellula due gradi sopra |
| 5, S | originale | originale | ritorno |
| 6, F | originale | originale | la F ripete già la battuta 1 |
| 7, V | originale | (0,8,4)(8,4,3)(12,4,2) | la cellula rovesciata, discendente |
| 8, C o Z | originale | originale | ritorno |

- In B i gradi si specchiano (7 − g), come nel resto di B2; in A′ come in A. Conflitti con Corpo: regola di I9. Tutto il resto è T2.
- **R1** resta come àncora d'ascolto.

## 2. Criteri

| ID | Criterio | Previsione |
|---|---|---|
| L1 | Fuori dalle battute 1 delle frasi 2, 3, 4 e 7 di ogni sezione, T3 identica a T2; T2 rigenerata uguale a I9 sexies (CSV identico, render entro 0,001); fuori dal Vettore tutto identico | Sì |
| L2 | Conflitti 0; note spostate ≤ 20 % per sezione | Sì |
| L3 | Almeno metà delle note sopra Corpo in ogni frase | Sì |
| L4 | Nessuna nota sopra 84 in A e A′; salto massimo ≤ 9; confini A→B e B→A′ ≤ 9 | Sì |
| L5 | Battute 1 distinte fra le otto frasi di A: T2 1, T3 5; l'originale in 4 su 8 | Sì, per costruzione |
| L6 | Render MEASURED, limiter 0 dB, nessuno scarto, picco ≤ −1 dBFS; estratti entro 0,1 LU | Sì |

L1 e L6 bloccano la consegna; gli altri si riportano senza ritocchi.

## 3. Ascolto cieco del titolare (circa 5 minuti)

Quattro estratti di 64 s, la sezione A intera: R1, T2, T3 e un duplicato di T2 o di T3, scelto a caso. Ordine casuale, loudness alla più debole.

Domande:
1. Metterli in ordine dal meno al più ripetitivo (parità ammesse).
2. Per ciascuno: la melodia è «una frase con inizio e fine» o «una figura che si ripete»?
3. Per ciascuno: sembra **sempre lo stesso tema**, anche quando cambia? (sì / a tratti / no)

| ID | Previsione |
|---|---|
| W1 | T3 meno ripetitiva di T2, in ogni esemplare presente |
| W2 | T3 «una frase con inizio e fine» in almeno un esemplare |
| W3 | T3 «sempre lo stesso tema»: «sì» in ogni esemplare |
| W4 | Duplicato adiacente o alla pari con l'originale |

**Regola**
1. **T3 candidata** se W1, W3 e W4 sono confermate. W2 si riporta: è H2 dell'esperto, che decide lui.
2. **W3 mancata:** l'inizio variato rompe l'identità del tema, cioè varietà fittizia. T3 si scarta, qualunque sia W1.
3. **W4 mancata:** indicazione debole, nessuna candidata.
4. Altrimenti T2 non diventa candidata per questo: resta la decisione di I9 sexies (R1).

## 4. Limiti

- **La V riscritta non si riconferma qui:** la conferma della parte 1 di I9 sexies si rimanda all'ascolto dell'esperto, con estratti di controllo scelti lontano dagli attacchi della battuta 3. È una rinuncia dichiarata.
- Un ascoltatore che conosce l'ipotesi e ha descritto l'incipit lui stesso; con tre versioni un ordine favorevole può capitare a caso circa una volta su due.
- Le quattro operazioni cambiano insieme: se T3 passa, non si sa quale conti.
- Motivi d'autore, un seed, timbri provvisori; un'adozione richiede un ADR.
