# Semplificazioni da riaprire

Richiesta del titolare, 2026-12-09: semplificare ora è giusto, ma ogni semplificazione si segna nella milestone in cui conviene riaprirla. Regola in AGENTS §1.2.

- **Questo è l'unico elenco.** Chi semplifica aggiunge qui una riga nella stessa modifica.
- **All'ingresso di una milestone** si legge la sua tabella e ogni voce riceve un esito con la data: **confermata**, **cambiata** (con la decisione che la sostituisce) o **rinviata** (a quale milestone e perché). Nessuna voce si chiude da sola e nessuna riga si cancella.
- Una voce non è una promessa: dice quando riparlarne, non che si farà.
- I suggerimenti degli ascoltatori esperti restano in [ADR-0007](adr/0007-m2-5-entry-decisions.md) §8.1 e seguenti; da M3 i nuovi sono in [ADR-0011](adr/0011-m3-entry-decisions.md) §6.

Cambiare il movimento o il dash dopo M4 richiede di rifare le verifiche di M4 (specifica §32).

## M4 — quando il controllo automatico dirà se un pattern è schivabile

| ID | Oggi, in M3 | Da riaprire | Origine | Esito |
|---|---|---|---|---|
| SEM-01 | I muri non si attraversano mai col dash | Muri attraversabili («cambiare fase», DESIGN §6.2)? Con quale segno? | D-M3-05 | aperta |
| SEM-02 | Il dash non è mai obbligatorio | Da quale difficoltà lo diventa? (open question 7). Indicazione del titolare (S-M3-06): una chiusura che si supera solo col dash non è vietata, può entrare alle difficoltà più alte; il validatore deve garantire che si possa sempre superare e che la successiva non arrivi prima che il dash sia di nuovo pronto. Caso già trovato: seed 102, tick 1618–1621, chiuso anche col dash pronto ([game.md](m3/game.md) §3.5). **Dalla [prova D-M3-10](research/experiments/m3_5_playtest/README.md), 2026-12-25:** le C che da certi posti si superano solo col dash piacciono al titolare e non sono un difetto; si scartano solo le situazioni impossibili (S-M3-15). **Richiesta per il validatore, arrivata dopo la prova** (S-M3-14): l'uscita deve esserci da qualunque punto libero, non solo lungo un percorso. Decidere se vale anche mentre il dash si ricarica: nei tre livelli, subito dopo un dash, i posti chiusi arrivano al 5–6 %. Casi di prova: le C di fila dei seed 1, 2 e 3 | D-M3-05 | aperta |
| SEM-03 | Il dash da fermo va nell'ultima direzione | Serve un segno della direzione sul Seme? | D-M3-05 | aperta |
| SEM-04 | La pressione durante la ricarica si perde | Una memoria breve? Di quanti millisecondi? | D-M3-05 | aperta |
| SEM-05 | Solo pressione breve, distanza fissa | Anteprima e distanza variabile, anche col mouse: in M4 o in M5? | D-M3-05 | aperta |
| SEM-06 | Nessun aiuto all'atterraggio | Nel modello di M4 o in M5? | D-M3-05 | aperta |
| SEM-07 | Nessuna inerzia | Il movimento cambia con l'archetipo (DESIGN §6.1)? | D-M3-05 | aperta |
| SEM-08 | Muri fissi per tutto il livello | Muri che compaiono o si muovono, senza chiudere il giocatore in un angolo | D-M3-03 | aperta |
| SEM-09 | Nessun pattern segue il giocatore | `VectorPursuit` e pattern orientati sul giocatore (specifica §11.5) | D-M3-03 | aperta |
| SEM-10 | Fuori `FractureBurst`, `DriftField` e `PolymetricOverlay` | Quali aggiungere; quanti pattern insieme (DESIGN §14.4) | D-M3-03 | aperta |
| SEM-11 | Solo rotazione, specchio, spostamento e scala | L'inversione e le altre trasformazioni della specifica §11.3 | D-M3-03 | aperta |
| SEM-12 | Preavviso minimo di 0,6 s e massimo di 16 sedicesimi, uguali per tutti | I valori giusti, e se cambiano con velocità e difficoltà | D-M3-03 | aperta |
| SEM-13 | Il segno «nodo sicuro» esiste ma non si usa | Usarlo, quando un punto sicuro si potrà dimostrare. Nella lettura alla cieca di Gemini si confonde con la sabbia dello sfondo: va distinto meglio prima | D-M3-01 | aperta |
| SEM-14 | Al massimo 256 proiettili e 64 barre, anelli e archi insieme | Più o meno, misurando schivabilità e velocità | D-M3-06 | aperta |
| SEM-15 | Nessuna maschera di collisione nelle immagini di prova | Servono per capire i difetti? (D-AO-04) | D-M3-02 | aperta |
| SEM-29 | Pattern solo sulla griglia dei sedicesimi | Terzine e poliritmi (specifica §11.3) | D-M3-03 | aperta |
| SEM-30 | Ricarica contata dalla partenza del dash; contro un muro il Seme resta invulnerabile per tutti i 6 tick | Vanno bene per il validatore e per chi gioca? | D-M3-02 | aperta |
| SEM-33 | Un solo pattern attivo per slot di 2 battute, senza sovrapporre due famiglie | Due pattern di ruoli diversi insieme (DESIGN §14.4), certificati dal validatore | D-M3-04 | aperta |
| SEM-34 | Tempi di gioco limitati a 40–300 BPM e margine operativo fisso di 200 ms sul thread coordinatore | Ricalibrare margine e anticipo col costo reale del validatore (open question 5) | D-M3-07 | aperta |
| SEM-60 | I livelli li prova solo una persona. Le vie d'uscita dicono se una strada esiste, non quanto è difficile trovarla; i giocatori simulati della specifica §18.5 sono previsti in M8 | Anticiparne una versione piccola a M4, per confrontare regole e alternative sugli stessi seed: vista limitata a ciò che è già comparso, reazione in ritardo, errori. Una prova breve prima di decidere. Non sostituisce la prova umana né il validatore. Proposta, prove e limiti: [ricerca](research/M4_Simulated_Player_Research.md). Da vedere con SEM-12 e, per il confronto con più persone, SEM-26 | Titolare, 2026-12-25 | aperta |
| SEM-40 | I livelli non hanno muri: esistono solo nei test | Muri nei livelli: chi li mette, dove, e se le minacce li attraversano. I muri tolgono spazio di fuga: le chiusure di SEM-02 si ricontrollano con i muri. Il titolare si chiede anche se la loro assenza renda i colpi meno evidenti: da guardare insieme a SEM-56 | D-M3-04, D-M3-05 | aperta |
| SEM-43 | `min_safe_area` (specifica §11.1) non è nello schema dei pattern | Rimetterlo, quando il validatore lo può misurare | M3.2c | aperta |
| SEM-44 | In `NodalCorridor` il centro della piastra è sempre libero | Un giocatore fermo lì non rischia mai con questa famiglia: va bene? Nella [prova D-M3-10](research/experiments/m3_5_playtest/README.md) questa famiglia non ha mai colpito: vedi SEM-61 | M3.2c | aperta |
| SEM-45 | Molte barre di `NodalCorridor` stanno lungo il bordo | Quanto contano davvero per chi gioca. Nella [prova D-M3-10](research/experiments/m3_5_playtest/README.md): zero colpi su 48, e per il titolare sono banali (S-M3-17): vedi SEM-61 | M3.2c | aperta |
| SEM-55 | Una partita registrata non dice la versione del pianificatore musicale. Se cambia, la rilettura può fallire senza dirne il motivo, oppure riuscire con una musica diversa se minacce e giocatore restano uguali. La rilettura ignora anche i campi sconosciuti e non controlla `difficulty_policy`, che oggi è solo un'etichetta | Scriverla nella partita e controllarla prima di rileggere, prima di toccare il pianificatore; decidere se rifiutare i campi sconosciuti e controllare la difficoltà | M3.4, revisione giri 1 e 2 | aperta |
| SEM-57 | La difficoltà è una sola. Il generatore non controlla quanto tempo resta per reagire: col dash pronto restano sempre almeno 0,54 s, a piedi spesso meno di 0,5 s o niente (seed 100–109) | Una scala larga di difficoltà, con i preset come punti e la possibilità di salire un po' alla volta. Il validatore controlla il tempo di reazione R del livello scelto. Proposta: 11 livelli, R da 2,0 a 0,35 s ([nota](research/M3_5_Reaction_Time.md)). Valori e preset si provano in M5, la velocità di salita in M6. Da vedere con SEM-02 e SEM-12. **Richiesta per il validatore, arrivata dopo la [prova D-M3-10](research/experiments/m3_5_playtest/README.md)** (S-M3-14, 2026-12-25): R si misura da qualunque punto libero in cui ci si trova quando compare il segno, perché chi non conosce il livello non sa cosa arriva. Misura sui seed 1, 2 e 3: a piedi l'ultima uscita è già persa prima del segno nel 2,2, 8,0 e 7,9 % dei casi; col dash pronto restano sempre almeno 0,54 s. Le meccaniche da imparare rigiocando vanno bene nei livelli fissi (S-M3-16) | M3.5, S-M3-08 | aperta |

