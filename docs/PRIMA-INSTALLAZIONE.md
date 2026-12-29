# Ichnusa FPV – Prima installazione (guida semplice)

🇬🇧 English: [FIRST-INSTALLATION.md](FIRST-INSTALLATION.md)

Questa guida è per chi installa Ichnusa FPV **per la prima volta** e non ha esperienza con
Linux o con i comandi. Usa i file già pronti: niente da compilare.

| Passo | Cosa si fa |
|---|---|
| 1 | controllare i file scaricati |
| 2 – 3 | **VRX:** scrivere l'immagine, primo avvio e password |
| 4 | **unità aria:** firmware e abbinamento al VRX, con **Ichnusa Installer VTX** |
| 5 | collegare il flight controller |
| 6 | controllo finale |

- **Tempo:** circa un'ora, quasi tutta attesa.
- **Come leggerla:** fai i passi **nell'ordine**, uno alla volta. Ogni passo dice cosa devi
  vedere alla fine: se non lo vedi, **fermati** e chiedi aiuto prima di andare avanti.
- **Più dettagli:** la guida completa è [INSTALLAZIONE.md](INSTALLAZIONE.md).

> **Nota.** Con Ichnusa Installer VTX (passo 4) la **scrittura del firmware** non è ancora stata
> provata da zero su un'unità nuova; l'abbinamento sì. Tutto il resto è quello usato sul nostro
> impianto.

---

## Cosa ti serve

**Hardware**

- [ ] **Unità aria** RunCam WiFiLink 2, con la sua **antenna** e una **microSD** (per le
      registrazioni)
- [ ] **VRX** Radxa ZERO 3 con due radio, schermo o occhiali **HDMI**, joystick
- [ ] **PC** con Windows 10 o 11
- [ ] **Router** di casa (quello di Internet va benissimo)
- [ ] un **cavo di rete** (Ethernet) per l'unità aria
- [ ] un **adattatore USB–Ethernet** per il VRX, più un secondo cavo di rete
- [ ] un **cavo USB-C per dati** (non solo ricarica) tra PC e VRX

**Programmi da scaricare sul PC**

| Programma | Da dove | A cosa serve |
|---|---|---|
| **RKDevTool** e **DriverAssitant** | sito Radxa / Rockchip | scrivere l'immagine nel VRX |
| loader `rk356x_spl_loader_ddr1056_v1.10.111.bin` | insieme a RKDevTool (lo stesso usato per Ruby) | serve a RKDevTool |
| **7-Zip** | https://www.7-zip.org | aprire il file `.xz` |
| **Git per Windows** | https://git-scm.com | porta con sé **Git Bash**, la finestra dove si incollano i pochi comandi dei passi 1 e 3 |

**File di Ichnusa** (dalla pagina delle **release** su GitHub)

- [ ] `ichnusa-vrx-X.Y.Z.img.xz` e `ichnusa-vrx-X.Y.Z.img.xz.sha256` (il VRX; `X.Y.Z` è la
      versione, per esempio `ichnusa-vrx-1.6.0.img.xz`: prendi la più recente)
