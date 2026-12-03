# M2.5.6, P2 — Qualificazione su device: pre-registrazione

- **Data:** 2026-12-03, prima della build finale e di ogni corsa di qualificazione.
- **Riferimenti:**
  - [ADR-0007](../adr/0007-m2-5-entry-decisions.md) D-M2-22, il criterio PASS del device;
  - [ingresso di M2.5.6](../M2_5_6_Entry.md), P2 e §2.4;
  - [dati di CP-1](experiments/cp1_device_clock/README.md).
- **Regola:** questo documento non si modifica dopo la firma in `progress.md`. Gli errata vanno nei risultati o in una pre-registrazione «bis». Le soglie non si adattano dopo le corse.

## 1. Le due soglie che D-M2-22 lascia aperte

Il monitor legge `IAudioClock::GetPosition` dal thread del coordinatore ogni 50 ms nominali. Le letture attese sono 20 al secondo; `coverage` è il rapporto fra letture valide e letture attese.

| Soglia | Valore | Motivo |
|---|---|---|
| **S1, copertura minima** (`device_clock.coverage`) | **≥ 0,70** | A CP-1 la copertura è stata circa 0,81 (2.955 letture in 182,8 s), con 0 fallimenti. La causa probabile è il ciclo che dorme 1 ms con la granularità del timer di Windows: l'intervallo medio sale a circa 62 ms, quindi il massimo strutturale è circa 0,80. Con 0,70 si tollera una perdita di circa il 12 % rispetto a quel massimo; più sotto il monitor non segue la corsa con regolarità. Un buco nel device resta comunque visibile nello scarto cumulativo, anche con letture rade |
| **S2, intervallo massimo fra letture** (`device_clock.max_read_interval_ms`) | **≤ 200 ms** | Sono 4 periodi nominali e circa 3 periodi effettivi. A CP-1 il ciclo del coordinatore non si è mai fermato più di 17 ms (`max_coordinator_gap_ms`), quindi un intervallo oltre 200 ms indica uno stallo del coordinatore, non la granularità del timer. Con 200 ms un salto resta localizzato entro un quinto di secondo |

La cadenza del monitor non cambia in M2.5.6. Correggerla, per esempio con la risoluzione del timer, è una modifica del runtime fuori dal perimetro. Il limite è dichiarato.

## 2. Il criterio completo, per corsa

Tutte le condizioni insieme, con i campi del manifest di `device_probe_v1` dove esistono:

1. **Controllo positivo:**
   - `glitchcal` (procedura B di R-M25-8) superato sull'uscita;
   - ripetuto dopo ogni cambio di driver;
   - un rilevatore che non reagisce rende la corsa `INVALID`.
2. **Binario:** compilato dal commit della build finale; `build_id` uguale a quel commit.
3. **Manifest:**
   - endpoint e formato attesi;
   - `auto_stream_routing` false e `client_changed` false;
   - cursore dell'app a 1,0;
   - volume di sistema registrato.
4. **PCM della callback:** `device_matches_golden` true e `dropped_frames` 0.
5. **Callback:** `suspected_underruns` 0.
6. **Monitor:**
   - `device_clock.status` `MEASURED`;
   - `failures` 0;
   - `coverage` ≥ 0,70 (S1);
   - `max_read_interval_ms` ≤ 200 (S2);
   - `jumps_over_5ms_after_500ms` 0 (DIF-CP1-D22-01).
7. **Loopback:** con `analyze_loopback.py`, 0 slittamenti, silenzi, raffiche e `overflow_frames`.
8. **Durata:** almeno 180 s (`run.elapsed_s` ≥ 180).
9. **Ascolto:** un ascolto umano della stessa corsa, senza artefatti. Basta per una sola delle tre corse dell'uscita: la stessa che va all'esperto (ingresso §2.5).

Un'uscita è qualificata con **tre corse** che passano tutte. Se una corsa non passa, si riporta e non si ripete per sostituirla. Prima di una nuova serie servono una causa e una correzione registrate.

## 3. Uscite dichiarate

- **U1:** le cuffie USB usate a CP-1, come uscita predefinita, `--device-usage games`. È il default attuale; R-M25-10 passa a M5 (P4).
- Altre uscite entrano solo se il titolare le dichiara prima della prima corsa, con il loro controllo positivo.

Comando, da eseguire tre volte con la macchina silenziosa:

```powershell
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run device_probe_v1 --device-usage games --device-capture-pcm --device-loopback
```

## 4. Predizioni, per ogni corsa su U1

| ID | Predizione |
|---|---|
| Q1 | `coverage` fra 0,75 e 0,85 |
| Q2 | `max_read_interval_ms` ≤ 100 |
| Q3 | `jumps_over_5ms_after_500ms` 0 e salto massimo ≤ 1 ms |
| Q4 | PCM uguale al golden e loopback senza difetti |

## 5. Limiti

- Tre corse non stimano gli eventi rari.
- La qualificazione vale per le uscite dichiarate, con il default MMCSS attuale (P4).
- `glitchcal` valida il principio di rilevazione sull'endpoint, non la sensibilità esatta del monitor a circa 16 Hz (OSS-CP1-CLOCK-02).
