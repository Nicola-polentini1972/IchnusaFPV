# Ichnusa FPV – caratteristiche principali

🇬🇧 English: [FEATURES.md](FEATURES.md)

Ichnusa FPV è un'interfaccia grafica propria (OSD e menu) per il sistema video digitale
**OpenIPC** con **wfb-ng**. L'unità aria resta con il firmware OpenIPC originale: radio, video
e correzione degli errori sono quelli già collaudati. Ichnusa aggiunge quello che si vede a
schermo e il menu che comanda tutto il sistema, dal VRX.

Installazione: [INSTALLAZIONE.md](INSTALLAZIONE.md). VRX pronto con RKDevTool:
[IMMAGINE-VRX.md](IMMAGINE-VRX.md).

---

## Hardware

| Parte | Componente |
|---|---|
| **Unità aria** | RunCam WiFiLink (SigmaStar SSC338Q, sensore Sony IMX415, radio RTL8812EU), firmware OpenIPC wfb-ng |
| **VRX** | Radxa ZERO 3 (RK3566, 1 GB RAM, eMMC 32 GB), Debian 11, uscita HDMI 1080p o 720p (si sceglie nel menu) |
| **Radio del VRX** | due schede RTL8812EU che ricevono insieme |
| **Comandi** | joystick a 5 direzioni e tasto REC del VRX, oppure una tastiera USB |

## Video e collegamento

- **Banda 5,8 GHz**, canali da **149 a 165** (5745–5825 MHz), larghezza 20 MHz.
- **Ricezione con due schede**: per ogni pacchetto il VRX usa quello ricevuto meglio. Più
  portata e meno interruzioni.
- **Risoluzione e fps**: 720p fino a 120 fps, 1080p fino a 90 fps (30, 60, 90, 120).
  L'esposizione massima si adatta da sola agli fps.
- **Formato 16:9 o 4:3**: per schermi e occhiali 4:3 la camera taglia i lati e trasmette un
  quarto di punti in meno. In alto e in basso si vede come in 16:9, non di più. Vale
  anche per le registrazioni, sul VRX e sulla SD dell'unità aria: i lati tagliati non si
  recuperano nel montaggio. L'OSD sta tutto dentro
  l'immagine 4:3 e, se con la scala scelta non ci sta, si rimpicciolisce da solo. Se lo
  cambi mentre registri, la registrazione si chiude e ne comincia subito una nuova, con il
  suo file dell'OSD: si perde circa un secondo. Lo stesso vale per risoluzione e fps.
- **Immagine ruotata di 180°** dal menu, per chi monta la camera capovolta: vale anche per
  le registrazioni.
- **Link adattivo** di OpenIPC: bitrate e velocità radio (MCS) cambiano da soli in base al
  segnale, e il bitrate scelto nel menu diventa il massimo. Senza link adattivo si sceglie
  un MCS fisso (da 0 a 7).
- **Bitrate video**: 4, 8, 12, 16, 20, 25 Mbps.
- **Potenza di uscita in milliwatt**: 25, 50, 100, 200, 350, 500 mW. Sopra i 25 mW, il
  limite di legge in Europa, il menu mostra un `!`.
- **Potenza auto**: la radio usa meno potenza quando il segnale è forte e torna subito al
  massimo che hai scelto quando si indebolisce. Guarda il segnale ricevuto, non la distanza,
  quindi funziona anche senza GPS. Se il drone non sente più il VRX va da solo al massimo.
  Non aumenta la portata: serve a disturbare meno gli altri quando voli vicino.
- **Modalità PIT**: con i motori disarmati l'unità aria trasmette alla potenza minima, per non
  disturbare ai box. All'armo torna da sola alla potenza scelta.
- **Il menu comanda l'unità aria**: canale, video, potenza, link adattivo, registrazione e
  microfono si cambiano dal VRX. Il cambio di canale avviene su unità aria e VRX insieme, e
  se il collegamento non riparte torna da solo al canale di prima.
