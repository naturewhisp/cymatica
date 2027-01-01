# M3.5 — Dossier dei criteri

- **Stato, 2026-12-25:** dopo il passo 4 del [piano](M3_5_Gate_Plan.md). La prova D-M3-10 passa (§6). Dopo la prova è stato corretto DIF-M35-02, il gioco che si chiudeva con un accento nel percorso ([gate.md](m3/gate.md) §7.6). Le due revisioni finali, di Gemini e di Claude, sono **OK su `dec177f`** ([esiti](M3_5_Closure_Review_Prompt.md)). Le verifiche finali su `main` sono passate (§5). **M3 è chiusa** dal titolare il 2027-01-01 («Chiudi M3 se verde»).
- **Codice provato:** `f8a7ceb`, base di `m3/gate`, per E1–E5; `b87e40c`, con la correzione dei preavvisi, per E6–E8; `de82762`, con il nuovo finale, per E9–E11. Fra il primo e l'ultimo cambiano il disegno dei preavvisi, la dissolvenza delle ultime note e i loro test. La prova D-M3-10 e E12–E15 sono su `352c5bf`: dopo `de82762` cambiano ancora il segno sulle barre che si riaccendono (`27793cc`) e l'ultima riga del log (`af4dc3d`), con le prove in [gate.md](m3/gate.md) §7.4 e §7.5. E16–E18 sono sulla correzione di DIF-M35-02, che non tocca livelli, disegno né suono.
- **Regola:** «Claude, M3.5» è ciò che ho eseguito io adesso. I risultati di altri, o di fasi precedenti, hanno la loro fonte e non contano come nuova verifica.

## 1. Comandi eseguiti in M3.5

