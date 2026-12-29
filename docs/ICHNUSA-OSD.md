# Ichnusa OSD – guida

*English: [ICHNUSA-OSD-EN.md](ICHNUSA-OSD-EN.md)*

**Ichnusa OSD** è un piccolo programma per Windows che crea l'**OSD trasparente**
dei tuoi voli (file `.osd.mov`). Nel programma di montaggio lo metti sopra il
video e ottieni le stesse scritte che vedevi negli occhiali: batteria, segnale,
tempo di volo, altezza, orizzonte…

Il video resta pulito: l'OSD è un file a parte, quindi puoi decidere nel
montaggio se mostrarlo, spostarlo o toglierlo.

---

## 1. Cosa serve

- Un PC con **Windows 10 o 11**.
- **ffmpeg** (gratuito). Se manca, l'installatore propone di installarlo.
- I file registrati dal **VRX Ichnusa** con **REGISTRAZIONE → FILE OSD = SI**:
  - `ichnusa_AAAA-MM-GG_hh-mm-ss.osd.csv`: i dati dell'OSD
  - `ichnusa_AAAA-MM-GG_hh-mm-ss.osd.conf`: colori, posizioni e scala dell'OSD
  - `ichnusa_AAAA-MM-GG_hh-mm-ss.mp4`: il video del VRX, se hai registrato anche sul VRX

---

## 2. Installazione

1. Fai doppio clic su **`Ichnusa-OSD-<versione>.exe`**.
2. Se Windows mostra **"Windows ha protetto il PC"**, clicca **Ulteriori
   informazioni** e poi **Esegui comunque**. Succede perché il file non è firmato.
3. Conferma con **OK**. Il programma va in
   `%LOCALAPPDATA%\Programs\Ichnusa OSD` e non servono i permessi di amministratore.
4. Se manca **ffmpeg**, l'installatore chiede se installarlo con winget (circa 100 MB).
   Rispondi **Sì**: si apre una finestra e, se chiede di accettare le condizioni,
   rispondi tu.
5. Alla fine trovi l'icona **Ichnusa OSD** nel **menu Start** e sul **desktop**.

**Lingua:** la finestra è in italiano se Windows è in italiano, altrimenti in inglese.
Si cambia dalla casella **Italiano / English** in alto a destra, e la scelta si ricorda.

**Aggiornare:** lancia l'installatore della versione nuova. Sostituisce i file e
non serve disinstallare prima.

**Disinstallare:** **Impostazioni → App → App installate → Ichnusa OSD →
Disinstalla**. I tuoi video e gli `.osd.mov` non vengono toccati.

---

## 3. Uso

### Passo 1 – Copia i file dal VRX

Spegni il VRX, togli la **microSD** e inseriscila nel PC. Copia in una cartella,
per esempio `D:\Voli\2026-12-14`, i file `ichnusa_….mp4`, `.osd.csv` e
`.osd.conf` della cartella **`Video`**.

Puoi anche scegliere direttamente la cartella `Video` della microSD: il programma copia
da solo i file nella cartella **Video → Ichnusa OSD** del PC (o in quella che scegli in
**Salva in**) e crea lì l'OSD. Sulla scheda non ci starebbe: spesso non accetta file oltre
4 GB, cioè circa 4 minuti di OSD.

Senza microSD nel VRX i file sono nella memoria interna, in `/home/radxa/Video`:
si copiano via rete.

### Passo 2 – Apri Ichnusa OSD e scegli la cartella

Apri **Ichnusa OSD** e scegli la cartella in uno di questi modi:
- **trascina** la cartella dentro la finestra;
- usa il pulsante **Sfoglia…**;
- scrivi il percorso e premi **Invio**.

Compare l'elenco delle registrazioni trovate:

| Colonna | Significato |
|---|---|
| **Registrazione** | nome della registrazione (data e ora) |
| **Durata** | quanto dura l'OSD |
| **Video VRX** | **si** se accanto c'è il video `.mp4` del VRX |
| **OSD .mov** | `fatto: …` se l'OSD è già stato creato |

Le registrazioni senza OSD sono già spuntate. Con **Seleziona tutto** le spunti tutte.

### Passo 3 – Scegli dove salvare e le opzioni

- **Salva in**: la cartella dove va l'OSD. Di solito non serve toccarla: è la stessa dei
  file, oppure **Video → Ichnusa OSD** se i file sono su una scheda. Per cambiarla usa
  **Sfoglia…** accanto; la scelta si ricorda. Per tornare all'automatica svuota la casella
  e premi **Invio**. Se i file sono sul PC, lì va solo l'OSD (e la copia `_zero` del video,
  con "Allinea"); se sono su una scheda ci vanno anche i video.
- **Scritte dell'OSD**: **Italiano** o **English**, per esempio ARMATO oppure ARMED. Può
  essere diversa dalla lingua della finestra.
- **Allinea al video del VRX (tempo a zero)**: lascialo **acceso**. Se c'è il video
  del VRX, prima ne crea una copia `…_zero.mp4` che parte da 0 secondi, poi crea
  un OSD che va a tempo con quella copia (vedi il punto 4).
