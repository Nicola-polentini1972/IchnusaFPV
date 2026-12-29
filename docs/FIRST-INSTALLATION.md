# Ichnusa FPV – First installation (simple guide)

🇮🇹 Italiano: [PRIMA-INSTALLAZIONE.md](PRIMA-INSTALLAZIONE.md)

This guide is for people installing Ichnusa FPV **for the first time** with no experience of
Linux or commands. It uses the ready-made files: nothing to compile.

| Step | What you do |
|---|---|
| 1 | check the downloaded files |
| 2 – 3 | **VRX:** write the image, first boot and password |
| 4 | **air unit:** firmware and pairing with the VRX, with **Ichnusa Installer VTX** |
| 5 | connect the flight controller |
| 6 | final check |

- **Time:** about one hour, mostly waiting.
- **How to read it:** do the steps **in order**, one at a time. Each step says what you must
  see at the end: if you don't see it, **stop** and ask for help before going on.
- **More details:** the full guide is [INSTALLATION.md](INSTALLATION.md).
- **Language:** the interface starts in Italian. To switch to English: open the menu with the
  joystick centre, go to **SISTEMA → LINGUA / LANGUAGE** and change it with left/right. The
  menu names in this guide are the English ones.

> **Note.** With Ichnusa Installer VTX (step 4) **writing the firmware** has not been tested
> from scratch on a new unit yet; pairing has. Everything else is what we use on our own setup.

---

## What you need

**Hardware**

- [ ] **Air unit** RunCam WiFiLink 2, with its **antenna** and a **microSD card** (for
      recordings)
- [ ] **VRX** Radxa ZERO 3 with two radios, **HDMI** screen or goggles, joystick
- [ ] **PC** with Windows 10 or 11
- [ ] home **router** (your Internet one is fine)
- [ ] a **network cable** (Ethernet) for the air unit
- [ ] a **USB–Ethernet adapter** for the VRX, plus a second network cable
- [ ] a **USB-C data cable** (not charge-only) between the PC and the VRX

**Programs to download on the PC**

| Program | Where from | What it is for |
|---|---|---|
| **RKDevTool** and **DriverAssitant** | Radxa / Rockchip website | writing the image to the VRX |
| loader `rk356x_spl_loader_ddr1056_v1.10.111.bin` | together with RKDevTool (the same one used for Ruby) | needed by RKDevTool |
| **7-Zip** | https://www.7-zip.org | opening the `.xz` file |
| **Git for Windows** | https://git-scm.com | includes **Git Bash**, the window where you paste the few commands of steps 1 and 3 |

**Ichnusa files** (from the **releases** page on GitHub)

- [ ] `ichnusa-vrx-X.Y.Z.img.xz` and `ichnusa-vrx-X.Y.Z.img.xz.sha256` (the VRX; `X.Y.Z` is the
      version, for example `ichnusa-vrx-1.6.0.img.xz`: take the newest)
- [ ] `unit-air-ssc338q-YYYYMMDD.tgz` (the air unit firmware; `YYYYMMDD` is the date)
- [ ] `Ichnusa-Installer-VTX-X.Y.Z.exe` (the program that installs the air unit; on Linux
      `ichnusa-installer-vtx-X.Y.Z-linux.sh`)

Put all the Ichnusa files in **one folder**, for example `Desktop\ichnusa`.

> **First of all, two rules.**
> 1. **Never power the air unit without its antenna:** the radio can be damaged.
> 2. **Law:** in Italy and the EU, on 5.8 GHz you may transmit at most **25 mW**. Ichnusa
>    starts at 25 mW; the menu allows more but marks it with `!`. The pilot is responsible.

### How to use Git Bash (needed in steps 1 and 3)

1. Open the folder with the Ichnusa files, right-click on an empty space →
   **Show more options** → **Open Git Bash here**.
2. To paste a command: **right-click → Paste** (or `Shift + Insert`), then **Enter**.
3. When it asks for a **password**, type it and press Enter: **nothing appears** while you
   type, that is normal.
4. The first time you connect to a device it asks
   `Are you sure you want to continue connecting (yes/no)?`: type `yes` and Enter.

### How to find the IP address (needed in step 3)

Every device connected to the router has an address, like `192.168.1.25`. You find it in the
router's page (usually `http://192.168.1.1`), under **Connected devices** (or "DHCP",
"Local network"). In the commands below:

- `IP_VRX` = address of the VRX (its name usually contains `radxa` or `ruby`).

Replace it with the real numbers, **without** leaving spaces. In step 4 the installer finds
the VRX and air unit addresses by itself.

---

## Step 1 – Check the downloaded files

In the files folder open Git Bash and paste (put the version you downloaded in place of
`X.Y.Z`, for example `1.6.0`):

```bash
sha256sum -c ichnusa-vrx-X.Y.Z.img.xz.sha256
```

✅ **You must see:** `ichnusa-vrx-X.Y.Z.img.xz: OK`.
❌ If it says `FAILED`, the file is damaged: download it again.

