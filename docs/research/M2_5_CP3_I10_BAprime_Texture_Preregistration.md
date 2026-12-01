# M2.5 CP-3 — I10, il passaggio 2→3 e la Trama. Pre-registrazione

- **Stato:** scritto il 2026-12-01, **prima** di codice, render e ascolti. L'hash SHA-256 (LF) è registrato in `progress.md`. Dopo l'hash non si modifica.
- **Origine:** passaggio 2→3 (B→A′) «brusco» in sei sessioni su sei, anche nel terzo ascolto con W, per l'esperto e per Gemini; 1→2 «naturale» nel terzo ascolto.
- **Classe (D-M2-52):** difetto percepito. **Ambito D-M2-55:** passaggi, quindi Gemini decide; l'esperto conferma al gate di CP-3.
- **Base:** W (T3 di I9 septies), seed 1337, stesso kick, basso e tempo; solo offline, nulla adottato.

## 1. Diagnosi sul piano (letta prima di scrivere)

| Confine | Kick | Basso | Trama | Tempo |
|---|---|---|---|---|
| 1→2, 64 s | continuo | pedale (4 note) nell'ultima frase di A e nella prima di B | **continua**: 20 note prima, 20 dopo | 120 → 140 |
| 2→3, 118,86 s | continuo | pedale nell'ultima di B e nella prima di A′ | **si spegne**: 20 note nella frase 15, 0 nelle frasi 16–19 (maschera d'autore D-M2-44) | 140 → 120 |

L'ipotesi di Gemini (A finisce «senza batteria») non è confermata: il kick suona fino alla fine di A. La differenza fra i due confini è la Trama, che a 2→3 sparisce nello stesso istante in cui il tempo rallenta.

## 2. Versioni (una sola variabile: dove la Trama esce)

| Versione | Trama |
|---|---|
| **W** | come oggi: esce al confine |
| **Wa**, continua | nella frase 16 suona la Trama della frase 20, spostata di 4 battute (stesso accordo per battuta); esce al confine fra 16 e 17 |
| **Wb**, prepara | tace nelle ultime 2 battute di B (62–63); esce prima del confine, come un respiro |

Tutto il resto è W, nota per nota.

## 3. Criteri

| ID | Criterio |
|---|---|
| E1 | Fuori dalla Trama nelle battute 62–67, tutto identico a W; W rigenerata uguale a `k3_T3` di I9 septies (CSV identico, render entro 0,001) |
| E2 | Wa: note della Trama nella frase 16 uguali per numero e ritmo a quelle della frase 20; nessun conflitto di classe 1 o 6 con Corpo all'attacco |
| E3 | Wb: nessuna nota della Trama che attacca nelle battute 62–63 |
| E4 | Render MEASURED, limiter 0 dB, nessuno scarto, picco ≤ −1 dBFS; estratti entro 0,1 LU |

E1 ed E4 bloccano la consegna.

## 4. Ascolto: Gemini, ascoltatore agente (D-M2-55)

- **Estratti:** 24 s, da 106,86 a 130,86 s (confine a 12 s): W, Wa, Wb e un duplicato di uno dei tre, scelto a caso. Ordine casuale, loudness alla più debole.
- **Pacchetto:** zip con i quattro WAV e un `LEGGIMI` con le domande, la **domanda d'onestà** e i **campi d'accesso** (P-M25-03 §1).
- **Due sessioni nuove** aperte solo sulla cartella estratta fuori dal repository; risposte trascritte prima della chiave.
- **Domande, per estratto:** il passaggio a metà è naturale, un po' forzato o brusco? Che cosa lo rende così? Ordine di preferenza dei quattro.

| ID | Previsione |
|---|---|
| G1 | W «brusco» o «un po' forzato» in entrambe le sessioni (la prova riproduce il difetto) |
| G2 | Wa o Wb «naturale» in entrambe le sessioni |
| G3 | Il duplicato riceve lo stesso giudizio dell'originale in ogni sessione |

**Regola**
1. **G1 mancata:** la prova non riproduce il difetto; nessuna versione è candidata.
2. **G3 mancata in una sessione:** quella sessione è indicazione debole; serve l'altra coerente.
3. **Candidata** la versione «naturale» in entrambe le sessioni coerenti. Se lo sono entrambe, quella con posto medio migliore; a parità, **Wb**, che non aggiunge note.
4. Una voce non coincidente fra le sessioni è dubbia (R4): nessuna decisione su quella voce.
5. L'esito è `accepted for implementation`; l'esperto lo conferma al gate di CP-3 (R7). Un'adozione cambia la tabella delle maschere di D-M2-44 e richiede la sua riga nell'ADR.

## 5. Limiti

- Un seed; motivi d'autore; timbri provvisori.
- Il rallentamento resta: se il difetto dipende soprattutto dal tempo, nessuna versione basta (I5 non aveva dimostrato la rampa).
- La Trama di Wa è presa da un'altra frase: è materiale già nel brano, non nuovo.
- Gemini e io conosciamo l'ipotesi; l'ascolto avviene in sessioni senza accesso al repository.
