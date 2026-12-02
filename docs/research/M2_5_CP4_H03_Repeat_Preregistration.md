# CP-4, K1: ripetizione del null test di H-03 sul contenuto attuale — pre-registrazione

- **Data:** 2026-12-02. **Milestone:** M2.5, CP-4, decisione K1 ([ingresso di CP-4](../M2_5_CP4_Entry.md), approvato dal titolare il 2026-12-02 con tre precisioni della revisione di Gemini).
- **Origine:** il [null test di H-03](M2_5_H03_Release_Null_Test_Results.md) del 2026-11-25 era sul contenuto prima di CP-3. La sua [pre-registrazione](M2_5_H03_Release_Null_Test_Preregistration.md) (seconda firma `bb456006…`) dice: «se il contenuto cambia, la misura si ripete prima del congelamento».
- **Che cosa resta uguale:** parti A e B, controlli C1–C7, predizioni P1–P10 nel loro testo e la **regola del §6**. Tutto quello che questo documento non nomina si applica come firmato allora.

## 1. Che cosa cambia nel contenuto (letto oggi sul piano esportato, prima delle predizioni)

Seed 1337, produzione dopo CP-3 (`83fc071`): kick Do2 con click +3 dB, basso dentro Corpo sullo slot 1, melodia T3.

| | Note | NoteOff | Coincidenti con un attacco dello stesso ruolo | Liberi |
|---|---:|---:|---:|---:|
| Pulso | 436 | 436 | 0 | 436 (one-shot, il NoteOff non agisce) |
| Diade di Corpo | 192 | 188 (4 pad aperti con NoteOff del planner) | 186 | 2 |
| Basso (Corpo, slot 1) | 243 | 243 | 0 | 243, di cui 30 seguiti da un attacco del basso entro 80 ms |
| Trama | 252 | 252 | 40 | 212 (come il 25/11) |
| Vettore (T3) | 259 | 259 | 255 | 4 (erano 1) |

## 2. Il basso (precisione 1a di Gemini)

- **Il basso resta a 2 ms in ogni variante.** L'override offline del rilascio si applica alle sole voci della corsia normale; il basso usa sempre il de-click di 2 ms.
  - **Motivo:** con un rilascio lungo, i 30 NoteOff del basso seguiti da un nuovo attacco entro 80 ms taglierebbero la coda sul suo unico slot. Questi tagli sporcherebbero C6, P2 e il residuo di Corpo.
  - K1 lascia comunque il basso a 2 ms.
  - La produzione non cambia, perché senza override il rilascio è già 2 ms per tutti.
- **Parte A:** lo stem di Corpo contiene il basso, che è uguale in ogni variante e si cancella nel residuo. P2 e le finestre di Corpo usano i soli NoteOff della diade: gli eventi applicati dello slot 1 sono esclusi.
- **Parte B:**
  - le diadi si formano senza gli eventi del basso, così il basso non sposta l'alternanza pari/dispari;
  - tutto il basso va nel mezzo-render pari, perché ha un suo slot e non interagisce con la diade;
  - i tagli e M_hi si contano sui soli NoteOff della diade.

## 3. Vettore (precisione 1b)

La regola del §6 vale **per Trama e per Vettore, come firmata**. Con T3 Vettore ha solo 4 NoteOff liberi: le rilevazioni sui rilasci a 2 ms saranno quasi certamente meno di 20, quindi la condizione è `NOT_APPLICABLE` e nessun candidato si propone per costruzione. Se invece a 2 ms Vettore avesse almeno 20 rilevazioni, la regola si applicherebbe anche a Vettore e il suo candidato entrerebbe nell'ADR di K1.

## 4. Controllo aggiunto, C8: slot 5 della Trama sulle varianti (precisione 1c)

Al valore candidato della Trama (se la regola ne dà uno) si rende in offline, contando le **ReleaseCut** e i **furti di voce della Trama**, cioè dello slot 5:
- le 768 combinazioni di `fixture-variants-v1` con il seed 1337 (melodia T3);
- i seed 1–64 con la variante estratta (melodia del generatore o T3, come esce);
- i seed 1–64 con la melodia scambiata.

**Atteso:** 0 tagli e 0 furti della Trama in tutti gli 896 render. Se C8 fallisce, il candidato non si adotta e si riporta al titolare.

## 5. Predizioni aggiornate

Restano P1, P3, P4, P5, P6, P8 e P9 come firmate. Cambiano:

| ID | Predizione |
|---|---|
| P2 | Parte A, diade di Corpo: tagli uguali al conteggio a 2 ms per ogni R; energia del residuo di Corpo confinata per ≥ 99,9 % dopo i NoteOff liberi della diade |
| P7 | Trama a 2 ms: rilevazioni sui rilasci ≥ 191 dei 212 NoteOff liberi (invariata). Vettore: meno di 20 |
| P10 | Tagli della diade segnalati da M_hi a 30 ms: al più 24, quanto il 25/11. Il click del kick è più forte di 3 dB e copre di più |
| P11 | Candidato della Trama dalla regola: 80 ms come il 25/11 (11 rilevazioni su 212) |

## 6. Esito e decisione

- **Trama:** si adotta il candidato della regola, se C1–C8 passano, con un ADR di K1, il golden aggiornato con il suo motivo e la suite.
- **Vettore:** si adotta un candidato solo se la regola lo dà (vedi §3).
- **Corpo:** la regola del §6 resta. Se propone l'A/B d'ascolto, l'A/B va **in coda al gate di M2.5.6** (opzione A del titolare) e la diade resta a 2 ms.
- **Basso e Pulso:** 2 ms e nessuna modifica.

## 7. Strumento

Prima della misura servono due modifiche, solo offline, con test:
- l'override del rilascio non si applica alla corsia del basso;
- `release_null_v1` esclude lo slot 1 da NoteOff, finestre e diadi di Corpo.

Poi `release_null_v1` sul contenuto attuale e, per C8, un render delle varianti con il candidato. Release e Debug `/WX`, suite. Nessun ascolto.

## 8. Che cosa non si cambia dopo

Regola, soglie, griglia di R, profilo usato dalla regola e predizioni non cambiano dopo i numeri.