- [ ] `unit-air-ssc338q-AAAAMMGG.tgz` (il firmware dell'unità aria; `AAAAMMGG` è la data)
- [ ] `Ichnusa-Installer-VTX-X.Y.Z.exe` (il programma che installa l'unità aria; su Linux
      `ichnusa-installer-vtx-X.Y.Z-linux.sh`)

Metti tutti i file di Ichnusa in **una sola cartella**, per esempio `Desktop\ichnusa`.

> **Prima di tutto, due regole.**
> 1. **Mai accendere l'unità aria senza antenna:** la radio si può rovinare.
> 2. **Legge:** in Italia e in UE, sui 5,8 GHz si può trasmettere al massimo **25 mW**. Ichnusa
>    parte a 25 mW; il menu permette di più ma lo segnala con `!`. La responsabilità è di chi vola.

### Come si usa Git Bash (ti serve ai passi 1 e 3)

1. Apri la cartella con i file di Ichnusa, clic destro in uno spazio vuoto →
   **Mostra altre opzioni** → **Open Git Bash here**.
2. Per incollare un comando: **clic destro → Paste** (oppure `Maiusc + Ins`), poi **Invio**.
3. Quando chiede una **password**, scrivila e premi Invio: mentre scrivi **non compare nulla**,
   è normale.
4. La prima volta che ti colleghi a un apparecchio chiede
   `Are you sure you want to continue connecting (yes/no)?`: scrivi `yes` e Invio.

### Come trovare l'indirizzo IP (ti serve al passo 3)

Ogni apparecchio collegato al router ha un indirizzo, tipo `192.168.1.25`. Lo trovi nella
pagina del router (di solito `http://192.168.1.1`), alla voce **Dispositivi collegati** (o
"DHCP", "Rete locale"). Nei comandi qui sotto:

- `IP_VRX` = indirizzo del VRX (il nome di solito contiene `radxa` o `ruby`).

Sostituiscilo con i numeri veri, **senza** lasciare spazi. Al passo 4 l'installer trova da solo
gli indirizzi di VRX e unità aria.

---

## Passo 1 – Controllare i file scaricati

Nella cartella dei file apri Git Bash e incolla (al posto di `X.Y.Z` la versione che hai
scaricato, per esempio `1.6.0`):

```bash
sha256sum -c ichnusa-vrx-X.Y.Z.img.xz.sha256
```

✅ **Devi vedere:** `ichnusa-vrx-X.Y.Z.img.xz: OK`.
❌ Se dice `FAILED`, il file è rovinato: scaricalo di nuovo.

Poi, con **7-Zip**, estrai `ichnusa-vrx-X.Y.Z.img.xz` (clic destro → 7-Zip → Estrai qui).
Ottieni `ichnusa-vrx-X.Y.Z.img` (circa 8 GB).

---

## Passo 2 – VRX: scrivere l'immagine

> Tutto quello che c'è nel VRX viene cancellato (anche Ruby, se c'era).

1. Installa il driver: apri **DriverAssitant** → `DriverInstall.exe` → **Install Driver**.
2. Con il **VRX spento**, tieni premuto il tasto **maskrom** del Radxa ZERO 3 e, sempre
   tenendolo premuto, collega il cavo USB-C al PC. Poi rilascia.
3. Apri **RKDevTool**. In basso deve dire **Found One MASKROM Device**.
4. Scheda **Download Image**: lascia solo due righe spuntate e compilale così (per scegliere il
   file fai clic nella colonna **Path**):

   | # | Storage | Address | Name | Path |
   |---|---|---|---|---|
   | 1 | | `0x00000000` | Loader | `rk356x_spl_loader_ddr1056_v1.10.111.bin` |
   | 2 | EMMC | `0x00000000` | | `ichnusa-vrx-X.Y.Z.img` |

5. Spunta **Write by Address**. ⚠️ Senza questa spunta RKDevTool si chiude da solo, senza dire
   niente.
6. Premi **Run** e aspetta (alcuni minuti).

✅ **Devi vedere:** a destra `Download image OK`. Stacca il cavo USB-C dal PC.

---

## Passo 3 – VRX: primo avvio e password

1. Collega lo schermo (o gli occhiali) all'**HDMI** del VRX, l'**adattatore USB–Ethernet** con il
   cavo verso il router, poi l'**alimentazione**.

   > **Come alimentare il VRX.** Per il RunCam WiFiLink-RX usa lo **spinotto tondo** (5,5 × 2,1 mm):
   > **9–30 V**, cioè una LiPo da **3S a 6S**, con il cavo XT60 in dotazione. La porta USB-C serve
   > per i dati: **non alimentarlo da un caricatore USB**. Se il tuo VRX è un altro modello,
   > segui le sue istruzioni: una tensione sbagliata lo rovina.

2. Il primo avvio dura **un minuto in più** del solito: il VRX si sistema da solo e crea la sua
   **chiave di collegamento** (serve al passo 4).

✅ **Devi vedere:** il **logo Ichnusa** e poi lo schermo dell'OSD (senza video: l'unità aria non
c'è ancora).

3. Cambia la password del VRX. Trova `IP_VRX` nel router, poi in Git Bash:

   ```bash
   ssh radxa@IP_VRX
   ```

   Ti chiede la password di fabbrica dell'immagine (per le immagini Radxa di solito è `radxa`).
   Quando sei dentro, scrivi:

   ```bash
   passwd
   ```

   Ti chiede la password attuale, poi due volte quella nuova. **Segnatela.** Poi scrivi `exit`.

---

## Passo 4 – Unità aria: firmware e abbinamento (Ichnusa Installer VTX)

**Ichnusa Installer VTX** fa tutto da solo: installa il firmware nell'unità aria e le dà la
**stessa chiave** del VRX, così si parlano. Tu scrivi solo le password, accetti la licenza
dell'unità aria e confermi: **non devi creare né copiare nessuna chiave**.

