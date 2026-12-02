# M2.5.5 — Congelamento e ricalibrazione: ingresso e piano

- **Data:** 2026-12-02. **Stato:** **approvato dal titolare il 2026-12-02** (ordine E1–E6; E5 a Gemini), sulla revisione di Gemini.
- **Riferimenti:** [ADR-0007](adr/0007-m2-5-entry-decisions.md) §3 (deliverable di M2.5.5) e §4 (CP-5); [ADR-0009](adr/0009-m2-5-cp4-decisions.md), D-M2-59..64.
- **Deliverable di M2.5.5 (ADR-0007):**
  - applicazione di H-03 e H-04;
  - contenuto congelato;
  - ricalibrazione di AC-AO-02 con verifica su insiemi separati;
  - pacchetto con un seed nuovo;
  - sessione alla cieca.

## 1. Stato di partenza

| Voce | Stato |
|---|---|
| H-03 | **Applicata** (D-M2-59, Trama 80 ms) |
| H-04 | Decisa (D-M2-60): nessun `descriptors_v2`; δ si ricalibra qui |
| Contenuto | **Congelato** (D-M2-61) ai golden di `0785e5d` |
| Dati | Tre insiemi dichiarati (D-M2-62) |
| Statistica | Disegno II (D-M2-64), da implementare |
| Adapter | Evidenza offline (D-M2-63) |

## 2. Lavori proposti, in ordine

| # | Lavoro | Contenuto | Verifica |
|---|---|---|---|
| E1 | **`presence_stats_v2`** (D-M2-64) | Unità collassate, `BA_u` non pesata, permutazione per ruolo, p per ruolo (esatto sotto 1000 assegnazioni) e globale; super-gruppi dal piano; v1 accanto | Test su casi costruiti a mano: indipendenza con p uniforme, verificatore perfetto, duplicati; confronto con `pack_structure.py` su `evaluation_pack_v3` |
| E2 | **Ricalibrazione di δ e del profilo degli onset** (D-M2-60) | Sul seed 1337 congelato, con la stessa procedura della calibrazione di M2.4; nuova versione del profilo, la vecchia resta per confronto | Pre-registrazione con la regola di scelta; nessun dato dei seed di verifica |
| E3 | **Verifica delle soglie proposte** (H-01, H-02; D-M2-62) | Sui 63 seed diversi dal 1337 (due melodie, tre armonie), con il profilo di E2. Le soglie **non si toccano** qui: si misura quanto reggono | Pre-registrazione; esito per ruolo `MEASURED` o `INSUFFICIENT_DATA` |
| E4 | **Pacchetto con il seed nuovo** | Seed estratto ora, fuori da 1–64 e mai usato prima, con commitment SHA-256 registrato prima di generarlo. Pubblico e sigillato come oggi; unità e p minimo per ruolo calcolati dalla struttura prima della sessione | Controlli del generatore; p minimo ≤ 0,01 per ruolo, altrimenti si rivede il pacchetto |
| E5 | **Sessione alla cieca del verificatore** | Il verificatore riceve il pacchetto pubblico e produce affermazioni; si leggono con `presence_stats_v2` e v1. Chi esegue la sessione è da decidere: un'istanza dell'agente senza accesso al sigillato, o Gemini come per gli ascolti (D-M2-55) | Pre-registrazione con soglie e livello a CP-5 |
| E6 | **Evidenza dell'adapter** (D-M2-63) | Adapter esercitato sui render offline, percorso dei dati documentato | Manifest |

Poi **CP-5**: si ratificano le soglie (H-01, H-02) sui dati di E3, si legge l'esito di E5 e si decide il passaggio alla build finale di M2.5.6.

## 3. Che cosa resta fuori

- **Musica e timbri:** il contenuto è congelato.
- **Ascolti umani:** nessuno fino al gate di M2.5.6.
- **Al gate di M2.5.6:** l'A/B di Corpo; K4 e D1 come orientamento per M6; la riga sul timbro (riesame di D-M2-53).

## 4. Decisioni del titolare (2026-12-02)

1. **Ordine E1–E6 approvato.**
2. **E5 a Gemini**, ragionamento medio, in sessioni nuove aperte solo sulla cartella pubblica del pacchetto di E4, fuori dal repository, senza terminale né accesso al sigillato (D-M2-54, D-M2-55). Motivi:
   - l'agente di sviluppo non ascolta audio in modo nativo;
   - la cecità è garantita per costruzione;
   - si verifica proprio il percorso del verificatore multimodale cieco.

   Il numero di sessioni e le regole d'onestà seguono D-M2-55.
3. **E4 chiude le due note assegnate a M2.5.5** (ADR-0007, riga «OSS-5e.2-R2-01, staging dei pacchetti; AG-ADR-03»):
   - **AG-ADR-03:** l'impegno del seed usa il prefisso `evaluation_pack_v1` anche per v2 e v3; serve una separazione di dominio per versione;
   - **OSS-5e.2-R2-01:** staging dei pacchetti.

   Entrambe si risolvono o si chiudono in modo esplicito con il pacchetto nuovo.
