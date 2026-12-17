# Ichnusa FPV – Prima installazione (guida semplice)

🇬🇧 English: [FIRST-INSTALLATION.md](FIRST-INSTALLATION.md)

Questa guida è per chi installa Ichnusa FPV **per la prima volta** e non ha esperienza con
Linux o con i comandi. Usa i file già pronti: niente da compilare.

| Passo | Cosa si fa |
|---|---|
| 1 | controllare i file scaricati |
| 2 – 3 | **VRX:** scrivere l'immagine, primo avvio e password |
| 4 | **unità aria:** installare il firmware, password |
| 5 | **abbinare** unità aria e VRX (stessa chiave) |
| 6 | collegare il flight controller |
| 7 | controllo finale |

- **Tempo:** circa un'ora, quasi tutta attesa.
- **Come leggerla:** fai i passi **nell'ordine**, uno alla volta. Ogni passo dice cosa devi
  vedere alla fine: se non lo vedi, **fermati** e chiedi aiuto prima di andare avanti.
- **Più dettagli:** la guida completa è [INSTALLAZIONE.md](INSTALLAZIONE.md).

> **Nota.** Il percorso dell'unità aria con OpenIPC Companion e il pacchetto Ichnusa (passo 4)
> non è ancora stato provato da zero su un'unità nuova. Tutto il resto è quello usato sul
> nostro impianto.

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
| **OpenIPC Companion** | pagina GitHub di OpenIPC | installare il firmware nell'unità aria |
| **Git per Windows** | https://git-scm.com | porta con sé **Git Bash**, la finestra dove si incollano i pochi comandi di questa guida |

**File di Ichnusa** (dalla pagina delle **release** su GitHub)

- [ ] `ichnusa-vrx-X.Y.Z.img.xz` e `ichnusa-vrx-X.Y.Z.img.xz.sha256` (il VRX; `X.Y.Z` è la
      versione, per esempio `ichnusa-vrx-1.6.0.img.xz`: prendi la più recente)
