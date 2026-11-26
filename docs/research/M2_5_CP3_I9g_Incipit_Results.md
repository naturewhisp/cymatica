# M2.5 CP-3 — I9 septies, l'inizio delle frasi: risultati

- **Pre-registrazione:** [documento](M2_5_CP3_I9g_Incipit_Preregistration.md), SHA-256 (LF) `d4ba96ec14c37184ccf9b54149333f86488818a1a59d8c56c0d347a8e9e6d866`.
- **Dati:** `experiments/m25_cp3_motif/incipit.{py,json}`. Solo offline, seed 1337; nulla adottato.

| ID | R1 | T2 | T3 | Esito |
|---|---|---|---|---|
| L1 | CSV e render identici a I9 sexies | identici | fuori dalle battute 1 variate uguale a T2 | Confermata |
| L2, note spostate A / B / A′ | 2 / 13 / 1 | 2 / 13 / 1 | 2 / 13 / 1 | Confermata, conflitti 0 |
| L3, minimo sopra Corpo | 1,00 | 1,00 | 1,00 | Confermata |
| L4, nota più alta in A e A′; salto massimo; confini | 88; 9; 5 / 5 | 84; 7; 5 / 5 | 84; 7; 5 / 5 | Confermata |
| L5, battute 1 distinte in A; originali | 1; 8 | 1; 8 | 5; 4 | Confermata, per costruzione |
| L6 | | | | MEASURED, limiter 0; estratti entro 0,0004 LU; picco −5,1 dBFS |

**Effetto non previsto, nella direzione del rilievo dell'esperto:** in T3 le frasi che cominciano sulla tonica scendono da 8 a 5 per sezione, e la durata sulla tonica dal 22 al 18 % in A. Non era un obiettivo.

## Ascolto cieco del titolare (2026-11-26)

Risposte trascritte prima di aprire la chiave:

> 1. Ordine dal meno al più ripetitivo
> `2 = 3, 1, 4`
>
> * `2 = 3` mi sono risultati indistinguibili all'ascolto e sono nettamente i meno ripetitivi: l'attacco delle frasi cambia nei punti giusti e fa finalmente respirare il discorso.
> * `1` resta a metà: scorrevole nelle code (movimento per grado congiunto già a ~0:11, poi ~0:19–0:22 e ~0:51–0:54), ma riparte tutte e 8 le volte dallo stesso.
> * `4` è il più ripetitivo e rigido: ripete 8 volte su 8 e presenta i due salti spigolosi a ~0:19–0:21 e ~0:51–0:53.
>
> 2. «Frase con inizio e fine» o «figura che si ripete»?
>
> * brano_1.wav: «figura che si ripete»
> * brano_2.wav: «frase con inizio e fine»
> * brano_3.wav: «frase con inizio e fine»
> * brano_4.wav: «figura che si ripete»
>
> 3. Sembra sempre lo stesso tema, anche quando cambia?
>
> * brano_1.wav: Sì
> * brano_2.wav: Sì
> * brano_3.wav: Sì
> * brano_4.wav: Sì (salvo il breve scarto a ~0:19 e ~0:51 che suona un po' estraneo alla linea, ma il tema resta chiaramente lo stesso).

**Chiave, aperta dopo:** 1 = T2, 2 = T3, 3 = T3 (duplicato), 4 = R1. Le risposte sopra non sono state modificate.

| Versione | Posto | Melodia | Stesso tema |
|---|---|---|---|
| **T3** (due volte) | **meno ripetitiva**, alla pari | **frase con inizio e fine** (due volte) | sì, sì |
| T2 | metà | figura che si ripete | sì |
| R1 | più ripetitiva | figura che si ripete | sì, con «uno scarto» a ~0:19 e ~0:51 |

| ID | Esito |
|---|---|
| W1, T3 meno ripetitiva di T2 in ogni esemplare | Confermata |
| W2, T3 «frase con inizio e fine» | Confermata, in entrambi gli esemplari |
| W3, T3 sempre lo stesso tema | Confermata |
| W4, duplicato alla pari | Confermata («indistinguibili») |

**Regola:** W1, W3 e W4 confermate, quindi **T3 è candidata** offline. W2 è il primo «frase con inizio e fine» da quando si prova N2: è del titolare, e per H2 decide l'esperto. Nulla adottato.

**Lettura, post hoc**
- Le descrizioni coincidono ancora con il piano: in T2 il movimento a ~0:11 (cellula x a 12 s) e le V a ~0:19–0:22 e ~0:51–0:54; in R1 i due salti a 20 e 52 s, ora detti anche «un po' estranei alla linea».
- Il salto di R1 è indicato per la terza volta, in tre prove e con domande diverse. Sostiene la V riscritta, che resta da confermare con l'esperto.
- L'ordine coincide di nuovo con la sequenza delle versioni (R1 → T2 → T3). Con tre versioni può capitare a caso, ma il duplicato è riconosciuto e le descrizioni nominano le differenze giuste.

**Limiti:** un ascoltatore che conosce l'ipotesi e ha indicato lui la causa; solo la sezione A; un seed; le quattro operazioni non sono separate.

**Esito:** T3 candidata, con la V riscritta e il respiro pieno che contiene. Prossimo passo proposto: brano intero con T3 all'esperto.
