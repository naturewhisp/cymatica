# ADR-0011 — Decisioni d'ingresso di M3 (D-M3-01..11)

- **Stato:**
  - D-M3-01..08, -10 e -11: `accepted for implementation`, approvate dal titolare fra il 2026-12-09 e il 2026-12-10 (colonna «Approvata» di §1).
  - D-M3-09: **rinviata**.
  - Nessun valore è `validated`. Le precisazioni di §2 sono scelte di chi scrive, reversibili. La scelta del titolare sui muri (A-01) è in §3.
  - Revisione di Gemini: **OK al giro 2**, 2026-12-10 ([prompt](../M3_0_ADR-0011_Review_Prompt.md)).
- **Data:** 2026-12-10. **Milestone:** M3, sotto-fase M3.0. **Autore:** Claude; D-M3-04 e D-M3-07 di Gemini.
- **Relazioni:**
  - dà uno stato unico alle decisioni dei quattro documenti d'ingresso, senza copiarli;
  - completa [`PlayerProfile_v1`](../player_contract_m1.md) (§6 di quel documento) e DESIGN §6.2.1;
  - risponde alle open question 5 e 7 della specifica per la parte di M3;
  - chiude D-AO-03 ([analisi CACP](../agent_control_observability.md));
  - non cambia i contratti di M2 (ADR-0003..0010), gli ABI audio né i golden.

**Come leggerlo.** Ogni riga di §1 dice **quale documento fa fede**: lì stanno i valori, le unità e i dettagli. Se questo riassunto e la fonte non coincidono, vale la fonte. Fanno eccezione §2 e §3, che valgono sulle fonti.

