# Ichnusa OSD – guide

*Italiano: [ICHNUSA-OSD.md](ICHNUSA-OSD.md)*

**Ichnusa OSD** is a small Windows program that creates the **transparent OSD** of
your flights (`.osd.mov` files). In your video editor you put it over the video
and get the same overlay you saw in the goggles: battery, signal, flight time,
altitude, horizon…

The video stays clean. The OSD is a separate file, so in the edit you can choose
whether to show it, move it or remove it.

---

## 1. What you need

- A PC with **Windows 10 or 11**.
- **ffmpeg** (free). If it is missing, the installer offers to install it.
- The files recorded by the **Ichnusa VRX** with **RECORDING → OSD FILES = YES**:
  - `ichnusa_YYYY-MM-DD_hh-mm-ss.osd.csv`: the OSD data
  - `ichnusa_YYYY-MM-DD_hh-mm-ss.osd.conf`: OSD colours, positions and scale
  - `ichnusa_YYYY-MM-DD_hh-mm-ss.mp4`: the VRX video, if you also recorded on the VRX

---

## 2. Installation

1. Double-click **`Ichnusa-OSD-<version>.exe`**.
2. If Windows shows **"Windows protected your PC"**, click **More info** and then
   **Run anyway**. This happens because the file is not signed.
3. Confirm with **OK**. The program goes to
   `%LOCALAPPDATA%\Programs\Ichnusa OSD` and needs no administrator rights.
4. If **ffmpeg** is missing, the installer asks whether to install it with winget
   (about 100 MB). Answer **Yes**: a window opens, and if it asks you to accept the
   terms, you answer.
5. When it finishes, the **Ichnusa OSD** icon is in the **Start menu** and on the
   **desktop**.

**Updating:** run the installer of the new version. It replaces the files, and you
don't need to uninstall first.

**Uninstalling:** **Settings → Apps → Installed apps → Ichnusa OSD → Uninstall**.
Your videos and `.osd.mov` files are not touched.

**Language:** the window is in Italian if Windows is in Italian, otherwise in English.
Change it with the **Italiano / English** box at the top right; the choice is remembered.

---

## 3. How to use it

### Step 1 – Copy the files from the VRX

Turn off the VRX, take out the **microSD** and put it in the PC. From the
**`Video`** folder, copy the `ichnusa_….mp4`, `.osd.csv` and `.osd.conf` files to
a folder, for example `D:\Flights\2026-12-14`.

You can also choose the `Video` folder of the microSD directly: the program copies the
files to the **Videos → Ichnusa OSD** folder of the PC (or to the one you choose in
**Save to**) by itself and creates the OSD there. It would not fit on the card, which often does not accept files over 4 GB, about
4 minutes of OSD.

Without a microSD in the VRX, the files are in its internal memory, in
`/home/radxa/Video`, and are copied over the network.

### Step 2 – Open Ichnusa OSD and choose the folder

Open **Ichnusa OSD** and choose the folder in one of these ways:
- **drag** the folder into the window;
- use the **Browse…** button;
- type the path in **Folder** and press **Enter**.

The list of recordings found appears:

| Column | Meaning |
|---|---|
| **Recording** | recording name (date and time) |
| **Duration** | how long the OSD lasts |
| **VRX video** | **yes** if the VRX `.mp4` video is next to it |
| **OSD .mov** | `done: …` if the OSD has already been created |

Recordings without an OSD are already ticked. **Select all** ticks
them all.

### Step 3 – Choose where to save and the options

- **Save to**: the folder where the OSD goes. Usually there is no need to change it: it is
  the same folder as the files, or **Videos → Ichnusa OSD** if the files are on a card. To
  change it use **Browse…** next to it; the choice is remembered. To go back to automatic,
  empty the box and press **Enter**. If the files are on the PC, only the OSD goes there
  (and the `_zero` copy of the video, with "Align"); if they are on a card, the videos go
  there too.
- **OSD language**: **Italiano** or **English**, for example ARMATO or ARMED. It can differ
  from the language of the window.
- **Align to the VRX video (time to zero)**:
  leave it **on**. If the VRX video is there, it first makes a copy `…_zero.mp4`
  that starts at 0 seconds, then creates an OSD that is in time with that copy
  (see section 4).
