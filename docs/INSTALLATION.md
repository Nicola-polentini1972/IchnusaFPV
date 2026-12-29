# Ichnusa FPV – Installation guide

🇮🇹 Italiano: [INSTALLAZIONE.md](INSTALLAZIONE.md)

> **First time and little experience?** There is a simple step-by-step guide that uses the
> ready-made files: [FIRST-INSTALLATION.md](FIRST-INSTALLATION.md).

This guide explains how to install Ichnusa FPV on a new air unit and a new VRX.
The steps are the ones used on the development setup (December 2026). A complete
installation from scratch on different hardware has not been repeated yet: if a step
does not go as described, stop and check before going on.

Commands, file names and backup names (such as `.prima-di-ichnusa`, "before Ichnusa") are
written exactly as they must be typed, so some of them stay in Italian. Menu labels are given
as they appear with the menu language set to English.

## Contents

1. [What you need](#1-what-you-need)
2. [How the system works](#2-how-the-system-works)
3. [Air unit](#3-air-unit)
4. [VRX](#4-vrx)
5. [PC: OSD video for editing](#5-pc-osd-video-for-editing)
6. [Final check](#6-final-check)
7. [Common problems](#7-common-problems)
8. [Going back](#8-going-back)

---

## 1. What you need

| Part | Model tested | Notes |
|---|---|---|
| Air unit | RunCam WiFiLink 2 (SigmaStar SSC338Q, IMX415 sensor, RTL8812EU radio) | microSD for recordings (tested with 32 GB) |
| VRX | Radxa ZERO 3 (RK3566, 1 GB RAM, eMMC) with Debian 11 | two USB RTL8812EU radios, HDMI out, 5-way joystick + REC button |
| Flight controller | INAV, Betaflight or ArduCopter | connected to the air unit serial port (ttyS2, 115200) |
| PC | Windows 10/11 | only needed for installation and video editing |

You also need:
- a **home network** (router) to connect the air unit and the VRX with an Ethernet cable
  during installation;
- **Git for Windows** on the PC (https://git-scm.com), which includes **Git Bash**: all the
  commands in this guide are typed in Git Bash, in the project folder. Do not use
  PowerShell to copy files to the air unit: it changes the bytes of binary files and accented
  letters;
- an **SSH key** on the PC (`ssh-keygen -t ed25519` in Git Bash, if you don't have one yet).

> **Warning – law.** In Italy and the European Union, channels 149–165 (5.7 GHz) are free to
> use only up to **25 mW EIRP**. The menu allows up to 500 mW and marks it with a `!` next to
> the value: the pilot is responsible for the chosen power.

> **Warning – VRX power.** The RunCam WiFiLink-RX is powered from the round jack
> (5.5 × 2.1 mm) with **9–30 V**, that is a 3S to 6S LiPo. The USB-C port is for data: do not
> power it from a USB charger. Other VRX models may need a different voltage: follow their
> own instructions.

> **Warning – firmware.** Changing the air unit firmware can make it unusable if something
> goes wrong (power loss, wrong file). **Always** make the flash backup (step 3.1) before
> starting.

---

## 2. How the system works

```
 AIR UNIT (OpenIPC wfb-ng)                            VRX (Radxa ZERO 3)
 ─────────────────────────────                        ──────────────────────────────────
 camera ─► majestic ─► wfb-ng ════ 5.8 GHz radio ════► wfb-ng ─► PixelPilot + Ichnusa ─► HDMI
 FC ─► mavfwd ───────► wfb-ng ════                  ══► telemetry ──┘    (video + OSD + menu)
 alink_drone ◄═══════════════════ link quality ══════ alink_gs
 ichnusa-cmd ◄═══════════════════ menu settings ═════ Ichnusa  (tunnel 10.5.0.1 ↔ 10.5.0.10)
 ichnusa-txpower ════════════════ real TX power ════► Ichnusa
 ichnusa-files ◄═════════════════ list/delete SD videos ═ Ichnusa (MEDIA MANAGER)
```

- **Air unit:** original OpenIPC wfb-ng firmware. Ichnusa only adds four small scripts
  (`air/`) that apply the menu settings, report the real TX power, and list or delete the
  videos on the SD card.
- **VRX:** wfb-ng (receiver), alink_gs (ground side of the adaptive link) and PixelPilot
  (video decoding). The Ichnusa interface is compiled **inside** PixelPilot.
- **PC:** the `ichnusa-osd-render` program turns the OSD files saved by the VRX into a
  transparent video to put over the recordings.

---

## 3. Air unit

Connect the air unit to the home network with the Ethernet cable and find its IP address
in the router's page. In the examples it is `192.168.1.7`: replace it with yours.

> **Easiest way: Ichnusa Installer VTX** (`Ichnusa-Installer-VTX-X.Y.Z.exe` on the releases
> page; on Linux `ichnusa-installer-vtx-X.Y.Z-linux.sh`). It does by itself, in this order,
> what follows in this step: finds the air unit and the VRX on the network, checks it is an
> SSC338Q, saves the flash backup (3.1) in Documents\Ichnusa FPV, uploads
> `unit-air-ssc338q-YYYYMMDD.tgz` with an MD5 check and writes it (case 1 or case 2 below,
> bootloader fix included), finds the unit again after the reboot, opens its first
> setup page (licence and password are up to the user) and copies the VRX key (3.3). **Pair
> only** does just the last step. It logs in with its own
> SSH key (`%LOCALAPPDATA%\Ichnusa FPV\installer-vtx`): passwords are typed only once.
> Step-by-step use: [FIRST-INSTALLATION.md](FIRST-INSTALLATION.md), step 4. Built with
> `tools\crea-installer-vtx.cmd [firmware.tgz]` (with the firmware, it goes inside the exe).
> *Pairing tested; writing the firmware not yet tested with the installer.*

> ⚠️ **Do not accept the updates offered by OpenIPC** (air unit web page, Companion, or
> `sysupgrade` without a file): they put the official firmware in place of the Ichnusa one. You
> lose the power and PIT control from the menu and the management of the files on the SD card, the
> telemetry in the OSD may disappear, and an untested version may even fail to restart. Update
> the air unit only with a new Ichnusa `unit-air-ssc338q-YYYYMMDD.tgz` and the installer. If the
> update has already started, **do not unplug the power**: when it ends, put the Ichnusa firmware
> back with **INSTALL AND PAIR**.

> **Quick way:** the ready-made air unit firmware, `unit-air-ssc338q-YYYYMMDD.tgz` (on the
> GitHub releases page), contains the stock OpenIPC wfb-ng firmware for the RunCam WiFiLink
> **plus** the Ichnusa scripts and the telemetry already set up: it replaces steps 3.2, 3.4,
> 3.5 and 3.6. You still need the flash backup (3.1, before anything else) and the link key
> (3.3).
>
> **How to install it depends on what is already on the air unit.** To find out:
> `ssh root@192.168.1.7 "cat /proc/mtd"` (with the RunCam or Ruby firmware, or from the
> command tab of Companion).
>
> **Case 1: the list has NO `"firmware"` partition** (new unit, RunCam or Ruby firmware).
> Install with **OpenIPC Companion**: Firmware tab, local file
> `unit-air-ssc338q-YYYYMMDD.tgz`. Companion uses the two files inside it, kernel and rootfs.
> Or by hand as in step 3.2, with the files from this package. *Not tested yet with this
> package; it is the same path as step 3.2, which was tested starting from the Ruby firmware.*
>
> **Case 2: the list has `"firmware"`** (recent OpenIPC already installed, "split" flash
> layout). **Companion does not work:** it stops at 40% without writing anything, even with
> the official OpenIPC firmware. These units can only be updated with the `firmware.bin` file
> inside the package, and Companion cannot send it. It is done over SSH, in two steps.
>
> 1. **Once only**, fix the bootloader. RunCam writes the rootfs size there as a variable
>    (`${rootmtd}`) and the OpenIPC update program does not understand it. Write the number
>    in place of the variable (same value):
>
>    ```bash
>    ssh root@192.168.1.7 'fw_printenv rootmtd; fw_setenv bootargs "$(fw_printenv -n bootargs | sed "s/\${rootmtd}(rootfs)/8192k(rootfs)/")"; fw_printenv bootargs'
>    ```
>
>    `rootmtd` must be `8192k` and the last line must show `8192k(rootfs)` (or already
>    `-(firmware)`, if the fix had been done before). If `bootargs` does not contain
>    `${rootmtd}` the command changes nothing.
>
> 2. **Every time**, upload the package and update:
>
>    ```bash
>    ssh root@192.168.1.7 "cat > /tmp/fw.tgz" < unit-air-ssc338q-YYYYMMDD.tgz
>    ssh root@192.168.1.7 "sysupgrade --archive=/tmp/fw.tgz --force_ver -n -z"
>    ```
>
>    `sysupgrade` picks `firmware.bin` by itself and, the first time, switches the bootloader
>    to the split layout. It writes from RAM: the SSH connection closes and you can follow the
>    progress at `http://192.168.1.7/`. At the end the unit reboots by itself. This also works
>    for future updates, including the official OpenIPC firmware.
>
> **In both cases** the old air unit settings are erased. After the reboot:
> - SSH warns "host key changed": the unit has new keys. Remove the old line with
>   `ssh-keygen -R 192.168.1.7`, only if you are sure it is your own unit, just updated;
> - at the first login with `ssh root@192.168.1.7` you choose the root password;
> - copy the PC's SSH key, as at the end of step 3.2;
> - copy the link key from the VRX (3.3): until then there is no video, because the unit has
>   the **stock** OpenIPC key.
>
> At first boot OpenIPC sets up video, radio and adaptive link by itself.
>
> The file is built with `air/crea-firmware.sh` (Linux or WSL, with squashfs-tools and
> fakeroot) from a firmware with a **kernel from 8 Dec 2026 or newer**, for example the previous
> `unit-air-ssc338q-20261211.tgz`: it only adds the Ichnusa files, no keys or passwords.
> ⚠️ With the kernel of `ssc338q_wfbng_runcam-wifilink-nor.tgz` from 20 Nov 2026 a unit with the
> "split" flash (case 2) does not restart: the script and the installer refuse it.

### 3.1 Flash backup (before anything else)

The flash is 16 MB. Copy all of it to the PC, one partition at a time (Git Bash):

```bash
mkdir -p ~/Desktop/backup-unita-aria && cd ~/Desktop/backup-unita-aria
ssh root@192.168.1.7 "cat /proc/mtd" > mtd.txt
for n in 0 1 2 3 4; do ssh root@192.168.1.7 "cat /dev/mtdblock$n" > mtd$n.bin; done
ls -l
```

The sizes of `mtd0.bin` ... `mtd4.bin` must match the ones written in `mtd.txt` (in
hexadecimal). Keep this backup: you need it if the new firmware does not boot. In
that case see [Air unit recovery](CH341A-MODIFICA.md) (in Italian): serial console first, then
a **CH341A** programmer.

### 3.2 OpenIPC wfb-ng firmware

The firmware tested is `ssc338q_wfbng_runcam-wifilink-nor.tgz` (OpenIPC 2.6.12.08,
December 2026), from the OpenIPC website. The bootloader is **not** touched.

Copy the file to the air unit (busybox has no `sftp`: copy with `cat`) and update:

```bash
ssh root@192.168.1.7 "cat > /tmp/fw.tgz" < ssc338q_wfbng_runcam-wifilink-nor.tgz
ssh root@192.168.1.7 "cd /tmp && tar xzf fw.tgz && ls"
```

You must see `uImage.ssc338q` and `rootfs.squashfs.ssc338q` (with their `.md5sum`). Then:

```bash
ssh root@192.168.1.7 "cd /tmp && sysupgrade --kernel=/tmp/uImage.ssc338q --rootfs=/tmp/rootfs.squashfs.ssc338q -n -z"
```

`-n` erases the old settings, `-z` does not update `sysupgrade` itself. Do not cut the power
during the update.

After the reboot the air unit may have a **new IP** (the MAC address changes): find it again
in the router. At the first login with `ssh root@IP` it asks you to choose the root password.

To log in without a password, copy the PC's key:

```bash
ssh root@192.168.1.7 "mkdir -p /root/.ssh && cat >> /root/.ssh/authorized_keys && cp /root/.ssh/authorized_keys /etc/dropbear/authorized_keys" < ~/.ssh/id_ed25519.pub
```

### 3.3 Link key

The air unit and the VRX must have the **same wfb-ng key pair**. It is created on the VRX
(step 4.3); then `drone.key` goes on the air unit:

```bash
ssh root@192.168.1.7 "cp /etc/drone.key /etc/drone.key.predefinita"
ssh radxa@192.168.1.18 "sudo cat /etc/drone.key" | ssh root@192.168.1.7 "cat > /etc/drone.key"
```

### 3.4 Flight controller telemetry

To read battery, GPS, attitude and flight modes (INAV/Betaflight with MSP, ArduCopter with
MAVLink) the telemetry router must pass the bytes through unchanged, in both directions:

```bash
ssh root@192.168.1.7 "cp /etc/wfb.yaml /etc/wfb.yaml.prima-di-ichnusa && cp /usr/bin/wifibroadcast /root/wifibroadcast.prima-di-ichnusa"
ssh root@192.168.1.7 "wifibroadcast cli -s .telemetry.router mavfwd"
ssh root@192.168.1.7 "sed -i 's/ -a 15 -t / -a 0 -t /' /usr/bin/wifibroadcast && grep -n 'mavfwd -b' /usr/bin/wifibroadcast"
```

The last line must show `-a 0`. The FC serial port is `ttyS2` at 115200: in the flight
controller enable **MSP** (INAV/Betaflight) or **MAVLink** (ArduCopter) on that UART.

### 3.5 Ichnusa scripts

From the project folder on the PC:

```bash
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-cmd && chmod 755 /usr/bin/ichnusa-cmd" < air/ichnusa-cmd
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-txpower && chmod 755 /usr/bin/ichnusa-txpower" < air/ichnusa-txpower
ssh root@192.168.1.7 "cat > /usr/bin/ichnusa-files && chmod 755 /usr/bin/ichnusa-files" < air/ichnusa-files
ssh root@192.168.1.7 "cat > /etc/init.d/S99ichnusa-txpower && chmod 755 /etc/init.d/S99ichnusa-txpower" < air/S99ichnusa-txpower
```

> The files must have Unix line endings (LF). The repository keeps them that way
> (`.gitattributes`); if a script gives errors like `not found` or `^M` characters, the line
> endings are wrong.

Check and start:

```bash
ssh root@192.168.1.7 "sh -n /usr/bin/ichnusa-cmd && /etc/init.d/S99ichnusa-txpower start && ps | grep 'nc -ll'"
```

You must see three lines: `nc -ll -p 5610`, `nc -ll -p 5611` and `nc -ll -p 5612`. At start
the script also sets `allow_set_power=0` in `/etc/alink.conf`: the TX power is decided by the
menu and by PIT mode, not by the adaptive link.

### 3.6 Adaptive link (air side)

The OpenIPC wfb-ng firmware already has `alink_drone`. It must start at power-on:

```bash
ssh root@192.168.1.7 'grep -q "^alink_drone" /etc/rc.local || sed -i -e "\$i alink_drone &" /etc/rc.local; cat /etc/rc.local'
```

The line `alink_drone &` must come before `exit 0` (if the file has `exit 0`).

From then on, the ADAPTIVE LINK item of the menu turns it on and off.

---

## 4. VRX

The VRX tested is a Radxa ZERO 3 with **Debian 11** (starting from the Ruby FPV image;
only Ichnusa starts at boot, step 4.7). User `radxa`, with passwordless `sudo`.
In the examples the VRX is `192.168.1.18`.

> **Quick way:** instead of steps 4.1–4.7 you can write the ready-made image to the VRX with
> RKDevTool: see [VRX-IMAGE.md](VRX-IMAGE.md). After that only keys and password are left,
> as in step 3 of that guide.

> **Always compile with a single process (`-j1`).** With 1 GB of RAM, `-j4` freezes the VRX
> and you have to pull the power.

### 4.1 Base system

Debian 11 is no longer supported: packages come from the archive. The file
`/etc/apt/sources.list` must contain only:

```
deb http://archive.debian.org/debian bullseye main contrib non-free
deb http://archive.debian.org/debian-security bullseye-security main contrib non-free
```

The `bullseye-updates` and `bullseye-backports` lists in `/etc/apt/sources.list.d/` no longer
exist in the archive: rename them (for example by adding `.disattivato`). Then:

```
sudo apt update
```

The VRX has no clock battery: without the right time, HTTPS downloads fail.

```
sudo timedatectl set-ntp true
```

### 4.2 wfb-ng (receiver)

Version 26.11 was tested (`https://github.com/svpcom/wfb-ng`), installed as a package:

```
sudo apt install python3-all libpcap-dev libsodium-dev libevent-dev python3-pip python3-pyroute2 \
     python3-twisted python3-serial python3-all-dev python3-venv iw socat \
     debhelper dh-python fakeroot build-essential python3-msgpack python3-setuptools \
     libgstrtspserver-1.0-dev git
cd ~ && git clone https://github.com/svpcom/wfb-ng.git && cd wfb-ng
sudo make deb
sudo apt install ./deb_dist/wfb-ng_*.deb
```

The `wifibroadcast@gs` service must **not** be enabled at boot: the script of step 4.7
starts it.

### 4.3 Link keys

```
cd /tmp && wfb_keygen
sudo cp gs.key drone.key /etc/ && sudo chmod 600 /etc/gs.key /etc/drone.key
```

Copy `drone.key` to the air unit (step 3.3) and keep a copy of both keys on the PC: they
must **not** go to GitHub.

### 4.4 wfb-ng configuration

From the PC, copy the project's `vrx/wifibroadcast.cfg`:

```bash
scp vrx/wifibroadcast.cfg radxa@192.168.1.18:/tmp/
```

```
sudo cp /etc/wifibroadcast.cfg /etc/wifibroadcast.cfg.prima-di-ichnusa 2>/dev/null
sudo cp /tmp/wifibroadcast.cfg /etc/wifibroadcast.cfg
```

It contains: channel 161, region `BO`, statistics every 200 ms (`log_interval`, for the
adaptive link) and raw telemetry to the interface (port 14560).

**Both radio cards.** The VRX has two cards (`wlan0` and `wlan1`), each with two antennas.
The wfb-ng automatic search (`wfb-nics`) only finds `wlan0`, and with a single card reception
is worse. Set both by hand:

```
sudo cp -n /etc/default/wifibroadcast /etc/default/wifibroadcast.prima-di-wlan1
sudo sed -i 's/^WFB_NICS=.*/WFB_NICS="wlan0 wlan1"/' /etc/default/wifibroadcast
grep ^WFB_NICS /etc/default/wifibroadcast
```

The last line must show `WFB_NICS="wlan0 wlan1"`. In the OSD, with two cards, A1 and A2 are
the two cards (each with its best antenna).

### 4.5 Adaptive link (ground side)

`alink_gs` comes from the [OpenIPC/adaptive-link](https://github.com/OpenIPC/adaptive-link)
project (Python, standard library only). Do not use its install script: it changes other
wfb-ng settings.

```
cd /tmp
wget https://raw.githubusercontent.com/OpenIPC/adaptive-link/refs/heads/main/alink_gs
wget https://raw.githubusercontent.com/OpenIPC/adaptive-link/refs/heads/main/alink_gs.conf
sudo install -m 755 alink_gs /usr/local/bin/alink_gs
sudo install -m 644 alink_gs.conf /etc/alink_gs.conf
```

From the PC, copy the service and enable it:

```bash
scp vrx/alink_gs.service radxa@192.168.1.18:/tmp/
```

```
sudo install -m 644 /tmp/alink_gs.service /etc/systemd/system/alink_gs.service
sudo systemctl daemon-reload && sudo systemctl enable alink_gs
```

### 4.6 PixelPilot with the Ichnusa interface

Dependencies (from [PixelPilot_rk](https://github.com/OpenIPC/PixelPilot_rk)):

```
sudo apt install cmake g++ pkg-config libdrm-dev libpng-dev librockchip-mpp-dev libspdlog-dev \
     nlohmann-json3-dev libmsgpack-dev libgpiod-dev libyaml-cpp-dev libcairo2-dev \
     libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev libgstreamer-plugins-bad1.0-dev
```

PixelPilot (tested at commit `58c9a18`):

```
cd ~ && git clone https://github.com/OpenIPC/PixelPilot_rk.git && cd PixelPilot_rk
git checkout 58c9a18 && git submodule update --init
```

The Ichnusa project goes into the `~/ichnusa` folder of the VRX. From the PC, in the project
folder (Git Bash):

```
tar --force-local -czf /tmp/ichnusa.tgz --exclude=build --exclude=backup --exclude=prove --exclude=.git .
scp /tmp/ichnusa.tgz radxa@192.168.1.18:/tmp/
```

On the VRX:

```
mkdir -p ~/ichnusa && tar xzmf /tmp/ichnusa.tgz -C ~/ichnusa
python3 ~/ichnusa/vrx/pixelpilot/apply-ichnusa.py ~/PixelPilot_rk
cd ~/PixelPilot_rk
cmake -B build-ichnusa -DCMAKE_BUILD_TYPE=Release -DICHNUSA_DIR=$HOME/ichnusa -DICHNUSA_VERSION=1.6.0
cmake --build build-ichnusa -j1
sudo install -m 755 build-ichnusa/pixelpilot /usr/local/bin/pixelpilot-ichnusa
```

Replace `1.6.0` with the version written in the project's `CMakeLists.txt`.
Compiling takes several minutes. The first time, CMake downloads LVGL from GitHub.

The `m` in `tar xzmf` matters for updates: it gives the files the current date, so they are all
recompiled. Without it, `make` may skip some of them and the program mixes old and new parts
(for example, the OSD shows `---` instead of the flight mode).

To also have the original PixelPilot OSD (the `pixelpilot` choice in step 4.7), install the
same PixelPilot compiled **without** Ichnusa as `/usr/local/bin/pixelpilot`.

### 4.7 Automatic start

From the PC, copy the files of the `vrx/` folder to the VRX:

```bash
scp vrx/ichnusa-wfbng-start vrx/ichnusa-set-channel vrx/ichnusa-cerca-canale vrx/ichnusa-guardia-radio vrx/ichnusa-abbina vrx/ichnusa-copia vrx/root-profile vrx/pixelpilot-vuoto.json radxa@192.168.1.18:/tmp/
```

On the VRX:

```
sudo install -m 755 /tmp/ichnusa-wfbng-start /tmp/ichnusa-set-channel /tmp/ichnusa-cerca-canale /tmp/ichnusa-guardia-radio /tmp/ichnusa-abbina /tmp/ichnusa-copia /usr/local/bin/
sudo mkdir -p /etc/ichnusa
sudo install -m 644 /tmp/pixelpilot-vuoto.json /etc/ichnusa/
echo ichnusa | sudo tee /etc/ichnusa/ui
sudo cp /root/.profile /root/.profile.prima-di-ichnusa
sudo install -m 644 /tmp/root-profile /root/.profile
```

The interface starts from the `tty1` console with root automatic login. If the image does
not already do this (the Ruby image does), enable it:

```
sudo mkdir -p /etc/systemd/system/getty@tty1.service.d
printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin root --noclear %%I $TERM\n' | sudo tee /etc/systemd/system/getty@tty1.service.d/autologin.conf
sudo systemctl daemon-reload
```

Reboot (`sudo reboot`): after the Ichnusa logo the video and the OSD appear.

| Command on the VRX | What it does |
|---|---|
| `echo pixelpilot \| sudo tee /etc/ichnusa/ui` | original PixelPilot OSD (`ichnusa` to go back) |
| `sudo pkill -x pixelpilot-ichn` | restarts the interface (it comes back by itself in 2 s) |

VRX recordings and the OSD files for editing go into the `Video` folder of the **VRX
microSD**, if a card is inserted at power-on (formatted on the PC as exFAT or FAT32),
otherwise into `/home/radxa/Video`. The RECORDING → VRX menu shows which one is in use and how
much space is left. A card inserted while the VRX is on is used from the next reboot.
Settings and models are in `/etc/ichnusa/`.

### 4.8 Buttons

VRX joystick (same pins as PixelPilot's "RuncamVRX"):

| Button | Menu closed | Menu open | Video player |
|---|---|---|---|
| centre | opens the menu | confirms | pause / resume |
| up / down / left / right | – | moves and changes values | left / right: 10 s back / forward |
| REC | starts / stops recording | back | exits the player |

With a USB keyboard: arrows (or w a s d), Enter, Esc (or q).

### 4.9 Video on a spectator's phone

An **Android** phone connected with a USB cable to the VRX receives the same video (without
OSD). wfb-ng receives the video a second time (`phone` service, port 5700) and
`ichnusa-telefono` sends it to the phone: it cuts the packets to 1400 bytes (the air unit
sends up to ~4000 and phone apps truncate them: green blocky picture) and leaves the audio
out. The HDMI video does not go through it.

```bash
scp vrx/ichnusa-telefono vrx/ichnusa-telefono.service radxa@192.168.1.18:/tmp/
ssh radxa@192.168.1.18
sudo install -m 755 /tmp/ichnusa-telefono /usr/local/bin/
sudo install -m 644 /tmp/ichnusa-telefono.service /etc/systemd/system/
sudo systemctl daemon-reload && sudo systemctl enable --now ichnusa-telefono
```

`/etc/wifibroadcast.cfg` needs the `phone` service and the `[gs_phone]` section, as in
`vrx/wifibroadcast.cfg`; then `sudo systemctl restart wifibroadcast@gs`.

On the phone:
1. USB cable from the phone to the VRX;
2. Settings → Network → Hotspot & tethering → **USB tethering**;
3. **QGroundControl**: Settings (Q icon) → Application Settings → Video →
   Video Source **UDP h.265 Video Stream**, UDP URL `0.0.0.0:5600`.

The log `/var/log/ichnusa-telefono.log` tells whether the phone was found and, every
10 seconds, how many packets arrive and how many go to the phone.

---

## 5. PC: OSD video for editing

Only needed to turn the OSD files into a transparent video.

**Easiest way:** run the installer `Ichnusa-OSD-x.y.z.exe` from the GitHub releases page and
follow [ICHNUSA-OSD-EN.md](ICHNUSA-OSD-EN.md). The steps below are only needed to build it
yourself.

1. Install **MSYS2** (https://www.msys2.org) and, from the **UCRT64** terminal:
   ```
   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 git
   ```
2. Install **ffmpeg** (in PowerShell):
   ```powershell
   winget install Gyan.FFmpeg
   ```
3. Build the project (simulator and `ichnusa-osd-render`) as explained in the
   [README](../README.md#simulatore-su-windows) (Italian).

---

## 6. Final check

With the air unit and the VRX on and connected to the network:

```bash
ssh root@192.168.1.7 "ps | grep -E 'nc -ll|alink_drone' | grep -v grep; netstat -tn | grep 561"
```

You must see the `nc -ll` lines, `alink_drone` and two `ESTABLISHED` connections from
`10.5.0.1` (the VRX, through the radio).

```bash
ssh radxa@192.168.1.18 "systemctl is-active wifibroadcast@gs alink_gs; pgrep -l pixelpilot"
```

The result must be `active`, `active` and `pixelpilot-ichn`.

In the goggles or on the HDMI monitor:

- [ ] smooth video with the OSD on top;
- [ ] when disarmed, in the statistics box: **PIT – MIN POWER**;
- [ ] flight controller data (battery, craft name, flight mode);
- [ ] **MCS n – ADAPTIVE** changing by itself after a few seconds;
- [ ] REC button: **REC AIR** (or VRX) appears, pressing again makes it disappear;
- [ ] on the ground, **without propellers**: when arming, the power goes back to the flight
      value and recording starts (if RECORD TO is not OFF).

---

## 7. Common problems

| Problem | Likely cause | What to do |
|---|---|---|
| No video | different keys or different channels | check that `drone.key` on the air unit comes from the VRX (3.3) and the channel in `/etc/wfb.yaml` and `/etc/wifibroadcast.cfg` |
| Video, but OSD without FC data | serial protocol or router | FC UART on MSP/MAVLink at 115200; `router: mavfwd` and `-a 0` (3.4) |
| The menu does not change anything on the air unit | scripts not running | `ps` on the air unit (step 6); `logread \| grep ichnusa` shows what was applied |
| MCS never changes | alink_gs missing | `systemctl status alink_gs` on the VRX |
| Air unit script: `not found` | Windows line endings (CRLF) | copy the file again with LF line endings |
| VRX freezes while compiling | too many processes | pull the power, compile again with `-j1` |
| `ssh`: "host key changed" | the IP now belongs to another device (DHCP) | find the right IP in the router; do not delete the key blindly |
| Weak signal already at 200 m, A2 always at −100 | the VRX receives with one card only | `WFB_NICS="wlan0 wlan1"` (4.4) |
| Signal weaker than expected | noise close to the VRX, or VRX facing the wrong way | HDMI and power cables away from the antennas: on the RunCam WiFiLink-RX a close HDMI cable more than doubled the false alarms of the radios (`Total False Alarm` in `/proc/net/rtl88x2eu/wlan0/trx_info_debug`, with the drone off). Wide face of the VRX towards the drone |
| Video lost for about 10 s in flight | channel changed from the menu | air unit and VRX restart the radio: change channel only on the ground |
| Companion stuck at 40% (air unit) | the unit already has a recent OpenIPC ("split" flash): Companion cannot update it | update over SSH, case 2 at the start of step 3 |
| No video on the phone | tethering not active or service stopped | `tail /var/log/ichnusa-telefono.log`: it must say "telefono collegato" (phone connected) (4.9) |
| Green blocky picture on the phone | packets too big | use the version of `ichnusa-telefono` that cuts them (4.9) |
| Choppy recordings on the air SD | air unit resources | lower AIR SD BITRATE; the JPEG stream must be off (`cli -g .jpeg.enabled` = `false`) |

---

## 8. Going back

- **VRX, to Ruby FPV:** there is no boot choice any more; write the Ruby image with
  RKDevTool. The air unit must go back to Ruby too: the two systems do not talk to each other.
- **VRX, to the original PixelPilot OSD:** `echo pixelpilot | sudo tee /etc/ichnusa/ui`.
- **Air unit, remove Ichnusa:**
  ```
  rm /etc/init.d/S99ichnusa-txpower /usr/bin/ichnusa-txpower /usr/bin/ichnusa-cmd /usr/bin/ichnusa-files
  cp /etc/wfb.yaml.prima-di-ichnusa /etc/wfb.yaml
  cp /root/wifibroadcast.prima-di-ichnusa /usr/bin/wifibroadcast
  reboot
  ```
- **Air unit, back to the previous firmware:** write back the flash backup (3.1), with
  `sysupgrade` if the previous firmware was OpenIPC, otherwise with a CH341A programmer.
