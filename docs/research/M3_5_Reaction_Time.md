# Tempo di reazione e scala di difficoltà

- **Data:** 2026-12-25, M3.5. **Autore:** Claude, su richiesta del titolare (S-M3-08).
- **Stato:** **proposta** per M4. Nessun valore è accettato o validato. Le soglie di D-M3-10 non cambiano.

## 1. La regola proposta

> Dal momento in cui un preavviso compare, da ogni posto in cui il giocatore era ancora salvo deve restare una via d'uscita per almeno **R** secondi. Alle difficoltà alte la via può richiedere il dash, se è pronto.

R è il tempo concesso per vedere, scegliere e cominciare a muoversi. Il tempo del movimento è già dentro la via d'uscita. La specifica ha già il posto per questa misura: `minReactionSeconds` (§12.6).

Se servono due dash di fila, fra una chiusura e l'altra devono passare la ricarica (0,5 s) più R.

## 2. Quanto ci mette una persona

| Fonte | Compito | Risultato | Letta |
|---|---|---|---|
| [Woods e altri 2015, tempi semplici](https://pmc.ncbi.nlm.nih.gov/articles/PMC4374455) | premere appena si vede qualcosa, 1469 adulti | media 231 ms | solo il riassunto |
| [Woods e altri 2015, tempi di scelta](https://www.frontiersin.org/articles/10.3389/fnhum.2015.00193/full) | scegliere fra due risposte, 1466 adulti di 18–65 anni | 550 ms, deviazione standard 72; circa +2,8 ms per ogni anno d'età | sì, non la correzione pubblicata dopo |
| [Jiang, Kundu e Claypool 2020](https://web.cs.wpi.edu/~claypool/papers/reaction-time/paper.pdf) | giocatori, dal browser | circa 325–350 ms; con due scelte circa la metà in più, con tre circa il doppio | sì |

Gli autori dell'ultimo studio dicono che i loro tempi assoluti non sono affidabili, perché misurati via web, e la differenza fra giocatori più e meno abili non è significativa. Nessuno studio misura un gioco come questo: qui lo schermo è pieno, ma il preavviso è lungo e si impara.

**Lettura:** sotto 0,35 s non c'è scelta, solo riflesso. Circa 0,55 s è una scelta fra due, a mente libera. Da 0,7 s in su c'è margine.

## 3. Provata sui livelli di oggi

`escape_routes --reaction`, `structural`, tutto il livello, un posto ogni 16 u, tutte le minacce. Percentuale di casi in cui resta meno di R:

| Seed | Dash pronto: minimo | meno di 0,6 s | di 0,7 s | di 1 s | A piedi: già perso | meno di 0,5 s | di 0,7 s | di 1 s |
|---|---|---|---|---|---|---|---|---|
| 100 | 0,54 s | 7,3 | 11,6 | 25,5 | 11,4 | 20,8 | 34,3 | 49,9 |
| 101 | 0,54 s | 5,1 | 12,9 | 23,1 | 5,8 | 12,1 | 27,2 | 40,5 |
| 102 | 0,58 s | 1,1 | 3,5 | 24,3 | 9,4 | 18,0 | 28,7 | 48,0 |
| 103 | 0,57 s | 4,8 | 11,3 | 20,1 | 4,1 | 9,7 | 24,2 | 37,3 |
| 104 | 0,57 s | 5,0 | 12,8 | 25,5 | 11,6 | 19,1 | 34,4 | 46,7 |
| 105 | 0,58 s | 2,1 | 5,6 | 23,7 | 7,6 | 16,5 | 29,9 | 47,2 |
| 106 | 0,54 s | 1,5 | 11,3 | 24,2 | 9,1 | 16,5 | 30,0 | 44,8 |
| 107 | 0,54 s | 6,8 | 12,2 | 25,4 | 13,4 | 21,1 | 35,9 | 51,3 |
| 108 | 0,62 s | 0,0 | 2,1 | 18,8 | 3,2 | 6,3 | 10,6 | 30,3 |
| 109 | 0,54 s | 4,8 | 7,7 | 20,7 | 5,1 | 12,3 | 23,4 | 40,7 |

**Col dash pronto restano sempre più di 0,5 s, ma quasi mai 0,7 s dappertutto.** A piedi la regola non è rispettata da nessun livello: per una difficoltà bassa il generatore va cambiato, non basta il preavviso più lungo.

## 4. Provata sulle partite

**Le tre partite intere del titolare** (2026-12-22, seed 100, 15, 12 e 13 colpi). Per ognuno dei 40 colpi, quanto dopo il preavviso esisteva ancora una via d'uscita dal posto in cui era:

| Partita | Col dash com'era: minimo | mediana | A piedi: colpi con meno di 0,5 s |
|---|---|---|---|
| `193252Z` | 0,60 s | 1,42 s | 3 su 15 |
| `193419Z` | 0,57 s | 1,13 s | 2 su 12 |
| `193656Z` | 0,74 s | 1,30 s | 3 su 13 |

Nessuno dei 40 colpi è arrivato con meno di 0,57 s di margine, contando il dash. In 8 su 40, invece, senza il dash il margine era sotto 0,5 s o già finito. Non dice perché il titolare sia stato colpito: poteva non aver visto, non aver capito o aver scelto male.

**Una misura che non funziona.** Ho provato a ricavare il tempo di reazione dal primo cambio di comando dopo ogni preavviso. Le minacce dirette al giocatore danno mediane di 0,28, 0,42 e 0,47 s; tutte le altre, che non lo riguardano, 0,36, 0,42 e 0,57 s. Sono quasi uguali: chi gioca cambia direzione di continuo, quindi quel numero non misura una reazione. **Non va usato per fissare R.** Per un tempo vero serve una prova apposta, con una minaccia alla volta: M5.

**Alla prova di M3.5** si rifà la tabella dei colpi sulle partite dei tre livelli. È solo informativa.

## 5. La scala

Undici punti, da 0 a 10. I preset sono punti sulla scala, non mondi separati.

`R = 2 s × 2^(−livello / 4)`: ogni quattro livelli il tempo si dimezza.

| Livello | 0 | 1 | 2 | 3 | **4** | 5 | **6** | 7 | **8** | 9 | 10 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| R, secondi | 2,00 | 1,68 | 1,41 | 1,19 | **1,00** | 0,84 | **0,71** | 0,59 | **0,50** | 0,42 | 0,35 |
| Preset | | | | | **Assistito** | | **Standard** | | **Intenso** | | |

- **Perché passi in proporzione:** passare da 2,0 a 1,9 s non si nota, da 0,5 a 0,4 s sì. È un'ipotesi da provare in M5.
- **Livelli 0–3:** spazio sotto Assistito, per imparare o per chi ha bisogno di più tempo.
- **Livelli 9–10: riservati.** Stanno sotto il tempo di una scelta fra due. Non si usano finché una prova con persone, in M5, non mostra che sono giocabili.
- **Pure Seed** sta fermo su un livello, scritto nella partita. **Training** usa il livello che serve all'esercizio.
- **I livelli di oggi:** col dash pronto nove su dieci rispettano il livello 8, uno solo (seed 108) il 7. Nessuno rispetta il 6.

**Non cambia solo R.** Lungo la scala si muovono anche:

| | In basso | In alto |
|---|---|---|
| Dash | mai necessario | può essere necessario, sempre pronto (S-M3-06) |
| Preavviso | più lungo, mai meno di R più il tempo per uscire | minimo di oggi, 0,6 s |
| Minacce insieme | poche | molte |
| Spazio libero | largo | stretto |

Il punto in cui il dash diventa necessario è da decidere: propongo dal livello 7, cioè mai in Standard.

**Aumentare un po' alla volta.** La scala si può leggere come numero da 0 a 1 (livello / 10) e muovere a passi piccoli. La specifica ha già un limite del genere, 0,08 per frase (§23.1): sarebbero 0,8 livelli per frase. Un salto si fa solo a inizio frase e mai su una minaccia già annunciata.

## 6. Cosa resta da decidere

| | Quando |
|---|---|
| Regola R nel validatore, con la scala come parametro; livello minimo in cui il dash è necessario | ingresso di M4 |
| Come il generatore rispetta i livelli bassi, dove oggi fallisce | M4 |
| R, passo della scala e posizione dei preset provati da persone; livelli 9 e 10 | M5 |
| Quanto in fretta la difficoltà può salire | M6 |