| | Comando | Esito | Dove |
|---|---|---|---|
| E1 | Release da zero, headless, avvisi come errori | **534 test su 534**, nessun avviso | `build/gate_release_headless.log` in `m3-core`, non versionato |
| E2 | test `[gpu]`, Release | **20 su 20** | eseguiti in questa sessione, uscita non salvata |
| E3 | `play_v1` seed 100; `jukebox_v1` seed 100, 102, 103 | PASS, `complete` vero, `missing_ticks` vuoto, 0 eventi persi o rinviati | pacchetto, [gate.md](m3/gate.md) §2 |
| E4 | `escape_routes` seed 100–109, prove e rifiuti | [gate.md](m3/gate.md) §1 | `artifacts/escape_routes/`, non versionato |
| E5 | misure sui WAV, immagini guardate | [gate.md](m3/gate.md) §3 e §4 | pacchetto |
| E6 | `b87e40c`, Release incrementale con avvisi come errori; headless e `[gpu]` | **534 su 534** e **21 su 21**, nessun avviso | `artifacts/gate_pack/fix/`, non versionato |
| E7 | `b87e40c`, le tre catture di E3 rifatte e confrontate con quelle di prima | WAV identici; nei manifest cambia solo la versione del programma; cambiano solo pixel | stessa cartella, `c1`, `c2`, `c3` |
| E8 | `b87e40c`, `--check-replay` sulle nove partite in `artifacts/plays/` | nove su nove identiche | uscita non salvata |
| E9 | `de82762`, Release incrementale con avvisi come errori; headless e `[gpu]` | **537 su 537** e **21 su 21**, nessun avviso | `artifacts/gate_pack/end/`, non versionato |
| E10 | `de82762`, catture di `play_v1` seed 100 e `jukebox_v1` seed 100, 102, 103 | PASS, 0 eventi persi. Suono identico a prima, campione per campione, fino a 400 campioni (8 ms) dalla fine; poi la dissolvenza, udibile per 2,7 s | stessa cartella |
| E11 | `de82762`, `--check-replay` sulle nove partite | nove su nove identiche | uscita non salvata |
| E12 | `352c5bf`, `--check-replay` sul riscaldamento e sulle sette partite della prova | otto su otto identiche | uscita non salvata |
| E13 | `352c5bf`, `escape_routes --reaction --verify` sui seed 1, 2, 3 | uscita 0 su tutti e tre: attraversabili a piedi, mai chiusi col dash pronto | [prova](research/experiments/m3_5_playtest/README.md), `analisi/uscite/` |
| E14 | `352c5bf`, `escape_routes --reaction` sulle sette partite | uscita 0 su tutte | stessa cartella |
| E15 | `352c5bf`, conteggi per ondata, griglia fine, cassa | [prova](research/experiments/m3_5_playtest/README.md) §4–§7 | stessa cartella |
| E16 | correzione di DIF-M35-02, Release e Debug incrementali con avvisi come errori, headless; `--check-replay` sulle otto partite della prova | **539 su 539** in entrambe, nessun avviso; otto su otto identiche | `artifacts/gate_pack/accent_*.log`, non versionato |
| E17 | stesso codice, Release, `gpu`, `device` e `perf`, uno alla volta | **39 su 39** (22 `gpu`, 2 `device`, 9 `perf`, uno in comune, più 7 `device_probe`) | stessa cartella |
| E18 | stesso codice, avvio con finestra, `-SmokeSeconds 4`; partita di 2 s giocata, salvata e riletta da una cartella con accenti e caratteri giapponesi | 4,01 s, 60 fps, 0 sospensioni, 0 note perse; partita identica | stessa cartella; seconda uscita non salvata |
| E19 | `e659a9b`, `main` dopo la PR 11: Release e Debug da zero, headless, avvisi come errori | **539 su 539** in entrambe, nessun avviso | `artifacts/final_m3_e659a9b/` del checkout principale, non versionato, come le righe sotto |
| E20 | stesso commit, `gpu`; poi `device` e `perf` da soli | **22 su 22** e **18 su 18**. Con E19 sono tutti i 571 test | `release_gpu.log`, `release_device_perf.log` |
| E21 | stesso commit, avvio con finestra, `-SmokeSeconds 4` | 4,01 s, 60,0 fps, immagine peggiore 17,0 ms, 0 sospensioni, 0 note perse, `audio=OK`, `level=OK` | `smoke.log` |
| E22 | stesso commit, `play_v1` e `jukebox_v1`, seed 100 | PASS, `complete` vero, `missing_ticks` vuoto, 0 eventi persi o rinviati. Suono identico a E10 (SHA-256 `f69684f7…`); le 645 immagini di `play_v1` identiche a quelle di E10; un foglio guardato | `artifacts/cacp/` nella stessa cartella |
| E23 | stesso commit, `--check-replay` sulle otto partite della prova | otto su otto identiche | `summary.txt` |

## 2. Criteri di accettazione

| Criterio | Prova, `f8a7ceb` | Esito |
|---|---|---|
| Catalogo validato al caricamento | E1: `test_pattern_catalog.cpp`, 9 casi: catalogo vero, una regola rotta alla volta, tutto o niente, impronta | **passato** |
| Pattern deterministici per chiave | E1: `test_pattern_families.cpp` (1000 seed per famiglia), `test_candidate_generator.cpp` (100 livelli, chiavi distinte), `test_level_session.cpp` (pianificato in corsa uguale a pianificato intero, 100 seed) | **passato** |
| Nessun pericolo senza preavviso | E1: `test_m3_contracts.cpp` (non si può costruire), `test_plan_scheduler.cpp` (NT-04, NT-19). E3: 169 minacce, tutte con almeno 0,6 s di preavviso nel piano. Fino a `f8a7ceb` l'11 % restava in vista meno di 0,6 s, sotto minacce accese (§9). Corretto in `b87e40c`: E6, test «DIF-M35-01», ed E7 | **passato** nei test, nelle immagini e nella revisione di Gemini |
| Budget delle entità rispettato | E1: `test_plan_scheduler.cpp`, `test_hazard_pool.cpp`, `test_pattern_families.cpp` (D-M3-06), `test_candidate_generator.cpp` (NT-26, 256 e 64) | **passato** |
| Livello di 60–90 s giocabile con policy fissa | Durata: 69,24–80,53 s sui seed 100–109 (E4). Percorso a piedi senza colpi: dieci su dieci (E4). Prova del titolare, soglie di D-M3-10: **passata** su tre livelli nuovi, seed 1–3, con percorso a piedi su tutti e tre (§6) | **passato**, confermato nelle due revisioni finali |
| AC-AO-03 | §4 | **passato** nei test, nelle immagini e nel controllo di Gemini (nove ondate su nove) |
| Tavola delle invarianti visive anche sui segnaposto | E1: `test_visual_scene.cpp` (NT-08). E2: `test_arena_renderer.cpp` (NT-07, 08, 09, 10). E5: segni distinti; per Gemini il preavviso coperto non si vedeva: corretto in `b87e40c` (§9), E6 | **passato** nei test, nelle immagini e nella revisione di Gemini |
| Deliverable della specifica | §3 | **presenti tutti** |
| Quattro configurazioni di AGENTS §5.1.1 e `[gpu]` | §5; E19–E21 | **passato** su `main`, `e659a9b` |

