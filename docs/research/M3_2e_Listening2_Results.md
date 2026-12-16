# NT-13, secondo ascolto cieco: i finali — risultati

- **Pre-registrazione:** [documento](M3_2e_Listening2_Preregistration.md), SHA-256 (LF) `f09f7b62…831f`.
- **Risposte:** [sessione 1](experiments/m3_2e_listening/risposte_gemini_2026-12-16_sessione1.txt) (SHA-256 LF `8ab1d712…49d1`) e [sessione 2](experiments/m3_2e_listening/risposte_gemini_2026-12-16_sessione2.txt) (`905f1581…b5bf`), salvate prima di aprire la chiave.
- **Validità:** due sessioni nuove di Gemini 4 Carbon, ragionamento medio, i quattro campi d'accesso falsi. Valide.

## Lettura

| ID | Voce | Sessione 1 | Sessione 2 | Esito |
|---|---|---|---|---|
| F1 | brano: finale | concluso | concluso | **confermata** |
| F2 | finali corretti: `102`, duplicato, `104` | conclusi tutti e tre | conclusi tutti e tre | **confermata** |
| F3 | ultima nota, seed `104` | naturale | naturale | confermata |
| F3 | ultima nota, seed `102` e duplicato | naturale, naturale | **non so, non so** | **dubbia** |
| F4 | finale T3 | concluso | concluso | confermata |
| F5 | brano: forma, coerenza, ripetitività, fuori posto | b, 6, 4, no | b, 6, 3, no | confermata |
| C1 | finale prima della correzione | interrotto | interrotto | **superato** |
| B0-1 | coppia identica | uguali | **non so** (più conclusa: pari) | vedi sotto |
| B0-2 | duplicato | stesse risposte | stesse risposte | superato |

**Solo descrittivo:** nella coppia prima/dopo tutte e due le sessioni sentono chiusure diverse e trovano più conclusa quella corretta. Interesse 5 e 6.

## Che cosa dice

- **La correzione funziona:** la stessa domanda separa il finale vecchio da quelli nuovi in entrambe le sessioni.
- **Resta un dubbio sul salto d'ottava.** La sessione 1 lo sente («salto netto», «consonante») e lo giudica naturale. La sessione 2 non riesce a isolare l'ultima nota. Il dubbio compare solo sul seed `102`, quello con il salto. Per la regola si annota per M3.5 e non blocca.

## Coppia identica, sessione 2: «non so»

La regola chiedeva «uguali» e un controllo fallito porta a una terza sessione. Il protocollo P-M25-03 §8 chiama fallimento una coppia identica giudicata **diversa**; qui la sessione dice «non so» e «pari». La pre-registrazione non prevedeva il caso.

Una terza sessione al posto della seconda non potrebbe bloccare NT-13: una voce blocca solo se manca in tutte e due le sessioni, e nella sessione 1 nessuna voce F manca. **Proposta al titolare:** deroga esplicita, niente terza sessione.

**Decisione del titolare:** in attesa.