- [ ] `unit-air-ssc338q-AAAAMMGG.tgz` (l'unità aria; `AAAAMMGG` è la data)

Metti tutti i file di Ichnusa in **una sola cartella**, per esempio `Desktop\ichnusa`.

> **Prima di tutto, due regole.**
> 1. **Mai accendere l'unità aria senza antenna:** la radio si può rovinare.
> 2. **Legge:** in Italia e in UE, sui 5,8 GHz si può trasmettere al massimo **25 mW**. Ichnusa
>    parte a 25 mW; il menu permette di più ma lo segnala con `!`. La responsabilità è di chi vola.

### Come si usa Git Bash (ti serve ai passi 3, 4 e 5)

1. Apri la cartella con i file di Ichnusa, clic destro in uno spazio vuoto →
   **Mostra altre opzioni** → **Open Git Bash here**.
2. Per incollare un comando: **clic destro → Paste** (oppure `Maiusc + Ins`), poi **Invio**.
3. Quando chiede una **password**, scrivila e premi Invio: mentre scrivi **non compare nulla**,
   è normale.
4. La prima volta che ti colleghi a un apparecchio chiede
   `Are you sure you want to continue connecting (yes/no)?`: scrivi `yes` e Invio.

### Come trovare l'indirizzo IP (ti serve ai passi 3 e 4)

Ogni apparecchio collegato al router ha un indirizzo, tipo `192.168.1.25`. Lo trovi nella
pagina del router (di solito `http://192.168.1.1`), alla voce **Dispositivi collegati** (o
"DHCP", "Rete locale"). Nei comandi qui sotto:

- `IP_VRX` = indirizzo del VRX (il nome di solito contiene `radxa` o `ruby`);
- `IP_ARIA` = indirizzo dell'unità aria (il nome di solito contiene `openipc`).

Sostituiscili ogni volta con i numeri veri, **senza** lasciare spazi.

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
2. Il primo avvio dura **un minuto in più** del solito: il VRX si sistema da solo e crea la sua
   **chiave di collegamento** (serve al passo 5).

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

## Passo 4 – Unità aria: installare il firmware

1. Avvita l'**antenna** all'unità aria. Collega il **cavo di rete** verso il router, poi
   l'alimentazione (dalla batteria del drone o da un alimentatore).
2. Aspetta un minuto e trova `IP_ARIA` nel router.
3. Apri **OpenIPC Companion**, scrivi `IP_ARIA` e collegati (utente `root`, con la password
   di fabbrica dell'unità; per OpenIPC di solito è `12345`).
4. Scheda **Firmware**: scegli il **file locale** `unit-air-ssc338q-AAAAMMGG.tgz` e avvia
   l'aggiornamento.
5. ⚠️ **Non staccare la corrente** finché non ha finito: l'unità si riavvia da sola.

✅ **Devi vedere:** l'avanzamento arriva in fondo e l'unità si riavvia.
❌ **Se si ferma al 40 %:** la tua unità ha già un OpenIPC recente e Companion non riesce ad
aggiornarla. Non insistere: segui il **caso 2** del punto 3 della
[guida completa](INSTALLAZIONE.md#3-unità-aria) (sono due comandi), o chiedi aiuto.

6. Dopo il riavvio l'indirizzo può essere **cambiato**: ricontrolla `IP_ARIA` nel router.
7. Scegli la password dell'unità aria. In Git Bash:

   ```bash
   ssh root@IP_ARIA
   ```

   Al primo accesso ti chiede di **scegliere la password** di root. **Segnatela.** Poi `exit`.

> Se Git Bash avvisa **"REMOTE HOST IDENTIFICATION HAS CHANGED"**: l'unità ha chiavi nuove
> dopo l'aggiornamento. Solo se sei sicuro che sia la tua unità appena aggiornata, scrivi
> `ssh-keygen -R IP_ARIA` e riprova.

---

## Passo 5 – Abbinare unità aria e VRX

Unità aria e VRX si parlano solo se hanno la **stessa chiave**. Il VRX l'ha creata al passo 3:
ora la copi nell'unità aria. VRX e unità aria devono essere accesi e collegati al router.

In Git Bash, uno alla volta (`IP_VRX` e `IP_ARIA` con i numeri veri):

```bash
ssh radxa@IP_VRX "sudo cat /etc/drone.key" > drone.key
```

(password del **VRX**). Poi:

```bash
ssh root@IP_ARIA "cp /etc/drone.key /etc/drone.key.predefinita; cat > /etc/drone.key; reboot" < drone.key
```

(password dell'**unità aria**). L'unità aria si riavvia.

✅ **Devi vedere:** dopo circa un minuto, sullo schermo del VRX compare il **video della
camera** con l'OSD sopra.

> Il file `drone.key` rimasto sul PC è la chiave del tuo collegamento: conservalo in un posto
> sicuro e **non darlo a nessuno**, né metterlo su Internet.

Da qui in poi il cavo di rete non serve più: unità aria e VRX si parlano via radio.

> **Cambiare la chiave più avanti, senza PC:** quando unità aria e VRX si vedono già, dal menu
> degli occhiali **SISTEMA → ABBINA UNITÀ ARIA** (drone disarmato, INVIO due volte) crea una
> chiave nuova e la mette su tutti e due. Dopo circa 15 secondi compare **FATTO**. Se qualcosa
> va storto (**NON RIUSCITO**), entro un minuto tornano da soli alla chiave di prima.

---

## Passo 6 – Collegare il flight controller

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

## Passo 7 – Controllo finale (senza eliche!)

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

Fatto: buon volo! 🎉

---

## Se qualcosa non va

| Cosa succede | Cosa fare |
|---|---|
| Non trovo l'IP nel router | aspetta un minuto e aggiorna la pagina; controlla il cavo di rete e che l'apparecchio sia acceso |
| RKDevTool non trova il VRX | rifai il passo 2.2 tenendo premuto **maskrom** mentre colleghi il cavo; prova un altro cavo USB-C (deve essere per dati) |
| RKDevTool si chiude da solo | manca la spunta **Write by Address** (passo 2.5) |
| Companion si ferma al 40 % | vedi il riquadro ❌ al passo 4 |
| Nessun video dopo il passo 5 | rifai il passo 5 controllando gli indirizzi; riavvia VRX e unità aria |
| Video ma niente batteria/GPS | controlla i cavi TX/RX (incrociati) e MSP o MAVLink a 115200 (passo 6) |
| `Permission denied` in Git Bash | password sbagliata: riprova piano, ricordando che mentre scrivi non compare nulla |

Per tutto il resto: [guida completa](INSTALLAZIONE.md), punto 7 "Problemi comuni".
