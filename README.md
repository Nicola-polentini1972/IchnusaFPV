# Ichnusa FPV – interfaccia grafica per VRX

Interfaccia grafica propria (OSD, menu, statistiche) per il ricevitore **RunCam WiFiLink-RX**,
su base **OpenIPC**. L'air unit **RunCam WiFiLink 2** resta con il firmware OpenIPC originale:
radio, video e FEC sono quelli già collaudati, noi scriviamo solo quello che si vede a schermo.

**Versione attuale: 1.6.0**

⭐ **Caratteristiche principali: [docs/CARATTERISTICHE.md](docs/CARATTERISTICHE.md)** · 🇬🇧 **Features: [docs/FEATURES.md](docs/FEATURES.md)**

🟢 **Prima installazione, guida semplice per chi comincia: [docs/PRIMA-INSTALLAZIONE.md](docs/PRIMA-INSTALLAZIONE.md)** · 🇬🇧 **First installation: [docs/FIRST-INSTALLATION.md](docs/FIRST-INSTALLATION.md)**

📖 **Installazione su unità aria e VRX: [docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md)** · 🇬🇧 **Installation: [docs/INSTALLATION.md](docs/INSTALLATION.md)**

💾 **VRX pronto con RKDevTool: [docs/IMMAGINE-VRX.md](docs/IMMAGINE-VRX.md)** · 🇬🇧 **VRX image: [docs/VRX-IMAGE.md](docs/VRX-IMAGE.md)**

