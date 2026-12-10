# M3.2d, grafica: appunti della pista

- **Branch:** `m3/visual`, base `ceb570e`. **Autore:** Claude. **Revisore:** Gemini, sessione nuova.
- **Stato:** lavoro finito, in attesa di revisione. Nessun valore qui è `validated`.

## 1. Cosa c'è di nuovo

| File | Cosa fa |
|---|---|
| `engine/graphics/visual_palette.*` | Colori provvisori della tavola di D-M3-01, calcolo di L* e fasce delle luci ausiliarie |
| `engine/graphics/scene.*` | Decide cosa disegnare, senza scheda grafica: fase di ogni minaccia, stato del Seme, grani, scala |
| `engine/graphics/arena_renderer.cpp` | L'unico percorso di disegno, vista `player` e vista `debug` |
| `engine/graphics/frame_capture.*` | Cattura fuori schermo, PNG, foglio riassuntivo, finestra nascosta per i test |
| `engine/cacp/visual_probe_manifest.cpp` | Scelta dei tick e JSON `visual_probe_v1` |
| `engine/cacp/visual_probe_session.*` | Una cattura intera: file, limite di byte, buchi, manifest. Non conosce né raylib né la simulazione |

Nessuna dipendenza nuova e nessuna interfaccia di M3.1 cambiata.

**Come si disegna.** Ogni forma è un quadrato con la distanza esatta calcolata sulla scheda grafica: il bordo che si vede è quello della forma pianificata, già liscio a 720p, senza antialiasing della finestra.

**Ordine, dal fondo:** piastra e grani, alone del Seme, muri e bordo, dissolvenze, preavvisi, pericoli, Seme. Le minacce si tagliano al filo esterno della piastra (±400 u).

**Il riempimento del preavviso** è un colore pieno (`#114d5a`, L* 29,8), lo stesso che la tavola otteneva con una trasparenza del 45 % sullo sfondo. Cade fra i grani (26) e i muri (32): una barra che si riempie non sembra un muro.

## 2. La fine di una minaccia

D-M3-01 chiede che il segno si spezzi nel tick della fine, quando il pool ha già liberato il posto. **Non è semplificato:** la memoria sta in `ThreatScene`, un membro privato del renderer, e i contratti non cambiano.

- A ogni disegno ricorda le minacce viste, con i loro tempi pianificati. Al primo disegno da `endTick` in poi le disegna spezzate, ferme dove sono finite, per 18 tick (0,15 s).
- Una minaccia che sparisce **prima** della sua fine si dimentica e non lascia segni. Un tick che torna indietro (nuova partita) azzera tutto.
- Dopo `endTick` una minaccia non è mai disegnata come pericolo, nemmeno se il pool non l'ha ancora tolta.
- **Limite:** una minaccia finita prima della prima immagine di una cattura non si vede spezzare. Per le altre, il tick esatto della fine è sempre fra quelli catturati.

## 3. Note tecniche (esiti da riportare in M3_Entry_Proposal §3.2)