Then, with **7-Zip**, extract `ichnusa-vrx-X.Y.Z.img.xz` (right-click → 7-Zip → Extract Here).
You get `ichnusa-vrx-X.Y.Z.img` (about 8 GB).

---

## Step 2 – VRX: write the image

> Everything on the VRX is erased (Ruby too, if it was there).

1. Install the driver: open **DriverAssitant** → `DriverInstall.exe` → **Install Driver**.
2. With the **VRX off**, hold down the **maskrom** button of the Radxa ZERO 3 and, still
   holding it, connect the USB-C cable to the PC. Then release it.
3. Open **RKDevTool**. At the bottom it must say **Found One MASKROM Device**.
4. **Download Image** tab: leave only two rows ticked and fill them in like this (to choose the
   file, click in the **Path** column):

   | # | Storage | Address | Name | Path |
   |---|---|---|---|---|
   | 1 | | `0x00000000` | Loader | `rk356x_spl_loader_ddr1056_v1.10.111.bin` |
   | 2 | EMMC | `0x00000000` | | `ichnusa-vrx-X.Y.Z.img` |

5. Tick **Write by Address**. ⚠️ Without this tick RKDevTool closes by itself, without saying
   anything.
6. Press **Run** and wait (a few minutes).

✅ **You must see:** `Download image OK` on the right. Unplug the USB-C cable from the PC.

---

## Step 3 – VRX: first boot and password

1. Connect the screen (or goggles) to the VRX **HDMI**, the **USB–Ethernet adapter** with the
   cable to the router, then the **power**.

   > **How to power the VRX.** For the RunCam WiFiLink-RX use the **round jack** (5.5 × 2.1 mm):
   > **9–30 V**, that is a **3S to 6S** LiPo, with the supplied XT60 cable. The USB-C port is for
   > data: **do not power it from a USB charger**. If your VRX is a different model, follow its
   > own instructions: the wrong voltage destroys it.

2. The first boot takes **one minute longer** than usual: the VRX sets itself up and creates
   its **link key** (needed in step 4).

✅ **You must see:** the **Ichnusa logo** and then the OSD screen (no video: the air unit is not
there yet).

3. Change the VRX password. Find `IP_VRX` in the router, then in Git Bash:

   ```bash
   ssh radxa@IP_VRX
   ```

   It asks for the factory password of the image (for Radxa images it is usually `radxa`).
   Once you are in, type:

   ```bash
   passwd
   ```

   It asks for the current password, then the new one twice. **Write it down.** Then type
   `exit`.

---

## Step 4 – Air unit: firmware and pairing (Ichnusa Installer VTX)

**Ichnusa Installer VTX** does everything by itself: it installs the firmware on the air unit
and gives it the **same key** as the VRX, so they can talk. You only type the passwords, accept
the air unit licence and confirm: **you don't have to create or copy any key**.

1. Screw the **antenna** onto the air unit. Connect the **network cable** to the router, then
   the power (from the drone battery or a power supply). The **VRX** stays on and connected to
   the router, as in step 3.
2. Wait one minute, then open **`Ichnusa-Installer-VTX-X.Y.Z.exe`** (best in the same folder
   as the firmware).
   If Windows says **"Windows protected your PC"**: **More info → Run anyway** (the program is
   not signed).
3. Top right you can choose the language: **Italiano / English**.
4. Check the window:
   - **1. Firmware:** the file `unit-air-ssc338q-YYYYMMDD.tgz` must be there; if it is empty,
     **Browse...** and choose it;
   - **2. Air unit and VRX:** it finds the addresses by itself. If one is missing, type it,
     taken from the router page.
5. Press **3. INSTALL AND PAIR** and follow the messages:
   - a **black window** opens: type the **VRX** password (the one from step 3) and Enter.
     Nothing appears while you type: that is normal;
   - then comes the **air unit**. If it is new, its setup page opens (see below); otherwise
     another black window asks for its password. It is the one you chose; with an old OpenIPC,
     never set up, it may be `12345`;
   - the installer checks that it is the right unit and **saves a copy of its memory** in
     **Documents\Ichnusa FPV** (only needed if something ever goes wrong);
   - it asks for **confirmation** before writing the firmware: answer **Yes**.
     ⚠️ From here, for a few minutes, **do not unplug** the air unit power;
   - after the reboot the air unit is erased and must be **set up once**: press OK and its page
     opens in the browser. Read the licence of Majestic (the video software: free for personal
     and noncommercial use) and, if you agree, accept it. Then **choose your own password** and
     **write it down**;
   - go back to the installer: it notices by itself and opens a black window. Type the password
     you have just chosen;
   - at the end it copies the VRX key and waits for them to link.

✅ **You must see:** **DONE** in the window and, in the goggles, the **camera video** with the
OSD on top.
❌ **If it stops:** the message says why and nothing wrong has been written. The
**Backups and log** button opens the folder with the log (`installer-vtx.log`): send it to
whoever is helping you.

