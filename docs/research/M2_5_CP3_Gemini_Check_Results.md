# CP-3, controllo cieco dell'ascoltatore agente — risultati

- **Pre-registrazione:** [documento](M2_5_CP3_Gemini_Check_Preregistration.md), SHA-256 (LF) `3e79898f…058b`.
- **Risposte:** [trascrizione](experiments/m25_cp3_gemini_check/risposte_gemini_2026-12-02.txt), salvata prima della lettura (SHA-256 LF `6b2cf3a2…96d0`).
- **Sessioni:** due sessioni nuove di Gemini 4 Carbon, la 1 con ragionamento basso e la 2 con ragionamento medio. Il titolare le ha aperte su una copia della cartella estratta; i file sono identici al pacchetto (`brano.wav` `18e26f69…`, `LEGGIMI.txt` `a6eaba30…`). In entrambe `repository` e `code_execution` sono falsi: le sessioni sono **valide**.

## Lettura delle regole

| ID | Regola | Sessione 1 (basso) | Sessione 2 (medio) | Esito |
|---|---|---|---|---|
| N1 | coerenza ≥ 5 | 6 | 6 | confermata |
| N2 | ripetitività ≤ 4 | **5** | **5** | **mancata in entrambe: regressione concorde** |
| N3 | melodia «una frase» | «una figura che si ripete», con una lunga precisazione | «una frase con un inizio e una fine» | discordante: dubbia (R4) |
| N4 | nulla fuori posto | no | no | confermata |

Interesse: 5 e 5 (riferimento 6). Riferimento per tutte le voci: la sessione cieca di Gemini su W, il 26/11: coerenza 6, interesse 6, ripetitività 3, melodia frase.

**Esito secondo la regola:** c'è una **regressione concorde sulla ripetitività** (5 contro 3). Mi fermo e la riporto al titolare prima di CP-4. CP-3 non si chiude ancora.

## Fatti verificabili nelle risposte

I fatti li ho controllati contro il piano: B comincia a 1:04,0 e A′ a 1:58,9, il brano dura 3:03,9, il kick tace nella frase 20 (2:30,9–2:38,9) e lì il basso suona.

- **Sessione 1:** **quattro istanti sbagliati** dati con sicurezza.
  - B «a 1:17», in realtà 1:04;
  - A′ «a 2:15», in realtà 1:59;
  - la fine «a 3:12», in realtà 3:04;
  - lo «svuotamento» con percussioni e basso fermi «2:44–2:54»: in realtà tace solo il kick, 2:31–2:39, e il basso continua.

  È contro R3 di D-M2-55: niente istanti inventati. Le sue voci scalari restano valide per la regola, perché la validità dipende dai soli campi d'accesso; i fatti errati però ne indeboliscono il peso.

  **Fatto giusto:** sente in B «un intervallo ascendente alterato» alla chiusura dei cicli, «dal sapore di minore armonica». È la sensibile Fa♯ introdotta in `ee42c23`, e la giudica intenzionale, non fuori posto.
- **Sessione 2:** non dà istanti («non so indicare gli istanti al secondo»), descrive la forma correttamente e non inventa fatti.

## Lettura (deduzioni, non verificate)

- **Il riferimento è debole:** una sola sessione, su un altro brano (W, seed 1337). La scala di ripetitività di Gemini non è tarata. «5 contro 3» può essere una differenza vera del seed 34 o una deriva della scala o del livello di ragionamento.
- **Cause possibili, se la differenza è vera:**
  - la Trama entra solo alla frase 6, in A come in A′: più a lungo meno strati;
  - l'armonia alternativa 2 ripete lo stesso giro i–VI–iv–V in ogni frase di B;
  - lo spostamento di B più tardi (frase 13).

  Sono ipotesi, non misure.
- **Controllo proposto:** lo stesso protocollo cieco, con la stessa pagina e due sessioni allo stesso livello di ragionamento, sul brano del seed 1337 di produzione, cioè W nel motore.
  - Se anche lì la ripetitività è ≥ 5, il rilievo non riguarda il seed 34: è la scala di Gemini, o la ripetitività del materiale comune.
  - Se resta ≤ 4, il seed 34 è più ripetitivo e le cause sopra vanno misurate.

## Livello di ragionamento

Una coppia sola non basta a scegliere. In questa coppia il livello basso ha inventato quattro istanti, mentre il medio ha dichiarato «non so». Anche in I10 bis una delle due sessioni era accurata e l'altra sbagliava fatti.

Le due sessioni di un controllo devono avere **lo stesso livello**, altrimenti la concordanza (R4, R8) mescola due strumenti. Il livello si sceglie per tutti i controlli successivi e si registra.

## Controllo della scala sul seed 1337 (2026-12-02)

- **Pre-registrazione:** [documento](M2_5_CP3_Gemini_Control_Preregistration.md), `71f7ba75…958a`.
- **Risposte:** [trascrizione](experiments/m25_cp3_gemini_check/risposte_gemini_controllo_2026-12-02.txt), salvata prima della lettura (SHA-256 LF `1d412c76…0211`).
- **Sessioni:** due sessioni nuove, entrambe a ragionamento medio, valide. Hanno ascoltato la copia della cartella estratta, con file identici al pacchetto (`9028596e…`, `a6eaba30…`).

| Voce | Seed 1337, sessione 1 | Seed 1337, sessione 2 | Seed 34 (sessioni 1 e 2) |
|---|---|---|---|
| Coerenza | 6 | 6 | 6 / 6 |
| Interesse | 5 | 5 | 5 / 5 |
| **Ripetitività** | **5** | **5** | 5 / 5 |
| Melodia | frase | frase | figura / frase |
| Fuori posto | no | no | no / no |

**Esito: caso C1.** Entrambe le ripetitività del seed 1337 sono ≥ 4. Il brano approvato dall'esperto riceve gli stessi punteggi del seed 34, quindi la mancata N2 viene dalla scala non tarata, non dal seed 34.
- Il nuovo riferimento della ripetitività per i controlli agente è **5**.
- Anche le motivazioni sono le stesse sui due brani: timbro solista e dinamica fissi, batteria uniforme. Sono limiti già destinati a M7 e a D1.
- Il 3 del 26/11 veniva da una sola sessione e da un'altra pagina: non era un riferimento.
- **CP-3 si chiude** secondo la regola, e si apre CP-4.

**Fatti:** nel seed 1337 B comincia a 1:04, A′ a 1:59, la fine è a 3:04 e il kick tace nella frase 22 (2:47–2:55).
- La sessione 1, a ragionamento medio, dà istanti approssimati con «circa» (1:07, 2:05, 3:10, svuotamento 2:38–2:55), sbagliati di 3–9 s. Sono meno lontani di quelli della sessione a ragionamento basso, ma anche il livello medio non è esente: va annotato per la taratura.
- La sessione 2 non dà istanti.