- **Cerca canale**: il VRX misura in circa 3 secondi quanto sono occupati i cinque canali e
  consiglia il più libero. Si fa a terra e con il **drone spento**: da vicino il suo stesso
  video sporca anche i canali accanto. Il canale scelto passa al drone quando lo si accende.

## OSD

Tutto in riquadri, sopra il video:

| Riquadro | Cosa mostra |
|---|---|
| **Segnale** | barre e dBm delle due antenne (A1, A2), qualità del collegamento (LQ %) |
| **Tempo di volo** | minuti:secondi, ARMATO / DISARMATO |
| **Bitrate e canale** | Mbps ricevuti, MCS (adattivo o fisso), risoluzione e fps, canale e MHz, pacchetti corretti e persi, potenza vera della radio |
| **Batteria** | tensione, tensione per cella, corrente, mAh consumati |
| **Navigazione** | altitudine, velocità, satelliti GPS |
| **Casa** | distanza e freccia che indica dove si trova il punto di decollo |
| **REC e MIC** | registrazione in corso, dove (ARIA, VRX, ARIA+VRX) e da quanto tempo, microfono acceso |
| **Modo di volo** | ACRO, ANGLE, RTH, LOITER… con colore: bianco a mano, giallo assistito, rosso emergenza |

Inoltre: **orizzonte artificiale**, **mirino** al centro e **avvisi lampeggianti** al centro
(SEGNALE PERSO, SEGNALE DEBOLE, BATTERIA BASSA, A1 / A2 NON RICEVE se una delle due radio del VRX si ferma, ALTEZZA MASSIMA, problemi della SD aria).
Sotto SEGNALE PERSO si legge dov'era il drone, per esempio **340 m A NORD-EST DEL DECOLLO**.

**VRX PERSA** vuol dire che il video arriva ancora, ma il drone non sente più il VRX: abbassa da solo la
qualità dell'immagine e non riceve i comandi dal menu. LQ può restare al 100%, perché misura solo quello che
riceve il VRX. Conviene rientrare. Quando il collegamento torna compare **VRX RIPRISTINATA**, in verde, per 3
secondi. Funziona solo con il link adattivo acceso.

**Dati in grigio** (volt, corrente, modo di volo, altitudine, velocità, satelliti, casa): il flight controller
non risponde da più di 2 secondi e quelli sono gli **ultimi valori ricevuti**, non quelli di adesso. L'orizzonte
sparisce. Il tempo di volo continua, perché lo conta il VRX.

**Personalizzabile dal menu:**
- **stile**: riquadri sul bordo dello schermo oppure **due barre**, in alto e in basso, con il
  centro dell'immagine libero;