> **Air unit already installed**, or video gone after changing the VRX: open the installer and
> press **Pair only** (it only copies the key, in one minute).
>
> **On Linux:** `bash ichnusa-installer-vtx-X.Y.Z-linux.sh` does the same steps in the terminal.
>
> **By hand**, without the installer (Companion or SSH): [full guide](INSTALLATION.md#3-air-unit).
>
> The memory copy in Documents\Ichnusa FPV also contains your keys: keep it to yourself,
> **don't give it to anyone** or put it on the Internet.

> ⚠️ **Do not accept the updates offered by OpenIPC** (air unit web page, Companion, or
> `sysupgrade` without a file): they put the official firmware in place of the Ichnusa one. You
> lose the power and PIT control from the menu and the management of the files on the SD card, the
> telemetry in the OSD may disappear, and an untested version may even fail to restart. Update
> the air unit only with a new Ichnusa `unit-air-ssc338q-YYYYMMDD.tgz` and the installer. If the
> update has already started, **do not unplug the power**: when it ends, put the Ichnusa firmware
> back with **INSTALL AND PAIR**.

From now on the network cable is no longer needed: the air unit and the VRX talk over the
radio.

> **Changing the key later, without a PC:** once the air unit and the VRX already see each
> other, the goggles menu **SYSTEM → PAIR AIR UNIT** (drone disarmed, ENTER twice) creates a new
> key and puts it on both. After about 15 seconds **DONE** appears. If something goes wrong
> (**FAILED**), within a minute they go back to the previous key by themselves.

---

## Step 5 – Connect the flight controller

To see battery, GPS and flight mode, the air unit must read the flight controller (FC).

1. **Wires:** connect a free serial port (UART) of the FC to the serial port of the air unit:
   **FC TX → unit RX**, **FC RX → unit TX**, and a common **GND**. The air unit pins are in the
   RunCam manual.
2. **FC settings** on the port used, speed **115200**:

   | FC | Where | What |
   |---|---|---|
   | **INAV** or **Betaflight** | Configurator → **Ports** | enable **MSP** on that UART |
   | **ArduCopter** | Mission Planner → **Parameters** | `SERIALn_PROTOCOL = 2` (MAVLink 2) and `SERIALn_BAUD = 115` |

✅ **You must see:** in the OSD the battery voltage, the number of satellites and the flight
mode.

---

## Step 6 – Final check (without propellers!)

With the **propellers removed**, power the drone and the VRX and check in the goggles:

- [ ] smooth video with the OSD on top;
- [ ] with the drone disarmed, in the statistics box: **PIT – MIN POWER** (the radio is at
      minimum while you are on the ground);
- [ ] battery, satellites and flight mode;
- [ ] **MCS … ADAPTIVE** changing by itself after a few seconds;
- [ ] **ENTER** (joystick centre) opens the menu, **REC** goes back;
- [ ] in the menu **AIR UNIT → LINK → POWER** shows **25 mW** (the legal limit);
- [ ] when arming the drone: the power goes back to the flight value and, if you set it,
      recording starts (**REC**).

**How to place the VRX before flying** (better reception without raising the power):

- **HDMI cable away from the antennas:** let it hang straight down and hold it with a zip tie.
  Close to the antennas it disturbs reception. Keep the power cable away too;
- **wide face of the VRX towards the flying area**, not the narrow side: the short cap antennas
  hear little in the direction of their tip;
- VRX up high, for example on a tripod, with a clear view;
- screen **connected and on**: without a screen the VRX does not record and the menu does not work.

Done: have a good flight! 🎉

---

## If something goes wrong

| What happens | What to do |
|---|---|
| I can't find the IP in the router | wait a minute and refresh the page; check the network cable and that the device is on |
| RKDevTool does not find the VRX | redo step 2.2 holding **maskrom** while you connect the cable; try another USB-C cable (it must be a data cable) |
| RKDevTool closes by itself | the **Write by Address** tick is missing (step 2.5) |
| The installer does not find the air unit or the VRX | check they are on and connected to the router; type the address from the router page |
| The black window asks for the password again or closes | wrong password: the installer asks whether to try again. Type slowly, remembering that nothing appears |
| No video after step 4 | check the antennas; open the installer and press **Pair only**; restart the VRX and the air unit |
| The signal drops early in flight | place the VRX as in step 6: HDMI cable away from the antennas and wide face towards the drone; check that the antennas are screwed on tightly (with everything off) |
| The video disappears after a while on the bench | the air unit gets too hot without airflow: the OSD says **AIR UNIT HOT**. Switch it off for a few minutes and keep it ventilated |
| Video but no battery/GPS | check the TX/RX wires (crossed) and MSP or MAVLink at 115200 (step 5) |
| `Permission denied` in Git Bash | wrong password: try again slowly, remembering that nothing appears while you type |

For everything else: [full guide](INSTALLATION.md), section 7 "Common problems".