## 3. Deliverable della specifica (§32, Milestone 3)

I test girano in E1; quelli `[gpu]` in E2.

| Deliverable | File | Test |
|---|---|---|
| Pattern schema | `engine/generation/pattern_definition.h`, `pattern_catalog.*`; `data/patterns/`, 10 file | `test_pattern_catalog.cpp` |
| Registry nativo | `engine/generation/pattern_registry.h` | «Every generator name is registered, and no other» |
| Almeno cinque famiglie | `engine/generation/pattern_families.cpp`: cinque, due pattern ciascuna | `test_pattern_families.cpp`; tutte e cinque nelle immagini |
| Transform chain | `engine/generation/pattern_emitter.*` | rotazione, specchio, scala e spostamento in `test_pattern_families.cpp` |
| Candidate generator | `engine/generation/candidate_generator.*`, `level_validator.*` | `test_candidate_generator.cpp` |
| Plan/event scheduler | `engine/gameplay/plan_scheduler.*` | `test_plan_scheduler.cpp` |
| Bullet/barrier pools | `engine/gameplay/hazard_pool.*` | `test_hazard_pool.cpp` |
| Telegraph primitives | `engine/graphics/scene.*`, `arena_renderer.*` | `test_visual_scene.cpp`, `test_arena_renderer.cpp` |
| Debug view | `engine/graphics/arena_renderer.*` | «Debug colours appear in the debug view and never in the player view»; quattro immagini guardate |
| Tavola delle invarianti visive | `engine/graphics/visual_invariants.h`, `visual_palette.*` | NT-07..10 |

## 4. AC-AO-03

| Parte | Prova | Esito |
|---|---|---|
| Press/release e confini di tick | E1: `test_player_commands.cpp` (tastiera e agente, stesso stato a ogni tick; ordine e rifiuti dei lotti), `test_level_play.cpp` (tastiera, agente e file, livello intero) | passato |
| Ciclo preavviso/accensione nella sequenza | E3: immagini nei tick esatti di preavviso, accensione e fine; otto fogli guardati | passato |
| Buchi, scarto e interpolazione dichiarati | E3: `missing_ticks` vuoto, `logical_skew_frames` 0, `interpolation` per ogni immagine. `screen_to_speaker_delay` è dichiarato **`not_measured`** | passato, col ritardo reale non misurato |
| Immagini, suono e manifest insieme | E5: energia degli acuti alle ondate +5,7 e +5,1 dB, 0 dB in momenti a caso. Gemini ha ascoltato e confrontato nove ondate: tutte concordi | passato |

## 5. Configurazioni

Le verifiche che chiudono M3 sono fatte il 2027-01-01 su `main`, `e659a9b`, il merge della PR 11. Dopo cambiano solo documenti.