1. Avvita l'**antenna** all'unità aria. Collega il **cavo di rete** verso il router, poi
   l'alimentazione (dalla batteria del drone o da un alimentatore). Il **VRX** resta acceso e
   collegato al router, come al passo 3.
2. Aspetta un minuto, poi apri **`Ichnusa-Installer-VTX-X.Y.Z.exe`** (meglio se è nella stessa
   cartella del firmware).
   Se Windows dice **"PC protetto da Windows"**: **Ulteriori informazioni → Esegui comunque**
   (il programma non è firmato).
3. In alto a destra puoi scegliere la lingua: **Italiano / English**.
4. Controlla la finestra:
   - **1. Firmware:** deve esserci il file `unit-air-ssc338q-AAAAMMGG.tgz`; se è vuoto,
     **Sfoglia...** e sceglilo;
   - **2. Unità aria e VRX:** gli indirizzi li trova da solo. Se uno manca, scrivilo tu,
     preso dalla pagina del router.
5. Premi **3. INSTALLA E ABBINA** e segui i messaggi:
   - si apre una **finestra nera**: scrivi la password del **VRX** (quella del passo 3) e Invio.
     Mentre scrivi non compare nulla: è normale;
   - poi tocca all'**unità aria**. Se è nuova si apre la sua pagina di configurazione (vedi
     sotto); altrimenti un'altra finestra nera chiede la sua password. È quella che hai scelto
     tu; con un OpenIPC vecchio, mai configurato, può essere `12345`;
   - l'installer controlla che l'unità sia quella giusta e **salva una copia della sua
     memoria** in **Documenti\Ichnusa FPV** (serve solo se un giorno qualcosa va storto);
   - ti chiede **conferma** prima di scrivere il firmware: rispondi **Sì**.
     ⚠️ Da qui, per alcuni minuti, **non staccare la corrente** dell'unità aria;
   - dopo il riavvio l'unità aria è azzerata e va **configurata una volta**: premi OK e si apre
     la sua pagina nel browser. Leggi la licenza di Majestic (il programma del video: gratis per
     uso personale e non commerciale) e, se sei d'accordo, accettala. Poi **scegli la tua
     password** e **segnatela**;
   - torna all'installer: se ne accorge da solo e apre una finestra nera. Scrivi la password che
     hai appena scelto;
   - alla fine copia la chiave del VRX e aspetta che si colleghino.

✅ **Devi vedere:** nella finestra **FATTO** e, negli occhiali, il **video della camera** con
l'OSD sopra.
❌ **Se si ferma:** il messaggio dice perché e non è stato scritto niente di sbagliato. Il
pulsante **Copie e registro** apre la cartella con il registro (`installer-vtx.log`): mandalo
a chi ti aiuta.

