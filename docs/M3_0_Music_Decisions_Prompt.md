# Incarico a Gemini: D-M3-04 e D-M3-07

Prompt di lavoro (AGENTS §6), 2026-12-09. Ramo `main`, commit `bfb9c11`. Qui sei **autore**; Claude rivede, il titolare decide.

**Consegna:** un documento, `docs/M3_0_Music_Decisions_Proposal.md`, con stato `proposed`. Prima D-M3-04, poi D-M3-07, che ne dipende.

## Regole

- Crea quel file e aggiungi le tue righe a `docs/deferred_decisions.md`, da SEM-33. **Nient'altro:** niente codice, niente commit, niente `progress.md`.
- Non aprire `CHIAVE_*`, `NON_APRIRE`, `artifacts/sealed`.
- Separa ciò che hai verificato (file:riga, calcolo) da ciò che deduci. Nessun valore è `validated`.
- Non riaprire le decisioni già approvate (sotto). Se una ti impedisce di procedere, scrivilo con la prova.
- Scrivi breve, in italiano semplice. **All'inizio, le scelte che spettano al titolare:** al massimo tre, spiegate da ciò che il giocatore sente e vede, con la tua raccomandazione.

## Cosa leggere

- Specifica §11.1–§11.4, §14, §16.9, §16.13, §17.1 e §32 (M3); open question 5. DESIGN §14.
- `docs/M3_0_Decisions_Proposal.md` (approvata), `docs/M3_Entry_Proposal.md` §1–§3.2, `docs/deferred_decisions.md`.
- `engine/audio/music_planner.h`, `music_intent.h`, `music_clock.h`; ADR-0003 (confine di commitment).

## Già deciso, da rispettare

- Cinque famiglie: `RadialPulse`, `CartesianCrossfire`, `ExpandingRing`, `RotatingArc`, `NodalCorridor`; `RecoveryWindow` è la pausa. Nessuna segue il giocatore; muri fissi per tutto il livello; dash mai obbligatorio.
- Attivazione sulla griglia dei sedicesimi. Preavviso da 0,6 s a 16 sedicesimi; mai prima dell'inizio del brano.
- Budget controllato prima del preavviso. Se tutti i candidati sono scartati, la frase resta vuota.
- Ogni pattern dichiara `roles` e `descriptors`.
- Un cambio di tempo alza l'epoch dell'audio ma non tocca i comandi del giocatore.
- I seed 1, 2 e 3 sono della prova finale: **non usarli** per provare o mettere a punto.

## A. D-M3-04 — Dalla musica ai pattern

1. **Cosa comanda i pattern:** solo il battito, i quattro ruoli, oppure anche motivi e frasi? Confronta le tre strade su ciò che si sente e si vede, costo in M3, rischio. La musica deve «ricordare, sviluppare, sorprendere e ritornare»: quanto di questo deve vedersi già in M3?
2. **Il contratto:** quali dati passano al generatore, con tipi e unità; chi li possiede e quando sono definitivi. Vettore, motivi e frasi stanno nel `MusicPlanner`, non in `MusicIntentEvent`: servono un dato interno nuovo o bastano quelli esistenti? Non cambiare i formati pubblici senza dirlo.
3. **La tabella:** quale segnale musicale fa scegliere quale famiglia e quali parametri; quando scatta la pausa; come si evita di avere sempre lo stesso pattern.
4. **Il brano del livello:** quale musica suona nei 60–90 s, e come si ottiene un brano diverso per seed.
5. **Determinismo:** stesso seed e stesse versioni, stessi pattern. Quali stream di `RandomKey` usi.
6. **Jukebox:** il contratto lascia più opzioni da confrontare con `--mapping`, oppure no?

## B. D-M3-07 — Con quanto anticipo si fissa il piano

1. **La regola:** quando una minaccia non si può più cambiare. Specifica §14.1: al primo fra pubblicazione dell'audio e inizio del preavviso.
2. **I valori iniziali** dell'orizzonte fisso e di quello modificabile, in frame audio e in battute, distinti in: anticipo dell'audio, preavviso, margine operativo.
3. **I tempi estremi:** quali BPM supporta davvero il gioco in M3? Tabella con almeno il minimo, 60, 120, 240, il massimo, e un metro diverso dal 4/4.
4. **Il cambio di tempo** dopo che una minaccia è stata fissata: resta al suo frame o si sposta? E se l'attivazione non cade più sulla griglia?
5. **Chi arriva tardi:** cosa succede se il piano non è pronto, in Pure Seed e fuori (§14.6, §15.9).
6. **Quanto anticipo dà oggi il `MusicPlanner`**, verificato nel codice.

## Per ogni decisione

Scelta, motivo, alternative scartate, contratti toccati, valori iniziali con unità, come si verifica (con almeno un test che possa fallire), sotto-fase che lo implementa. Le verifiche possibili solo sul codice si elencano come proposte di righe `NT-13` e seguenti, per `docs/M3_Entry_Proposal.md` §3.2.

## Risposta in chat

```text
File scritti
Scelte per il titolare (in parole semplici)
Decisioni proposte, una riga ciascuna
Cosa non ho verificato
```
