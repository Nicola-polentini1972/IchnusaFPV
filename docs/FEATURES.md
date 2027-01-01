# Ichnusa FPV – main features

🇮🇹 Italiano: [CARATTERISTICHE.md](CARATTERISTICHE.md)

Ichnusa FPV is a custom user interface (OSD and menu) for the **OpenIPC** digital video
system with **wfb-ng**. The air unit keeps the original OpenIPC firmware: radio, video and
error correction are the proven ones. Ichnusa adds what you see on screen and a menu that
controls the whole system from the VRX.

Installation: [FIRST-INSTALLATION.md](FIRST-INSTALLATION.md) (simple, for beginners) and
[INSTALLATION.md](INSTALLATION.md) (full). Ready-made VRX image for
RKDevTool: [VRX-IMAGE.md](VRX-IMAGE.md).

---

## Hardware

| Part | Component |
|---|---|
| **Air unit** | RunCam WiFiLink (SigmaStar SSC338Q, Sony IMX415 sensor, RTL8812EU radio), OpenIPC wfb-ng firmware |
| **VRX** | Radxa ZERO 3 (RK3566, 1 GB RAM, 32 GB eMMC), Debian 11, HDMI output at 1080p or 720p (chosen in the menu) |
| **VRX radios** | two RTL8812EU adapters receiving together |
| **Controls** | VRX 5-way joystick and REC button, or a USB keyboard |

## Video and link

- **5.8 GHz band**, channels **149 to 165** (5745–5825 MHz), 20 MHz wide.
- **Dual-adapter reception**: for every packet the VRX uses the best copy received. More
  range and fewer dropouts.
- **Resolution and fps**: 720p up to 120 fps, 1080p up to 90 fps (30, 60, 90, 120).
  Maximum exposure follows the fps automatically.
- **16:9 or 4:3 aspect ratio**: for 4:3 screens and goggles the camera cuts the sides and
  sends a quarter fewer pixels. Top and bottom show the same as in 16:9, not more. It
  applies to the recordings too, on the VRX and on the air unit SD: the sides cut off
  cannot be recovered when editing. The whole OSD stays inside the 4:3 picture
  and, if it does not fit at the chosen scale, it shrinks by itself. If you change it
  while recording, the recording is closed and a new one starts right away, with its own OSD
  file: about one second is lost. The same goes for resolution and fps.
- **Image rotated by 180°** from the menu, for cameras mounted upside down: recordings are
  rotated too.
- **OpenIPC adaptive link**: bitrate and radio speed (MCS) change on their own with the
  signal, and the bitrate chosen in the menu becomes the maximum. With the adaptive link off
  you pick a fixed MCS (0 to 7).
- **Video bitrate**: 4, 8, 12, 16, 20, 25 Mbps.
- **Output power in milliwatts**: 25, 50, 100, 200, 350, 500 mW. Above 25 mW, the legal
  limit in Europe, the menu shows a `!`.
- **Auto power**: the radio uses less power when the signal is strong and goes straight back
  to the maximum you chose when it weakens. It looks at the received signal, not at the
  distance, so it works without GPS too. If the drone stops hearing the VRX it goes to the
  maximum by itself. It does not increase range: it is meant to disturb others less when you
  fly close.
- **PIT mode**: with the motors disarmed the air unit transmits at minimum power, so it does
  not disturb others in the pits. On arming it goes back to the chosen power by itself.
- **The menu controls the air unit**: channel, video, power, adaptive link, recording and
  microphone are changed from the VRX. A channel change happens on the air unit and the VRX
  together, and if the link does not come back it returns to the previous channel by itself.
- **Find channel**: in about 3 seconds the VRX measures how busy the five channels are and
  suggests the clearest one. Do it on the ground with the **drone off**: at close range its own
  video also spills over the nearby channels. The drone gets the chosen channel when you power
  it on.

## OSD

Everything in panels, over the video:

| Panel | What it shows |
|---|---|
| **Signal** | bars and dBm of both antennas (A1, A2), link quality (LQ %) |
| **Flight time** | minutes:seconds, ARMED / DISARMED |
| **Bitrate & channel** | received Mbps, MCS (adaptive or fixed), resolution and fps, channel and MHz, recovered and lost packets, actual radio power |
| **Battery** | voltage, voltage per cell, current, mAh used |
| **Navigation** | altitude, speed, GPS satellites |
| **Home** | distance and an arrow pointing to the take-off point |
| **REC & MIC** | recording in progress, where (AIR, VRX, AIR+VRX) and for how long, microphone on |
| **Flight mode** | ACRO, ANGLE, RTH, LOITER… colour-coded: white manual, yellow assisted, red emergency |

