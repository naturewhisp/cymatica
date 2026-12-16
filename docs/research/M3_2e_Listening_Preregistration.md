# NT-13, ascolto cieco di `LevelFormM3_v1` — pre-registrazione

- **Data:** 2026-12-15. **Sotto-fase:** M3.2e, pista musica, codice a `bc78fcf` (revisione OK al giro 3).
- **Chi prepara:** la chat di coordinamento (Claude), su richiesta del titolare. La musica è di Gemini; ascolta una sessione nuova di Gemini (AGENTS §5.4, regole 1 e 7).
- **Domanda:** chi ascolta sente la forma A–B–A′, il ritorno dell'inizio e un brano che si tiene insieme?
- **Non sceglie fra versioni.** Dopo è previsto l'ascolto umano (titolare in M3.5, esperto in M6), quindi basta **una sessione** ([D-M2-55 §10](../M2_5_D-M2-55_Proposal.md)).

## 1. Materiale

| File | Contenuto |
|---|---|
| due brani interi, 69 e 75 s | seed `100` (melodia scritta T3) e seed `102` (melodia del generatore, riposo della cassa in A′) |
| due coppie «ritorno» | prima frase di A, poi prima frase di A′, una per brano |
| due coppie «contrasto» | prima frase di A, poi prima frase di B, una per brano |
| una coppia identica (B0) | prima frase di A′ del seed `100`, due volte |
| un duplicato nascosto (B0) | la coppia «ritorno» del seed `102`, sotto un altro nome |

- **Scelta del secondo seed:** il primo da `101` in su con melodia del generatore e riposo della cassa, cioè le due strade che il seed `100` non prova. Regola fissata prima di generare l'audio.
- **Risposte vere note:** nel piano la melodia della prima frase di A′ è uguale nota per nota, e negli stessi istanti, a quella di A, in tutti e due i brani. Cambia ciò che la accompagna: in A il basso tace, in A′ suona. In B melodia, scala e tempo sono altri.
- **Provenienza:** [`render_levels.cpp`](experiments/m3_2e_listening/render_levels.cpp) sulle librerie della pista, build Release. Il WAV del seed `100` ha lo stesso SHA-256 di quello della pista (`c2ad8c65…`). Manifest dei due brani: `PASS`.
- **Pacchetto:** [`make_package.py`](experiments/m3_2e_listening/make_package.py), impronte in [`package.json`](experiments/m3_2e_listening/package.json). Ordine mescolato; la chiave sta in `artifacts/expert_listening`, fuori dal versionamento, con SHA-256 `eda23910…2b01`.

## 2. Esecuzione

- Una sessione nuova, ragionamento **medio**, aperta solo sulla cartella `ascolto_agente_2026-12-15`, fuori dal repository, con il [prompt d'apertura](experiments/m3_2e_listening/prompt_apertura.txt).
- Le risposte si trascrivono parola per parola prima di aprire la chiave.
- Con `repository`, `sealed`, `diagnostic_pack` o `code_execution` veri la sessione non vale e si ripete.

## 3. Regole

| ID | Voce | Atteso |
|---|---|---|
| L1 | forma, per ciascun brano | `b` (cambia e alla fine torna qualcosa dell'inizio) |
| L2 | coerenza, per ciascun brano | ≥ 5 |
| L3 | ripetitività, per ciascun brano | ≤ 5, il riferimento del [controllo del 2026-12-02](M2_5_CP3_Gemini_Check_Results.md) |
| L4 | fuori posto, per ciascun brano | no |
| L5 | finale, per ciascun brano | concluso |
| L6 | melodia nelle coppie «ritorno», duplicato compreso | stessa |
| L7 | melodia nelle coppie «contrasto» | diversa |
| B0-1 | coppia identica | stessa, uguale |
| B0-2 | duplicato | le stesse due risposte dell'originale |

Descrizione, interesse, osservazioni e il «resto» delle coppie non identiche si riportano, ma non decidono.

**Esiti:**
- **Tutto come atteso:** la parte d'ascolto di NT-13 è fatta.
- **Una voce L diversa, oppure «non so»:** seconda sessione nuova, stesso pacchetto e stesso livello. Se la voce manca in entrambe, mi fermo, la indago e la riporto al titolare prima dell'integrazione. Se manca in una sola, è dubbia: si annota per l'ascolto di M3.5 e non blocca. Per L4 le due sessioni devono indicare lo stesso brano e punti entro 4 s.
- **Un controllo B0 fallito:** i confronti della sessione sono un'indicazione debole; seconda sessione nuova. Se fallisce anche lì, le coppie non decidono e lo riporto al titolare.

## 4. Fuori ambito, e quindi non chiesto

Cambi di tempo, registro e timbro, groove, stanchezza, istanti sotto 1 s, click (AGENTS §5.4, regola 5). Registro e cambi di tempo restano a `SEM-39`.

## 5. Limiti

- Due brani su 1 536 profili: è un controllo, non una prova su tutti.
- Coppie e brani stanno nella stessa sessione: i brani ascoltati prima possono aiutare a riconoscere i ritorni.
- Le coppie identica e duplicata hanno file della stessa lunghezza di altre, ma chi guardasse le dimensioni potrebbe farsi un'idea; il prompt vieta il terminale.

Materiale, pagina e regole non cambiano dopo le risposte.
