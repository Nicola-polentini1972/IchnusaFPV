# Immagine del VRX per RKDevTool

🇬🇧 English: [VRX-IMAGE.md](VRX-IMAGE.md)

Invece di installare tutto a mano (vedi [INSTALLAZIONE.md](INSTALLAZIONE.md), punto 4) si può
scrivere sul VRX un'immagine già pronta, con RKDevTool, come si fa con Ruby.

Ci sono due immagini:

| File | Per chi | Cosa contiene |
|---|---|---|
| `ichnusa-vrx-X.Y.Z.img.xz` (X.Y.Z = versione, per esempio `ichnusa-vrx-1.6.0.img.xz`) | da distribuire | tutto il software Ichnusa (wfb-ng, link adattivo, PixelPilot con l'interfaccia Ichnusa, avvio automatico), **senza** chiavi, password Wi-Fi, chiavi SSH autorizzate e cronologie. Impostazioni di serie, canale 161 |
| `ichnusa-vrx-completa.img.xz` | solo per te | copia identica del tuo VRX, chiavi e impostazioni comprese: funziona subito con la tua unità aria. **Non va data ad altri** (dentro ci sono le chiavi del tuo collegamento) |

L'immagine contiene solo lo spazio usato (circa 8,2 GB; 1,7 GB il file compresso .xz). Al **primo avvio** il VRX allarga da solo
il sistema a tutta la memoria e, nell'immagine da distribuire, crea chiavi nuove: quel primo avvio dura
un po' di più. Il resoconto è in `/var/log/ichnusa-primo-avvio.log`.

Provata su: Radxa ZERO 3 con eMMC da 32 GB (lo stesso VRX dell'immagine di Ruby
`ruby_image_radxa3ew`).

---

## 1. Cosa serve

- **RKDevTool** (v2.93 o più recente) e il suo **DriverAssitant**: si installa prima il driver
  (`DriverInstall.exe`), poi si usa RKDevTool;
- il **loader** `rk356x_spl_loader_ddr1056_v1.10.111.bin` (lo stesso usato per Ruby);
- **7-Zip** per estrarre il file `.img` dal `.img.xz`;
- un cavo USB-C dati tra il PC e la porta USB-C OTG del VRX.

Controllare il file scaricato (Git Bash, nella cartella del file):

```bash
sha256sum -c ichnusa-vrx-X.Y.Z.img.xz.sha256
```

Al posto di `X.Y.Z` scrivere la versione del file scaricato. Deve rispondere `OK`. Poi estrarre con 7-Zip: si ottiene `ichnusa-vrx-X.Y.Z.img`.

## 2. Scrivere l'immagine

> Tutto quello che c'è sul VRX viene cancellato (anche Ruby, se c'era).

1. VRX spento. Tenere premuto il tasto **maskrom** del Radxa ZERO 3 e, sempre premendolo,
   collegare l'USB-C al PC; poi rilasciare. RKDevTool in basso mostra
   **"Found One MASKROM Device"**.
2. Scheda **Download Image**: due righe, tutte e due spuntate:

   | # | Storage | Address | Name | Path |
   |---|---|---|---|---|
   | 1 | | `0x00000000` | Loader | `rk356x_spl_loader_ddr1056_v1.10.111.bin` |
   | 2 | EMMC | `0x00000000` | | `ichnusa-vrx-X.Y.Z.img` |

   Per cambiare un file: clic sulla casella del percorso (colonna **Path**, o i tre puntini a
   destra). Sono le stesse righe usate per installare Ruby: basta cambiare il file della riga 2.
3. Spuntare **Write by Address** (sotto i pulsanti). **Senza questa spunta RKDevTool si chiude da
   solo**, senza messaggi, appena prima di scrivere.
4. **Run**. A destra scorre l'avanzamento; alla fine compare `Download image OK` e il VRX si
   riavvia da solo.
5. Staccare l'USB-C dal PC e alimentare il VRX come al solito. Il primo avvio dura circa un
   minuto in più.

## 3. Dopo il primo avvio (immagine da distribuire)

