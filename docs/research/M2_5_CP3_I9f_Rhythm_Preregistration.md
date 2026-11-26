# M2.5 CP-3 — I9 sexies, ritmo delle frasi e V riscritta. Pre-registrazione

- **Stato:** scritto il 2026-11-25, **prima** di codice, render e misure. L'hash SHA-256 (LF) è registrato in `progress.md`. Dopo l'hash non si modifica.
- **Origine:** ripetitività 5 e «una figura che si ripete» dell'esperto (2026-11-25); in R1 sette frasi su otto per sezione hanno gli stessi attacchi; V suona forzata dodici volte su dodici ([I9 quinquies](M2_5_CP3_I9e_V_Leap_Results.md)). Scelta del titolare: riscrivere V insieme al ritmo. Solo offline, seed 1337; stesso kick, basso e tempo; nulla adottato.
- **Classe (D-M2-52):** difetto percepito (ripetitività, V forzata). Nessun brano dell'esperto è un obiettivo.
- **Principio:** «ricordi, sviluppi, sorprenda e ritorni». Non si cercano otto ritmi diversi: sarebbe varietà fittizia. Una sola cellula nuova si sviluppa e il ritmo originale ritorna in metà delle frasi.

## 1. Versioni

Formato (sedicesimo, durata, grado). Base R1 (respiro pieno).

- **Cellula x**, battuta 2: (16,4,5)(20,4,4)(24,8,3) al posto di (16,8,5)(24,8,3).
- **Cellula y**, battuta 3: (32,6,6)(38,6,5)(44,4,4) al posto di (32,12,·)(44,4,·).
- **Cellula z**, battuta 4: (48,4,2)(52,4,1)(56,8,0) al posto di (48,6,2)(54,2,1)(56,8,0).

| Frase | R1 | T1 | T2 |
|---|---|---|---|
| 1, S | originale | originale | originale |
| 2, S′ | originale | originale | x |
| 3, V | V di oggi | **x + y** | x + y |
| 4, S′ | originale | originale | originale |
| 5, S | originale | originale | originale |
| 6, F | con risposta | con risposta | con risposta |
| 7, V | V di oggi | **x + y** | x + y + z |
| 8, C o Z | originale | originale | originale |

- **T1** cambia solo V, in A e A′; B resta di oggi. **T2** si applica anche a B, con i gradi specchiati (7 − g) e la stessa regola sui conflitti (I9).
- In T1 e T2 V non sale più di due gradi: la cima scritta è il grado 6, come nelle altre frasi.

## 2. Criteri

| ID | Criterio | Previsione |
|---|---|---|
| K1 | Fuori dal Vettore identico; R1 rigenerata uguale a I9 quinquies (CSV identico, render entro 0,001); T1 identica a R1 fuori dalle frasi 3 e 7 di A e A′ | Sì |
| K2 | Conflitti 0; note spostate ≤ 20 % per sezione | Sì |
| K3 | Almeno metà delle note sopra Corpo in ogni frase | Sì |
| K4 | T1 e T2: nessuna nota sopra 84 in A e A′; salto massimo ≤ 9 | Sì |
| K5 | Ritmi distinti fra le otto frasi di A: R1 2, T1 3, T2 5; in T2 il ritmo originale in 4 frasi su 8 | Sì, per costruzione |
| K6 | Note per sezione: T2 al massimo il 10 % in più di R1 | Sì |
| K7 | Render MEASURED, limiter 0 dB, nessuno scarto, picco ≤ −1 dBFS; estratti di ogni parte entro 0,1 LU | Sì |

K1 e K7 bloccano la consegna; gli altri si riportano senza ritocchi. K5 ha poco peso.

## 3. Ascolto cieco del titolare (circa 7 minuti)

**Parte 1, forzato.** Otto estratti di 20 s, ordine casuale:
- R1, T1, T2 alle battute 10 e 74 (la battuta 3 di V), con inizio casuale fra 6 e 14 s;
- **due controlli senza V**, da R1, interamente fra la battuta 12 e la battuta 23 (A) e fra la 76 e la 87 (A′).

Domanda: il passaggio più forzato, a che secondo, e quanto: **0 per niente, 1 poco, 2 abbastanza, 3 molto**. Conta se dista al massimo 1 dal secondo intero in cui comincia la battuta 3 di V; altrimenti la versione vale 0 in quel punto. Nei controlli conta l'intensità ovunque.

**Parte 2, ripetitività.** Quattro estratti di 64 s: A intera di R1, T1, T2 e un duplicato di uno dei tre a caso. Domanda: **metterli in ordine dal meno al più ripetitivo** (parità ammesse), e dire per ciascuno se la melodia è «una frase con inizio e fine» o «una figura che si ripete». Niente voti.

**Previsioni**

| ID | Previsione |
|---|---|
| G1 | R1 con intensità ≥ 1 in entrambi i punti, e la sua somma maggiore della somma dei due controlli (la prova è informativa) |
| G2 | T1: somma delle intensità ≤ 1 e almeno 2 in meno di R1 |
| G3 | T2: come G2 |
| G4 | T2 meno ripetitiva di R1 in ogni esemplare presente |
| G5 | Duplicato adiacente o alla pari con l'originale |

**Regola**
1. **G1 mancata:** la parte 1 non è informativa; nessuna conclusione su V.
2. **T1 candidata** se G1 e G2 sono confermate.
3. **T2 candidata** se G1, G3, G4 e G5 sono confermate. Se passano entrambe, si preferisce T2 solo se è meno ripetitiva anche di T1; altrimenti T1, che cambia meno.
4. Se G5 manca, la parte 2 è indicazione debole e T2 non è candidata.
5. Altrimenti R1 resta, senza ritocchi a tentativi.

La candidatura di T2 vale come proposta da confermare nel prossimo ascolto dell'esperto: H1 e H2 sono sue.

## 4. Limiti

- V riscritta abbassa la cima **e** cambia il ritmo: se G2 passa, non si sa quale dei due conti. È dichiarato e accettato dal titolare.
- G4 ha un peso modesto: con tre versioni un ordine favorevole può capitare a caso circa una volta su due.
- Un ascoltatore che conosce l'ipotesi; pochi estratti; un seed; timbri provvisori.
- La battuta 1 di ogni frase resta identica in tutte le versioni: è l'identità del tema, ma può bastare a far dire «figura che si ripete».
- Motivi d'autore, senza planner né K4: un'adozione richiede un ADR.