Sigle delle fonti: **PI** [proposta d'ingresso](../M3_Entry_Proposal.md) · **FV** [firme visive](../M3_D-M3-01_Proposal.md) · **SD** [sei decisioni](../M3_0_Decisions_Proposal.md) · **MU** [decisioni musicali](../M3_0_Music_Decisions_Proposal.md) · **PP** [contratto del giocatore](../player_contract_m1.md).

## 1. Le decisioni

| ID | Scelta | Perché | Fonte che fa fede | Approvata |
|---|---|---|---|---|
| **D-M3-01** | **Firme visive, `VisualInvariants_v1`.** Sei segni distinti per forma, luce (L*) e movimento, rispettati già dai segnaposto. Opportunità tenue | Il pericolo si deve riconoscere anche in bianco e nero e prima dello spettacolo | FV §1; DESIGN §13.3 | 2026-12-09 |
| **D-M3-02** | **Comandi e immagini.** Un solo `PlayerCommand` intero per tick, uguale per giocatore e agente; ordine fisso dentro il passo `k`; `input_trace_v1`; `VisualProbe` solo offline, con `visual_probe_v1` | Replay esatto, e un agente che gioca come una persona | SD §1 | 2026-12-09 |
| **D-M3-03** | **Catalogo dei pattern.** Un JSON per pattern, caricato tutto o niente; cinque famiglie; tempi in sedicesimi; preavviso fra 0,6 s e 16 sedicesimi; senza preavviso una minaccia non si può costruire | Dati e non codice (specifica §4.7); nessun arrotondamento | SD §2 | 2026-12-09 |
| **D-M3-04** | **Dalla musica ai pattern.** Guidano i quattro strumenti più la memoria dei temi (`Structural`); un pattern per slot; brano `LevelFormM3_v1` A–B–A′ di 40 battute, 69–81 s | Ciò che si vede segue ciò che si sente, e il tema che ritorna si riconosce | MU §0 (scelte 1 e 2), §1 (vedi §2, P-12) | 2026-12-09 (1), 2026-12-10 (2) |
| **D-M3-05** | **Voci del giocatore.** Muri solidi anche col dash; dash da fermo nell'ultima direzione; mai obbligatorio; nessuna inerzia, memoria, anteprima o aiuto | La regola più semplice da validare in M4; la sensazione va a M5 | PP §6; motivi e alternative in PI §8.2 | 2026-12-09 |
| **D-M3-06** | **Budget.** 512 dischi (256 insieme nel piano), 128 fra barre, anelli e archi (64), 16 muri, coda di 1024, 64 creazioni per tick. Il preavviso occupa già il posto | Una minaccia annunciata ha sempre il posto per attivarsi | SD §3 | 2026-12-09 |
| **D-M3-07** | **Quanto prima si fissa il piano.** Audio fisso entro 16 800 frame, pattern intero fisso se si mostra entro 9 600; orologio di gioco da 40 a 300 BPM | Nessuna minaccia già mostrata cambia; oltre a quelle fissate resta almeno 1 s di piano modificabile, finché ci sono frasi da pianificare | MU §0 (scelta 3), §2 | 2026-12-10 |
| **D-M3-08** | **Lavoro in parallelo.** Un branch per lavoro e una cartella per sviluppatore, al massimo tre cartelle attive; un solo owner per i file condivisi. Fino al 2026-12-16: un worktree e un branch per pista | I lavori non si disturbano, e due sviluppatori possono dividersi una pista | PI §5.2; AGENTS §6.3 | 2026-12-09, cambiata il 2026-12-16 |
| **D-M3-09** | **Preset Linux: rinviato.** Si riparla in M12, o prima se le piste aspettano la macchina locale (SEM-28) | Worktree e CI Windows bastano | PI §6, §8.1 | 2026-12-09 |
| **D-M3-10** | **Prova di giocabilità.** Il titolare, tre livelli (seed 1, 2, 3), circa 15 minuti; soglie fissate prima | Il criterio «giocabile» chiede una persona (AGENTS §5.1) | SD §5 | 2026-12-09 |
| **D-M3-11** | **Jukebox.** Strumento di sviluppo: stesso brano, stesso piano, stesso disegno del gioco. Non è un criterio di accettazione | Guardare e ascoltare insieme prima che il livello sia finito | SD §6; PI §3.1 | 2026-12-09 |

### 1.1 Contratti, verifica e sotto-fase

| ID | Contratti toccati | Come si verifica | Dove |
|---|---|---|---|
| D-M3-01 | `VisualInvariants_v1` | Fasce di luce misurate sui frame catturati; NT-07..11. Leggibilità: M7 | M3.2d; M3.4 per NT-11 |
| D-M3-02 | `InputAction`, `PlayerCommand`, `input_trace_v1`, `visual_probe_v1` | AC-AO-03: stessa sequenza da tastiera simulata e da agente, stesso stato a ogni tick; una sequenza preavviso → attivazione → fine guardata e ascoltata; NT-02, NT-03, NT-12 | M3.1, M3.2a, M3.2d, M3.4; M3.5 per NT-12 |
| D-M3-03 | Schema dei pattern (`schema_version` 1), impronta del catalogo | File sbagliati rifiutati col motivo giusto; stesso seed, stessi eventi; nessun evento senza preavviso su 1000 seed per famiglia; NT-01, NT-06 | M3.1, M3.2c |
| D-M3-04 | `core::PhraseMusicContext`, `GeneratorConfig`, campi di `RunRecord` e del manifest | NT-13, NT-14, NT-15, NT-20 | M3.1, M3.2e, M3.3 |
| D-M3-05 | `PlayerProfile_v1` §6 | Dash e muri, bordo, ricarica, invulnerabilità ai confini di tick; nella prova di D-M3-10 una partita per livello senza dash | M3.2a, M3.5 |
| D-M3-06 | Pool, coda del piano | Pool pieno e oltre; zero allocazioni in gioco; tick sotto 1 ms (p95, Release); NT-04, NT-05, NT-19 | M3.2b |
| D-M3-07 | `PlanScheduler`, `RunRecord` (`planner_deadline_miss`), manifest | NT-16, NT-17, NT-18 | M3.1, M3.2b, M3.2e, M3.4 |
| D-M3-08 | `scripts/new_worktree.ps1`, `CYMATICA_DEPS_SRC` in `scripts/build.ps1` | Build da zero in un worktree nuovo, con e senza la variabile | Prima di M3.2 |
| D-M3-10 | — | Soglie di SD §5 | M3.5 |
| D-M3-11 | `--jukebox`, `--mapping`, scenario `jukebox_v1` | Stesso seed, stessi eventi del gioco; nessun codice di disegno proprio | M3.2d, M3.4 (§2, P-03) |

Le **NT** sono in PI §3.2: una sotto-fase non si integra finché le sue righe non hanno un esito.

## 2. Precisazioni

Rileggendo le fonti insieme sono emersi punti in contrasto o lasciati impliciti. Questi valgono sulle fonti.

| ID | Punto | Cosa vale | Perché |
|---|---|---|---|
| **P-01** | I moduli hanno nomi diversi fra PI (`engine/patterns`, `engine/render`), SD e la specifica §21 | `engine/generation`, `engine/graphics`, `engine/gameplay`. In M3 anche il generatore di candidati sta in `engine/generation` (MU), benché §21 lo metta in `engine/intelligence`. Riceve i posti occupati dei pool come dato (M3.1), senza dipendere da `engine/gameplay` | §21 è una struttura proposta. `intelligence` nasce con il direttore adattivo, in M6: lì si decide se spostarlo |
| **P-02** | Se nessun candidato va bene, SD §3 dice che resta vuota la **frase**, MU §1.3 lo **slot** | Lo slot di 2 battute | MU è venuta dopo ed è più precisa |
| **P-03** | Quando arriva il jukebox: PI dice «alla fine di M3.2d», SD «dopo M3.2b e M3.2d», MU «in M3.4» | **In due tempi.** Dopo M3.2b e M3.2d: minacce di prova sul brano del livello, `LevelFormM3_v1` (titolare, 2026-12-22; prima diceva «sul brano di M2.5», scritto quando la forma di M3.2e non esisteva). In M3.4: il livello vero, con `--mapping`. La riga in `main.cpp` per il primo tempo la integra il suo owner | Prima di M3.3 non esistono pattern generati, quindi nemmeno mapping da confrontare |
| **P-04** | I seed 1, 2 e 3 sono vietati solo «per mettere a punto» | Anche jukebox, catture e test usano i seed da 100 in su | Vedere prima quei livelli cambierebbe la prova |
| **P-05** | Camminando contro un muro o il bordo | Il Seme **scivola** lungo la superficie. Solo il dash si ferma | Fermarsi del tutto, camminando in diagonale, sembrerebbe un comando perso |
| **P-06** | Comandi di movimento durante il dash | La direzione si fissa alla partenza, con lunghezza sempre 96 u; nei 6 tick muove solo il dash. Gli assi premuti intanto valgono dal tick seguente e aggiornano l'«ultima direzione», che è l'ultimo comando di movimento non nullo: scivolare o fermarsi contro un muro non la cambia | Completa «distanza fissa» |
| **P-07** | Colpi durante l'invulnerabilità | Non contano e non consumano il colpo della minaccia: se al settimo tick il Seme è ancora dentro, il colpo conta | Altrimenti si potrebbe attraversare e restarci |
| **P-08** | «Mai obbligatorio» (D-M3-05) e «M3 non garantisce che ogni pattern sia schivabile» (D-M3-10) | Non si contraddicono: in M3 il catalogo dichiara `requires_dash = false` e si prova giocando senza dash; a dimostrarlo è M4 | — |
| **P-09** | Graze nel contratto del giocatore | In M3 il raggio esiste ma non genera eventi; arriva con M5 | Specifica §32 |
| **P-10** | Ordine degli eventi del piano nel passo `k`: SD §1.1 metteva prima il frame audio, quindi un preavviso poteva passare davanti alla fine che libera il suo posto | **`(priorità, sampleFrame, eventId)`**, con priorità fine → attivazione → preavviso. Preavviso, attivazione e fine di una minaccia cadono in tre tick diversi e crescenti, altrimenti il pattern è scartato | Dentro un passo la simulazione vede un solo istante, il tick: per la specifica §7.5 quegli eventi hanno la stessa data. Con tre tick diversi la fine non può precedere l'attivazione della stessa minaccia |
| **P-11** | I muri nel formato dei pattern: SD §2 elenca il muro fra le forme | I JSON di `data/patterns/` descrivono **solo minacce**: disco, barra, anello, arco. Il muro è un elemento di `engine/gameplay`, con `dash_passable` falso; quel campo non entra nei JSON. `requires_dash` sì, e deve essere falso | Un muro non ha preavviso, attivazione e fine, che lo schema impone a tutti |
| **P-12** | Chiusura melodica della battuta finale in `MusicPlanner::planPhrase` (`PhrasePlan::resolveFinalBarToTonic`) | `PhrasePlan::resolveFinalBarToTonic` è un campo opt-in (`false` per difetto); se `true` e `melodySource == MelodySource::Generator`, nella battuta finale sostituisce `Vettore` con una nota lunga sulla tonica dell'accordo (`D-M3-04` / NT-13) e registra `PhraseDecisionTrace::finalBarTonicResolved` / `finalBarTonicRejected`. È attivo solo sulla frase `9` di `LevelFormM3_v1` con `MelodySource::Generator`, mentre resta spento per `AuthoredT3`, per `CadenceGoal::ModalResolution` da solo e per tutte le fixture e i golden di M2. Supera la formulazione «usando `MusicPlanner::planPhrase` invariato» di `MU §1.4` (`docs/M3_0_Music_Decisions_Proposal.md:105`) limitatamente a questo campo opt-in spento per difetto | Introdotto dopo l'ascolto cieco NT-13 sul seed `102` ([risultati ascolto M3.2e](../research/M3_2e_Listening_Results.md)) per assicurare una risoluzione melodica conclusiva sulla tonica senza alterare `AuthoredT3` né le fixture/golden di M2 |
| **P-13** | Fine del livello: ogni nota si chiude in 2 ms (80 ms la Trama, ADR-0009) e lo `Stop` cade alla fine della forma, quindi il finale è tagliato | I NoteOff che cadono a `releaseLeadFrames` dalla fine della forma, o dopo, portano `kEventFlagFinalRelease`: la voce sfuma in **3 s**, curva cubica. Mai la corsia del basso, che tiene i 2 ms (CP-4 K1). Lo `Stop` arriva 3 s dopo la fine della forma (`LevelCoordinator::stopFrame`); la partita finisce alla fine della forma (`over`). Spento per difetto: M2 e la sonda di M3.2e non cambiano. `accepted for implementation`, scelto a orecchio sul seed 102 fra tagliato, 1,5 s e 3 s | SEM-59, S-M3-10; [dossier](../M3_5_Dossier.md) §9 |

## 3. A-01: i muri nei livelli

**Deciso dal titolare il 2026-12-10: in M3 i livelli generati non hanno muri.** Nessuna fonte diceva chi li mette: MU §1.3 esclude che lo faccia un pattern.

- **Cosa resta:** le regole dei muri (D-M3-03, D-M3-05), il loro segno (D-M3-01) e i 16 posti (D-M3-06) si implementano e si provano nei test (M3.2a, M3.2b) e nelle immagini di prova (M3.2d). Il bordo della piastra c'è sempre.
- **Perché:** muri e minacce insieme possono lasciare senza uscita, e in M3 nessuno lo verifica.
- **Alternativa scartata:** poche disposizioni disegnate a mano, scelte dal seed. Si riapre in M4 (SEM-40), insieme alla domanda se le minacce attraversano i muri.
- **Verifica:** NT-20.

## 4. Open question

| Domanda | Risposta in M3 | Cosa resta |
|---|---|---|
| Specifica §36.5, commit horizon | D-M3-07 | Verifica e taratura in M4 (SEM-34) |
| Specifica §36.7, dash | Regola e disponibilità: D-M3-05. Obbligatorietà: mai in M3 | Per preset in M4 (SEM-02); taratura in M5 |
| DESIGN §24 Q3, dash e battito | Parte subito (`PlayerProfile_v1` §4) | Taratura in M5 |
| DESIGN §24 Q10, segni visivi | D-M3-01 | Leggibilità in M7 |
| D-AO-03, Diagnostic Observation Bundle | È il manifest `visual_probe_v1`, senza maschere | Maschere in M4 (SEM-15) |

## 5. Alternative considerate

Le alternative di ogni decisione, con il motivo dello scarto, sono nelle fonti: FV §3, SD §0 e §2, MU §0 e le schede finali di §1 e §2, PI §5.2, §6 e §8.2. Quelle scartate **solo per semplificare** sono nel registro unico [`deferred_decisions.md`](../deferred_decisions.md) (SEM-01..40), da riesaminare all'ingresso di M4, M5, M6 e M7 (AGENTS §1.2).

Per questo documento:
- **copiare qui tutti i valori.** Scartato: due copie della stessa regola prima o poi si contraddicono;
- **un ADR per decisione.** Scartato: le undici si approvano e si leggono insieme.

## 6. Registro dei suggerimenti degli esperti

- Nessuna voce di ADR-0007 §8.1 e §8.2 con destinazione M3 è aperta: le quattro sono state chiuse in M3.0a.
- **I suggerimenti di M3 stanno qui** (AGENTS §5.3); da M4 i nuovi entrano in [ADR-0012](0012-m4-entry-decisions.md) §6. Le voci di ADR-0007 con altra destinazione restano là.

| Voce | Da chi | Suggerimento | Destinazione | Esito |
|---|---|---|---|---|
| S-M3-01 | Titolare, jukebox di M3.4 (`72a8210`) | Animazioni e musica si devono sentire come una cosa sola: a ogni evento grafico un evento caratteristico della musica (batteria, nota della melodia, cambio di tempo o di tema). All'inizio riesce, nel finale un po' meno | Domanda 6 della prova di M3.5; SEM-50 (M5) per le reazioni della piastra | destinazioni approvate dal titolare il 2026-12-22; misure in [`docs/m3/game.md`](../m3/game.md) §4. **Risposta del titolare, 2026-12-25:** abbastanza, abbastanza, in parte ([prova D-M3-10](../research/experiments/m3_5_playtest/README.md)); resta SEM-50 |
| S-M3-02 | Gemini, stesso jukebox | Evitare 3–4 s di arena vuota mentre suona la coda (slot 18 e 19) | Domanda 7 della prova di M3.5; SEM-51 (M5) | destinazioni approvate dal titolare il 2026-12-22; non si cambia il generatore in M3. **Risposta del titolare, 2026-12-25:** un po', sì, no ([prova D-M3-10](../research/experiments/m3_5_playtest/README.md)); resta SEM-51 |
| S-M3-03 | Titolare, gioco di M3.4 (`42fc82c`) | Col pad il gioco è molto appagante, soprattutto per la velocità modulata con la levetta | SEM-18 (M5): partire da qui per curva e zona morta | aperto |
| S-M3-04 | Titolare, stessa prova | Premendo il dash più volte di seguito non succede nulla e non si capisce se è voluto: la ricarica di 0,5 s non si nota. Chiede anche dei suoni per dash e colpi | SEM-54 (M5) | aperto; in M3 resta com'è: suoni ed effetti sono fuori |
| S-M3-05 | Gemini Carbon, video di M3.4 (`3e6c0a3`); il titolare concorda | Quando si viene colpiti non si capisce abbastanza; il Seme si perde sopra le forme piene; la ricarica del dash è difficile da leggere | SEM-56 e SEM-54 (M5) | aperto; in M3 è previsto solo l'anello spezzato, che c'è |
| S-M3-06 | Titolare, 2026-12-22, sulla chiusura vista da Carbon | Una chiusura che si supera solo col dash è difficile ma non va vietata: può stare alle difficoltà più alte. Non devono mai esistere situazioni impossibili, né due chiusure prima che il dash torni pronto | SEM-02 (M4), con SEM-40 per i muri | in M3 aperto; misure in [`docs/m3/game.md`](../m3/game.md) §3.5. **Ingresso di M4, 2027-01-01: adottata** in D-M4-01 e D-M4-02 ([ADR-0012](0012-m4-entry-decisions.md)) |
| S-M3-07 | Gemini Carbon, stessi video | Arena vuota mentre la musica va avanti: circa 4 s nel finale, 2,3–2,5 s in due pause a metà. Le barre accese restano ferme per più di 2 s su una musica fitta. I preavvisi piccoli sul bordo si perdono sotto gli anelli | SEM-51 per il finale, SEM-37 (M6) per le pause, SEM-50 (M5) per le barre, SEM-25 (M7) per i segni piccoli | aperto; finale e pause sono scelte note di M3 |
| S-M3-08 | Titolare, 2026-12-25, preparando M3.5 | Tenere conto dei tempi di risposta umani e farli scalare con la difficoltà. Una scala ampia, per poter alzare la difficoltà un po' alla volta; i preset sono punti su quella scala | SEM-57 (M4 per la regola, M5 per i valori, M6 per la salita), con SEM-02 e SEM-12 | in M3 aperto; proposta e misure in [`docs/research/M3_5_Reaction_Time.md`](../research/M3_5_Reaction_Time.md). Le soglie di D-M3-10 non cambiano. **Ingresso di M4, 2027-01-01: adottata** in D-M4-03 ([ADR-0012](0012-m4-entry-decisions.md)); valori in M5, salita in M6 |
| S-M3-09 | Gemini, controllo di M3.5 | In `nodal.breath` il preavviso resta nascosto sotto le barre ancora accese dell'ondata precedente | Titolare, prima di aprire la prova D-M3-10 | **adottata** dal titolare, 2026-12-25: contorno e raggi dei preavvisi sopra le minacce accese (DIF-M35-01, `b87e40c`). Misure e limiti: [`docs/M3_5_Dossier.md`](../M3_5_Dossier.md) §9 |
| S-M3-10 | Gemini, stesso controllo | L'ultima nota è tagliata di netto, senza coda | NT-27, ascolto del titolare in M3.5 | **adottata**, 2026-12-25: l'ultima nota è naturale (NT-27 chiusa), ma il finale era tagliato. Il titolare ha scelto a orecchio una dissolvenza di 3 s: P-13 |
| S-M3-11 | Titolare, 2026-12-25 | Per la revisione finale, registrare con OBS una partita, anche rigiocata, e farla esaminare a Gemini | Titolare, prima del passo 5 del piano di M3.5 | **adottata** dal titolare, 2026-12-25: passo 2 bis del piano di M3.5, [`docs/m3/gate.md`](../m3/gate.md) §7. Due giri eseguiti il 2026-12-25, nessun difetto nuovo aperto: §7.1 e §7.5 |
| S-M3-12 | Titolare, 2026-12-25 | Gemini è molto utile anche per le verifiche video: tenerne conto. Dai video di M3.4 aveva già notato che il Seme si perde sopra le forme piene (S-M3-05) | Titolare, prima della revisione finale di M3.5 | **adottata** dal titolare, 2026-12-25, per ogni file audio o video: AGENTS §5.4, punto 8 |
| S-M3-13 | Titolare, 2026-12-25 | Per il Seme che si perde sopra le forme accese: invertirne i colori, o fonderlo con una maschera come due livelli nel fotoritocco (additiva, moltiplicativa ecc.); oppure lasciarlo bianco con un contorno, e portare soluzioni di questo tipo fra le future opzioni di accessibilità | SEM-56 (M5), o prima se il titolare chiede una prova | aperto; solo l'inversione e la fusione cambierebbero la regola di DESIGN §13.3 sulla luminosità del Seme |
| S-M3-14 | Titolare, 2026-12-25, **dopo** la prova D-M3-10 | Non basta che un percorso senza dash esista: bisogna poterlo raggiungere da qualunque punto in cui ci si trova, perché chi non conosce il livello non sa cosa sta per arrivare | SEM-57 e SEM-02 (M4), come richiesta per il validatore | in M3 aperto; misurato sui tre livelli, solo informativo: col dash pronto vale già, a piedi no ([prova D-M3-10](../research/experiments/m3_5_playtest/README.md) §5). **Non cambia le soglie di D-M3-10 né G-5**. **Ingresso di M4, 2027-01-01: adottata** in D-M4-01 ([ADR-0012](0012-m4-entry-decisions.md)), anche col dash in ricarica |
| S-M3-15 | Titolare, 2026-12-25, prova D-M3-10 | Le C difficili, o superabili solo col dash, non sono un difetto. Si scartano solo le situazioni impossibili; le altre dinamiche si includono o si escludono secondo la difficoltà | SEM-02 e SEM-57 (M4), con S-M3-06 | in M3 aperto; misure delle C in [prova D-M3-10](../research/experiments/m3_5_playtest/README.md) §4. **Ingresso di M4, 2027-01-01: adottata** in D-M4-02 ([ADR-0012](0012-m4-entry-decisions.md)) |
| S-M3-16 | Titolare, stessa prova | Le meccaniche che si imparano rigiocando vanno bene nei livelli fissi. In un livello continuo con musica dinamica sarebbero proibitive: solo a difficoltà alta | SEM-57 (M4 e M5) per i livelli fissi, SEM-37 (M6) per il livello continuo | in M3 aperto. **Ingresso di M4, 2027-01-01: adottata** in D-M4-03 ([ADR-0012](0012-m4-entry-decisions.md)) per i livelli fissi, dentro D-M4-01; il livello continuo resta a M6 (SEM-37) |
| S-M3-17 | Titolare, stessa prova | Barre e gabbie sono banali, sembrano fuori posto con la musica e un momento morto. Idee: un bonus che invogli a entrare nella gabbia o a passare oltre la barra mentre arriva una minaccia, oppure usarle come complicazione di altri pattern | SEM-61 (M5), con SEM-44 e SEM-45 (M4) e SEM-31 | in M3 aperto; sono `nodal.lattice` e `nodal.breath`, zero colpi su 48 ([prova D-M3-10](../research/experiments/m3_5_playtest/README.md) §7). **Ingresso di M4, 2027-01-01: rinviata a M5** con SEM-44, SEM-45 e SEM-61; in M4 barre e gabbie non cambiano (D-M4-05, [ADR-0012](0012-m4-entry-decisions.md)) |
| S-M3-18 | Titolare, stessa prova | Le raffiche veloci di palline dovrebbero andare a tempo con la cassa | SEM-50 (M5) | aperto; si accendono sulla cassa 7 ondate di `crossfire.grid` su 19 e 3 di `crossfire.weave` su 14, contro 20 di `radial.spiral` su 22 ([prova D-M3-10](../research/experiments/m3_5_playtest/README.md) §7) |
| S-M3-19 | Titolare, 2026-12-27, confronto fra i suoi progetti fatto da Claude | Approfondire qui tre metodi di Dreamforge: casi casuali con risposta nota per il validatore, miglioramento a cricchetto per le difficoltà basse, errori separati nel giocatore simulato | Ingresso di M4, con SEM-57 e SEM-60 | in M3 aperto; dettagli, misure e limiti in [`docs/agent_control_observability.md`](../agent_control_observability.md) §13.6. **Ingresso di M4, 2027-01-01:** casi casuali **adottati** per il validatore ([proposta di M4](../M4_Entry_Proposal.md) §4.2, M4.2b); cricchetto **rinviato**: si usa in M4.2d solo se i valori scelti a mano non bastano (D-M4-13); errori separati: ritardo ed errore di tempo sono già distinti nello schema della [ricerca](../research/M4_Simulated_Player_Research.md) §5, che si prova in M4.2c (D-M4-06) |
| S-M3-20 | Titolare, 2026-12-30 e 2026-12-31, lavorando a Dreamforge | Offrire il compositore ad altri progetti, come programma da riga di comando con un involucro MCP; e una musica che scandisce i gesti attesi, così chi gioca trova il ritmo giusto | Da decidere dopo la prova del battito in Dreamforge | aperto; dettagli, fattibilità e limiti in [`docs/agent_control_observability.md`](../agent_control_observability.md) §13.7 |
| S-M3-21 | Titolare, 2026-12-31, lavorando a Dreamforge | Il giocatore simulato di SEM-60, alternativa C, è stato scritto e provato in Dreamforge: tenerne conto al passo 1 | Ingresso di M4, con SEM-60 | in M3 aperto; esiti, limiti e avvertenze in [`docs/research/M4_Simulated_Player_Research.md`](../research/M4_Simulated_Player_Research.md) §10. **Ingresso di M4, 2027-01-01: adottata** come metodo, senza riprendere il codice: D-M4-06 ([ADR-0012](0012-m4-entry-decisions.md)), prova breve in M4.2c |