📡 **Unità aria pronta: `unit-air-ssc338q-AAAAMMGG.tgz` nelle release, si installa con Ichnusa Installer VTX (`Ichnusa-Installer-VTX-X.Y.Z.exe`, su Linux `ichnusa-installer-vtx-X.Y.Z-linux.sh`), vedi [docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md#3-unità-aria)**

La versione compare in basso nella schermata di avvio e nel menu. Si cambia in un solo
posto, la riga `project(ichnusa_ui VERSION 1.6.0 LANGUAGES C)` in `CMakeLists.txt`, poi si
ricompila. Ricordarsi di aggiornare anche il numero qui sopra.

Regola per il numero MAGGIORE.MINORE.CORREZIONE:
- **MAGGIORE**: grandi cambiamenti (per esempio il passaggio dal simulatore al VRX);
- **MINORE**: una funzione nuova (un menu, un elemento dell'OSD...);
- **CORREZIONE**: solo errori corretti, nessuna novità.

## Hardware

| Parte | Componente | Note |
|---|---|---|
| Air unit – SoC | SigmaStar SSC338Q | firmware OpenIPC originale, non modificato |
| Air unit – sensore / radio | Sony IMX415 / RTL8812EU | |
| Ground – VRX | RunCam WiFiLink-RX | mini-HDMI, 32 GB interni + microSD. SoC ancora da verificare |

## Architettura (VRX)

```
 radio ─► wfb-ng ──► stream video ──► PixelPilot (decodifica) ──► piano video      ┐
            │                              │                                       ├─► HDMI
            └─► statistiche link ─► [interfaccia Ichnusa dentro PixelPilot] ─► piano OSD
                (porta 8003)            (LVGL 9.2.2, trasparente)            ┘
```

PixelPilot possiede lo schermo (DRM) e disegna già un OSD con LVGL 9.2.2, la stessa versione
dell'interfaccia Ichnusa. Per questo l'interfaccia viene compilata **dentro** PixelPilot
(`pixelpilot-ichnusa`): PixelPilot pensa al video, OSD e menu sono quelli di Ichnusa.
La modifica a PixelPilot è piccola e si applica con `vrx/pixelpilot/apply-ichnusa.py`;
senza la variabile `ICHNUSA_UI` PixelPilot funziona come l'originale.

Il codice è diviso in modo che la stessa interfaccia giri sia sul PC (simulatore) sia sul VRX:

```
src/ui/      interfaccia LVGL, uguale su PC e VRX
src/data/    struttura dati comune + sorgenti dati
               fake_source.c   dati finti per il simulatore
               wfb_source.c    statistiche vere del link da wfb-ng (sul VRX)
               (futuro) msp_source.c / mavlink   telemetria del flight controller
sim/         programma principale per PC (finestra SDL2)
vrx/         file per il VRX (avvio, configurazione, collegamento con PixelPilot)
lv_conf.h    configurazione LVGL
```

## Simulatore su Windows

Requisiti: MSYS2 con l'ambiente **UCRT64** e i pacchetti
`mingw-w64-ucrt-x86_64-gcc`, `-cmake`, `-ninja`, `-SDL2`, più `git`.

Compilare e avviare da PowerShell, nella cartella del progetto:

```powershell
.\tools\build-sim.cmd
```

(Il file `.cmd` lancia `build-sim.ps1` aggirando il blocco degli script di Windows,
senza cambiare impostazioni di sistema.)

Oppure dalla shell *MSYS2 UCRT64*:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/ichnusa-sim.exe
```

Al primo `cmake` viene scaricata LVGL v9.2.2 da GitHub (serve internet, qualche minuto).

Opzioni del simulatore:
- `--menu` apre subito il menu
- `--shot schermo.bmp 8000` dopo 8 secondi salva lo schermo in `schermo.bmp` ed esce (utile per confrontare modifiche)

- `--config file.conf` usa un altro file di impostazioni; `--no-config` non legge e non salva nulla
- `--no-splash` salta la schermata di avvio con il logo (dura 2,5 s, poi resta solo il logo che sfuma sopra l'OSD)

Le impostazioni del menu vengono salvate quando si chiude il menu, se è cambiato qualcosa,
e rilette all'avvio. Ogni **modello** (drone) ha le sue, in un file a parte nella cartella
da cui si avvia il simulatore:

| File | Contenuto |
|---|---|
| `ichnusa.conf` | quale modello è attivo (`active_model=2`) |
| `ichnusa.model1.conf` | impostazioni del modello 1 (con il suo nome, `name=QUAD 5`) |
| `ichnusa.model2.conf` ... | gli altri modelli, fino a 8 |

Sono file di testo `chiave=valore` che si possono anche modificare a mano; valori non validi
vengono ignorati e resta il valore predefinito. Un vecchio `ichnusa.conf` con le impostazioni
dentro (versioni fino alla 1.2.0) viene trasformato da solo nel modello 1.

I dati finti simulano un volo: si arma dopo 3 s e ogni 20 s c'è un calo di segnale
(compaiono "SEGNALE DEBOLE" / "SEGNALE PERSO", FEC e pacchetti persi).

Comandi nel simulatore (simulano i tasti del VRX):

| Tasto | Azione |
|---|---|
| `Invio` | apre il menu / entra in un sottomenu / conferma |
| `↑` `↓` | si muove nel menu |
| `←` `→` | cambia il valore selezionato |
| `Esc` | torna alla pagina precedente / chiude il menu |

### Video dimostrativo

Un video di quattro minuti con quasi tutte le funzioni, didascalie e parlato, girato con
l'interfaccia vera sopra un volo finto. Servono `ffmpeg` e Pillow; `--lang en` fa la versione
inglese, `--muto` quella senza voce:

```powershell
cmake --build build --target ichnusa-demo
python tools\crea-demo.py
```

Il risultato è `prove\ichnusa-demo-it.mp4`. Scene, tasti e didascalie sono in cima a
`tools/crea-demo.py`, le frasi del parlato in `tools/demo_voce.py` (voci di Windows, senza
Internet): dopo una modifica al menu basta rilanciarlo.

### Logo nel menu

Il logo compare in cima alla pagina principale del menu. Per metterlo o cambiarlo:

```powershell
python tools\logo2c.py logo.png
.\tools\build-sim.cmd
```

Lo script trova il cerchio rosso del logo, ritaglia l'immagine e rende trasparente tutto
quello che sta fuori dal cerchio (sfondo bianco e scritte negli angoli). Il risultato è
`src/ui/logo_img.c`, che viene compilato dentro il programma. Senza quel file il menu
funziona lo stesso, solo senza logo.

Struttura del menu:

```
IMPOSTAZIONI
├── UNITA ARIA
│   ├── VIDEO          risoluzione, formato (16:9 / 4:3), fps, esposizione max (automatica),
│   │                  ruota 180° (camera montata capovolta)
│   ├── COLLEGAMENTO   canale (e CERCA CANALE), potenza in mW, modalità pit, link adattivo, MCS (solo con link
│   │                  adattivo spento), bitrate video (massimo se adattivo)
│   └── MICROFONO      microfono unità aria (spento / con il REC), volume
├── VRX
│   ├── OSD            stile (riquadri / barre), trasparenza, colore testo, scala OSD (50 ... 150 %)
│   │   ├── ELEMENTI VISIBILI   (due pagine: 1/2 riquadri principali, 2/2 il resto)
│   │   └── POSIZIONE ELEMENTI
│   ├── ALLARMI        batteria bassa (V/cella), segnale debole (LQ %), altezza massima (m)
│   ├── AUDIO SU HDMI  audio sull'uscita HDMI del VRX (si sente solo mentre si registra)
│   └── RISOLUZIONE HDMI  uscita HDMI del VRX a 1080p o 720p
├── REGISTRAZIONE      dove (spenta / SD unità aria / VRX / entrambi)
│                      e quando (all'armo / sempre), bitrate della SD aria (12–40 Mbps),
│                      file divisi ogni 1 minuto / ~1 GB / ~2 GB, file OSD per il montaggio
│                      sì / no, dove registra il VRX
│                      (microSD / interna) e spazio libero
├── GESTIONE MULTIMEDIA  video registrati sul VRX e sulla SD dell'unità aria:
│                      elenco con data, ora e dimensione, CANCELLA TUTTI; INVIO apre
│                      un video: durata, RIPRODUCI (solo VRX), CANCELLA. Il file in
│                      registrazione non si cancella
├── ULTIMA POSIZIONE   dove si trovava il drone negli ultimi 5 voli (serve il GPS): distanza e
│                      direzione dal decollo, altezza, verso in cui si muoveva, codice Google
│                      Maps, coordinate, CODICE QR per il telefono
├── SISTEMA
│   ├── MODELLI        modello attivo, rinomina, nuovo, elimina
│   ├── LINGUA / LANGUAGE   ITALIANO / ENGLISH (per tutti i modelli)
│   ├── ABBINA UNITA ARIA  chiave wfb-ng nuova, solo vostra, per VRX e unità aria
│   │                  (drone disarmato e collegato; secondo INVIO di conferma; se il
│   │                  VRX non si risente con la chiave nuova tornano da soli alla vecchia)
│   ├── COPIA IMPOSTAZIONI  salva modelli, canale e chiavi di abbinamento sulla microSD del
│   │                  VRX, e li ripristina (secondo INVIO di conferma; ANNULLA RIPRISTINO
│   │                  torna a com'era prima)
│   └── RIAVVIA VRX    riavvia il VRX (secondo INVIO di conferma; le impostazioni si salvano prima)
└── ESCI
```

**Lingua:** menu e OSD in italiano o in inglese, dalla voce LINGUA / LANGUAGE. La scelta vale
per tutti i modelli ed è salvata in `ichnusa.conf` (`language=it` / `language=en`). Le
traduzioni sono in `src/ui/lang.c`: per una scritta nuova basta aggiungere una riga.

**Tasto REC del VRX** (pin 32): a menu chiuso avvia o ferma la registrazione a mano, dove dice
REGISTRA SU (con SPENTA registra sul VRX). Avviata col tasto, continua finché non si ripreme
REC, anche dopo armo e disarmo; fermata col tasto mentre registrava in automatico, riparte da
sola al prossimo armo (`src/ui/rec_control.c`). A menu aperto REC resta il tasto INDIETRO.

Quando si registra (dall'armo al disarmo, oppure sempre se AVVIO = SEMPRE), compare il riquadro
**REC** rosso lampeggiante, che dice dove si sta registrando (ARIA, VRX, ARIA+VRX).
È un elemento a sé: si sposta e si nasconde come gli altri. Di base sta in ALTO CENTRO
insieme al tempo di volo: in quel caso non si impila ma gli si affianca a sinistra (a destra
se il tempo di volo è sul bordo sinistro) e mostra solo "REC" e il tempo registrato (`REC 01:24`). Sul VRX
il tempo avanza solo se il video entra davvero nella registrazione; se si ferma, REC lampeggia tutto.
Nello stesso riquadro di REC compare **MIC** (verde, fisso) quando anche l'audio viene registrato.
Il microfono dell'unità aria si attiva **solo mentre si registra il video**: in AUDIO il valore
"CON REC" diventa giallo se la registrazione è spenta (il microfono non partirebbe mai).

Nel menu **MODELLI** si tiene un profilo per ogni drone (fino a 8): ognuno ha tutte le sue
impostazioni (canale, MCS, OSD, allarmi, registrazione...).
- **MODELLO ATTIVO**: con ← → si passa da un modello all'altro; le impostazioni cambiano subito.
- **RINOMINA**: POSIZIONE sceglie il carattere (tra `[ ]` nel nome), LETTERA lo cambia
  (A-Z, 0-9, trattino, spazio). Nome di 12 caratteri al massimo.
- **NUOVO MODELLO**: con INVIO crea un modello copiando le impostazioni di quello attivo.
- **ELIMINA MODELLO**: sinistra/destra sceglie quale modello (si parte da quello attivo),
  INVIO chiede la conferma ("ELIMINO <nome>?" in rosso), INVIO di nuovo elimina. Eliminando
  un altro modello quello attivo non cambia. L'ultimo modello rimasto non si può eliminare
  (il suo nome è grigio).
- **ABBINA DRONE**: per ora solo segnaposto. Sul VRX vero servirà ad abbinare l'unità aria
  (coppia di chiavi wfb-ng `gs.key` / `drone.key`) e a riconoscere il drone da solo.

![Menu MODELLI, RINOMINA e conferma di ELIMINA](docs/modelli.png)

**STILE OSD** (menu OSD): **RIQUADRI**, i riquadri sparsi sul bordo dello schermo, oppure
**BARRE**, gli stessi dati in fila dentro due barre a tutta larghezza, in alto e in basso, con il
centro dell'immagine libero. Nelle barre ogni riquadro diventa una riga (valore grande e, accanto,
i dati piccoli in colonna); le posizioni dicono in quale barra e in quale punto (sinistra, centro,
destra) va ogni gruppo, e quelle a metà altezza vanno nella barra in alto. REC sta prima del tempo
di volo; il gruppo al centro, se non ci sta, si sposta nello spazio libero. Per farci
stare tutto alcuni testi sono più corti (niente titoli SEGNALE e BATTERIA, canale senza MHz,
potenza solo in mW, MIC solo con l'icona). Trasparenza e colore testo valgono anche per le barre.

**SCALA OSD** (menu OSD) ingrandisce o rimpicciolisce tutto l'OSD insieme, dal 50 al 150 %
a passi di 10: scritte, riquadri, barre del segnale, freccia di casa, REC, mirino, orizzonte,
avvisi al centro e distanza dal bordo dello schermo. Per le scritte si usa il font Montserrat
più vicino alla misura giusta (da 10 a 48 punti). Se a scala grande il riquadro REC non sta
più accanto al tempo di volo, si mette da solo in fondo alla sua pila.
La scala è relativa allo schermo: 100 % ha le stesse proporzioni a 1080p e a 720p
(RISOLUZIONE HDMI). Le versioni fino alla 1.6 la contavano in pixel di 1280x720
(`osd_scale`): all'aggiornamento il valore si divide per 1,5 (150 % diventa 100 %, stessa misura
sullo schermo a 1080p) e si salva come `osd_scale_rel`. Il vecchio valore `osd_size`
(PICCOLO / MEDIO / GRANDE) diventa 80 / 100 / 130 % e poi si converte allo stesso modo.

![SCALA OSD a 50 %, 100 % e 150 %](docs/scala-osd.png)

Nel sottomenu **ELEMENTI VISIBILI** si sceglie quali riquadri mostrare, più orizzonte e mirino
(gli avvisi al centro, come "SEGNALE PERSO", restano sempre attivi).

Nel sottomenu **POSIZIONE ELEMENTI** ogni riquadro dell'OSD (segnale, tempo di volo,
bitrate e canale, batteria, navigazione, casa, REC e MIC, modo volo) si sposta in uno degli 8 punti sul bordo dello
schermo. Più riquadri nello stesso punto vengono impilati.

## OSD per la post produzione

Mentre si registra (sul VRX o sulla SD dell'unità aria), se REGISTRAZIONE → FILE OSD
è SI (predefinito), il VRX salva nella
cartella delle sue registrazioni (`Video` sulla microSD del VRX, se c'è, altrimenti
`/home/radxa/Video`), con lo stesso nome del video del VRX:

- `ichnusa_AAAA-MM-GG_hh-mm-ss.osd.csv`: i dati dell'OSD 10 volte al secondo
  (si apre anche con un foglio di calcolo);
- `ichnusa_AAAA-MM-GG_hh-mm-ss.osd.conf`: le impostazioni dell'OSD in quel momento.

Sul PC `ichnusa-osd-render` (nella cartella `build`, serve ffmpeg) ridisegna lo
stesso OSD come video **trasparente** (ProRes 4444 con alfa, `.osd.mov`):

```powershell
./build/ichnusa-osd-render.exe ichnusa_2026-12-09_21-03-12.osd.csv
```

Opzioni: `--fps 60`, `--size 1920x1080`, `--out FILE.mov`, `--start S` (salta i
primi S secondi). Nel montaggio (DaVinci Resolve, Premiere, Final Cut) il `.mov`
va sulla traccia sopra il video, allineato all'inizio; con il video della SD
aria può servire spostarlo di qualche frazione di secondo. Il `.mov` è grande
(circa 14 MB al secondo): si può cancellare dopo il montaggio.

### Ichnusa OSD: finestra per creare l'OSD

Guida completa per l'uso e l'installazione: [docs/ICHNUSA-OSD.md](docs/ICHNUSA-OSD.md)
(in inglese: [docs/ICHNUSA-OSD-EN.md](docs/ICHNUSA-OSD-EN.md)).


Senza comandi: doppio clic su **`tools\ichnusa-osd.cmd`** (o trascinarci sopra la
cartella dei file). Nella finestra si sceglie o si trascina la cartella con i
file copiati dalla microSD del VRX, si spuntano le registrazioni e si preme
**Crea OSD**: per ognuna crea il `.osd.mov` nella cartella scritta in **Salva in**
(automatica, oppure scelta). Finestra e scritte dell'OSD sono in italiano o in inglese
(per il comando: `--lang en`). Con "Allinea al video del VRX" prima
rimette il video a tempo zero (vedi sotto) e crea l'OSD del file `_zero`, che va
a tempo con quel video. Servono ffmpeg e `build\ichnusa-osd-render.exe`.

**Installatore** (per un PC senza il progetto): `tools\crea-installatore-osd.cmd`
crea `build\Ichnusa-OSD-<versione>.exe` con IExpress di Windows (serve prima
`build\ichnusa-osd-render.exe`). L'exe installa per l'utente, senza permessi di
amministratore, in `%LOCALAPPDATA%\Programs\Ichnusa OSD`, con icona nel menu Start
e sul desktop; se manca ffmpeg propone di installarlo con winget. Si disinstalla
da Impostazioni → App → Ichnusa OSD (video e `.osd.mov` restano).

### Ichnusa Installer VTX (unità aria)

`tools\installer-vtx\ichnusa-installer-vtx.ps1` (Windows, finestra) e
`tools/installer-vtx/ichnusa-installer-vtx.sh` (Linux, terminale): installano il firmware
dell'unità aria e la abbinano al VRX, senza Companion né comandi. Cosa fanno: punto 3 di
[docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md#3-unità-aria); uso: passo 4 di
[docs/PRIMA-INSTALLAZIONE.md](docs/PRIMA-INSTALLAZIONE.md).
`tools\crea-installer-vtx.cmd [unit-air-ssc338q-AAAAMMGG.tgz]` crea
`build\Ichnusa-Installer-VTX-<versione>.exe` (con IExpress; il firmware, se indicato, va
dentro l'exe) e `build\ichnusa-installer-vtx-<versione>-linux.sh`.
Per provarli senza scrivere niente: `-Prova` / `--prova`.

### Video del VRX: tempo a zero

PixelPilot scrive nei video del VRX i tempi da quando ha cominciato a ricevere,
non da zero: un video di 30 s può dire di iniziare a 4 minuti e alcuni programmi
di montaggio mostrano minuti vuoti. `tools/video-vrx-tempo-zero.ps1` crea per ogni
`ichnusa_*.mp4` una copia `_zero.mp4` che parte da 0 s, senza ricodificare (serve
ffmpeg, per esempio `winget install Gyan.FFmpeg`); gli originali restano:

```powershell
.\tools\video-vrx-tempo-zero.cmd D:\Video
```

Il `.cmd` evita il blocco degli script di Windows ("L'esecuzione di script è
disabilitata"): si può anche trascinarci sopra la cartella dei video, o fare
doppio clic e scrivere la cartella.

Toglie anche i secondi di solo audio prima del primo fotogramma. Il `.osd.csv`
parte con l'audio: se è accanto al video, lo script scrive anche
`_zero.osd.csv` (e `.osd.conf`) spostato degli stessi secondi. Per l'OSD dei
video `_zero` si usa quello:

```powershell
./build/ichnusa-osd-render.exe D:\Video\ichnusa_2026-12-14_21-43-16_zero.osd.csv
```

Provato: video `_zero` e OSD durano uguale, 2029 fotogrammi tutti e due.

## Roadmap

### Fase 0 – Sicurezza e informazioni
- [ ] Backup completo del firmware originale del VRX
- [ ] Identificare SoC, sistema operativo e uscita video del VRX (`uname -a`, `cat /proc/cpuinfo`, `ls /dev/dri /dev/fb*`)
- [ ] Verificare il microfono dell'unità aria e l'audio sull'HDMI del VRX (`aplay -l`)
- [ ] Capire quali programmi girano già (`ps`): wfb-ng, PixelPilot, msposd

### Fase 1 – Simulatore (PC)
- [x] Progetto LVGL + SDL2 che compila su Windows
- [x] OSD con dati finti: RSSI, qualità link, bitrate, batteria, tempo di volo, orizzonte
- [x] Menu navigabile con i tasti
- [ ] Rifinire grafica e layout

### Fase 2 – Dati veri
- [x] Leggere le statistiche di wfb-ng sul VRX (`src/data/wfb_source.c`)
- [x] Leggere la telemetria MSP/MAVLink del flight controller (`src/data/fc_source.c`; provato con INAV,
      Betaflight e ArduCopter ancora da provare su un drone vero). **Deve funzionare con tutti e tre:**

      | Flight controller | Protocollo | Note |
      |---|---|---|
      | Betaflight | MSP | niente navigazione: casa e GPS solo se c'è il GPS (GPS Rescue) |
      | INAV | MSP (+ estensioni INAV) | modi di navigazione: POSHOLD, RTH, WP, CRUISE, ALTHOLD... |
      | ArduCopter | MAVLink | modi come numeri da tradurre in nomi: STABILIZE, LOITER, RTL, LAND, AUTO... |

      L'interfaccia usa già una struttura dati unica (`src/data/ichnusa_data.h`): per ogni
      flight controller serve solo un lettore che la riempia. Il protocollo si riconosce da solo
      dai primi pacchetti, oppure si sceglie nel menu. Già fatto: i colori dei modi di volo
      riconoscono i nomi di tutti e tre (bianco = pilotato a mano, giallo = il drone vola da
      solo, rosso = emergenza) e la tabella numero → nome dei modi ArduCopter è pronta
      (`src/data/fc_modes.c`). Da fare: voltaggio/celle quando il FC non manda il numero di celle.

      ![Modi di volo ArduCopter nell'OSD](docs/modi-arducopter.png)

### Fase 3 – Sul VRX
- [x] Compilare l'interfaccia sul VRX (dentro PixelPilot, direttamente sul Radxa)
- [x] Disegnare su livello trasparente sopra il video (piano OSD DRM di PixelPilot)
- [x] Leggere i tasti fisici del VRX (joystick GPIO) e una tastiera USB
- [x] Avvio automatico (`ichnusa-wfbng-start`), con ritorno a PixelPilot originale

### Fase 4 – Funzioni
- [x] **Abbinamento unità aria ↔ VRX**: nuova coppia di chiavi wfb-ng (`wfb_keygen`), `gs.key`
      sul VRX e `drone.key` sull'unità aria (verificare sul dispositivo la funzione "bind" di
      OpenIPC). Le chiavi di fabbrica sono uguali per tutti i dispositivi OpenIPC.
- [ ] **Riconoscimento automatico del modello**: dalla chiave di abbinamento, oppure dal nome
      del drone (craft name di Betaflight/INAV, SYSID di ArduCopter). Il menu MODELLI è già fatto.
- [x] **Il menu comanda l'unità aria.** Il VRX manda ogni secondo all'unità aria una riga
      con tutto lo stato voluto (`src/ui/air_settings.c` → `src/data/air_source.c`, porta TCP
      5611 nel tunnel wfb-ng); sull'unità aria `air/ichnusa-cmd` applica solo quello che è
      cambiato e risponde "OK". Video, radio, registrazione e audio partono alla chiusura del
      menu (non a ogni passo di SINISTRA/DESTRA); pit e avvio/pausa della registrazione subito.
      Un lucchetto (`/tmp/ichnusa/lock`) fa applicare una sola copia dello script alla volta:
      mentre la camera si riavvia lo script tace più di 8 s e il VRX apre un'altra connessione.

      | Voce | Sull'unità aria |
      |---|---|
      | RISOLUZIONE, FPS, ESPOSIZIONE MAX | `majestic.yaml` + riavvio completo della camera (~5 s senza video; al volo il sensore restava a ~25 fps). Se la camera non riparte si torna ai valori di prima. La stabilizzazione digitale (`isp.dis`) si tiene sempre spenta: stringe l'immagine |
      | RUOTA 180° | `image.flip` + `image.mirror` di majestic, al volo; vale per il video trasmesso e per la SD |
      | FORMATO | 4:3 = `video0.crop` di majestic, al volo: la camera taglia i lati (1440x1080 o 960x720 al centro, in alto e in basso si vede come prima). Vale per il video trasmesso (e la registrazione sul VRX) e, con `video1.crop`, per la SD aria. Se si sta registrando, SD e VRX chiudono il file e ne cominciano uno nuovo, con il suo file OSD |
      | BITRATE VIDEO | fisso (`video0.bitrate`, al volo) o, con il link adattivo, massimo nei profili di alink (colonna 8 di `/etc/txprofiles.conf`, originale in `.ichnusa-orig`) |
      | POTENZA | `iw set txpower fixed` in mBm (= 1000·log10 mW) e `wfb.yaml` (`txpower` = mBm/50) |
      | POTENZA AUTO | `pwr=` nella riga del VRX: potenza di adesso in mBm, mai sopra `txmbm` e mai salvata. Decide il VRX sul segnale (`link_power_auto_mw`): sotto -58 dBm, pacchetti persi o collegamento perso = subito il massimo; 5 s sempre sopra -50 dBm = un gradino in meno. Se il VRX tace 3 s, o cambia qualcosa che ferma lo script (camera, canale), l'unità aria torna al massimo da sola |
      | MODALITA PIT | 50 mBm (0,5 dBm) da disarmato, non salvata. Se il VRX tace 10 s o la connessione cade torna la potenza di volo |
      | LINK ADATTIVO, MCS | avvia/ferma `alink_drone` (anche in `/etc/rc.local`); MCS fisso con `wfb_tx_cmd 8000 set_radio` e `mcs_index`. alink non tocca più la potenza (`allow_set_power=0`) |
      | REGISTRA SU (SD ARIA), AVVIO | `records.enabled`; all'armo `records/resume` (nuovo file), al disarmo `records/standdown` (rinnovata ogni 5 min: majestic la toglie dopo 10) |
      | RISOLUZIONE SD | `video1.size`, con riavvio della camera come RISOLUZIONE; il VRX manda `recsize` (COME VIDEO = quella del video). In 4:3 ogni flusso ha il suo ritaglio. Provato 720p trasmesso e 1080p sulla SD a 60 e 90 fps; a 120 fps resta 720p. Con 1080p sulla SD a 90 fps in 16:9 il video trasmesso scende a 720p (`ichnusa_video_resolution_idx`): due 1080p90 insieme danno solo 70-75 fps |
      | BITRATE SD ARIA | la SD registra un **secondo flusso** (`video1`, stessi fps, bitrate fisso, bitrate fisso, un fotogramma chiave al secondo, `records.substream: true`) separato da quello trasmesso: il link adattivo non ne abbassa la qualità. Per avere le risorse si spegne il JPEG (`jpeg.enabled: false`, niente anteprima nella pagina web). Il solo bitrate cambia al volo. Provato: 1080p60 a 20, 30 e 40 Mbps senza fotogrammi persi; con il JPEG acceso perdeva metà dei fotogrammi. Registrando solo sul VRX `video1` si spegne |
      | MICROFONO, VOLUME | `audio.enabled`, `audio.volume` |
      | CANALE | `iw set channel`; salvato in `wfb.yaml` solo quando il VRX risponde sul canale nuovo. Senza VRX per 30 s torna al canale di prima |

      Sul VRX: CANALE con `/usr/local/bin/ichnusa-set-channel` (riavvia wfb-ng quando
      l'unità aria ha cambiato e il video sparisce; un canale scelto a drone spento si applica
      all'accensione, appena l'unità aria risponde; senza risposta in 40 s torna indietro e rimette la voce del menu); CERCA CANALE
      con `/usr/local/bin/ichnusa-cerca-canale` (tre scansioni passive di `iw` con una sola
      radio, numeri del driver in `/proc/net/rtl88x2eu/<radio>/chan_info`, poi la radio si
      rimette in ascolto; stato in `/run/ichnusa-cerca-canale`); `/usr/local/bin/ichnusa-guardia-radio` rimette sul
      canale giusto una radio che il driver ha riavviato (registro in `/var/log/ichnusa-radio.log`); ABBINA UNITA ARIA
      con `/usr/local/bin/ichnusa-abbina` (`wfb_keygen`, manda `drone.key` all'unità aria con
      `PAIR` su `ichnusa-files`, porta 5612, poi conferma con `PAIROK`; senza conferma il VRX
      torna alla chiave vecchia in 40 s, l'unità aria in 60 s o all'accensione; stato in
      `/run/ichnusa-abbina`, copie `*.prima-abbinamento`); COPIA IMPOSTAZIONI con
      `/usr/local/bin/ichnusa-copia` (`Ichnusa/impostazioni-vrx.tar.gz` sulla microSD: modelli,
      lingua, HDMI, canale, `gs.key` e `drone.key`; chiavi e canale si ripristinano solo se
      l'unità aria non è collegata; stato in `/run/ichnusa-copia`); REGISTRA SU (VRX)
      con il DVR di PixelPilot (`--dvr-template`, SIGUSR1) nella cartella `Video` della microSD del VRX se all'avvio c'è (exFAT/FAT32, montata in `/mnt/sd-vrx`), altrimenti in `/home/radxa/Video`; la riga VRX del menu mostra dove e lo spazio libero; AUDIO SU HDMI
      con `--audio --audio-device rockchiphdmi0` (file `/etc/ichnusa/audio-hdmi`, riavvio
      dell'interfaccia quando cambia); RISOLUZIONE HDMI con `--screen-mode 1280x720@60` (file
      `/etc/ichnusa/hdmi-mode`, `720` o `1080`; 720p solo se lo schermo collegato la offre,
      altrimenti resta 1080p; riavvio dell'interfaccia quando cambia). I canali sono 149–165: 169 e 173 sono disabilitati sulla
      radio del VRX (regione 'BO').

      Installazione sull'unità aria: copiare `air/ichnusa-cmd`, `air/ichnusa-txpower` in
      `/usr/bin` e `air/S99ichnusa-txpower` in `/etc/init.d` (eseguibili).
      Da sapere: il tunnel di ritorno perde circa il 20% dei pacchetti anche a piena potenza.
- [x] **Potenza di uscita in milliwatt**: voce POTENZA in COLLEGAMENTO (25, 50, 100, 200, 350,
      500 mW, massimo 500; predefinita 25 mW, il limite UE per i 5,8 GHz; sopra compare "!").
      Salvata per modello (`txpower_mw=`). La tabella dell'adattatore `bl-m8812eu2` dice che
      non è stata misurata con strumenti: la potenza vera all'antenna può essere diversa.

      ![Potenza di uscita in mW nel menu COLLEGAMENTO](docs/potenza.png)
- [x] **Potenza auto** (COLLEGAMENTO → POTENZA AUTO, predefinita NO, salvata per modello come
      `txpower_auto=`): POTENZA diventa il massimo ("MAX 200 mW") e l'OSD scrive "POTENZA 50 mW
      - AUTO". Regola provata sulle registrazioni dei voli del 29 e 31/12: sotto -60 dBm senza
      essere al massimo per meno di mezzo secondo a volo. **Da provare in volo.**
- [x] **Modalità PIT** (COLLEGAMENTO → MODALITA PIT, predefinita SI, salvata per modello come
      `pit_mode=`): con i motori disarmati la radio va alla potenza minima, per non disturbare
      ai box; appena il FC dice ARMATO torna alla potenza scelta. Nell'OSD, sotto le statistiche,
      compare in giallo "PIT - POTENZA MINIMA", altrimenti "POTENZA 25 mW". Se la telemetria del
      FC si perde resta l'ultimo stato conosciuto, così in volo la potenza non crolla mai.
      Calcolo in `src/ui/link_power.c`; sull'unità aria la radio scende davvero a 0,5 dBm.
- [x] **Potenza reale nell'OSD**: con i motori armati la riga mostra la potenza che la radio
      sta usando davvero (es. "POTENZA 100 mW"; "POTENZA --" se il dato non arriva).
      Sull'unità aria `air/ichnusa-txpower` (in `/usr/bin`, avviato da
      `/etc/init.d/S99ichnusa-txpower`) legge ogni secondo il driver
      (`/proc/net/rtl88*/wlan0/txpwr_total_dbm`) e la dà sulla porta TCP 5610; il VRX si
      collega nel tunnel wfb-ng (10.5.0.10) da `src/data/air_source.c`. È la potenza impostata
      nel driver, non misurata con uno strumento.
- [x] **Temperatura dell'unità aria nell'OSD**: riga "ARIA 63°C" sotto la potenza (nelle barre
      solo "63°C"): grigia, gialla da 75 °C, rossa da 85 °C con l'avviso "UNITA ARIA CALDA".
      Troppo calda la radio smette di trasmettere (provato: bloccata a 88 °C sul banco, senza
      aria). La manda `air/ichnusa-txpower` (riga `TEMP`, da `ipcinfo --temp`) sulla stessa
      porta 5610; finisce anche nel file dell'OSD delle registrazioni (`air_temp_c`).

      ![Modalità PIT: potenza minima con i motori disarmati](docs/pit.png)
- [x] **Link adattivo di OpenIPC** (alink): con il link adattivo attivo bitrate, MCS e potenza
      cambiano da soli in base al segnale, quindi BITRATE VIDEO nel menu diventa un limite
      massimo e non un valore fisso. Già fatto nell'interfaccia: voce LINK ADATTIVO in
      COLLEGAMENTO e riga MCS nell'OSD. Con il link adattivo spento si sceglie un MCS fisso
      (da 0 a 7, voce MCS; predefinito 3): più alto = più velocità ma serve segnale più forte.
      L'MCS vero arriva da wfb-ng; la scelta va all'unità aria (vedi sopra).
      **Parte di terra installata sul VRX**: `alink_gs` di
      [OpenIPC/adaptive-link](https://github.com/OpenIPC/adaptive-link) (Python, solo libreria
      standard) in `/usr/local/bin/alink_gs`, configurazione `/etc/alink_gs.conf` (quella del
      progetto), servizio `vrx/alink_gs.service` (`systemctl enable --now alink_gs`). Legge le
      statistiche JSON di wfb-ng (127.0.0.1:8103) e manda la qualità del segnale ad
      `alink_drone` (10.5.0.10:9999). In `vrx/wifibroadcast.cfg` `log_interval = 200`
      (statistiche ogni 200 ms invece di 1 s); l'OSD calcola il bitrate sul tempo vero.
      Prova sul banco: con segnale forte alink è passato da MCS 2 a MCS 4, FEC 11/15, bitrate
      al massimo scelto (12 Mbps).

      ![MCS: AUTO con il link adattivo, a scelta senza](docs/mcs.png)
- [x] Registrazione video: SD dell'unità aria e/o VRX (menu REGISTRAZIONE)
- [x] Gestione dei video dagli occhiali: elenco e cancellazione su VRX e unità aria (menu GESTIONE MULTIMEDIA)
- [x] Player negli occhiali per i video del VRX: pausa, ±10 s, REC esce; si ferma se il drone si arma
- [x] Ultima posizione del drone per ritrovarlo (menu ULTIMA POSIZIONE, `src/ui/lastpos.c`), salvata in
      `/etc/ichnusa/ichnusa.posizioni`; provata nel simulatore, non ancora sul VRX
- [ ] Temi e layout OSD personalizzabili

## Ruby FPV

Il VRX è partito dall'immagine di Ruby FPV. All'inizio si sceglieva all'avvio tra Ruby e
Ichnusa; ora parte **solo Ichnusa**: un VRX con Ruby non riceverebbe comunque un'unità aria
OpenIPC (unità aria e VRX devono usare lo stesso sistema).

### Stato reale (dicembre 2026)

Il VRX è un **Radxa ZERO 3** (RK3566, 1 GB RAM, eMMC 29 GB) con Debian 11 e Ruby FPV,
con due radio RTL8812EU. Sono installati, compilati direttamente sul VRX:

| Programma | Versione | Dove |
|---|---|---|
| wfb-ng (ricevitore) | 26.11 | servizio `wifibroadcast@gs`, avviato da `ichnusa-wfbng-start` |
| PixelPilot_rk (video) | 1.3 | `/usr/local/bin/pixelpilot` |

Le chiavi wfb-ng (`/etc/gs.key` sul VRX, `drone.key` per l'unità aria) sono state generate sul VRX.
Una copia è sul PC in `backup/`, che non va su GitHub.

La cartella [vrx/](vrx/) contiene i file installati sul VRX:

| File | Sul VRX | A cosa serve |
|---|---|---|
| `ichnusa-wfbng-start` | `/usr/local/bin/` | avvia wfb-ng e PixelPilot |
| `root-profile` | `/root/.profile` | all'accensione lancia wfb-ng e PixelPilot |
| `wifibroadcast.cfg` | `/etc/` | canale (161), video verso PixelPilot, telemetria del FC sulla porta 14560 |

L'unità aria (RunCam WiFiLink, SSC338Q + IMX415) è passata da Ruby a OpenIPC wfb-ng con
`sysupgrade` e il firmware `ssc338q_wfbng_runcam-wifilink-nor.tgz` (il bootloader non viene toccato).
Ha la nostra `drone.key`, canale 161, video 1920x1080 a 60 fps in H.265, link adattivo (alink)
e OSD msposd. Sul VRX il video arriva sull'HDMI senza pacchetti persi.

Le statistiche del collegamento si leggono dal servizio wfb-ng del VRX (porta 8003, msgpack):
saranno la fonte dei dati veri per `ichnusa-ui` al posto di `fake_source.c`.

#### Interfaccia Ichnusa sul VRX

Compilazione (sul VRX, un file alla volta: con 1 GB di RAM `-j4` lo blocca):

```
python3 ~/ichnusa/vrx/pixelpilot/apply-ichnusa.py ~/PixelPilot_rk
cd ~/PixelPilot_rk
cmake -B build-ichnusa -DCMAKE_BUILD_TYPE=Release -DICHNUSA_DIR=$HOME/ichnusa -DICHNUSA_VERSION=1.6.0
cmake --build build-ichnusa -j1
sudo install -m 755 build-ichnusa/pixelpilot /usr/local/bin/pixelpilot-ichnusa
```

| Tasto | Joystick del VRX | Tastiera USB |
|---|---|---|
| su / giù / sinistra / destra | joystick | frecce (o w s a d) |
| apri menu / conferma | centro | Invio |
| indietro | REC | Esc (o q) |

Le impostazioni e i modelli sono in `/etc/ichnusa/`. Per tornare all'OSD originale di
PixelPilot: `echo pixelpilot | sudo tee /etc/ichnusa/ui` e riavviare.
#### Telemetria del flight controller

```
 FC ──seriale ttyS2──► mavfwd (unità aria, -a 0: byte così come sono) ──wfb-ng──►
 VRX: wfb-server, servizio "udp_proxy" in ascolto su 127.0.0.1:14560 ◄──► fc_source.c
```

- **INAV / Betaflight (MSP):** l'interfaccia chiede i dati 10 volte al secondo in formato
  **MSPv2** (INAV risponde solo a MSPv2): nome del drone, batteria, assetto, altitudine, GPS,
  casa, modi di volo (dai nomi dei box attivi: ANGLE, HORIZON, NAV RTH...).
- **ArduCopter (MAVLink):** nessuna richiesta, ArduPilot manda da solo HEARTBEAT, SYS_STATUS,
  ATTITUDE, GLOBAL_POSITION_INT... Il protocollo si riconosce dai pacchetti che arrivano.

Sull'unità aria il router della telemetria è passato da **msposd** (manda solo alcuni messaggi,
in una direzione) a **mavfwd** in modo grezzo:

| File sull'unità aria | Modifica | Copia dell'originale |
|---|---|---|
| `/etc/wfb.yaml` | `router: mavfwd` | `/etc/wfb.yaml.prima-di-ichnusa` |
| `/usr/bin/wifibroadcast` | `mavfwd ... -a 0` (invece di `-a 15`) | `/root/wifibroadcast.prima-di-ichnusa` |

Sul VRX wfb-ng deve passare la telemetria senza toccarla: il servizio `mavlink` di wfb-ng
scarterebbe tutto ciò che non è MAVLink (quindi MSP). Per questo `vrx/wifibroadcast.cfg`
ridefinisce il profilo `gs` con `udp_proxy`.

Il VRX non ha una batteria per l'orologio: la sincronizzazione dell'ora da Internet (NTP)
è stata attivata, altrimenti i download da HTTPS falliscono. Debian 11 non è più supportato:
i pacchetti vengono da `archive.debian.org`.

## Note legali

In Italia/UE la banda 5,8 GHz per uso libero ha limiti di potenza (SRD, 25 mW EIRP).
Le impostazioni di canale e potenza nel menu devono rispettarli.