| NT | Esito proposto | Prova |
|---|---|---|
| NT-07 | **fatta** | Il bordo sta sotto le minacce. Test «NT-07»: dischi ai quattro lati e ai quattro angoli, barra e anello con l'origine sul filo. Controllo negativo: un disco a metà fuori dalla piastra fa fallire la misura |
| NT-08 | **fatta** | Fasce in `visual_palette.h`: riempimento 28–31, bordo del pericolo 66–69,5, anello del Seme 70,5–74; nessuna tocca una fascia di `kLightness`. Test «NT-08» in CI sui colori e sulla scheda grafica sui pixel, a 720p e 1440p |
| NT-09 | **fatta**, da riguardare in M7 (SEM-25) | Test «NT-09»: il disco più piccolo (6 u) mostra almeno quattro tratti a 720p; i raggi stanno a L* ≥ 45, i grani sotto 26,5, anche lungo una linea nodale. Guardato da me, anche in bianco e nero (§4) |
| NT-10 | **fatta per M3.2d** | Piastra nuova con bordo e linee nodali a L* 20. Test «NT-10». Resta a M3.4 sostituire quella vecchia in `main.cpp` |
| NT-22 | **fatta per M3.2d** | Il segno (l'anello raddoppia) legge `SimulationView::invulnerable`: 6 tick, test in CI e sui pixel. Resta a M3.4 riempire il campo |

## 4. Prove

Comandi, dalla radice del worktree; l'ultimo lancia i test della scheda grafica, che `-Headless` esclude:

```powershell
$env:CYMATICA_DEPS_SRC = 'C:\Users\dendo\Documents\GitHub\cymatica-wt\deps'
.\scripts\build.ps1 -Config Release -Test -Headless -WarningsAsErrors
ctest --test-dir build\x64-release -L '^gpu$' --output-on-failure
```

| Controllo, 2026-12-10, sul codice di `c334023` | Risultato |
|---|---|
| Release, senza scheda grafica, avvisi come errori | 403/403 (386 prima della pista) |
| Debug, senza scheda grafica, avvisi come errori | 403/403 |
| Test `[gpu]`, Release e Debug | 16/16 in entrambe |
| Pool pieni (512 dischi e 128 anelli) a 720p, con la rilettura dei pixel | 4,7–7,9 ms per immagine in Release |
| Cattura di prova | 27 MB su 256 |
| 19 difetti messi apposta, uno alla volta, nel disegno e in VisualProbe | 19/19 presi dai test `[render]` |

**Un fallimento, non della grafica.** In una corsa di Debug è fallito una volta `full_m2_suite: an unwritable manifest path…`; da solo e nella corsa seguente è passato. **Causa probabile, non dimostrata:** usa per circa 50 secondi una cartella temporanea a nome fisso, `cymatica_m2_suite_unwritable`, comune a tutti i worktree. Se due piste lanciano i test insieme, una cancella la cartella dell'altra. Non l'ho toccato, perché non è un file della pista; i miei test usano nomi unici.

**Sequenza di prova.** Il test «VisualProbe records a hand-made scene» scrive in `artifacts/cacp/visual_probe_m3_2d/`: 320 tick, due viste, manifest e tre fogli riassuntivi. **Sono dati scritti a mano, non un livello generato:** nessun seed è estratto, e il manifest lo dice (`mapping_mode: fixture`). La cartella non è versionata e si rigenera con il test: non va conservata.

**Cosa ho visto nelle immagini:**
- Seme, pericoli, preavvisi e muri si distinguono subito, anche in bianco e nero. I preavvisi ai bordi e agli angoli sono interi.
- L'anello doppio del dash, la ricarica e l'anello rotto del colpo si distinguono fra loro.
- I raggi del preavviso non si confondono con i grani.
- Il segno spezzato della fine è debole (L* 20, come nella tavola approvata). È voluto: un segno finito non deve sembrare un pericolo.

**Difetti trovati guardando, e corretti:**
1. Mancava una minaccia nella scena di prova: il suo preavviso durava meno del minimo e il test usava lo stesso un dato non valido. Ora un dato così fa fallire il test.
2. L'onda del battito chiudeva l'anello rotto dopo un colpo: ora in quel quarto di secondo non si disegna.
3. Una barra lunga che si sposta aveva un raggio solo: ora ne ha uno ogni 60 u.

**Non fatto:** l'audio della sequenza (il WAV dello stesso piano arriva in M3.4) e un giudizio di chi non conosce i segni (M7).

## 5. Semplificazioni da riportare in `deferred_decisions.md`

| Milestone | Oggi, in M3 | Da riaprire | Origine |
|---|---|---|---|
| M5 | Il Seme non lascia traccia, nemmeno nel dash | La Traccia (DESIGN §13.0, §15.5). Serve la storia delle posizioni, che `SimulationView` non porta | D-M3-01 |
| M7 | Al cambio di figura i grani saltano al posto nuovo | Farli migrare (DESIGN §13.0). Serve sapere da quando vale la figura | D-M3-01 |

## 6. Da sapere per le altre piste

- **M3.2b, pool finto.** `tests/unit/hazard_pool_fake.cpp` definisce i metodi di `HazardPool`, solo nei test. **Va tolto quando arriva M3.2b**, insieme alle sue righe in `tests/CMakeLists.txt`. Attenzione: se restano tutti e due, il linker può non dare errore e i test usare in silenzio quello finto. Per questo `tests/CMakeLists.txt` lo esclude da sé appena `cymatica_gameplay` ha un file `hazard_pool*.cpp`; se M3.2b usa un altro nome, l'esclusione non scatta.
- **M3.2a, estremi degli archi.** Archi e anelli con varco sono disegnati con le estremità tagliate lungo il raggio. `touchesPlayer` deve usare la stessa forma, altrimenti il bordo visibile non è il limite della collisione.
- **M3.4.** `cymatica_game` deve collegare `cymatica_graphics`. `ArenaRenderer` si crea dopo `InitWindow` e si distrugge prima di `CloseWindow`. Per le catture: `runVisualProbe` con due funzioni, una che porta la simulazione a un tick e una che chiama `captureView`. La skill `cacp-testing` si aggiorna allora, con lo scenario da riga di comando.