## M5 — quando il gioco prende la sua sensazione

| ID | Oggi, in M3 | Da riaprire | Origine | Esito |
|---|---|---|---|---|
| SEM-16 | I colpi si contano e non si perde mai | Danno, invulnerabilità dopo il colpo, sconfitta e ripartenza (DESIGN §24 Q14) | D-M3-10 | aperta |
| SEM-17 | Spazio per il dash, tasti fissi | Tasti a scelta (DESIGN §19.6) | D-M3-02 | aperta |
| SEM-18 | Zona morta della levetta 0,20, valore iniziale | Valore e curva, provati con mani diverse | D-M3-02 | aperta |
| SEM-19 | Sul gamepad una pressione più breve di un frame può perdersi | Lettura più fitta, se nelle prove succede | D-M3-02 | aperta |
| SEM-20 | Nessuna misura dei ritardi reali e nessuna cattura dal vivo. Primo indizio (M3.4): nei video OBS l'immagine precede l'audio di 70–80 ms, costanti; la cattura stessa può contribuire | Ritardo di comandi, schermo e audio; cattura durante il gioco (D-AO-05) | D-M3-02 | aperta |
| SEM-21 | Opportunità tenue | Si nota abbastanza, quando varrà punti col Graze? Gemini, alla cieca, la trova da cercare | D-M3-01 | aperta |
| SEM-31 | Le opportunità non compaiono nei livelli | Generarle, insieme a Graze e Risonanza (DESIGN §24 Q15) | D-M3-03 | aperta |
| SEM-35 | Nessun suono dedicato all'accensione del preavviso | Eventuali suoni di preavviso (DESIGN §16.2), che anticipano il blocco di `L_audio` prima di `F_tel` | D-M3-07 | aperta |
| SEM-41 | Il Seme non lascia traccia, nemmeno nel dash | La Traccia (DESIGN §13.0, §15.5): serve la storia delle posizioni, che `SimulationView` non porta | D-M3-01 | aperta |
| SEM-48 | I punteggi di scelta portano spesso alle stesse aperture: sui seed `100`–`199`, `ExpandingRing` apre 75 livelli su 100 e `NodalCorridor` apre la sezione B in 59 | Tarare i pesi, se giocando i livelli sembrano cominciare tutti uguali. Prima occhiata in M3.5. **Prima occhiata fatta, 2026-12-25:** per il titolare cominciano tutti uguali («direi di sì così su due piedi»), e i dati lo confermano: nei seed 1, 2 e 3 il primo pattern è sempre `ring.echo`, il terzo sempre `crossfire.weave`; si ripete anche l'ordine degli slot 10–13 ([prova D-M3-10](research/experiments/m3_5_playtest/README.md) §6) | M3.3 | aperta |
| SEM-49 | Durante la partita `MusicPlanner::planPhrase` prende memoria nei tick in cui pianifica una frase (al massimo 19 allocazioni per frase, 8 frasi per partita, seed `100`–`119`), sul thread del coordinatore. Tick ordinari, slot delle minacce e callback audio: zero | Preallocare nel pianificatore, oppure pianificare su un thread dedicato; decidere con i tempi misurati quando la forma sarà aperta. Da rivedere in M5 e, se la pianificazione si allunga, in M6 | NT-31, M3.4 | aperta |
| SEM-50 | Della musica si vedono solo le ondate delle minacce, circa 0,4–0,8 al secondo. Cadono quasi sempre su una nota (91–98 %), ma circa quattro colpi di cassa su cinque e tre note di melodia su quattro non hanno un segno visivo. Il bordo segue il battito, non le note | Far reagire piastra e bordo agli eventi che non portano minacce: cassa, note importanti della melodia, cambi di sezione. Senza confonderli con un pericolo (DESIGN §4.1, §4.3; specifica §16.5). Serve un campo nuovo in `SimulationView`. Materiali ed effetti restano in M7. Le raffiche veloci di palline dovrebbero andare a tempo con la cassa (S-M3-18): oggi si accendono sulla cassa 10 ondate di `crossfire.*` su 33, contro 20 di `radial.spiral` su 22, che il titolare sente più a tempo ([prova D-M3-10](research/experiments/m3_5_playtest/README.md) §7) | S-M3-01, M3.4 | aperta |
| SEM-51 | L'ultimo slot è sempre una pausa: l'ultima ondata parte circa 6 s prima della fine, e in 57 livelli su 100 l'arena è vuota per più di 2 s mentre suona la coda (al massimo 4,8 s) | Un finale che si veda oltre che sentirsi: un pattern più lungo nello slot 18, oppure una chiusura della piastra senza minacce insieme a SEM-50. Nella [prova D-M3-10](research/experiments/m3_5_playtest/README.md) il finale sembra vuoto «un po'», «sì» e «no» nei livelli 1, 2 e 3 | S-M3-02, M3.4 | aperta |
| SEM-52 | Dopo una sospensione tecnica (almeno 16 tick persi in un'immagine) il gioco rilascia i comandi, esegue subito tutti i tick e continua; la partita è segnata come disturbata e nella prova si ripete. Le minacce possono colpire nei tick recuperati, che nessuno ha visto | Fermare il gioco e riprendere con un preavviso, come chiede la specifica §20.3 | M3.4 | aperta |
| SEM-53 | Se la finestra perde il focus i comandi si rilasciano ma il livello va avanti | Pausa automatica alla perdita del focus | M3.4 | aperta |
| SEM-54 | Il gioco non ha effetti sonori: dash, colpo e dash non pronto si vedono soltanto (anello del Seme). Si sente solo la musica | Suono immediato del dash, poi eventuale risoluzione a tempo (DESIGN §16.3); suono del colpo, distinguibile dalla musica ma intonato (§16.5); segnale per il dash premuto durante la ricarica; volume separato (§19) | M3.4, domanda del titolare 2026-12-22 | aperta |
| SEM-56 | Il colpo si vede solo dall'anello del Seme spezzato per 0,25 s. L'anello ha una luminosità vicina a quella delle forme piene (L* 70–74 contro 66–70 del bordo e 84 del nucleo) e lo stacco scuro attorno al Seme copre solo lo sfondo: sopra un anello o una barra pieni, Seme e colpo si notano poco. Durante la ricarica l'anello è scuro | Rendere evidente il colpo e staccare il Seme anche dalle forme piene, senza nascondere l'istante dopo (DESIGN §13.6, §14.5); ricarica leggibile senza guardare il Seme. Proposta del titolare (2026-12-25, S-M3-13), da provare: invertire i colori del Seme o fonderlo con ciò che ha sotto, come i livelli del fotoritocco. Sommare la luce serve a poco, la barra è già quasi bianca; inverso o moltiplicazione danno un Seme scuro sul chiaro, ma DESIGN §13.3 lo vuole sempre a L* 100: la regola va cambiata prima. In alternativa il Seme resta bianco con un contorno scuro anche sopra le forme accese, e la regola non cambia. Contorno più spesso o colori invertiti possono diventare opzioni di accessibilità, sopra una buona leggibilità di base. Insieme ai suoni di SEM-54 | S-M3-05, M3.4 | aperta |
| SEM-61 | Barre e gabbie (`nodal.breath`, `nodal.lattice`) al titolare sembrano banali, fuori posto con la musica e un momento morto. Zero colpi su 48 nella [prova D-M3-10](research/experiments/m3_5_playtest/README.md) §7 | Dare un motivo per avvicinarsi: un bonus dentro la gabbia o oltre la barra, da prendere e uscirne prima che arrivi una minaccia. Oppure usarle come complicazione di altri pattern, non da sole. Da vedere con SEM-31 (opportunità), SEM-44, SEM-45 e SEM-50 | S-M3-17 | aperta |

## M6 — quando il gioco si adatta

| ID | Oggi, in M3 | Da riaprire | Origine | Esito |
|---|---|---|---|---|
| SEM-22 | Difficoltà fissa, scelta nei file | Quali dei vincoli fissi di M3 diventano regolabili dal gioco | D-M3-03 | aperta |
| SEM-36 | Brano del livello in forma fissa A–B–A′ di 40 battute in `4/4`, su tabelle chiuse di M2.5 | Forma aperta per `Infinite Resonance`, metri diversi dal `4/4` nel contenuto musicale, motivi generati di 4 battute (D-M2-56) e cambi di tempo graduali | D-M3-04 | aperta |
| SEM-37 | Punteggio fisso di scelta famiglia e pausa ogni 6 slot pieni, senza leggere il giocatore né budget di sorpresa | `ExperienceTarget`, `PlayerModel`, `recoveryDebt`, `CandidateRetriever` (System 1), worker asincrono con deadline e ipotesi del budget condiviso di sorpresa (specifica §16.13). Nel livello continuo con musica dinamica le meccaniche che si imparano rigiocando stanno solo a difficoltà alta (S-M3-16) | D-M3-04, D-M3-07 | aperta |
| SEM-39 | Le nuove coppie di tempo (`112–150 BPM`) e le tonalità più gravi (`Sib3..Do4`) di `LevelFormM3_v1` sono provate in M3 dal titolare, senza gate dedicato dell'esperto | Ascolto dell'esperto su registro e cambi di tempo (fuori ambito per l'ascoltatore agente, AGENTS §5.4 punto 5), insieme al timbro delle lead in M7 (ADR-0007 §8.1) | D-M3-04 | aperta |
| SEM-47 | L'obiettivo di cadenza della frase non guida la melodia del generatore: solo l'ultima battuta del livello chiude, con una nota lunga sulla tonica | Cadenze vere anche a fine sezione e a fine frase, scelte dall'obiettivo armonico | ADR-0011, P-12 | aperta |
| SEM-59 | Alla fine del livello le ultime note sfumano in 3 s, uguali per tutti i livelli (ADR-0011 P-13) | Un finale composto: rallentare, accordo tenuto, gesto conclusivo. E una coda più corta, circa 1,4 s udibili, quando dopo il livello c'è una transizione o un altro brano: per il titolare lì funziona meglio | Ascolto del titolare e di Gemini, M3.5 | aperta |

## M7 — quando il gioco diventa bello

| ID | Oggi, in M3 | Da riaprire | Origine | Esito |
|---|---|---|---|---|
| SEM-23 | Una palette provvisoria per tutto | Le palette degli archetipi, con immagini di stile approvate prima | D-M3-01 | aperta |
| SEM-24 | Muri lisci, grani e materiali appena accennati | Materiali, luce ed effetti (DESIGN §13.4) | D-M3-01 | aperta |
| SEM-25 | Seme di circa 5 pixel; tratteggio poco leggibile sui proiettili piccoli | Dimensioni e risoluzione, con occhi che non conoscono i segni. Prima occhiata in M3.2d | D-M3-01 | aperta |
| SEM-58 | Sopra una minaccia accesa nello stesso posto si vedono il contorno del preavviso e il suo riempimento, che si ferma a metà: si sa che si riaccende, ma nella seconda metà non quando. Se i posti coincidono solo in parte resta il solo contorno. Prima del riempimento, in movimento il contorno si nota «quasi per nulla» (Gemini Carbon alla cieca, 2026-12-25) | Un segno del tempo che resta leggibile anche sopra una minaccia accesa, oppure tempi di `nodal.breath` che non fanno coincidere le barre | DIF-M35-01, M3.5 | aperta |
| SEM-26 | Prova di giocabilità con una persona sola | Più persone e dispositivi, secondo DESIGN §23 | D-M3-10 | aperta |
| SEM-32 | Una figura di Chladni alla volta, senza parametri che si muovono | Fusioni e parametri dinamici (specifica §17.3) | D-M3-03 | aperta |
| SEM-38 | Una sola tabella musica → pattern (stile Sintetico provvisorio) | Tabelle e pesi per archetipo (Sintetico, Organico e terzo archetipo) e verifica umana della riconoscibilità dei ritorni musicali e spaziali (specifica §16.13, DESIGN §23) | D-M3-04 | aperta |
| SEM-42 | Al cambio di figura i grani saltano al posto nuovo | Farli migrare (DESIGN §13.0): serve sapere da quando vale la figura | D-M3-01 | aperta |
| SEM-46 | Le figure di Chladni con più di 16 barre per segno sono rifiutate | Ammetterle, con un budget proprio | M3.2c | aperta |

## Dopo M7

| ID | Oggi | Da riaprire | Quando | Origine | Esito |
|---|---|---|---|---|---|
| SEM-27 | Il jukebox è solo uno strumento | Farne una modalità di gioco | Dopo M7 | D-M3-11 | aperta |
| SEM-28 | Niente build Linux | Se le piste pure aspettano la macchina locale, o per Android | M12, o prima se serve | D-M3-09 | aperta |
