# M2.5.5, E4 bis: rimozioni bilanciate sui super-gruppi in `evaluation_pack_v4` — pre-registrazione

- **Data:** 2026-12-03.
- **Sostituisce solo il §1 di v4** della [pre-registrazione E4](M2_5_5_E4_New_Seed_Pack_Preregistration.md) (SHA-256 `17294369…0377`), aggiungendo la regola delle rimozioni. Quel documento resta intatto e valido per tutto il resto: seed, controlli 1–8, via del §4.
- **Origine:** la [prima generazione](M2_5_5_E4_New_Seed_Pack_Results.md) è fallita al controllo 8. Pulso e Corpo avevano 3 unità negative su 4 richieste.
- **Decisione del titolare (2026-12-03):** opzione A, con gli stessi seed `S_f` e `S_p` già impegnati.

## 1. Regola (solo v4; v1–v3 invariati byte per byte)

Il generatore fa una clip di rimozione per gruppo di test, nell'ordine dato dal flusso di selezione di `S_p`, come prima. Cambia solo **quale ruolo togliere**.

1. **Copertura iniziale.** Per ogni ruolo r, l'insieme `C_r` dei super-gruppi (`t3SuperGroup` della frase) in cui r è già negativo nelle finestre di test. Si stima dall'estratto della frase: segnale non `Present`.
2. **Scelta** fra i ruoli presenti nella frase i della clip (almeno 2, come prima), con super-gruppo g. Si prende il ruolo con la chiave **lessicografica minima**:
   1. `g ∈ C_r`: prima i ruoli per cui g **non** è ancora coperto;
   2. `|C_r|`: meno super-gruppi negativi già coperti;
   3. rimozioni già fatte per r;
   4. indice del ruolo (Pulso, Corpo, Trama, Vettore).

   L'ultimo criterio è fisso e non consuma il flusso di `S_p`: le estrazioni successive (duplicato, controllo, riferimenti) restano quelle della regola vecchia.
3. Dopo la scelta, g entra in `C_r`.

**Limite dichiarato.**
- La copertura si stima sull'estratto della frase.
- Il controllo 8 resta sulla verità misurata delle finestre consegnate, come pre-registrato.
- La regola non garantisce 4 unità per classe: le aumenta dove è possibile.

## 2. Controlli e procedura

1. **Test unitario dedicato,** su una sorgente costruita a mano:
   - la regola v4 sceglie il ruolo non coperto;
   - a parità, sceglie il meno coperto;
   - v3 sulla stessa sorgente resta la regola vecchia.
2. **v1–v3 rigenerati** con il seed della suite: SHA256SUMS identici a quelli di riferimento (P4).
3. **`evaluation_pack_v4` rigenerato con gli stessi `S_f` e `S_p`:** controlli 1–8 della pre-registrazione E4, compresa la seconda generazione identica (controllo 6).
4. **Se il controllo 8 fallisce ancora,** il pacchetto non si consegna e si torna dal titolare. Non si cambiano i seed né la regola dopo averne visto i numeri.

## 3. Predizioni

| ID | Predizione |
|---|---|
| Q1 | Pulso e Corpo arrivano ad almeno 4 unità negative; tutti i ruoli superano il controllo 8 |
| Q2 | Trama e Vettore non scendono sotto 4 unità negative |
| Q3 | Controlli 1–7 superati, generazioni identiche |
| Q4 | v1–v3 identici byte per byte |
