# M2.5 CP-3 — I10, il passaggio 2→3 e la Trama: risultati

- **Pre-registrazione:** [documento](M2_5_CP3_I10_BAprime_Texture_Preregistration.md). Dati: `experiments/m25_cp3_motif/ba_texture.{py,json}`. Solo offline, seed 1337; nulla adottato.

| ID | Esito |
|---|---|
| E1 | W uguale a T3 di I9 septies (CSV identico, render diverso di 0); fuori dalla Trama nelle battute 62–67 tutto identico: confermata |
| E2 | Wa: 8 note della Trama nella frase 16, stesso ritmo della frase 20, nessun conflitto con Corpo: confermata |
| E3 | Wb: 10 note tolte nelle battute 62–63, nessuna nota che vi attacca: confermata |
| E4 | MEASURED, limiter 0, picco −5,7 dBFS, estratti entro 0,001 LU: confermata |

- **Erratum della pre-registrazione, firmata e non modificata:** dice «frase 20 spostata di 4 battute»; dalla frase 20 alla 16 le battute sono **16**. Si è applicato ciò che la frase descrive (la Trama della frase 20 nella frase 16). Una prima costruzione con lo spostamento di 4 battute ha fallito E1 ed E2 ed è stata scartata prima di produrre il pacchetto.
- **Da sapere per la lettura:** nella frase 20 la Trama suona 8 note, non 20 come nella frase 15 (con il kick presente suona il pattern ridotto). Wa quindi continua la Trama, ma più rada.
- **Pacchetto per Gemini:** `artifacts/expert_listening/cymatica_ascolto_agente_i10_2026-12-01.zip`, SHA-256 `e8ec3b44bf0989cb57941ce70487ff362a20e1b97e11d9b1016c600802c8a63c`; quattro estratti di 24 s e `LEGGIMI.txt` con domande, onestà e campi d'accesso. Chiave separata, non letta.

## Ascolto agente (Gemini 4 Carbon, 2026-12-01)

[Trascrizione](experiments/m25_cp3_motif/risposte_i10_gemini_2026-12-01.txt) delle due sessioni, salvata prima della chiave (SHA-256 LF `bfef562b…112e`).

| Sessione | Validità secondo D-M2-55 R1 | Giudizio, uguale per i quattro estratti | Preferenza |
|---|---|---|---|
| 1, fuori dal progetto | cieca; `code_execution: true` dichiarato per un elenco dei nomi dei file, nessun comando sull'audio | «tra naturale e un po' forzato» | 1 = 2 = 3 = 4, «non so» |
| 2, dentro il progetto | **non valida** (`repository: true`, conversazione precedente in memoria) | «un po' forzato» | 1 = 2 = 3 = 4, «non so» |

**Chiave, aperta dopo:** 1 = W, 2 = Wb, 3 = W (duplicato), 4 = Wa.

| ID | Esito |
|---|---|
| G1, W «brusco» o «un po' forzato» in entrambe le sessioni | **Mancata:** una sola sessione valida, che dice «tra naturale e un po' forzato» |
| G2, Wa o Wb «naturale» in entrambe | **Mancata:** nessuna differenza sentita fra le versioni |
| G3, duplicato coerente | Banalmente sì: tutti uguali |

**Regola, punto 1:** la prova non riproduce il difetto; **nessuna versione è candidata.**

**Verifica sul piano delle due descrizioni (post hoc):**

| Affermazione | Piano | Esito |
|---|---|---|
| Sessione 1: la pulsazione «non cambia velocità» | il tempo passa da 140 a 120 BPM al confine (kick da 2,3 a 2,0 colpi al secondo) | **sbagliata** |
| Sessione 1: dopo il confine la melodia «sale in un registro più acuto» | altezza media della melodia da 73,7 a 79,4 (MIDI) nei 12 s prima e dopo | esatta |
| Sessione 2: «il tempo rallenta di colpo» | sì | esatta |
| Sessione 2: «la pulsazione veloce sparisce» | il kick continua, più lento | in parte |
| Sessione 2: la melodia chiude «sulla nota da cui ripartirà» | chiude su Sol5, riparte da Re5 | sbagliata |

**Lettura**
- **Le tre versioni differiscono solo per la Trama**, per 4 secondi intorno al confine: per l'ascoltatore agente è sotto soglia. È la regola R3 che funziona: nessuna differenza inventata.
- **La sessione nel progetto non vale** (R1), e lo mostra anche il suo racconto: descrive la causa che conosceva dalle sessioni precedenti. Ma l'unica sessione valida sbaglia il dato più evidente, il cambio di tempo. In questa prova nessuna delle due è un riferimento affidabile per la causa del passaggio.
- **Il difetto resta aperto.** La leva della Trama non è stata scartata dall'esperto: non è stata distinguibile dall'agente.

**Procedura:** nel messaggio d'apertura della sessione cieca vanno elencati i nomi dei file e chiesto di non usare il terminale, così `code_execution` resta falso. La seconda sessione deve essere anch'essa fuori dal progetto: questa volta R4 non è stato soddisfatto.
