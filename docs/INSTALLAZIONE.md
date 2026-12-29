# Ichnusa FPV – Manuale di installazione

🇬🇧 English: [INSTALLATION.md](INSTALLATION.md)

> **Prima volta e poca esperienza?** C'è una guida semplice, passo per passo, con i file già
> pronti: [PRIMA-INSTALLAZIONE.md](PRIMA-INSTALLAZIONE.md).

Questo manuale spiega come installare Ichnusa FPV su un'unità aria e un VRX nuovi.
I passaggi sono quelli eseguiti sull'impianto di sviluppo (dicembre 2026). Una
installazione completa da zero su hardware diverso non è ancora stata ripetuta:
se un passaggio non va come descritto, fermarsi e controllare prima di proseguire.

## Indice

1. [Cosa serve](#1-cosa-serve)
2. [Come è fatto il sistema](#2-come-è-fatto-il-sistema)
3. [Unità aria](#3-unità-aria)
4. [VRX](#4-vrx)
5. [PC: video OSD per il montaggio](#5-pc-video-osd-per-il-montaggio)
6. [Controllo finale](#6-controllo-finale)
7. [Problemi comuni](#7-problemi-comuni)
8. [Tornare indietro](#8-tornare-indietro)

---

## 1. Cosa serve

| Parte | Modello provato | Note |
|---|---|---|
| Unità aria | RunCam WiFiLink 2 (SigmaStar SSC338Q, sensore IMX415, radio RTL8812EU) | microSD per le registrazioni (provata da 32 GB) |
| VRX | Radxa ZERO 3 (RK3566, 1 GB RAM, eMMC) con Debian 11 | due radio RTL8812EU USB, uscita HDMI, joystick a 5 vie + tasto REC |
| Flight controller | INAV, Betaflight o ArduCopter | collegato alla seriale dell'unità aria (ttyS2, 115200) |
| PC | Windows 10/11 | serve solo per installare e per il montaggio |

Serve anche:
- una **rete di casa** (router) a cui collegare con il cavo Ethernet l'unità aria e il VRX
  durante l'installazione;
- sul PC **Git per Windows** (https://git-scm.com), che porta con sé **Git Bash**: tutti i
  comandi di questo manuale si danno da Git Bash, nella cartella del progetto. Non usare
  PowerShell per copiare file verso l'unità aria: cambia i byte dei file binari e gli accenti;
- una **chiave SSH** sul PC (`ssh-keygen -t ed25519` in Git Bash, se non c'è già).

> **Attenzione – legge.** I canali 149–165 (5,7 GHz) in Italia e nell'Unione Europea sono
> liberi solo fino a **25 mW EIRP**. Il menu permette fino a 500 mW e lo segnala con un `!`
> accanto al valore: la responsabilità della potenza scelta è di chi vola.

> **Attenzione – alimentazione del VRX.** Il RunCam WiFiLink-RX si alimenta dallo spinotto tondo
> (5,5 × 2,1 mm) con **9–30 V**, cioè una LiPo da 3S a 6S. La USB-C serve per i dati: non
> alimentarlo da un caricatore USB. Altri modelli di VRX possono volere un'altra tensione:
> seguire le loro istruzioni.

> **Attenzione – firmware.** Cambiare il firmware dell'unità aria può renderla inutilizzabile
> se qualcosa va storto (corrente che manca, file sbagliato). Fare **sempre** la copia della
> flash (punto 3.1) prima di cominciare.

---

## 2. Come è fatto il sistema

```
 UNITÀ ARIA (OpenIPC wfb-ng)                          VRX (Radxa ZERO 3)
 ─────────────────────────────                        ──────────────────────────────────
 camera ─► majestic ─► wfb-ng ════ radio 5,8 GHz ════► wfb-ng ─► PixelPilot + Ichnusa ─► HDMI
 FC ─► mavfwd ───────► wfb-ng ════                  ══► telemetria ─┘    (video + OSD + menu)
 alink_drone ◄═══════════════════ qualità segnale ═══ alink_gs
 ichnusa-cmd ◄═══════════════════ impostazioni menu ═ Ichnusa  (tunnel 10.5.0.1 ↔ 10.5.0.10)
 ichnusa-txpower ════════════════ potenza reale ═══►  Ichnusa
 ichnusa-files ◄═════════════════ elenco/cancella video SD ═ Ichnusa (GESTIONE MULTIMEDIA)
```

- **Unità aria:** firmware OpenIPC wfb-ng originale. Ichnusa aggiunge solo quattro piccoli script
  (`air/`) che applicano le impostazioni del menu, mandano la potenza reale ed elencano o
  cancellano i video della SD.
- **VRX:** wfb-ng (ricevitore), alink_gs (parte di terra del link adattivo) e PixelPilot
  (decodifica il video). L'interfaccia Ichnusa è compilata **dentro** PixelPilot.
- **PC:** il programma `ichnusa-osd-render` trasforma i file OSD salvati dal VRX in un video
  trasparente da mettere sopra le registrazioni.

---

## 3. Unità aria

Collegare l'unità aria alla rete di casa con il cavo Ethernet e trovare il suo indirizzo IP
nella pagina del router. Negli esempi è `192.168.1.7`: sostituirlo con il proprio.

> **Strada più semplice: Ichnusa Installer VTX** (`Ichnusa-Installer-VTX-X.Y.Z.exe` nelle
> release; su Linux `ichnusa-installer-vtx-X.Y.Z-linux.sh`). Fa da solo, in quest'ordine, quello
> che segue in questo punto: trova unità aria e VRX in rete, controlla che sia una SSC338Q,
> salva la copia della flash (3.1) in Documenti\Ichnusa FPV, carica `unit-air-ssc338q-AAAAMMGG.tgz`
> con controllo MD5 e lo scrive (caso 1 o caso 2 qui sotto, correzione del bootloader compresa),
> ritrova l'unità dopo il riavvio, apre la sua pagina di prima configurazione (licenza e
> password le sceglie chi la usa) e copia la chiave del VRX (3.3).
> **Solo abbina** fa solo l'ultimo passo. Entra con una chiave SSH sua
> (`%LOCALAPPDATA%\Ichnusa FPV\installer-vtx`): le password si scrivono una volta sola.
> Uso passo per passo: [PRIMA-INSTALLAZIONE.md](PRIMA-INSTALLAZIONE.md), passo 4. Si crea con
> `tools\crea-installer-vtx.cmd [firmware.tgz]` (con il firmware, lo mette dentro l'exe).
> *Abbinamento provato; scrittura del firmware non ancora provata con l'installer.*

> ⚠️ **Non accettare gli aggiornamenti proposti da OpenIPC** (pagina web dell'unità aria,
> Companion o `sysupgrade` senza file): mettono il firmware ufficiale al posto di quello Ichnusa.
> Si perdono il controllo di potenza e PIT dal menu e la gestione dei file sulla SD, può sparire
> la telemetria nell'OSD, e una versione non provata può anche non riavviarsi. L'unità aria si
> aggiorna solo con un nuovo `unit-air-ssc338q-AAAAMMGG.tgz` di Ichnusa e l'installer. Se
> l'aggiornamento è già partito, **non staccare la corrente**: alla fine rimetti il firmware
> Ichnusa con **INSTALLA E ABBINA**.

> **Strada veloce:** il firmware dell'unità aria già pronto, `unit-air-ssc338q-AAAAMMGG.tgz`
> (nella pagina delle release su GitHub), contiene il firmware OpenIPC wfb-ng di serie per la
> RunCam WiFiLink **più** gli script Ichnusa e la telemetria già impostata: sostituisce i punti
> 3.2, 3.4, 3.5 e 3.6. Restano da fare la copia della flash (3.1, prima di tutto) e la chiave di
> collegamento (3.3).
>
> **Come si installa dipende da cosa c'è già sull'unità aria.** Per saperlo:
> `ssh root@192.168.1.7 "cat /proc/mtd"` (con il firmware RunCam o Ruby, oppure dalla scheda
> dei comandi di Companion).
>
> **Caso 1: nell'elenco NON c'è una partizione `"firmware"`** (unità nuova, firmware RunCam o
> Ruby). Si installa con **OpenIPC Companion**: scheda Firmware, file locale
> `unit-air-ssc338q-AAAAMMGG.tgz`. Companion usa i due file che ci sono dentro, kernel e rootfs.
> Oppure a mano come al punto 3.2, con i file di questo pacchetto. *Non ancora provato con
> questo pacchetto; è la stessa strada del punto 3.2, provata dal firmware Ruby.*
>
> **Caso 2: nell'elenco c'è `"firmware"`** (OpenIPC recente già installato, disposizione della
> flash "split"). **Companion non funziona:** si ferma al 40% senza scrivere nulla, anche con il
> firmware ufficiale di OpenIPC. Queste unità si aggiornano solo con il file `firmware.bin` che
> sta nel pacchetto, e Companion non sa mandarlo. Si fa da SSH, in due passi.
>
> 1. **Una volta sola**, correggere il bootloader. La RunCam vi scrive la misura del rootfs
>    come variabile (`${rootmtd}`) e il programma di aggiornamento di OpenIPC non la capisce.
>    Si scrive il numero al posto della variabile (stesso valore):
>
>    ```bash
>    ssh root@192.168.1.7 'fw_printenv rootmtd; fw_setenv bootargs "$(fw_printenv -n bootargs | sed "s/\${rootmtd}(rootfs)/8192k(rootfs)/")"; fw_printenv bootargs'
>    ```
>
>    `rootmtd` deve valere `8192k` e nella riga finale deve comparire `8192k(rootfs)` (o già
>    `-(firmware)`, se la correzione era stata fatta). Se `bootargs` non contiene `${rootmtd}`
>    il comando non cambia nulla.
>
> 2. **Ogni volta**, caricare il pacchetto e aggiornare:
>
>    ```bash
>    ssh root@192.168.1.7 "cat > /tmp/fw.tgz" < unit-air-ssc338q-AAAAMMGG.tgz
>    ssh root@192.168.1.7 "sysupgrade --archive=/tmp/fw.tgz --force_ver -n -z"
>    ```
>
>    `sysupgrade` prende da solo `firmware.bin` e, la prima volta, porta il bootloader alla
>    disposizione split. Scrive dalla RAM: la connessione SSH si chiude e l'avanzamento si segue
>    su `http://192.168.1.7/`. Alla fine l'unità si riavvia da sola. Vale anche per gli
>    aggiornamenti futuri, compreso il firmware ufficiale di OpenIPC.
>
> **In tutti e due i casi** le impostazioni vecchie dell'unità aria vengono cancellate. Dopo il
> riavvio:
> - SSH avvisa "host key changed": l'unità ha chiavi nuove. Togliere la vecchia riga con
>   `ssh-keygen -R 192.168.1.7`, solo se si è sicuri che sia la propria unità appena aggiornata;
> - al primo accesso con `ssh root@192.168.1.7` si sceglie la password di root;
> - chiave SSH del PC, come alla fine del punto 3.2;
> - chiave di collegamento dal VRX (3.3): fino ad allora niente video, perché l'unità ha la
>   chiave **di serie** di OpenIPC.
>
> Al primo avvio OpenIPC imposta da solo video, radio e link adattivo.
>
> Il file si crea con `air/crea-firmware.sh` (Linux o WSL, con squashfs-tools e fakeroot)
> partendo da un firmware con **kernel dell'8/12/2026 o più nuovo**, per esempio il precedente
> `unit-air-ssc338q-20261211.tgz`: aggiunge solo i file Ichnusa, niente chiavi né password.
> ⚠️ Con il kernel di `ssc338q_wfbng_runcam-wifilink-nor.tgz` del 20/11/2026 un'unità con la
> flash "split" (caso 2) non riparte: lo script e l'installer lo rifiutano.

### 3.1 Copia della flash (prima di tutto)

La flash è da 16 MB. Copiarla tutta sul PC, una partizione alla volta (Git Bash):

```bash
mkdir -p ~/Desktop/backup-unita-aria && cd ~/Desktop/backup-unita-aria
ssh root@192.168.1.7 "cat /proc/mtd" > mtd.txt
for n in 0 1 2 3 4; do ssh root@192.168.1.7 "cat /dev/mtdblock$n" > mtd$n.bin; done
ls -l
```

Le dimensioni dei file `mtd0.bin` ... `mtd4.bin` devono essere quelle scritte in `mtd.txt`
(in esadecimale). Conservare questa copia: serve se il firmware nuovo non parte. In quel
caso vedere [Recupero dell'unità aria](CH341A-MODIFICA.md): prima dalla seriale, poi con un
programmatore **CH341A**.

### 3.2 Firmware OpenIPC wfb-ng

Il firmware provato è `ssc338q_wfbng_runcam-wifilink-nor.tgz` (OpenIPC 2.6.12.08,
dicembre 2026), dal sito di OpenIPC. Il bootloader **non** viene toccato.

Copiare il file sull'unità aria (busybox non ha `sftp`: si copia con `cat`) e aggiornare:

```bash
ssh root@192.168.1.7 "cat > /tmp/fw.tgz" < ssc338q_wfbng_runcam-wifilink-nor.tgz
ssh root@192.168.1.7 "cd /tmp && tar xzf fw.tgz && ls"
```

Devono comparire `uImage.ssc338q` e `rootfs.squashfs.ssc338q` (con i loro `.md5sum`). Poi:

```bash
ssh root@192.168.1.7 "cd /tmp && sysupgrade --kernel=/tmp/uImage.ssc338q --rootfs=/tmp/rootfs.squashfs.ssc338q -n -z"
```

`-n` cancella le impostazioni vecchie, `-z` non aggiorna `sysupgrade` stesso. Non togliere
la corrente durante l'aggiornamento.

Dopo il riavvio l'unità aria può avere un **IP nuovo** (cambia l'indirizzo MAC): ritrovarlo nel
router. Al primo accesso con `ssh root@IP` chiede di scegliere la password di root.

Per entrare senza password, copiare la chiave del PC:

```bash
ssh root@192.168.1.7 "mkdir -p /root/.ssh && cat >> /root/.ssh/authorized_keys && cp /root/.ssh/authorized_keys /etc/dropbear/authorized_keys" < ~/.ssh/id_ed25519.pub
```

### 3.3 Chiave di collegamento

Unità aria e VRX devono avere la **stessa coppia di chiavi** wfb-ng. Si crea sul VRX
(punto 4.3); poi la `drone.key` va sull'unità aria:

```bash
ssh root@192.168.1.7 "cp /etc/drone.key /etc/drone.key.predefinita"
ssh radxa@192.168.1.18 "sudo cat /etc/drone.key" | ssh root@192.168.1.7 "cat > /etc/drone.key"
```

### 3.4 Telemetria del flight controller

Per leggere batteria, GPS, assetto e modi di volo (INAV/Betaflight con MSP, ArduCopter con
MAVLink) il router della telemetria deve passare i byte così come sono, nei due sensi:

```bash
ssh root@192.168.1.7 "cp /etc/wfb.yaml /etc/wfb.yaml.prima-di-ichnusa && cp /usr/bin/wifibroadcast /root/wifibroadcast.prima-di-ichnusa"
ssh root@192.168.1.7 "wifibroadcast cli -s .telemetry.router mavfwd"
ssh root@192.168.1.7 "sed -i 's/ -a 15 -t / -a 0 -t /' /usr/bin/wifibroadcast && grep -n 'mavfwd -b' /usr/bin/wifibroadcast"
```

L'ultima riga deve mostrare `-a 0`. La seriale del FC è `ttyS2` a 115200: nel flight
controller abilitare **MSP** (INAV/Betaflight) o **MAVLink** (ArduCopter) su quella UART.

### 3.5 Script Ichnusa

Dalla cartella del progetto sul PC:

```bash
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-cmd && chmod 755 /usr/bin/ichnusa-cmd" < air/ichnusa-cmd
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-txpower && chmod 755 /usr/bin/ichnusa-txpower" < air/ichnusa-txpower
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-files && chmod 755 /usr/bin/ichnusa-files" < air/ichnusa-files
ssh root@192.168.1.7 "cat > /etc/init.d/S99ichnusa-txpower && chmod 755 /etc/init.d/S99ichnusa-txpower" < air/S99ichnusa-txpower
```

> I file devono avere la fine riga Unix (LF). Il repository li tiene così (`.gitattributes`);
> se uno script dà errori tipo `not found` o caratteri `^M`, la fine riga è sbagliata.

Controllo e avvio:

```bash
ssh root@192.168.1.7 "sh -n /usr/bin/ichnusa-cmd && /etc/init.d/S99ichnusa-txpower start && ps | grep 'nc -ll'"
```

Devono comparire tre righe: `nc -ll -p 5610`, `nc -ll -p 5611` e `nc -ll -p 5612`. Lo script all'avvio mette
anche `allow_set_power=0` in `/etc/alink.conf`: la potenza la decidono il menu e la modalità PIT,
non il link adattivo.

### 3.6 Link adattivo (parte aria)

Il firmware wfb-ng di OpenIPC ha già `alink_drone`. Deve partire all'accensione:

```bash
ssh root@192.168.1.7 'grep -q "^alink_drone" /etc/rc.local || sed -i -e "\$i alink_drone &" /etc/rc.local; cat /etc/rc.local'
```

La riga `alink_drone &` deve stare prima di `exit 0` (se il file ha `exit 0`).

Da qui in poi lo accende e lo spegne la voce LINK ADATTIVO del menu.

---

## 4. VRX

Il VRX provato è un Radxa ZERO 3 con **Debian 11** (partendo dall'immagine di Ruby FPV;
all'avvio parte solo Ichnusa, punto 4.7). Utente `radxa`, con `sudo` senza password.
Negli esempi il VRX è `192.168.1.18`.

> **Via rapida:** invece dei punti 4.1–4.7 si può scrivere sul VRX l'immagine pronta con
> RKDevTool: vedi [IMMAGINE-VRX.md](IMMAGINE-VRX.md). Poi restano solo chiavi e password, come al
> punto 3 di quella guida.

> **Compilare sempre con un solo processo (`-j1`).** Con 1 GB di RAM, `-j4` blocca il VRX e
> serve togliere la corrente.

### 4.1 Sistema di base

Debian 11 non è più supportato: i pacchetti si scaricano dall'archivio. Il file
`/etc/apt/sources.list` deve contenere solo:

```
deb http://archive.debian.org/debian bullseye main contrib non-free
deb http://archive.debian.org/debian-security bullseye-security main contrib non-free
```

Le liste `bullseye-updates` e `bullseye-backports` in `/etc/apt/sources.list.d/` non esistono
più nell'archivio: rinominarle (per esempio aggiungendo `.disattivato`). Poi:

```
sudo apt update
```

Il VRX non ha la batteria per l'orologio: senza l'ora giusta i download HTTPS falliscono.

```
sudo timedatectl set-ntp true
```

### 4.2 wfb-ng (ricevitore)

Provata la versione 26.11 (`https://github.com/svpcom/wfb-ng`), installata come pacchetto:

```
sudo apt install python3-all libpcap-dev libsodium-dev libevent-dev python3-pip python3-pyroute2 \
     python3-twisted python3-serial python3-all-dev python3-venv iw socat \
     debhelper dh-python fakeroot build-essential python3-msgpack python3-setuptools \
     libgstrtspserver-1.0-dev git
cd ~ && git clone https://github.com/svpcom/wfb-ng.git && cd wfb-ng
sudo make deb
sudo apt install ./deb_dist/wfb-ng_*.deb
```

Il servizio `wifibroadcast@gs` **non** va abilitato all'avvio: lo avvia lo script del punto 4.7.

### 4.3 Chiavi di collegamento

```
cd /tmp && wfb_keygen
sudo cp gs.key drone.key /etc/ && sudo chmod 600 /etc/gs.key /etc/drone.key
```

Copiare `drone.key` sull'unità aria (punto 3.3) e conservare una copia delle due chiavi sul
PC: **non** vanno su GitHub.

### 4.4 Configurazione di wfb-ng

Dal PC, copiare `vrx/wifibroadcast.cfg` del progetto:

```bash
scp vrx/wifibroadcast.cfg radxa@192.168.1.18:/tmp/
```

```
sudo cp /etc/wifibroadcast.cfg /etc/wifibroadcast.cfg.prima-di-ichnusa 2>/dev/null
sudo cp /tmp/wifibroadcast.cfg /etc/wifibroadcast.cfg
```

Contiene: canale 161, regione `BO`, statistiche ogni 200 ms (`log_interval`, per il link
adattivo) e la telemetria grezza verso l'interfaccia (porta 14560).

**Tutte e due le schede radio.** Il VRX ha due schede (`wlan0` e `wlan1`), ognuna con due
antenne. La ricerca automatica di wfb-ng (`wfb-nics`) trova solo `wlan0`, e con una scheda
sola si riceve peggio. Si indicano tutte e due a mano:

```
sudo cp -n /etc/default/wifibroadcast /etc/default/wifibroadcast.prima-di-wlan1
sudo sed -i 's/^WFB_NICS=.*/WFB_NICS="wlan0 wlan1"/' /etc/default/wifibroadcast
grep ^WFB_NICS /etc/default/wifibroadcast
```

L'ultima riga deve mostrare `WFB_NICS="wlan0 wlan1"`. Nell'OSD, con due schede, A1 e A2
sono le due schede (ognuna con la sua antenna migliore).

### 4.5 Link adattivo (parte di terra)

`alink_gs` viene dal progetto [OpenIPC/adaptive-link](https://github.com/OpenIPC/adaptive-link)
(Python, solo libreria standard). Non usare il suo script di installazione: cambia altre
impostazioni di wfb-ng.

```
cd /tmp
wget https://raw.githubusercontent.com/OpenIPC/adaptive-link/refs/heads/main/alink_gs
wget https://raw.githubusercontent.com/OpenIPC/adaptive-link/refs/heads/main/alink_gs.conf
sudo install -m 755 alink_gs /usr/local/bin/alink_gs
sudo install -m 644 alink_gs.conf /etc/alink_gs.conf
```

Dal PC copiare il servizio e abilitarlo:

```bash
scp vrx/alink_gs.service radxa@192.168.1.18:/tmp/
```

```
sudo install -m 644 /tmp/alink_gs.service /etc/systemd/system/alink_gs.service
sudo systemctl daemon-reload && sudo systemctl enable alink_gs
```

### 4.6 PixelPilot con l'interfaccia Ichnusa

Dipendenze (da [PixelPilot_rk](https://github.com/OpenIPC/PixelPilot_rk)):

```
sudo apt install cmake g++ pkg-config libdrm-dev libpng-dev librockchip-mpp-dev libspdlog-dev \
     nlohmann-json3-dev libmsgpack-dev libgpiod-dev libyaml-cpp-dev libcairo2-dev \
     libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev libgstreamer-plugins-bad1.0-dev
```

PixelPilot (provato al commit `58c9a18`):

```
cd ~ && git clone https://github.com/OpenIPC/PixelPilot_rk.git && cd PixelPilot_rk
git checkout 58c9a18 && git submodule update --init
```

Il progetto Ichnusa va nella cartella `~/ichnusa` del VRX. Dal PC, nella cartella del progetto
(Git Bash):

```
tar --force-local -czf /tmp/ichnusa.tgz --exclude=build --exclude=backup --exclude=prove --exclude=.git .
scp /tmp/ichnusa.tgz radxa@192.168.1.18:/tmp/
```

Sul VRX:

```
mkdir -p ~/ichnusa && tar xzmf /tmp/ichnusa.tgz -C ~/ichnusa
python3 ~/ichnusa/vrx/pixelpilot/apply-ichnusa.py ~/PixelPilot_rk
cd ~/PixelPilot_rk
cmake -B build-ichnusa -DCMAKE_BUILD_TYPE=Release -DICHNUSA_DIR=$HOME/ichnusa -DICHNUSA_VERSION=1.6.0
cmake --build build-ichnusa -j1
sudo install -m 755 build-ichnusa/pixelpilot /usr/local/bin/pixelpilot-ichnusa
```

Al posto di `1.6.0` mettere la versione scritta nel `CMakeLists.txt` del progetto.
La compilazione dura parecchi minuti. La prima volta CMake scarica LVGL da GitHub.

La `m` di `tar xzmf` serve negli aggiornamenti: dà ai file la data di adesso, così vengono
ricompilati tutti. Senza, `make` può saltarne qualcuno e il programma mescola parti vecchie e
nuove (per esempio l'OSD mostra `---` al posto della modalità di volo).

Per avere anche l'OSD originale di PixelPilot (scelta `pixelpilot` al punto 4.7), installare
lo stesso PixelPilot compilato **senza** Ichnusa come `/usr/local/bin/pixelpilot`.

### 4.7 Avvio automatico

Dal PC copiare i file della cartella `vrx/` sul VRX:

```bash
scp vrx/ichnusa-wfbng-start vrx/ichnusa-set-channel vrx/ichnusa-cerca-canale vrx/ichnusa-guardia-radio vrx/ichnusa-abbina vrx/ichnusa-copia vrx/root-profile vrx/pixelpilot-vuoto.json radxa@192.168.1.18:/tmp/
```

Sul VRX:

```
sudo install -m 755 /tmp/ichnusa-wfbng-start /tmp/ichnusa-set-channel /tmp/ichnusa-cerca-canale /tmp/ichnusa-guardia-radio /tmp/ichnusa-abbina /tmp/ichnusa-copia /usr/local/bin/
sudo mkdir -p /etc/ichnusa
sudo install -m 644 /tmp/pixelpilot-vuoto.json /etc/ichnusa/
echo ichnusa | sudo tee /etc/ichnusa/ui
sudo cp /root/.profile /root/.profile.prima-di-ichnusa
sudo install -m 644 /tmp/root-profile /root/.profile
```

L'interfaccia parte dalla console `tty1` con l'accesso automatico di root. Se l'immagine non
lo fa già (l'immagine di Ruby sì), attivarlo:

```
sudo mkdir -p /etc/systemd/system/getty@tty1.service.d
printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin root --noclear %%I $TERM\n' | sudo tee /etc/systemd/system/getty@tty1.service.d/autologin.conf
sudo systemctl daemon-reload
```

Riavviare (`sudo reboot`): dopo il logo Ichnusa compaiono il video e l'OSD.

| Comando sul VRX | A cosa serve |
|---|---|
| `echo pixelpilot \| sudo tee /etc/ichnusa/ui` | OSD originale di PixelPilot (`ichnusa` per tornare) |
| `sudo pkill -x pixelpilot-ichn` | riavvia l'interfaccia (riparte da sola in 2 s) |

Le registrazioni del VRX e i file OSD per il montaggio vanno nella cartella `Video`
della **microSD del VRX**, se all'accensione c'è una scheda (formattata dal PC in exFAT
o FAT32), altrimenti in `/home/radxa/Video`. Il menu REGISTRAZIONE → VRX mostra quale
e quanto spazio resta. Una scheda inserita a VRX acceso vale dal riavvio successivo.
Impostazioni e modelli sono in `/etc/ichnusa/`.

### 4.8 Tasti

Joystick del VRX (pin come "RuncamVRX" di PixelPilot):

| Tasto | Menu chiuso | Menu aperto | Player video |
|---|---|---|---|
| centro | apre il menu | conferma | pausa / riprendi |
| su / giù / sinistra / destra | – | si muove e cambia i valori | sinistra / destra: 10 s indietro / avanti |
| REC | avvia / ferma la registrazione | indietro | esce dal player |

Con una tastiera USB: frecce (o w a s d), Invio, Esc (o q).

### 4.9 Video sul telefono di chi guarda

Un telefono **Android** collegato con il cavo USB al VRX riceve lo stesso video (senza OSD).
wfb-ng riceve il video una seconda volta (servizio `phone`, porta 5700) e `ichnusa-telefono`
lo manda al telefono: ritaglia i pacchetti a 1400 byte (dall'unità aria arrivano fino a
~4000 e le app sul telefono li troncano: immagine verde a blocchi) e lascia fuori l'audio.
Il video sull'HDMI non passa da lì.

```bash
scp vrx/ichnusa-telefono vrx/ichnusa-telefono.service radxa@192.168.1.18:/tmp/
ssh radxa@192.168.1.18
sudo install -m 755 /tmp/ichnusa-telefono /usr/local/bin/
sudo install -m 644 /tmp/ichnusa-telefono.service /etc/systemd/system/
sudo systemctl daemon-reload && sudo systemctl enable --now ichnusa-telefono
```

In `/etc/wifibroadcast.cfg` servono il servizio `phone` e la sezione `[gs_phone]`, come in
`vrx/wifibroadcast.cfg`; poi `sudo systemctl restart wifibroadcast@gs`.

Sul telefono:
1. cavo USB dal telefono al VRX;
2. Impostazioni → Rete → Hotspot e tethering → **Tethering USB**;
3. **QGroundControl**: Impostazioni (icona Q) → Application Settings → Video →
   Video Source **UDP h.265 Video Stream**, UDP URL `0.0.0.0:5600`.

Il registro `/var/log/ichnusa-telefono.log` dice se il telefono è stato trovato e, ogni
10 secondi, quanti pacchetti arrivano e quanti vanno al telefono.

---

## 5. PC: video OSD per il montaggio

Serve solo per trasformare i file OSD in video trasparente.

**Via più semplice:** lanciare l'installatore `Ichnusa-OSD-x.y.z.exe` dalla pagina delle release
su GitHub e seguire [ICHNUSA-OSD.md](ICHNUSA-OSD.md). I passi qui sotto servono solo per
compilarlo da sé.

1. Installare **MSYS2** (https://www.msys2.org) e, dal terminale **UCRT64**:
   ```
   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 git
   ```
2. Installare **ffmpeg** (in PowerShell):
   ```powershell
   winget install Gyan.FFmpeg
   ```
3. Compilare il progetto (simulatore e `ichnusa-osd-render`) come spiegato nel
   [README](../README.md#simulatore-su-windows).

Uso: vedere [OSD per la post produzione](../README.md#osd-per-la-post-produzione) nel README.

---

## 6. Controllo finale

Con unità aria e VRX accesi, collegati alla rete:

```bash
ssh root@192.168.1.7 "ps | grep -E 'nc -ll|alink_drone' | grep -v grep; netstat -tn | grep 561"
```

Devono esserci le righe `nc -ll`, `alink_drone` e due connessioni `ESTABLISHED` da `10.5.0.1`
(il VRX, attraverso la radio).

```bash
ssh radxa@192.168.1.18 "systemctl is-active wifibroadcast@gs alink_gs; pgrep -l pixelpilot"
```

Devono risultare `active`, `active` e `pixelpilot-ichn`.

Negli occhiali o sul monitor HDMI:

- [ ] video fluido con l'OSD sopra;
- [ ] da disarmato, nel riquadro delle statistiche: **PIT – POTENZA MINIMA**;
- [ ] dati del flight controller (batteria, nome del drone, modo di volo);
- [ ] **MCS n – ADATTIVO** che cambia da solo dopo qualche secondo;
- [ ] tasto REC: compare **REC ARIA** (o VRX), ripremendo sparisce;
- [ ] a terra, **senza eliche**: all'armo la potenza torna quella di volo e parte la registrazione
      (se REGISTRA SU non è SPENTA).

---

## 7. Problemi comuni

| Problema | Causa probabile | Cosa fare |
|---|---|---|
| Nessun video | chiavi diverse o canali diversi | controllare che `drone.key` sull'unità aria venga dal VRX (3.3) e il canale in `/etc/wfb.yaml` e `/etc/wifibroadcast.cfg` |
| Video ma OSD senza dati del FC | protocollo seriale o router | UART del FC su MSP/MAVLink a 115200; `router: mavfwd` e `-a 0` (3.4) |
| Il menu non cambia nulla sull'unità aria | script non avviati | `ps` sull'unità aria (punto 6); `logread \| grep ichnusa` mostra cosa è stato applicato |
| MCS sempre uguale | manca alink_gs | `systemctl status alink_gs` sul VRX |
| Script dell'unità aria: `not found` | fine riga Windows (CRLF) | ricopiare il file con fine riga LF |
| VRX bloccato durante la compilazione | troppi processi | togliere la corrente, ricompilare con `-j1` |
| `ssh`: "host key changed" | l'IP ora è di un altro dispositivo (DHCP) | ritrovare l'IP giusto nel router; non cancellare la chiave a caso |
| Segnale debole già a 200 m, A2 sempre a −100 | il VRX riceve con una scheda sola | `WFB_NICS="wlan0 wlan1"` (4.4) |
| Segnale debole prima del previsto | disturbi vicino al VRX, o VRX girato male | cavo HDMI e cavo di corrente lontani dalle antenne: sul RunCam WiFiLink-RX il cavo HDMI vicino ha più che raddoppiato i falsi allarmi delle radio (`Total False Alarm` in `/proc/net/rtl88x2eu/wlan0/trx_info_debug`, a drone spento). Faccia larga del VRX verso il drone |
| Video perso per circa 10 s in volo | canale cambiato dal menu | unità aria e VRX riavviano la radio: cambiare canale solo a terra |
| Companion fermo al 40% (unità aria) | l'unità ha già un OpenIPC recente (flash "split"): Companion non può aggiornarla | aggiornare da SSH, caso 2 all'inizio del punto 3 |
| Sul telefono nessun video | tethering non attivo o servizio fermo | `tail /var/log/ichnusa-telefono.log`: deve dire "telefono collegato" (4.9) |
| Sul telefono immagine verde a blocchi | pacchetti troppo grandi | versione di `ichnusa-telefono` che li ritaglia (4.9) |
| Registrazioni a scatti sulla SD aria | risorse dell'unità aria | BITRATE SD ARIA più basso; il flusso JPEG deve essere spento (`cli -g .jpeg.enabled` = `false`) |

---

## 8. Tornare indietro

- **VRX, a Ruby FPV:** non c'è più la scelta all'avvio; si riscrive l'immagine di Ruby con
  RKDevTool. Serve anche riportare l'unità aria a Ruby: i due sistemi non si parlano.
- **VRX, all'OSD originale di PixelPilot:** `echo pixelpilot | sudo tee /etc/ichnusa/ui`.
- **Unità aria, togliere Ichnusa:**
  ```
  rm /etc/init.d/S99ichnusa-txpower /usr/bin/ichnusa-txpower /usr/bin/ichnusa-cmd /usr/bin/ichnusa-files
  cp /etc/wfb.yaml.prima-di-ichnusa /etc/wfb.yaml
  cp /root/wifibroadcast.prima-di-ichnusa /usr/bin/wifibroadcast
  reboot
  ```
- **Unità aria, al firmware di prima:** riscrivere la copia della flash (3.1), con `sysupgrade`
  se il firmware di prima era OpenIPC, altrimenti con un programmatore CH341A.
