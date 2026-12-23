# Recupero dell'unità aria: seriale e CH341A

Due modi per recuperare un'unità aria che non si avvia più:

1. **dalla seriale**, senza toccare il chip della flash (da provare per primo);
2. con il programmatore **CH341A** e la pinza, se dalla seriale non risponde.

---

## Prima di tutto: prova dalla seriale (senza pinza)

Se il bootloader è ancora buono, l'unità aria si recupera con un **adattatore USB-seriale a
3,3 V**, senza toccare il chip della flash. È la strada più semplice: provala per prima. Così è
stata recuperata una RunCam WiFiLink 2 il 23 dicembre 2026.

Ti serve: un adattatore USB-seriale (va bene un YP-05 / FT232) con il ponticello su **3,3 V**,
tre fili sottili, il saldatore, un programma di terminale come **PuTTY**, il cavo di rete e una
**batteria ben carica**.

### S1 – Collegare la console

Sono i **3 pad tondi accanto al connettore della ventola (FAN)**. Con l'unità **spenta**:

| Pad sull'unità aria | Adattatore |
|---|---|
| in alto: **DTX** | **RXD** |
| al centro: **DRX** | **TXD** |
| in basso: **GND** | **GND** |
| – | **VCC: non collegarlo** |

⚠️ I pad **V G R T** dall'altra parte sono la seriale del flight controller: lì non si vede niente.

L'adattatore non alimenta l'unità aria: ci vuole la sua batteria. Antenne montate e una
ventola puntata sulla scheda.

### S2 – Guardare cosa dice

In PuTTY scegli **Serial**, la porta **COM** dell'adattatore (Gestione dispositivi → Porte) e
velocità **115200**. Apri la finestra e poi accendi l'unità aria.

| Cosa si vede | Cosa vuol dire |
|---|---|
| `Cannot open root device "mtdblock3"`, poi `Kernel panic` e `Rebooting in 20 seconds` | il kernel non trova il sistema: è il caso di questa guida, vai a S3 |
| `U-Boot 2015.01`, poi un errore diverso | il bootloader è buono: salva il testo e scrivimi |
| caratteri strani | velocità sbagliata, oppure GND staccato |
| niente | controlla batteria, GND e lo scambio RXD/TXD. Se resta muta, passa al CH341A |

**Perché succede.** Il kernel OpenIPC del 20 novembre 2026 non divide da solo la partizione
`firmware` in kernel e sistema; quello dell'**8 dicembre 2026** o più nuovo sì. Con il kernel
vecchio su una flash "split" i dati sono giusti, ma il sistema non viene trovato.

### S3 – Fermare il bootloader

Il bootloader non aspetta e non si ferma con Ctrl-C: vuole **INVIO**, premuto mentre parte.

1. Clicca nella finestra di PuTTY e **tieni premuto INVIO**.
2. Accendi l'unità aria. Se è già accesa e va in panic, si riavvia da sola ogni 30 secondi circa.
3. Appena compare **`OpenIPC #`** lascia il tasto. Se non compare, riprova.

(Noi abbiamo mandato INVIO di continuo con uno script; tenere premuto il tasto è la stessa
cosa fatta a mano, ma può servire più di un tentativo.)

### S4 – Avviarla una volta sola, dicendole dov'è il sistema

I comandi qui sotto cambiano solo la **memoria di lavoro**. **Non usare `saveenv`**, `sf erase`
o `sf write`: con quelli si scrive sulla flash.

```
setenv bootargs console=ttyS0,115200 panic=20 root=/dev/mtdblock3 init=/init mtdparts=NOR_FLASH:256k(boot),64k(env),2048k(kernel),8192k(rootfs),-(rootfs_data) LX_MEM=0xFFE0000 mma_heap=mma_heap_name0,miu=0,sz=0x9E9C000
printenv bootargs
```

- La prima è **una riga sola**. In PuTTY si incolla con il tasto destro.
- Confronta quello che stampa `printenv` con la riga qui sopra: incollando si può perdere
  qualche carattere. Se è diverso, ripeti.