| Configurazione | Claude, M3.5, `f8a7ceb` | Finale su `main`, `e659a9b` | Risultati precedenti, di altri o di altre fasi |
|---|---|---|---|
| Release da zero, headless | 534 su 534 | **539 su 539**, nessun avviso | [game.md](m3/game.md) §3 |
| Debug da zero, headless | **non eseguito** | **539 su 539**, nessun avviso | [game.md](m3/game.md) §3 |
| `[gpu]` (NT-12) | 20 su 20 | **22 su 22** | [game.md](m3/game.md) §3 |
| `device` | **non eseguito** | passato, con `perf`: **18 su 18** (filtro `device\|perf`) | [game.md](m3/game.md) §3: `device` e `perf` insieme, 11 su 11 |
| `perf` | **non eseguito** come gruppo | come sopra | come sopra |
| Avvio con finestra, `-SmokeSeconds 4` | **non eseguito** | passato, 60,0 fps (E21) | |
| CI Windows | su `f8a7ceb` è verde (corsa 51775180680): l'ha eseguita GitHub | `success` ([53132351990](https://github.com/naturewhisp/cymatica/actions/runs/53132351990)) | |
| CI completa, avviata a mano | **non eseguito** | `success` ([53132422882](https://github.com/naturewhisp/cymatica/actions/runs/53132422882)), Release e Debug | l'ultima automatica riguarda `bc9c14e` |

## 6. Prova D-M3-10

**Passa, secondo le soglie scritte.** Giocata dal titolare il 2026-12-25 sulla build `352c5bf`, pad compreso. Scheda, partite con impronte, misure e limiti: [prova](research/experiments/m3_5_playtest/README.md).

| | Livello 1 | Livello 2 | Livello 3 |
|---|---|---|---|
| Livello valido: famiglie (≥ 3), presenza (≥ 60 %) | 5; 86,1 % | 5; 92,0 % | 5; 87,8 % |
| Partite finite, senza crash né sospensioni | sì | sì | sì |
| Domanda 1 | sempre | sempre | sempre |
| Domanda 3 | sì | sì | sì |
| Momenti senza uscita segnalati | sì, una C | sì, le C di fila | sì, le C |
| **Confermati sulla registrazione, col dash pronto** | **0** | **0** | **0** |
| Percorso intero senza dash e senza colpi (G-5) | **esiste** | **esiste** | **esiste** |

- **I momenti segnalati** sono chiusi a piedi solo da una parte dei posti: al peggio 58,6, 83,4 e 77,8 %. Col dash pronto non sono mai chiusi. Diventano casi di prova per M4.
- **Precisazione del titolare arrivata dopo la prova** (S-M3-14): il percorso deve essere raggiungibile da qualunque punto. È misurata, solo informativa, ed è una richiesta per M4. **Non entra nel verdetto e non cambia le soglie.**
- **Limiti:** un solo giocatore. La partita col pad è stata giocata dopo le altre, a livello già conosciuto, e dopo le risposte: per quella partita c'è solo la domanda 3, «sì», chiesta a verdetto già scritto. «Mai chiuso» vale per i punti di una griglia di 2 u.

## 7. Note e osservazioni

| | Stato dopo il passo 4 |
|---|---|
| NT-12, `[gpu]` sul commit finale | **chiusa**: 22 su 22 su `main`, `e659a9b` (E20) |
| NT-27, ultima nota del seed 102 | **chiusa**, ascolto del titolare, 2026-12-25: l'ultima nota suona naturale. Il finale invece gli sembra leggermente tagliato e non si avverte come finale: SEM-59 |
| NT-36, programma delle vie d'uscita | parte di M3.5 **fatta**: accetta i seed 1–3 a prova aperta, usato sui tre livelli e sulle sette partite (E13, E14). Parte di M4 aperta: confronto col validatore |
| NT-25, dati accanto al gioco | con un accento nel percorso il gioco si chiudeva: **DIF-M35-02, MED**, corretto dopo la prova ([gate.md](m3/gate.md) §7.6), rivisto da Gemini: OK |
| NT-37, chiarimento su «senza uscita» | **chiusa**: letto nelle due revisioni finali, coerente con DESIGN §6.2.1 grazie a G-5 e scritto prima di aprire la prova |
| SEM-48, aperture spesso uguali | guardata: per il titolare cominciano uguali, e i dati lo confermano ([prova](research/experiments/m3_5_playtest/README.md) §6). Resta in M5 |
| Nota dubbia del seed 100 (L4) | nel pacchetto c'è il brano; nessuna domanda la nomina |
| Chiusura del seed 102 anche col dash pronto | vera, minuscola, caso di prova per M4: [game.md](m3/game.md) §3.5, SEM-02. Nei tre livelli della prova non se ne è trovata nessuna |
| Scala di difficoltà e tempo di reazione | proposta per M4: [nota](research/M3_5_Reaction_Time.md), S-M3-08, SEM-57 |
| Suggerimenti arrivati con la prova | S-M3-14..18 in [ADR-0011](adr/0011-m3-entry-decisions.md) §6; SEM-61 nuova, aggiornate SEM-02, 37, 44, 45, 48, 50, 51, 57 |

## 8. Non eseguito, in breve

1. ~~Prova del titolare~~: eseguita, passa (§6).
2. Seconda sessione di Gemini sul finale: sostituita dall'ascolto del titolare, che conferma il taglio.
3. ~~Vie d'uscita sui livelli 1, 2 e 3~~: eseguite, E13.
4. ~~CI completa a mano, Debug, `device`, `perf` e avvio con finestra~~: eseguiti su `main` (§5).
5. ~~Le due revisioni finali~~: OK su `dec177f`. ~~Verifiche finali su `main`~~: eseguite, E19–E23.
6. Ritardo reale fra schermo e altoparlanti, e fra comando e schermo.
7. Un vero tempo di reazione del titolare: dalle partite non si ricava.
8. ~~Revisione del segno e della riga di log~~: **OK**, 2026-12-25 ([gate.md](m3/gate.md) §7.5).
9. Lettura dei preavvisi a gioco in movimento: video esaminati da Gemini ([gate.md](m3/gate.md) §7.1). Il segno sulle barre che si riaccendono è nel gioco e al secondo giro si vede (§7.5). Nella prova il titolare dichiara di aver sempre visto arrivare i pericoli e di non aver confuso segni.

## 9. Passo 2: controllo di Gemini

[Risposta intera](research/experiments/m3_5_agent_check/risposta_gemini_2026-12-25.md), una sessione, 2026-12-25; versione e livello di ragionamento non indicati. Dichiara di aver ascoltato i quattro WAV e guardato 8 fogli e 40 immagini singole (in un punto scrive 30, ma l'elenco ne conta 40). Ogni punto è stato ricontrollato da Claude.

**Confermato senza riserve:** nessun click, buco o distorsione; parti distinte; nove ondate su nove con immagine, suono e manifest concordi; manifest tutti PASS.

| | Punto di Gemini | Verifica di Claude | Esito |
|---|---|---|---|
| 1 | Preavvisi nascosti sotto barre ancora accese, in `nodal.breath` | **Vero, e più esteso.** Sotto | **DIF-M35-01, MED**: corretto in `b87e40c`, con il via del titolare; **revisione OK** |
| 2 | L'ultima nota è tagliata, senza coda, in tutti e tre i brani | **Vero.** Negli ultimi 100 ms il suono resta fra −13 e −19 dBFS di picco, fino a circa 15 ms dalla fine, poi si spegne in circa 10 ms. È voluto dal codice: note chiuse 10 ms prima della fine, poi `Stop` con rampa di 2 ms | all'ascolto del titolare (NT-27) |
| 3 | Il Seme si perde sopra un pericolo acceso | vero, già noto | SEM-56 |
| 4 | Il colpo appare un tick dopo quello registrato | vero, ed è la convenzione dichiarata: il colpo avviene **durante** il tick, l'immagine è scattata all'inizio ([game.md](m3/game.md) §3.1) | scartato |
| 5 | Dash e colpi non hanno suono | vero, già noto | SEM-54 |
| 6 | Al tick 0 le immagini dicono `transport_epoch` 0, il manifest 2 | vero: l'immagine del tick 0 è scattata prima della risposta del motore audio. Solo un'etichetta, solo in quel tick | scartato: nessun effetto su gioco, suono o immagini |
| 7 | Il riquadro `end` dei fogli mostra la minaccia già sparita | vero: la fine è esclusa per contratto | scartato |

### Preavvisi coperti

Le minacce accese si disegnano sopra i preavvisi (`arena_renderer.cpp`, `ArenaRenderer::draw`). In `nodal.breath` le ondate 1 e 3, e 2 e 4, usano **le stesse barre**: se la prima è ancora accesa quando la seconda si annuncia, il preavviso non si vede.

Misura di Claude sui seed 100–199, `structural`, 31 413 minacce. «Coperto» vuol dire almeno metà della sagoma sotto minacce accese:

| Preavviso in vista per meno di | Minacce |
|---|---|
| 0,6 s, il minimo di D-M3-03 | 3575 (11,4 %) |
| 0,5 s | 2340 (7,4 %) |
| 0,35 s | 896 (2,9 %) |

- Sotto 0,35 s, 864 su 896 sono barre di `nodal.breath` coperte da altre barre di `nodal.breath`. Succede in almeno 64 livelli su 100, quindi probabilmente anche in quelli della prova.
- Casi estremi, coperti almeno a metà per **tutto** il preavviso: `crossfire.grid` del seed 125 (tick 4668–4743) e `radial.spiral` del seed 130 (tick 1664–1746), sotto barre del pattern precedente.
- Il numero di Gemini per il seed 100, 0,200 s ai tick 3963–4035, torna esatto.
- **Correzione a quanto avevo scritto al passo 1:** avevo contato la durata nel piano, non ciò che si vede, e guardando i fogli non me n'ero accorto.
- Contano anche per la domanda 1 della prova («avevi visto arrivare il pericolo?»). D-M3-01 vuole il contorno tratteggiato «sempre».

**Correzione** (`b87e40c`, scelta dal titolare il 2026-12-25):

- Contorno e raggi dei preavvisi si disegnano per ultimi, sopra le minacce accese.
- Fra un tratto e l'altro il contorno è scuro, non più trasparente. Serve perché il bordo di una barra accesa occupa gli stessi 2 u e ha quasi lo stesso colore dei tratti: spostarli e basta non si vedrebbe. Effetto minimo su tutti i preavvisi, anche quelli non coperti.
- Il riempimento resta sotto, altrimenti una barra accesa sembrerebbe spenta.

![Prima a sinistra, dopo a destra. Sopra: seed 100, tick 2400. Sotto: seed 125, tick 4720](research/experiments/m3_5_agent_check/preavvisi_prima_dopo.png)

**Prova:** il test «DIF-M35-01» falliva prima della correzione, con zero pixel di preavviso, e ora passa a 720p e 1440p. Controlla anche che la barra accesa resti chiara e che senza preavviso la misura non trovi nulla. Passa anche NT-11, i lampi.

**Limiti:**
- sopra una barra accesa si vede **che** si riaccenderà, non **quanto manca**: il riempimento è coperto (SEM-58);
- il segno è discreto, 2 pixel a 720p. Nelle immagini ferme lo leggo, anche in bianco e nero; in gioco, con gli occhi sul Seme, lo dirà la prova;
- il conteggio sui 100 livelli non è stato rifatto: misura quanto le sagome si sovrappongono, e questo non cambia.

**Revisione di Gemini, 2026-12-25: OK**, zero difetti, riportata dal titolare. Due osservazioni:

- manca una forma rotonda nel test: **accolta**, anello aggiunto in `bef5949`;
- nella vista `debug` due etichette nello stesso punto si sovrappongono: **scartata**, succedeva già e il giocatore non la vede.

**In movimento, 2026-12-25:** Gemini Carbon, alla cieca sui video del seed 100, il segno sopra una barra ancora accesa lo vede «quasi per nulla». Trova i tre casi veri (24 delle 32 barre annunciate a barra accesa, 0,20 o 0,40 s di buio prima di riaccendersi; le altre 8, 0,46 s) e ne aggiunge due che non lo sono. La correzione resta valida nei test, ma da sola a velocità normale si nota poco: SEM-58. Avvertenza: quei video avevano colori più spenti del gioco ([gate.md](m3/gate.md) §7.2). Il titolare ha scelto un segno più evidente, nel gioco da `27793cc` (§7.4). Revisione OK; al secondo giro alla cieca il segno si vede, ma il buio prima della riaccensione resta breve (§7.5).

### Finale tagliato

- Il 2026-12-16 due sessioni di Gemini avevano giudicato «conclusi» i finali di 100, 102 e 104, e naturale l'ultima nota (una sessione «non so» sul 102). Questa dice «concluso, ma troncato». Le domande sul finale erano simili; non ho verificato se gli estratti di allora finissero con lo stesso taglio.
- **Ascolto del titolare, seed 102, 2026-12-25:** ultima nota naturale; finale «leggermente tagliato, nel senso che non si avverte come un finale».
- **Causa trovata nel codice:** `LevelCoordinator::feedAudio` manda `Stop` proprio alla fine della forma, e `Stop` spegne in 2 ms tutto, code dell'eco comprese. La chiusura sulla tonica c'è già (P-12).
- **Fermare il motore più tardi non basta**, provato in una copia: anche le singole note si spengono in 2 ms. Serve una dissolvenza più lunga delle ultime note.
- **Scelta del titolare, 2026-12-25**, fra tre versioni con nomi neutri: prima A, la coda corta; poi **B, la coda lunga**, perché «dà un vero senso di chiusura armonica». A va meglio prima di una transizione o di un brano ravvicinato: in M3 non ce ne sono (SEM-59).
- **Nel gioco da `bef5949`** ([ADR-0011](adr/0011-m3-entry-decisions.md) P-13). Le ultime tre note, due del Corpo e la melodia, sfumano in 3 s. Sui seed 100–199 sono sempre queste tre e finiscono sempre nello stesso istante. Il file prodotto dal gioco coincide con quello ascoltato come B, salvo l'arrotondamento.
- **Non cambia:** note, minacce, collisioni, durata della partita, partite registrate. «FINE» appare come prima, mentre il suono sfuma; chiudere la finestra in quel momento non invalida la partita.
- **Un test cambia, e va detto:** il confronto fra il WAV del gioco e quello della sonda di M3.2e era sull'intero file. Ora è campione per campione fino a dove le ultime note si chiudono, perché da lì il gioco sfuma e la sonda taglia ancora.
- **Nella finestra vera**, seed 100, registrata con OBS: la dissolvenza c'è, entro 0,1 dB dalla cattura, e la finestra resta ferma fino al silenzio ([gate.md](m3/gate.md) §7).
- **Revisione di Gemini, 2026-12-25: OK**, zero difetti su `bef5949` e `de82762`, riportata dal titolare; 21 su 21 `[gpu]`, 538 su 538 gli altri, dieci partite identiche. Un numero è del seed sbagliato: la fine della forma che cita per il seed 100 (3 620 571) è del 102; per il 100 è 3 323 344. Non cambia l'esito. Due osservazioni, verificate nel codice:
  - `onStop` non azzera `finalRelease`: vero, senza effetto, perché la voce si spegne lì e chi la riusa lo azzera. **Scartata** dall'autore, salvo diverso parere del titolare;
  - la riga finale può dire `finished=yes` se si chiude la finestra pochi millesimi prima che la partita risulti conclusa: vero, i dati salvati e la validità della prova sono giusti. **Accolta** dal titolare, corretta in `af4dc3d` con un test.
- **Alla cieca sui video**, Gemini Carbon: musica conclusa in tutti e due, accordo tenuto fino a circa 2,4 s dopo la fine della forma.
- **Non provato:** altri tempi e tonalità, a orecchio. Il titolare ha sentito solo il seed 102.
