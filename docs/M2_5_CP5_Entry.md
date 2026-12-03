# M2.5, CP-5 — ingresso: decisioni, evidenze e proposte

- **Data:** 2026-12-03. **Stato:** **approvato dal titolare il 2026-12-03** (L1–L7 e rinvio a M6), sulla revisione di Gemini, con due precisioni integrate in [ADR-0010](adr/0010-m2-5-cp5-decisions.md) (D-M2-68, D-M2-70).
- **Riferimenti:**
  - [ADR-0007](adr/0007-m2-5-entry-decisions.md), §4 (CP-5) e §5 (calendario);
  - [ADR-0009](adr/0009-m2-5-cp4-decisions.md), D-M2-59..64;
  - [ingresso di M2.5.5](M2_5_5_Entry.md), lavori E1–E6, tutti eseguiti e committati.
- **Domande di CP-5 (ADR-0007):**
  - si ratificano le soglie di AC-AO-02 (H-01, H-02)?
  - si può passare alla build finale (M2.5.6)?
- **Evidenze:**
  - [E2, ricalibrazione](research/M2_5_5_E2_Recalibration_Results.md);
  - [E3, verifica delle soglie](research/M2_5_5_E3_Threshold_Verification_Results.md);
  - [E4, pacchetto con il seed nuovo](research/M2_5_5_E4_New_Seed_Pack_Results.md);
  - [E5, sessione alla cieca](research/M2_5_5_E5_Blind_Session_Results.md);
  - [E6, adapter](research/M2_5_5_E6_Adapter_Evidence_Results.md).

## 1. Decisioni e proposte

| # | Decisione | Evidenza | Proposta |
|---|---|---|---|
| L1 | **H-01, soglie di richiamo e precisione per ruolo** (±50 ms, `stem_onset_profile_v2`) | E3, seed 1–64 diversi dal 1337, nessun seed non valido: tutte le soglie reggono. Minimi (richiamo / precisione):<br>• Pulso 0,997 / 1,000;<br>• Corpo 0,862 / 0,944;<br>• Trama 1,000 / 1,000;<br>• Vettore 0,933 / 0,764.<br>La regola di M2.4 applicata in E2 dà le stesse soglie, tranne la Trama, più stretta: 0,90/0,95 invece di 0,70/0,40 | **Ratificare:**<br>• Pulso 0,90 / 0,95;<br>• Corpo 0,75 / 0,50;<br>• **Trama 0,90 / 0,95**, la versione più stretta, che regge in E3 con margine pieno: dopo il rilascio a 80 ms (D-M2-59) la Trama non ha più rilevazioni spurie, e la soglia larga del 2026-10 rispecchiava il rilascio di 2 ms;<br>• Vettore 0,90 / 0,45.<br>Stato `accepted for implementation`, non `validated` |
| L2 | **H-02, precisione senza le rilevazioni sui rilasci** | E3: 1,000 in ogni ruolo e seed | **Ratificare 0,95 per ruolo** |
| L3 | **Lettura di E5 e livello di `presence_stats_v2`** | Due sessioni cieche:<br>• `BA_u` 1,000 in tutti i ruoli (sessione 1);<br>• 1,000 tranne Trama 0,913, p 0,0076 (sessione 2);<br>• 173/176 concordi, tutte corrette | **Livello: `BA_u` ≥ 0,75 e p ≤ 0,01 per ruolo, in ogni sessione valida.** È il valore della predizione G2, scritto prima delle risposte; lo estendo a tutti i ruoli, dichiarando di aver già visto i numeri.<br>Lettura: **superato** in entrambe le sessioni per tutti i ruoli, Trama della sessione 2 compresa. La deroga sui tre errori non serve; le tre voci dubbie vanno comunque all'esperto al gate (D-M2-55, R4).<br>Lettura a consenso delle due sessioni come regola per le sessioni future |
| L4 | **Seed di E4 in chiaro** | La pre-registrazione E4 li tiene fuori dal repository «fino alla fine di E5». E5 è chiusa | **Pubblicarli** in `progress.md` con la verifica degli impegni (SHA-256). Chiunque può così rigenerare `evaluation_pack_v4` e controllare il sigillato. Il pacchetto non si riusa per sessioni cieche |
| L5 | **Misura finale di AC-AO-02 con soglie congelate** (D-M2-62) | Le soglie si fissano qui | A **M2.5.6**, sulla build finale:<br>• `acao02_v1` sul seed nuovo di E4 (la fixture `S_f`), con le soglie di L1–L2 congelate;<br>• l'esito per ruolo è `PASS` o `FAIL` contro le soglie, senza ritocchi |
| L6 | **Dimensionamento dei pacchetti ciechi futuri** | Costo di E5: 145 file, due sessioni da 30 minuti | **Regola:** il pacchetto si dimensiona al minimo che basta (per v2: almeno 4 unità per classe e p minimo ≤ 0,01, per esempio 4 + 5 unità per ruolo); finestre e costo si dichiarano prima della sessione |
| L7 | **Passaggio a M2.5.6** | E1–E6 eseguiti; contenuto congelato; adapter esercitato | **Procedi.** M2.5.6 comprende:<br>• build finale Release, Debug e Headless;<br>• corse su device con il criterio D-M2-22;<br>• misura finale (L5);<br>• review indipendente iterativa (AGENTS §5.1.1);<br>• gate dell'esperto, con la coda del §2 |

## 2. Coda per il gate di M2.5.6

**Già registrata:**
- A/B di Corpo (rilascio);
- K4 e D1 come orientamento per M6;
- riga sul timbro (riesame di D-M2-53);
- margini del kick;
- melodia del seed 34.

**Aggiunta da E5:**
- le tre voci dubbie di Trama (`w15b2e560`, `wf93a7a8a`, `w263fac10`);
- le note fuori ambito della sessione 2: «lieve saturazione», «interruzione a metà finestra», «click». Non sono verificate.

## 3. Registro dei suggerimenti (ADR-0007 §8.1)

- Nessuna voce ha scadenza CP-5.
- La voce dell'ascoltatore A del 2026-11-19 («cambiare qualcosa ogni 8 battute») cita M2.5.5 insieme a CP-3. Il contenuto però è congelato da D-M2-61, quindi in M2.5 non si tocca. Propongo di **rinviarla a M6**, con la forma e lo sviluppo, e di registrare l'esito nel registro.

## 4. Che cosa resta fuori

- Musica e timbri: il contenuto resta congelato fino al gate.
- Nessun profilo diventa `validated` a CP-5.

## 5. Dopo l'approvazione

1. ADR-0010 con L1–L3 e L6: soglie, livello, lettura a consenso, dimensionamento. Aggiornati il dossier delle evidenze (§3–§4) e il registro §8.1.
2. Seed in chiaro (L4) con la verifica degli impegni.
3. Ingresso di M2.5.6.
