# M2.5.6 — Qualificazione integrata e chiusura: ingresso e piano

- **Data:** 2026-12-03. **Stato:** **approvato dal titolare il 2026-12-03**, sulla revisione di Gemini (OK): ordine §1 → §2, **P4** rinviata a M5 con il limite dichiarato, **P5** senza sessione dal vivo. Il passaggio a M2.5.6 era approvato a CP-5 ([ADR-0010](adr/0010-m2-5-cp5-decisions.md), L7).
- **Riferimenti:**
  - [ADR-0007](adr/0007-m2-5-entry-decisions.md): §3 (M2.5.6), D-M2-20 (regola di chiusura), D-M2-22 (criterio PASS del device);
  - ADR-0010 (D-M2-65..70);
  - [dossier delle evidenze di M2](m2_procedural_evidence.md).
- **Deliverable (ADR-0007 §3):**
  - build finale e `full_m2_suite`;
  - AC-AO-01A con la prova fisica del tasto SPACE;
  - AC-AO-02;
  - WASAPI ≥ 180 s;
  - ascolto formale;
  - dossier di qualità;
  - review di AGENTS §5.1.1.
- **Regola:** M2.5.6 ripete tutte le verifiche. Nessun esito delle fasi precedenti vale per la build finale.

## 1. Prima della build finale

Sono lavori piccoli, senza ascolti, da fare prima di congelare il commit della build finale.

| # | Lavoro | Perché | Verifica |
|---|---|---|---|
| P1 | **Soglie di D-M2-65 e D-M2-66 nel codice di `acao02_v1`**, con esito `PASS`/`FAIL` per ruolo | D-M2-68: l'esito lo calcola il codice, non una lettura a posteriori | Test unitari su valori sopra, sotto e uguali alle soglie |
| P2 | **Pre-registrazione della qualificazione su device** | D-M2-22 chiede di fissare prima la copertura minima del monitor `IAudioClock` e l'intervallo massimo fra letture | Documento firmato con SHA-256 in `progress.md` |
| P3 | **Controllo sul PCM delle 5 finestre** annotate dalla sessione 2 di E5 (`w5379da20`, `we7db4c11`, `w62dd54a2`, `we833bc72`, `wbd7fcd07`) | D-M2-70: all'esperto vanno solo le anomalie che la misura trova | Campioni tagliati, discontinuità, salti d'ampiezza e rilasci tagliati, con gli strumenti esistenti (`discontinuity`, `fade_events`); esito per finestra |
| P4 | **R-M25-10 (MMCSS)**, «prima di M2.5.6» (D-M2-24) | Il default non è cambiato e il probe usa `games` | **Proposta:** non eseguirla in M2.5. Si qualifica con il default attuale e si dichiara il limite; R-M25-10 passa a M5 con il profilo realtime. Decisione del titolare |
| P5 | **Sessione dal vivo per l'adapter** (D-M2-63) | Il gate deve stabilire se serve | **Proposta: non serve.** E5 ed E6 hanno esercitato l'adapter con un client vero; una sessione dal vivo richiede streaming, fuori dal perimetro di M2 |

## 2. Qualificazione sulla build finale

1. **Commit della build finale,** congelato: Release, Debug e Headless con 0 warning; `full_m2_suite`; CI verde.
2. **AC-AO-01A:** `tone_test` più la prova fisica con il tasto SPACE, fatta dal titolare con la tastiera.
3. **AC-AO-02, misura finale** (D-M2-68): `acao02_v1` sulla configurazione di E4, con le soglie congelate.
4. **Device (D-M2-22):** tre corse WASAPI ≥ 180 s per ogni uscita dichiarata, con:
   - `glitchcal`;
   - PCM uguale al golden;
   - monitor `IAudioClock`;
   - loopback.
5. **Ascolto dell'esperto, breve** (circa 15 minuti, D-M2-70), su una corsa del device e sul pacchetto del gate:
   - una domanda generale su click, saturazione e interruzioni, che vale anche come ascolto della corsa per D-M2-22;
   - l'A/B di Corpo (rilascio);
   - una riga sul timbro (riesame di D-M2-53);
   - i margini del kick;
   - la melodia del seed 34;
   - K4 e D1 solo come orientamento per M6, se il tempo lo consente;
   - le finestre di P3 solo se la misura trova un'anomalia.
   
   Domande in parole semplici, senza nomi di versione.
6. **Dossier di qualità e regola di chiusura D-M2-20:** livello 1 come gate; livelli 2 e 3 riportati.
7. **Review indipendente iterativa** (AGENTS §5.1.1) fino a un esito **OK** senza difetti aperti.

## 3. Ruoli

- **Il titolare:**
  - fa la prova fisica SPACE e le corse sul device: l'agente prepara i comandi e legge i manifest;
  - fa ascoltare l'esperto;
  - decide P4 e P5.
- **L'agente:** P1–P3, la build, le misure, il dossier, la review.
- **Gemini:** revisione indipendente, come per CP-4 e CP-5.

## 4. Decisioni (2026-12-03)

1. Ordine §1, poi §2: approvato.
2. P4: R-M25-10 a M5, con il limite dichiarato: approvato.
3. P5: nessuna sessione dal vivo per l'adapter: approvato.

**Attenzioni della revisione, per l'esecuzione:**
- **P1:** `full_m2_suite` misura il seed 1337, la misura finale il seed `S_f`. Lo stesso codice di `acao02_v1` deve dare l'esito `PASS`/`FAIL` su entrambi, con un parametro di seed e variante, senza duplicare il codice.
- **Ascolto dell'esperto:** per restare in circa 15 minuti, un solo brano intero (la corsa del device sulla build finale) più al massimo uno o due confronti mirati. Si fissa nella pre-registrazione del pacchetto, dopo P1–P3.