- **Fotogrammi al secondo**: come il video su cui metti l'OSD. **60** per i video del
  VRX e della SD dell'unità aria registrati a 60 fps.

### Passo 4 – Crea OSD

Premi **Crea OSD**. La barra verde mostra l'avanzamento e sotto compare cosa sta
facendo. Ci vuole al massimo più o meno quanto dura il volo: **non ridurre la finestra a
icona**, perché Windows rallenta i programmi nascosti. Alla fine compare **Finito.**
e nell'elenco **fatto: ….osd.mov**.

Con **Apri cartella** apri in Esplora file la cartella dove sono gli OSD.

### Quali file si creano

Se hai lasciato acceso "Allinea", per una registrazione con il video del VRX:

| File | Cosa è |
|---|---|
| `ichnusa_…_zero.mp4` | il video del VRX con il tempo che parte da zero |
| `ichnusa_…_zero.osd.mov` | l'OSD trasparente, a tempo con il `_zero.mp4` |
| `ichnusa_…_zero.osd.csv` / `.osd.conf` | i dati spostati usati per crearlo |

Senza video del VRX, oppure con "Allinea" spento, si crea solo
`ichnusa_….osd.mov`, a tempo con l'inizio della registrazione.

Gli originali non vengono mai modificati.

---

## 4. Nel montaggio (DaVinci Resolve, Kdenlive, Premiere…)

1. Metti il video sulla **traccia 1**:
   - con il video del VRX usa il **`…_zero.mp4`**;
   - con il video della **SD dell'unità aria** (qualità migliore) usa quello.
2. Metti il **`.osd.mov`** sulla **traccia 2**, sopra il video, **all'inizio**.
3. La trasparenza è già nel file: si vede il video sotto e le scritte sopra.
4. Con il video della SD aria può servire spostare l'OSD di qualche frazione di
   secondo. Un buon riferimento è l'orizzonte dell'OSD che gira insieme
   all'immagine in virata.

**Se hai registrato in 4:3** (FORMATO nel menu) lascia il progetto in **16:9**
(1920x1080) e non allargare il video del VRX: resta al centro con una banda nera
per lato, e l'OSD ci cade sopra giusto. Il video della SD dell'unità aria è
sempre 16:9 intero: l'OSD sta nella parte centrale.

Il `.mov` è grande (circa 14 MB al secondo, quasi 1 GB al minuto) perché contiene la trasparenza. Dopo
il montaggio lo puoi cancellare: si ricrea quando vuoi dal `.osd.csv`.

---

## 5. Problemi comuni

| Cosa succede | Cosa fare |
|---|---|
| "Windows ha protetto il PC" | **Ulteriori informazioni → Esegui comunque** |
| "ffmpeg non trovato" | in PowerShell `winget install Gyan.FFmpeg`, poi riapri Ichnusa OSD |
| `ERRORE (codice -1073741515)` | versione vecchia del programma, a cui manca una libreria: lancia l'installatore nuovo |
| "Spazio insufficiente" o "disco FAT32" | scegli in **Salva in** una cartella su un altro disco del PC |
| DaVinci Resolve: "Media Offline" | il file è stato aggiunto prima che fosse finito: aspetta **Finito.**, togli la clip dal progetto e aggiungi di nuovo il `.osd.mov`. Il `.osd.csv` non si apre nel montaggio: serve solo a crearlo |
| L'elenco è vuoto | nella cartella non ci sono `ichnusa_*.osd.csv`: controlla di aver copiato i file `.osd.csv`, e che sul VRX **FILE OSD** fosse **SI** |
| "Video VRX: no" | il `.mp4` non c'è o ha un nome diverso; l'OSD si crea lo stesso, senza "Allinea" |
| "attenzione: … .osd.conf non trovato" | manca il `.osd.conf`: l'OSD usa colori e posizioni predefiniti |
| L'OSD è spostato rispetto al video | sopra il video del VRX usa il `_zero.mp4` con il `_zero.osd.mov`, non mescolarli con gli originali |
| Nel montaggio il video del VRX ha minuti vuoti all'inizio | usa il `_zero.mp4` creato con "Allinea" |

---

## 6. Per chi sviluppa

- La finestra è `tools/ichnusa-osd.ps1`: PowerShell con Windows Forms, niente da
  compilare. Dal progetto si avvia anche con `tools\ichnusa-osd.cmd`.
- Il disegno dell'OSD lo fa `ichnusa-osd-render.exe` (`tools/osd_render.c`, stesso
  codice dell'OSD del VRX), che scrive ProRes 4444 con canale alfa tramite ffmpeg.
- Il tempo a zero lo fa `tools/video-vrx-tempo-zero.ps1`.
- Per creare l'installatore: compila (`tools\build-sim.cmd -NoRun`), poi
  `tools\crea-installatore-osd.cmd`. Il risultato è `build\Ichnusa-OSD-<versione>.exe`
  (IExpress di Windows, niente da scaricare).