1. **Chiave di collegamento**: il VRX ne ha creata una nuova. Va copiata sull'unità aria come
   al punto 3.3 di [INSTALLAZIONE.md](INSTALLAZIONE.md) (`/etc/drone.key` del VRX →
   `/etc/drone.key` dell'unità aria). Finché non è copiata, niente video.
2. **Chiave SSH del PC**: le chiavi SSH del VRX sono nuove, quindi la prima connessione
   chiede di confermare la nuova impronta. Se il PC conosceva già un VRX a quell'indirizzo,
   `ssh` avvisa "host key changed": togliere la vecchia riga con
   `ssh-keygen -R 192.168.1.18` (solo se si è sicuri che sia il proprio VRX appena reinstallato).
3. **Password**: è quella dell'immagine di partenza (Radxa/Ruby). Cambiarla subito:
   `passwd`.
4. **Canale**: di serie 161, come l'unità aria installata con il manuale. Si cambia dal menu
   (UNITA ARIA → COLLEGAMENTO → CANALE), a terra.

> **Se prima di reinstallare hai salvato le impostazioni sulla microSD** (SISTEMA → COPIA
> IMPOSTAZIONI), i punti 1 e 4 non servono: RIPRISTINA DALLA MICROSD rimette chiavi e canale.

Con l'immagine **completa** non serve nulla di tutto questo: tutto è come prima.

---

## 4. Rifare le immagini (per chi sviluppa)

Le immagini si ricavano da un VRX già installato e funzionante, senza toglierlo dal suo posto:
la memoria si legge **via rete**, con il sistema del VRX in sola lettura. (RKDevTool in
modalità maskrom sa scrivere ma non leggere: "device did not support to read".)

Serve WSL con Ubuntu sul PC (`e2fsprogs`, `fdisk`, `gdisk`, `xz-utils`).

1. Sul VRX, dal PC (Git Bash): pulizia, poi servizi fermi e sistema in sola lettura:

   ```bash
   ssh radxa@192.168.1.18 'sudo apt-get clean; sudo truncate -s 0 /var/log/pixelpilot.log'
   ssh radxa@192.168.1.18 'sudo systemctl stop getty@tty1 alink_gs wifibroadcast@gs systemd-timesyncd haveged; sudo pkill -x pixelpilot-ichn; sudo systemctl stop user@0; sync; sudo mount -o remount,ro / && findmnt -no OPTIONS /'
   ```

   L'ultima riga deve iniziare con `ro`.

2. Copia sul PC (circa 30 minuti: comprime il VRX stesso):

   ```bash
   mkdir -p ~/Desktop/ichnusa-immagini-vrx/lavoro && cd ~/Desktop/ichnusa-immagini-vrx/lavoro
   ssh radxa@192.168.1.18 'sudo dd if=/dev/mmcblk0 bs=1M count=332 status=none | gzip -1' > head.img.gz
   ssh radxa@192.168.1.18 'sudo /sbin/e2image -ra /dev/mmcblk0p3 - | gzip -1' > rootfs.img.gz
   ssh radxa@192.168.1.18 'sudo reboot'
   ```

   `head.img.gz` sono i primi 332 MB della memoria (tabella GPT, caricatore, U-Boot,
   partizioni `config` e `boot`); `rootfs.img.gz` è la partizione del sistema.

3. Costruzione delle immagini (PowerShell, dalla cartella del progetto):

   ```powershell
   wsl -u root -- bash vrx/immagine/crea-immagini.sh /mnt/c/Users/NOME/Desktop/ichnusa-immagini-vrx/lavoro /mnt/c/Users/NOME/Desktop/ichnusa-immagini-vrx
   ```

   Lo script:
   - rimpicciolisce il sistema allo spazio usato, più 256 MB liberi (e controlla che resti sotto gli 8 GiB, per prudenza);
   - aggiunge il servizio del primo avvio (`vrx/immagine/ichnusa-primo-avvio`);
   - nell'immagine da distribuire toglie chiavi, chiavi SSH, password Wi-Fi, cronologie, registri e
     impostazioni Ichnusa;
   - scrive una tabella GPT con gli stessi identificatori dell'originale (U-Boot e caricatore
     restano identici: lo script lo controlla);
   - comprime con `xz` e scrive il file `.sha256` accanto.
