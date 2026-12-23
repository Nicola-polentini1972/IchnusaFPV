# CH341A: modifica a 3,3 V e recupero dell'unità aria

Guida per il programmatore **CH341A nero/dorato** (chip `CH341B`, regolatore `AMS1117 3.3`),
quello del kit con la pinza SOIC8. Serve a recuperare l'unità aria quando non si avvia più,
riscrivendo direttamente il chip della memoria flash.

**Il problema.** Su questa scheda il chip CH341 è alimentato a **5 V**, quindi i segnali verso
la memoria (CS, CLK, dati) escono a circa 5 V anche se l'alimentazione della memoria è a 3,3 V.
La memoria dell'unità aria è a 3,3 V: meglio non darle 5 V. La modifica fa lavorare il CH341 a
3,3 V. OpenIPC la indica per le schede **più vecchie della versione 1.7**.

Ti serve: saldatore a punta fine, stagno, un filo sottile (va bene un filo di un cavo di rete),
nastro isolante o Kapton, un taglierino, il tester.

---

## Passo 0 – Prima misura: serve davvero la modifica?

1. Collega la **pinza SOIC8** al CH341A con il suo cavo piatto (filo **rosso** = pin 1),
   **senza** agganciarla a niente.
2. Collega il CH341A al **PC**.
3. Col tester in **volt (V DC)**, misura sui contatti della pinza:
   - puntale nero sul **pin 4** (GND), puntale rosso sul **pin 1** (CS, filo rosso).

| Leggi | Cosa vuol dire |
|---|---|
| circa **3,3 V** | la tua scheda è già a posto: **non fare la modifica**, vai al passo "Recupero" |
| circa **5 V** | serve la modifica: continua |

Se non sei sicuro di quale contatto sia il pin 4, scrivimi prima di misurare.

---

## Passo 1 – Riconoscere i pin

**Chip CH341 (28 piedini).** Il **pin 1** è vicino al **puntino** stampato sul chip. Da lì si
conta **1 → 14** lungo quel lato, poi si torna indietro dall'altro lato **15 → 28**. Quindi:

- il **pin 28** è **di fronte al pin 1**, sull'altro lato, alla stessa estremità del chip;
- il **pin 9** è sullo stesso lato del pin 1, il nono piedino.

**Regolatore AMS1117 (3 piedini più la linguetta larga).** Il piedino **centrale** (pin 2) e la
**linguetta larga** sono l'**uscita a 3,3 V**.

Col CH341A collegato al PC, controlla col tester (nero su GND, cioè pin 4 della pinza):

| Punto | Prima della modifica |
|---|---|
| CH341 pin **28** | circa **5 V** |
| CH341 pin **9** | circa **3,3 V** |
| AMS1117 piedino **centrale** | circa **3,3 V** |

Se i numeri sono diversi, **fermati e scrivimi**: forse la tua scheda è diversa.

---

## Passo 2 – La modifica (metodo "solleva il pin 28")

È il metodo più semplice, senza tagliare piste. **Scollega il CH341A dal PC.**

1. **Solleva il pin 28.** Scaldalo col saldatore e, con la punta del taglierino o un ago,
   sollevalo **delicatamente** dalla piazzola, appena un millimetro. Non piegarlo troppo:
   può spezzarsi.
2. **Isola la piazzola.** Metti un pezzettino di nastro (meglio Kapton) sotto il piedino
   sollevato, così non tocca più la sua piazzola (che porta i 5 V).
3. **Il filo.** Salda un filo sottile **sul pin 28 sollevato**, poi portalo:
   - sul **pin 9** del CH341 (salda il filo sul piedino, senza staccarlo);
   - e poi sul **piedino centrale (o sulla linguetta) dell'AMS1117**.

   In pratica pin 28, pin 9 e uscita 3,3 V ora sono **tutti collegati insieme**.
4. Controlla con la lente che non ci siano **ponti di stagno** tra piedini vicini.

---

## Passo 3 – Controllo dopo la modifica

1. **Prima di collegarlo al PC**, col tester in **continuità**:
   - pin 28 e pin 9: **bip** (collegati);
   - pin 28 e la piazzola sotto di lui (quella dei 5 V): **nessun bip**.
2. Collega il CH341A al PC e misura in **volt** (nero sul pin 4 della pinza):

| Punto | Dopo la modifica |
|---|---|
| CH341 pin **28** | circa **3,3 V** |
| CH341 pin **9** | circa **3,3 V** |
| pinza, **pin 1** (filo rosso) | circa **3,3 V** (prima era 5 V) |

Se è tutto a 3,3 V, la modifica è riuscita. Se leggi ancora 5 V, o se il PC non riconosce più
il programmatore, scollegalo e scrivimi.

---

## Recupero dell'unità aria (lo facciamo insieme)

Non farlo da solo: lo facciamo insieme passo passo. Per sapere cosa succederà:

1. **Unità aria senza corrente** e senza cavo di rete: la alimenta il CH341A tramite la pinza.
2. **Foto della scritta** sul chip della flash (8 piedini): controllo modello e tensione. Se
   fosse un chip da **1,8 V** si usa l'adattatore 1,8 V del kit, altrimenti **no**.
   (RunCam WiFiLink 2 provata: Winbond `25Q128JVSQ`, 16 MB, **3,3 V**: niente adattatore.)
3. Si aggancia la **pinza** al chip, con il **filo rosso sul piedino del puntino** (pin 1).
4. **Lettura**: salviamo tutta la memoria com'è adesso (due volte, per controllare che le due
   copie siano uguali).
5. **Scrittura** della copia completa più recente dell'unità quando funzionava (16 MB esatti).
   L'installer ne salva una prima di scrivere, divisa per partizioni, in
   `Documenti\Ichnusa FPV`. Poi rilettura per controllo.
6. Si stacca la pinza, si dà corrente all'unità aria: deve tornare in rete come prima.

Se la lettura non riesce perché la pinza accende anche il processore dell'unità aria, OpenIPC
consiglia di isolare il contatto VCC (pin 8) della pinza e alimentare la memoria in un altro
modo: in quel caso ti spiego io come fare.

---

Fonti: [OpenIPC – CH341A voltage fix](https://github.com/OpenIPC/wiki/blob/master/en/hardware-programmer-ch341a-voltage-fix.md),
[EEVblog – CH341A power supply fix](https://www.eevblog.com/forum/repair/ch341a-serial-memory-programmer-power-supply-fix/msg1323827).
