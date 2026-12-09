# M2.5.6 — Richiesta di review indipendente iterativa (AGENTS §5.1.1)

Testo da dare al revisore indipendente (Gemini), in una sessione aperta sul repository locale. Il revisore non ha scritto il codice né i documenti.

```text
Review indipendente iterativa di chiusura di M2.5 (AGENTS.md §5.1.1), sul repository locale.

Oggetto: tutte le consegne di M2.5.6 e la build finale.
- Runtime qualificato: 6ac2a11. I commit successivi (568c4d4, a8a28b9, 37223a6, aae5e70 e quello del dossier) aggiungono solo strumentazione CACP offline e documentazione: verificalo con git diff 6ac2a11..HEAD su engine/audio, engine/core e apps/cymatica_game.
- Documento centrale: docs/M2_5_6_Quality_Dossier.md (livelli 1–3, addendum, regola di chiusura D-M2-20).
- Contesto: CYMATICA_Specifica_Agentica_Sviluppo.md §32 (riga M2.5), DESIGN.md, AGENTS.md, docs/adr/0007..0010, docs/M2_5_6_Entry.md, le pre-registrazioni e i risultati di M2.5.6 in docs/research/ (P2 device, ascolto del gate), i dati in docs/research/experiments/m25_6_*, e le voci di M2.5.6 in docs/progress.md.

Esamina le cinque dimensioni di AGENTS §5.1.1:
1. Conformità normativa: ogni criterio della riga M2.5 della specifica e di D-M2-20 ha un'evidenza sulla build finale; nessun criterio è stato indebolito; le decisioni richieste sono registrate (ADR, progress).
2. Accuratezza matematica e algoritmica: soglie di AC-AO-02 nel codice (engine/cacp/acao02_thresholds.*) e loro test; confini di campione, tempo razionale, assenza di deriva; nessun test tautologico.
3. Thread safety realtime: nessuna allocazione, lock bloccante o lavoro non limitato nella callback; ordine di memoria esplicito; il nuovo codice CACP resta offline.
4. Robustezza: aritmetica signed/unsigned, controlli sui limiti, input difensivo, segnalazione degli errori, zero warning /W4.
5. Verifica pulita: esegui tu Clean Release, Debug, Headless (/W4 /WX) e uno smoke run interattivo:
   powershell -NoProfile -File scripts/build.ps1 -Config Release -Clean -Test -Headless -WarningsAsErrors
   powershell -NoProfile -File scripts/build.ps1 -Config Debug -Clean -Test -Headless -WarningsAsErrors
   powershell -NoProfile -File scripts/build.ps1 -Config Release -Run -SmokeSeconds 4 -WarningsAsErrors
   e, se il tempo lo consente, build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run full_m2_suite --pack-seed 987654321

Controlla anche: i limiti dichiarati nel dossier (device su una sola uscita, campi mancanti in due manifest, perimetro del loopback, sospensione tecnica al primo avvio SPACE) sono onesti e accettabili, o uno di essi blocca la chiusura?

Non aprire file CHIAVE_* né la cartella artifacts/sealed: non servono alla review.

Verdetto: OK o NON OK. Per NON OK elenca i difetti numerati (DIF-M256-NN), con gravità, posizione, problema e correzione proposta. Il ciclo si ripete finché il verdetto è OK senza difetti aperti.
```
