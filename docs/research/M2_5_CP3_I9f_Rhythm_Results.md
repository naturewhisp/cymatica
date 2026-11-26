# M2.5 CP-3 — I9 sexies, ritmo delle frasi e V riscritta: risultati

- **Pre-registrazione:** [documento](M2_5_CP3_I9f_Rhythm_Preregistration.md), SHA-256 (LF) `82b26b69105c53d5a4e9fd51f6935ae5f9f144c0ac8b0933453a42b16a42c9dc`.
- **Dati:** `experiments/m25_cp3_motif/rhythm.{py,json}`. Solo offline, seed 1337; nulla adottato.

| ID | R1 | T1 | T2 | Esito |
|---|---|---|---|---|
| K1 | CSV identico a I9 quinquies, render diverso di 0 | fuori dalle V identica | | Confermata |
| K2, note spostate A / B / A′ | 2 / 13 / 1 | 2 / 13 / 1 | 2 / 13 / 1 | Confermata, conflitti 0 |
| K3, minimo sopra Corpo | 1,00 | 1,00 | 1,00 | Confermata |
| K4, nota più alta in A e A′; salto massimo | 88; 9 | 84; 7 | 84; 7 | Confermata |
| K5, ritmi distinti in A; frasi col ritmo originale | 2; 7 | 3; 5 | 5; 4 | Confermata, per costruzione |
| K6, note A / B / A′ | 81 / 81 / 79 | 85 / 81 / 83 | 86 / 86 / 84 | Confermata (T2 +6 %) |
| K7 | | | | MEASURED, limiter 0; estratti entro 0,013 e 0,0003 LU (seconda estrazione, quella consegnata); picco −5,1 dBFS |

## Ascolto cieco del titolare (2026-11-26)

Risposte trascritte prima di aprire la chiave:

> ho provato a essere il più dettagliato possibile questa volta, tieni presente che non sono esperto di musica e potrei essermi sbagliato su note o altro.
>
> parte 1
>
> 1: 0:12, 2
> 2: 0
> 3: 0
> 4: 0:11, 2
> 5: 0
> 6: 0
> 7: 0
> 8: 0:12, 2
>
> parte 2
> 4, 1 = 2, 3
>
> 4 mi è sembrato leggermente il meno ripetitivo perché introduce movimento già nella seconda frase (~0:11), evitando la doppia partenza identica iniziale di 1 e 2.
>
> 1 = 2 mi sono risultati indistinguibili all'ascolto: più morbidi e variati di 3 grazie alle frasi scorrevoli a ~0:16–0:24 e ~0:48–0:56, ma con più attacchi uguali.
>
> 3 è nettamente il più rigido e ripetitivo: attacca tutte e 8 le frasi allo stesso modo con scansione ritmica molto piatta, interrotta solo dal salto spigoloso a ~0:19 e ~0:51.
>
> in tutti i brani c'è una figura che si ripete.
>
> Nota: rispetto agli estratti da 78 s della sessione precedente, qui la chiusura generale a 64 s funziona molto meglio e in 4, 1 e 2 le code delle singole frasi dialogano con più naturalezza; tuttavia, poiché tutte e 8 le frasi continuano a ripartire ogni 8 secondi dallo stesso identico incipit ascendente, sull'arco dell'intero minuto prevale ancora in tutti e quattro l'impressione di una figura ciclica variata in coda più che di una frase compiuta.

**Chiave, aperta dopo.** Le risposte sopra non sono state modificate.

**Parte 1**

| Estratto | Contenuto | Battuta 3 di V | Risposta | Conta |
|---|---|---|---|---|
| 1 | controllo senza V, A′ (da 145,5 s) | — | 0:12, 2 | **2** (controllo: conta ovunque) |
| 2 | T2, battuta 74 | 12,17 | 0 | 0 |
| 3 | T2, battuta 10 | 10,41 | 0 | 0 |
| 4 | R1, battuta 74 | 9,93 | 0:11, 2 | **0** (dista 2 s: fuori dalla finestra) |
| 5 | T1, battuta 10 | 10,83 | 0 | 0 |
| 6 | controllo senza V, A (da 26,0 s) | — | 0 | 0 |
| 7 | T1, battuta 74 | 8,02 | 0 | 0 |
| 8 | R1, battuta 10 | 12,39 | 0:12, 2 | **2** |

Somme: R1 2, T1 0, T2 0, controlli 2.

**Parte 2:** 1 = T1, 2 = T1 (duplicato), 3 = R1, 4 = T2. Ordine dato: **T2 < T1 = T1 < R1**.

| ID | Esito |
|---|---|
| G1, R1 ≥ 1 in entrambi i punti e sopra i controlli | **Mancata:** a 74 la risposta è fuori finestra; somma 2 contro 2 dei controlli |
| G2, T1 | 0, ma subordinata a G1 |
| G3, T2 | 0, ma subordinata a G1 |
| G4, T2 meno ripetitiva di R1 | Confermata |
| G5, duplicato alla pari | Confermata (T1 = T1) |

**Regola, alla lettera:** G1 mancata, quindi la parte 1 non è informativa (punto 1). T1 e T2 richiedono G1 (punti 2 e 3): **nessuna è candidata. R1 resta.**

**Lettura, post hoc e non pesata dalla regola**
- **Parte 1:** il controllo di A′ è segnalato a 0:12, cioè a 157,5 s del brano: l'attacco della battuta 3 di una frase S (battuta 83), sul Do6 dopo un salto da Sol5. In R1 a 74 la risposta cade 1,1 s dopo l'attacco della battuta 3 di V. Possibile che il «forzato» riguardi l'attacco della battuta 3 in generale, non solo V: ipotesi, non provata, e in contrasto con I9 quinquies, dove S′ non era mai indicata.
- **Parte 2, descrizioni precise sul piano:** «salto spigoloso a ~0:19 e ~0:51» in R1, dove la battuta 3 di V attacca a 20 e 52 s; nessun salto indicato in T1 e T2. In T1 «frasi scorrevoli a ~0:16–0:24 e ~0:48–0:56», che sono esattamente le due frasi V. In T2 «movimento già nella seconda frase (~0:11)», dove la cellula x comincia a 12 s. È un sostegno spontaneo alla V riscritta, che la regola non permette di contare.
- **Il duplicato è riconosciuto** («indistinguibili»): la parte 2 è coerente.
- **«In tutti i brani c'è una figura che si ripete»:** H2 resta lontana anche in T2. Il titolare indica la causa: ogni frase riparte «dallo stesso identico incipit ascendente» ogni 8 s. È il limite dichiarato nel §4 della pre-registrazione.

**Errore di disegno, mio:** una sola risposta fuori di 1 s basta a far mancare G1, e i controlli non erano scelti lontano dagli attacchi delle battute 3. La regola è stata applicata com'era.

**Esito:** nessun candidato nuovo; R1 resta. Indicazioni non pesate: V riscritta e T2 preferite, incipit identico come causa principale della figura ripetuta. Nulla adottato.