Also: **artificial horizon**, centre **crosshair** and **flashing warnings** in the centre
(SIGNAL LOST, WEAK SIGNAL, LOW BATTERY, A1 / A2 NOT RECEIVING if one of the two VRX radios stops, MAX ALTITUDE, air unit SD problems).
Below SIGNAL LOST you can read where the drone was, for example **340 m NORTH-EAST OF TAKEOFF**.

**VRX LOST** means the video still arrives but the drone can no longer hear the VRX: it lowers the picture
quality by itself and does not receive commands from the menu. LQ can stay at 100%, because it only measures
what the VRX receives. It is best to fly back. When the link returns, **VRX RESTORED** is shown in green for 3
seconds. It only works with the adaptive link on.

**Greyed-out data** (volts, current, flight mode, altitude, speed, satellites, home): the flight controller has
not answered for more than 2 seconds and those are the **last values received**, not the current ones. The
horizon disappears. The flight time keeps running, because the VRX counts it.

**Customisable from the menu:**
- **style**: panels on the screen edge or **two bars**, top and bottom, leaving the centre
  of the picture clear;
- which panels to show, plus horizon and crosshair;
- position of each panel, at one of 8 points on the screen edge (panels at the same point
  stack one below the other);
- **scale** of the whole OSD from 50 to 150 %, with the same proportions at 1080p and 720p;
- **transparency** of the panel or bar background (0, 25, 50, 75, 100 %);
- text **colour**: white, yellow, cyan, green, orange, pink.

## Alarms

| Alarm | Setting |
|---|---|
| Low battery | 3.20 to 3.80 V per cell |
| Weak signal | LQ below 10 … 90 %, or off |
| Max altitude | 50 to 500 m, or off (default 120 m, the EASA limit) |
| Air unit SD | missing, read-only or full: warning on the ground before take-off |

## Recording

- **Where**: on the **air unit** microSD (full quality, no radio glitches), on the **VRX**
  (what you see, including any glitches), or **both**. The VRX records
  to its own **microSD** if one is in at power-on (take it out and read it on the PC),
  otherwise to internal memory; the menu shows where and how much space is left.
- **When**: from arming to disarming (one file per flight), or always.
- **VRX REC button**: starts or stops recording by hand at any time.
- **Air SD resolution**: same as the transmitted video, or its own 720p or 1080p. For
  example 720p over the air, which is lighter, and 1080p on the SD for editing. Fps and
  aspect ratio are those of the video; at 120 fps the SD records at 720p.
  At 90 fps in 16:9 the camera cannot handle two 1080p videos: if you record on the
  SD at 1080p, the transmitted video drops to 720p by itself (the menu shows it).
- **Air SD bitrate**: 12, 16, 20, 25, 30, 40 Mbps. It is a stream separate from the transmitted
  one: the adaptive link does not lower its quality.
- **Split SD files**: a new file every minute, every ~1 GB or every ~2 GB. The camera
  only splits by time: the menu works out the minutes from the bitrate (at 40 Mbps: 3 and 7 minutes).
  Shorter files = less video lost if the battery comes off while recording.
- Air unit **microphone** in the recordings, with volume.
- **OSD for editing**: while recording, the VRX saves the OSD data 10 times per second. On
  the PC `ichnusa-osd-render` redraws it as a **transparent** video, to put over the air SD
  video in DaVinci Resolve, Premiere or Final Cut. It can be turned off in RECORDING → OSD FILES.
  To do it without commands there is **Ichnusa OSD**, a Windows program with a window and an
  installer ([guide](ICHNUSA-OSD-EN.md)).
- **Media manager** from the goggles: list of the videos on the VRX and on the air unit SD
  (date, time, size, free space), delete one video (ENTER twice) or all of them. The video
  being recorded cannot be deleted. On the VRX the video and the OSD files of the same
  flight are deleted together; on the air unit only the camera videos.