- I valori sono quelli della **RunCam WiFiLink 2** (SSC338Q, flash da 16 MB). Per un'altra scheda
  parti dalla riga `Kernel command line:` che hai visto in S2 e cambia solo `-(firmware)` in
  `2048k(kernel),8192k(rootfs),-(rootfs_data)`.

Se è uguale:

```
run bootcmd
```

Deve arrivare a **`login:`**. Collega il cavo di rete e cerca l'unità aria nella pagina del
router: l'IP può essere nuovo.

⚠️ Vale **solo per questo avvio**: se manca la corrente si ricomincia da S3, finché non si scrive
il firmware giusto. Al primo avvio dopo un aggiornamento l'unità aria può anche **cancellare le
sue impostazioni**, chiave di abbinamento compresa.

### S5 – Password

Se le impostazioni sono state cancellate, l'unità aria non ha più nessuna password (nemmeno
`12345`) e rifiuta i comandi. Apri `http://IP-UNITA-ARIA/` nel browser, leggi la licenza di
Majestic e, se sei d'accordo, accettala e scegli la tua password.

### S6 – Scrivere il firmware giusto

Ci vuole un pacchetto Ichnusa con il kernel dell'**8 dicembre 2026 o più nuovo**. In **Git Bash**,
nella cartella del pacchetto (cambia l'IP e il nome del file):

```bash
IP=192.168.1.7
tar xzf unit-air-ssc338q-AAAAMMGG.tgz uImage.ssc338q rootfs.squashfs.ssc338q
ssh root@$IP "cat > /tmp/uImage.ssc338q" < uImage.ssc338q
ssh root@$IP "cat > /tmp/rootfs.squashfs.ssc338q" < rootfs.squashfs.ssc338q
md5sum uImage.ssc338q rootfs.squashfs.ssc338q
ssh root@$IP "cd /tmp && md5sum uImage.ssc338q rootfs.squashfs.ssc338q"
```

I codici sul PC e sull'unità aria devono essere **uguali**. Solo allora:

```bash
ssh root@$IP "sysupgrade --kernel=/tmp/uImage.ssc338q --rootfs=/tmp/rootfs.squashfs.ssc338q -z"
```

La connessione si chiude quasi subito: è normale, la scrittura continua da sola e si segue in
PuTTY. **Non togliere la corrente** finché non si riavvia e ricompare `login:`.

### S7 – Controllo finale

1. Nel registro ci deve essere `Linux version 4.9.84 ... Dec 8` (o più nuovo) e 6 partizioni.
2. **Spegni, aspetta 10 secondi e riaccendi**: deve partire da sola.
3. Rifai l'**abbinamento** con il VRX (installer, pulsante "Solo abbina").
4. Dissalda i fili a unità spenta.

Se è tutto a posto, il CH341A non serve. Il resto della guida vale quando dalla seriale non
esce niente o il bootloader è rovinato.

---

## CH341A: a cosa serve e perché va modificato

Questa parte è per il programmatore **CH341A nero/dorato** (chip `CH341B`, regolatore `AMS1117 3.3`),
quello del kit con la pinza SOIC8. Serve a recuperare l'unità aria quando non si avvia più,
riscrivendo direttamente il chip della memoria flash.

**Nota:** con una RunCam WiFiLink 2 la lettura con la pinza **non ci è riuscita** (sempre
`FF FF FF`, tensione instabile), neppure con la modifica fatta: la pinza alimenta tutta la
scheda, non solo la memoria.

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

Fonti: [OpenIPC – RunCam WiFiLink 2](https://docs.openipc.org/hardware/runcam/vtx/runcam-wifilink-v2/),
[OpenIPC – CH341A voltage fix](https://github.com/OpenIPC/wiki/blob/master/en/hardware-programmer-ch341a-voltage-fix.md),
[EEVblog – CH341A power supply fix](https://www.eevblog.com/forum/repair/ch341a-serial-memory-programmer-power-supply-fix/msg1323827).