- quali riquadri mostrare, più orizzonte e mirino;
- posizione di ogni riquadro, in uno degli 8 punti del bordo (più riquadri nello stesso punto
  si mettono uno sotto l'altro);
- **scala** di tutto l'OSD dal 50 al 150 %, con le stesse proporzioni a 1080p e a 720p;
- **trasparenza** dello sfondo dei riquadri o delle barre (0, 25, 50, 75, 100 %);
- **colore** delle scritte: bianco, giallo, ciano, verde, arancio, rosa.

## Allarmi

| Allarme | Regolazione |
|---|---|
| Batteria bassa | da 3,20 a 3,80 V per cella |
| Segnale debole | LQ sotto il 10 … 90 %, o spento |
| Altezza massima | da 50 a 500 m, o spento (predefinito 120 m, il limite EASA) |
| SD dell'unità aria | assente, in sola lettura o piena: avviso a terra prima del decollo |

## Registrazione

- **Dove**: sulla microSD dell'**unità aria** (qualità piena, senza disturbi radio), sul
  **VRX** (quello che si vede, con eventuali disturbi), o **entrambi**. Il VRX registra
  sulla sua **microSD** se all'accensione c'è (si toglie e si legge sul PC), altrimenti
  nella memoria interna; il menu mostra dove e quanto spazio resta.
- **Quando**: dall'armo al disarmo (un file per volo), oppure sempre.
- **Tasto REC** del VRX: avvia o ferma la registrazione a mano in qualsiasi momento.
- **Risoluzione della SD aria**: come il video trasmesso, oppure 720p o 1080p per conto suo.
  Per esempio 720p via radio, più leggero, e 1080p sulla SD per il montaggio. Fps e formato
  sono quelli del video; a 120 fps la SD registra a 720p.
  A 90 fps in 16:9 la camera non regge due video a 1080p: se registri sulla SD a
  1080p, il video trasmesso scende da solo a 720p (il menu lo mostra).
- **Bitrate della SD aria**: 12, 16, 20, 25, 30, 40 Mbps. È un flusso separato da quello
  trasmesso: il link adattivo non ne abbassa la qualità.
- **Dividi file SD**: un file nuovo ogni minuto, ogni ~1 GB o ogni ~2 GB. La camera
  divide solo a tempo: il menu calcola i minuti dal bitrate (a 40 Mbps: 3 e 7 minuti).
  File più corti = meno video perso se la batteria si stacca durante la registrazione.
- **Microfono** dell'unità aria nelle registrazioni, con volume.
- **OSD per il montaggio**: mentre si registra, il VRX salva i dati dell'OSD 10 volte al
  secondo. Sul PC `ichnusa-osd-render` li ridisegna come video **trasparente**, da mettere
  sopra il video della SD aria in DaVinci Resolve, Premiere o Final Cut. Si spegne da
  REGISTRAZIONE → FILE OSD. Per farlo senza comandi c'è **Ichnusa OSD**, un programma con
  finestra e installatore per Windows ([guida](ICHNUSA-OSD.md)).
- **Gestione multimedia** dagli occhiali: elenco dei video del VRX e della SD dell'unità
  aria (data, ora, dimensione, spazio libero), cancellazione di un video (INVIO due volte)
  o di tutti. Il video che si sta registrando non si cancella. Sul VRX si cancellano
  insieme video e file OSD dello stesso volo; sull'unità aria solo i video della camera.
- **Player negli occhiali** per i video del VRX: RIPRODUCI dalla pagina del video, barra con
  tempo e avanzamento, INVIO pausa, SINISTRA/DESTRA ±10 s, REC per uscire. Velocità
  reale (la stessa decodifica del video in diretta). Con il drone armato non parte, e se
  il drone si arma durante la riproduzione torna subito la diretta. I video dell'unità
  aria restano sulla sua SD: si guardano sul PC.

## Copia delle impostazioni

Menu **SISTEMA → COPIA IMPOSTAZIONI**: serve una microSD nel VRX.

- **SALVA SULLA MICROSD**: tutti i modelli, la lingua, l'uscita HDMI, il canale e le chiavi di
  abbinamento, nel file `Ichnusa/impostazioni-vrx.tar.gz`. La copia di prima resta accanto
  (`impostazioni-vrx-precedente.tar.gz`). Le posizioni GPS dei voli **non** ci sono.
- **RIPRISTINA DALLA MICROSD** (INVIO due volte): rimette tutto e riavvia l'interfaccia, circa
  3 secondi senza video. Una copia rovinata o incompleta viene rifiutata senza toccare niente.
- **ANNULLA RIPRISTINO**: torna a com'era prima.

| Che cosa si è reinstallato | Che cosa fare |
|---|---|
| **VRX** | RIPRISTINA: tornano modelli, canale e chiavi, e il drone si ricollega senza rifare l'abbinamento |
| **Unità aria** | dal PC, Ichnusa Installer VTX: le rimette la chiave del VRX. Le impostazioni gliele rimanda il VRX appena si collegano |
| **Tutti e due** | prima il VRX, poi l'unità aria |

- Se il drone è già collegato, chiavi e canale restano quelli in uso: si ripristina il resto.
- Le modifiche fatte a mano nei file dell'unità aria non sono nella copia.
- **La copia contiene le chiavi del collegamento: non va pubblicata né prestata.**

## Ultima posizione

Per ritrovare il drone caduto o atterrato lontano: menu **ULTIMA POSIZIONE**. Serve un GPS sul
drone, collegato al flight controller (INAV, Betaflight o ArduCopter).

- Distanza e direzione dal punto di decollo, altezza, velocità e verso in cui si muoveva, e da
  quanto tempo è arrivata la posizione.
- **Codice Google Maps** di 12 caratteri, per esempio `8FFF64CC+2M9`: si scrive nella ricerca di
  Google Maps e indica un riquadro di circa 3 metri. Ci sono anche le coordinate.
- **Codice QR** grande, comodo con un monitor: lo si inquadra con il telefono e si apre la mappa.
  Un tasto qualsiasi lo chiude.
- Restano gli **ultimi 5 voli**, anche a VRX spento. Si salva da sola ogni 10 secondi in volo e
  subito quando si perde il segnale. Dopo un riavvio si legge PRIMA DEL RIAVVIO al posto dei minuti.
- È l'ultima posizione **ricevuta**: se il segnale si perde in volo, il drone può essere caduto
  più avanti. Si cerca da lì, nel verso indicato da SI MUOVEVA A.

## Video sul telefono

- Un telefono **Android** collegato al VRX con il cavo USB (tethering USB) riceve lo stesso
  video, senza OSD, per chi guarda. App consigliata: **QGroundControl**.
- Il video sull'HDMI del pilota non ne risente.

## Audio

- Microfono dell'unità aria (solo insieme alla registrazione), volume regolabile.
- Audio sull'uscita **HDMI** del VRX, solo mentre si registra, amplificato e con limitatore.

## Modelli

- Fino a **8 modelli**, uno per drone, ognuno con tutte le sue impostazioni (canale, potenza,
  video, OSD, allarmi, registrazione…).
- Nome fino a 12 caratteri; nuovo modello copiando quello attivo; elimina con conferma.

## Flight controller

Telemetria letta direttamente dal flight controller, riconosciuta da sola:

| Flight controller | Protocollo |
|---|---|
| **INAV** | MSP v2 |
| **Betaflight** | MSP v2 |
| **ArduCopter** | MAVLink |

## Menu

```
IMPOSTAZIONI
├── UNITA ARIA   video, collegamento (canale, cerca canale, potenza, potenza auto, pit, link adattivo, MCS, bitrate), microfono
├── VRX          OSD (aspetto, elementi visibili, posizioni), allarmi, audio su HDMI,
│                risoluzione HDMI (1080p / 720p)
├── ULTIMA POSIZIONE  dove si trovava il drone: distanza, direzione, codice Google Maps, QR
├── SISTEMA      modelli, lingua, abbinamento, copia delle impostazioni, riavvio
└── ESCI
```

- **Lingua**: italiano o inglese (LINGUA / LANGUAGE), per menu e OSD.
- **Riavvio del VRX** dal menu SISTEMA, con conferma; le impostazioni si salvano prima.
- Sfondo semitrasparente: il video resta visibile dietro.
- Le impostazioni si salvano da sole alla chiusura del menu e restano dopo lo spegnimento.

## Installazione e sistema

- **Immagine pronta** del VRX da scrivere con **RKDevTool**. Al primo avvio il sistema si
  allarga a tutta la memoria e crea chiavi nuove, diverse per ogni VRX.
- **Simulatore su Windows** per provare menu e OSD senza hardware.

## Note legali

In Italia e in Europa la banda 5,8 GHz a uso libero è limitata a **25 mW EIRP**. Canale e
potenza vanno scelti rispettando i limiti del proprio paese.