> **Unità aria già installata**, o video sparito dopo un cambio di VRX: apri l'installer e
> premi **Solo abbina** (copia solo la chiave, in un minuto).
>
> **Su Linux:** `bash ichnusa-installer-vtx-X.Y.Z-linux.sh` fa gli stessi passi nel terminale.
>
> **A mano**, senza installer (Companion o SSH): [guida completa](INSTALLAZIONE.md#3-unità-aria).
>
> La copia della memoria in Documenti\Ichnusa FPV contiene anche le tue chiavi: tienila per
> te, **non darla a nessuno** né metterla su Internet.

> ⚠️ **Non accettare gli aggiornamenti proposti da OpenIPC** (pagina web dell'unità aria,
> Companion o `sysupgrade` senza file): mettono il firmware ufficiale al posto di quello Ichnusa.
> Si perdono il controllo di potenza e PIT dal menu e la gestione dei file sulla SD, può sparire
> la telemetria nell'OSD, e una versione non provata può anche non riavviarsi. L'unità aria si
> aggiorna solo con un nuovo `unit-air-ssc338q-AAAAMMGG.tgz` di Ichnusa e l'installer. Se
> l'aggiornamento è già partito, **non staccare la corrente**: alla fine rimetti il firmware
> Ichnusa con **INSTALLA E ABBINA**.

Da qui in poi il cavo di rete non serve più: unità aria e VRX si parlano via radio.

> **Cambiare la chiave più avanti, senza PC:** quando unità aria e VRX si vedono già, dal menu
> degli occhiali **SISTEMA → ABBINA UNITÀ ARIA** (drone disarmato, INVIO due volte) crea una
> chiave nuova e la mette su tutti e due. Dopo circa 15 secondi compare **FATTO**. Se qualcosa
> va storto (**NON RIUSCITO**), entro un minuto tornano da soli alla chiave di prima.

---

## Passo 5 – Collegare il flight controller

Per vedere batteria, GPS e modo di volo, l'unità aria deve leggere il flight controller (FC).

1. **Cavi:** collega una porta seriale (UART) libera dell'FC alla seriale dell'unità aria:
   **TX dell'FC → RX dell'unità**, **RX dell'FC → TX dell'unità**, e **GND** in comune. I pin
   dell'unità aria sono nel manuale RunCam.
2. **Impostazioni dell'FC** sulla porta usata, velocità **115200**:

   | FC | Dove | Cosa |
   |---|---|---|
   | **INAV** o **Betaflight** | Configurator → **Porte** | attiva **MSP** su quella UART |
   | **ArduCopter** | Mission Planner → **Parametri** | `SERIALn_PROTOCOL = 2` (MAVLink 2) e `SERIALn_BAUD = 115` |

✅ **Devi vedere:** nell'OSD la tensione della batteria, il numero di satelliti e il modo di
volo.

---

## Passo 6 – Controllo finale (senza eliche!)

Con le **eliche tolte**, accendi drone e VRX e controlla negli occhiali:

- [ ] video fluido con l'OSD sopra;
- [ ] a drone disarmato, nel riquadro delle statistiche: **PIT – POTENZA MINIMA** (la radio è
      al minimo finché sei a terra);
- [ ] batteria, satelliti e modo di volo;
- [ ] **MCS … ADATTIVO** che cambia da solo dopo qualche secondo;
- [ ] **INVIO** (centro del joystick) apre il menu, **REC** torna indietro;
- [ ] nel menu **UNITA ARIA → COLLEGAMENTO → POTENZA** c'è **25 mW** (il limite di legge);
- [ ] armando il drone: la potenza torna quella di volo e, se l'hai impostato, parte la
      registrazione (**REC**).

**Come sistemare il VRX prima di volare** (per ricevere meglio, senza alzare la potenza):

- **cavo HDMI lontano dalle antenne:** fallo scendere verso il basso e fermalo con una
  fascetta. Vicino alle antenne disturba la ricezione. Tieni lontano anche il cavo di corrente;
- **faccia larga del VRX verso la zona di volo**, non il fianco: le antenne corte a cappuccio
  sentono poco dalla parte della punta;
- VRX in alto, per esempio su un cavalletto, con la vista libera;
- schermo **collegato e acceso**: senza schermo il VRX non registra e il menu non funziona.

Fatto: buon volo! 🎉

---

## Se qualcosa non va

| Cosa succede | Cosa fare |
|---|---|
| Non trovo l'IP nel router | aspetta un minuto e aggiorna la pagina; controlla il cavo di rete e che l'apparecchio sia acceso |
| RKDevTool non trova il VRX | rifai il passo 2.2 tenendo premuto **maskrom** mentre colleghi il cavo; prova un altro cavo USB-C (deve essere per dati) |
| RKDevTool si chiude da solo | manca la spunta **Write by Address** (passo 2.5) |
| L'installer non trova unità aria o VRX | controlla che siano accesi e collegati al router; scrivi l'indirizzo preso dalla pagina del router |
| La finestra nera richiede la password o si chiude | password sbagliata: l'installer chiede se riprovare. Scrivi piano, ricordando che non compare nulla |
| Nessun video dopo il passo 4 | controlla le antenne; apri l'installer e premi **Solo abbina**; riavvia VRX e unità aria |
| In volo il segnale cala presto | sistema il VRX come al passo 6: cavo HDMI lontano dalle antenne e faccia larga verso il drone; controlla che le antenne siano ben avvitate (ad apparecchi spenti) |
| Il video sparisce dopo un po' sul banco | l'unità aria scalda troppo senza aria: l'OSD dice **UNITA ARIA CALDA**. Spegnila qualche minuto e tienila ventilata |
| Video ma niente batteria/GPS | controlla i cavi TX/RX (incrociati) e MSP o MAVLink a 115200 (passo 5) |
| `Permission denied` in Git Bash | password sbagliata: riprova piano, ricordando che mentre scrivi non compare nulla |

Per tutto il resto: [guida completa](INSTALLAZIONE.md), punto 7 "Problemi comuni".