- **Player in the goggles** for the VRX videos: PLAY from the video page, bar with time and
  progress, ENTER pause, LEFT/RIGHT ±10 s, REC to exit. Real speed (the same decoding as the
  live video). It does not start with the drone armed, and if the drone arms during playback
  the live video comes back at once. The air unit videos stay on its SD: watch them on the PC.

## Settings backup

Menu **SYSTEM → SETTINGS BACKUP**: it needs a microSD in the VRX.

- **SAVE TO MICROSD**: all models, language, HDMI output, channel and pairing keys, in the file
  `Ichnusa/impostazioni-vrx.tar.gz`. The previous backup is kept next to it
  (`impostazioni-vrx-precedente.tar.gz`). The GPS positions of the flights are **not** included.
- **RESTORE FROM MICROSD** (ENTER twice): puts everything back and restarts the interface, about
  3 seconds without video. A damaged or incomplete backup is refused without touching anything.
- **UNDO RESTORE**: goes back to how it was before.

| What was reinstalled | What to do |
|---|---|
| **VRX** | RESTORE: models, channel and keys come back, and the drone reconnects without pairing again |
| **Air unit** | from the PC, Ichnusa Installer VTX: it puts the VRX key back. The VRX sends the settings again as soon as they connect |
| **Both** | the VRX first, then the air unit |

- If the drone is already connected, keys and channel stay as they are: the rest is restored.
- Changes made by hand in the air unit files are not in the backup.
- **The backup contains the link keys: do not publish it or lend it.**

## Last position

To find a drone that crashed or landed far away: menu **LAST POSITION**. The drone needs a GPS
connected to the flight controller (INAV, Betaflight or ArduCopter).

- Distance and direction from the take-off point, altitude, speed and direction of movement, and
  how long ago the position arrived.
- 12-character **Google Maps code**, for example `8FFF64CC+2M9`: type it in the Google Maps
  search box, it marks a square of about 3 metres. The coordinates are shown too.
- Large **QR code**, handy with a monitor: point your phone at it and the map opens. Any key
  closes it.
- The **last 5 flights** are kept, even with the VRX switched off. It is saved automatically every
  10 seconds in flight and immediately when the signal is lost. After a restart it reads BEFORE THE
  REBOOT instead of the minutes.
- It is the last position **received**: if the signal is lost in flight, the drone may have come
  down further on. Start from there and search in the direction shown by WAS MOVING AT.

## Video on a phone

- An **Android** phone connected to the VRX with a USB cable (USB tethering) receives the same
  video, without OSD, for spectators. Recommended app: **QGroundControl**.
- The pilot's HDMI video is not affected.

## Audio

- Air unit microphone (only while recording), adjustable volume.
- Audio on the VRX **HDMI** output, only while recording, amplified and with a limiter.

## Models

- Up to **8 models**, one per drone, each with all its own settings (channel, power, video,
  OSD, alarms, recording…).
- Names up to 12 characters; new model copies the active one; delete with confirmation.

## Flight controllers

Telemetry read directly from the flight controller, detected automatically:

| Flight controller | Protocol |
|---|---|
| **INAV** | MSP v2 |
| **Betaflight** | MSP v2 |
| **ArduCopter** | MAVLink |

## Menu

```
SETTINGS
├── AIR UNIT   video, link (channel, find channel, power, auto power, pit, adaptive link, MCS, bitrate), microphone
├── VRX        OSD (look, visible elements, positions), alarms, audio on HDMI,
│              HDMI resolution (1080p / 720p)
├── LAST POSITION  where the drone was: distance, direction, Google Maps code, QR
├── SYSTEM     models, language, pairing, settings backup, restart
└── EXIT
```

- **Language**: Italian or English (LINGUA / LANGUAGE), for menu and OSD.
- **VRX restart** from the SYSTEM menu, with confirmation; settings are saved first.
- Semi-transparent background: the video stays visible behind it.
- Settings are saved automatically when the menu closes and survive power-off.

## Installation and system

- **Ready-made VRX image** to write with **RKDevTool**. On first boot the system grows to
  fill the whole memory and creates new keys, different for every VRX.
- **Windows simulator** to try the menu and OSD without hardware.

## Legal notes

In Italy and Europe the licence-free 5.8 GHz band is limited to **25 mW EIRP**. Choose
channel and power within the limits of your own country.