- **Frames per second**: the same as the video you put the
  OSD on. **60** for VRX and air-unit SD videos recorded at 60 fps.

### Step 4 – Create OSD

Press **Create OSD**. The green bar shows the progress, and the box below shows what
it is doing. It takes about as long as the flight at most: **don't minimise the window**,
because Windows slows down hidden programs. When it finishes you see
**Done.**, and the list shows **done: ….osd.mov**.

**Open folder** opens the folder with the OSDs in File Explorer.

**Guide** opens this guide.

### Which files are created

With "Align" on, for a recording that has the VRX video:

| File | What it is |
|---|---|
| `ichnusa_…_zero.mp4` | the VRX video, with its time starting from zero |
| `ichnusa_…_zero.osd.mov` | the transparent OSD, in time with the `_zero.mp4` |
| `ichnusa_…_zero.osd.csv` / `.osd.conf` | the shifted data used to create it |

Without the VRX video, or with "Align" off, only `ichnusa_….osd.mov` is created,
in time with the start of the recording.

The originals are never changed.

---

## 4. In the video editor (DaVinci Resolve, Kdenlive, Premiere…)

1. Put the video on **track 1**:
   - for the VRX video, use the **`…_zero.mp4`**;
   - for the **air-unit SD** video (better quality), use that one.
2. Put the **`.osd.mov`** on **track 2**, above the video, **at the start**.
3. The transparency is already in the file: you see the video underneath and the
   overlay on top.
4. With the air-unit SD video you may need to shift the OSD by a fraction of a
   second. A good reference is the OSD horizon turning together with the picture
   in a bank.

**If you recorded in 4:3** (ASPECT RATIO in the menu) keep the project in **16:9**
(1920x1080) and do not stretch the VRX video: it stays centred with a black band on
each side, and the OSD falls exactly on it. The air-unit SD video is always full
16:9: the OSD stays in its central part.

The `.mov` is large (about 14 MB per second, almost 1 GB per minute) because it carries transparency.
After editing you can delete it; you can recreate it any time from the `.osd.csv`.

---

## 5. Common problems

| What happens | What to do |
|---|---|
| "Windows protected your PC" | **More info → Run anyway** |
| "ffmpeg not found" | in PowerShell run `winget install Gyan.FFmpeg`, then reopen Ichnusa OSD |
| `ERRORE (codice -1073741515)` (error) | old version of the program with a missing library: run the new installer |
| "Not enough space" or "FAT32 disk" | in **Save to**, choose a folder on another disk of the PC |
| DaVinci Resolve: "Media Offline" | the file was added before it was finished: wait for **Done.**, remove the clip from the project and add the `.osd.mov` again. The `.osd.csv` does not open in the editor: it is only used to create it |
| The list is empty | there are no `ichnusa_*.osd.csv` files in the folder: check that you copied the `.osd.csv` files and that **OSD FILES** was **YES** on the VRX |
| "VRX video: no" | the `.mp4` is missing or has a different name; the OSD is still created, without "Align" |
| "warning: … .osd.conf not found" | the `.osd.conf` is missing: the OSD uses default colours and positions |
| The OSD is out of time with the video | over the VRX video, use the `_zero.mp4` with the `_zero.osd.mov`; don't mix them with the originals |
| In the editor the VRX video has empty minutes at the start | use the `_zero.mp4` created with "Align" |

---

## 6. For developers

- The window is `tools/ichnusa-osd.ps1`: PowerShell with Windows Forms, nothing to
  compile. From the project it also starts with `tools\ichnusa-osd.cmd`.
- The OSD is drawn by `ichnusa-osd-render.exe` (`tools/osd_render.c`, the same code
  as the VRX OSD), which writes ProRes 4444 with alpha through ffmpeg.
- Time to zero is done by `tools/video-vrx-tempo-zero.ps1`.
- To build the installer: compile (`tools\build-sim.cmd -NoRun`), then run
  `tools\crea-installatore-osd.cmd`. The result is `build\Ichnusa-OSD-<version>.exe`
  (Windows IExpress, nothing to download).
