# VRX image for RKDevTool

🇮🇹 Italiano: [IMMAGINE-VRX.md](IMMAGINE-VRX.md)

Instead of installing everything by hand (see [INSTALLATION.md](INSTALLATION.md), step 4) you
can write a ready-made image to the VRX with RKDevTool, the same way as with Ruby.

File names and commands are written exactly as they must be typed, so some of them stay in
Italian (`completa` = full).

There are two images:

| File | For whom | What it contains |
|---|---|---|
| `ichnusa-vrx-X.Y.Z.img.xz` (X.Y.Z = version, for example `ichnusa-vrx-1.6.0.img.xz`) | to share | all the Ichnusa software (wfb-ng, adaptive link, PixelPilot with the Ichnusa interface, automatic start), **without** keys, Wi-Fi passwords, authorized SSH keys and histories. Default settings, channel 161 |
| `ichnusa-vrx-completa.img.xz` | for you only | an exact copy of your VRX, keys and settings included: it works straight away with your air unit. **Do not give it to anyone** (it contains the keys of your link) |

The image contains only the used space (about 8.2 GB; 1.7 GB for the compressed .xz file).
At **first boot** the VRX extends the system to the whole memory by itself and, with the image to
share, creates new keys: that first boot takes a little longer. The report is in
`/var/log/ichnusa-primo-avvio.log`.

Tested on: Radxa ZERO 3 with 32 GB eMMC (the same VRX as the Ruby image
`ruby_image_radxa3ew`).

---

## 1. What you need

- **RKDevTool** (v2.93 or newer) and its **DriverAssitant**: install the driver first
  (`DriverInstall.exe`), then use RKDevTool;
- the **loader** `rk356x_spl_loader_ddr1056_v1.10.111.bin` (the same one used for Ruby);
- **7-Zip** to extract the `.img` file from the `.img.xz`;
- a USB-C data cable between the PC and the USB-C OTG port of the VRX.

Check the downloaded file (Git Bash, in the file's folder):

```bash
sha256sum -c ichnusa-vrx-X.Y.Z.img.xz.sha256
```

Replace `X.Y.Z` with the version of the downloaded file. It must answer `OK`. Then extract it with 7-Zip: you get `ichnusa-vrx-X.Y.Z.img`.

## 2. Writing the image

> Everything on the VRX is erased (Ruby too, if it was there).

1. VRX off. Hold down the **maskrom** button of the Radxa ZERO 3 and, still holding it,
   connect the USB-C cable to the PC; then release it. At the bottom RKDevTool shows
   **"Found One MASKROM Device"**.
2. **Download Image** tab: two rows, both ticked:

   | # | Storage | Address | Name | Path |
   |---|---|---|---|---|
   | 1 | | `0x00000000` | Loader | `rk356x_spl_loader_ddr1056_v1.10.111.bin` |
   | 2 | EMMC | `0x00000000` | | `ichnusa-vrx-X.Y.Z.img` |

   To change a file: click the path box (**Path** column, or the three dots on the right).
   These are the same rows used to install Ruby: just change the file in row 2.
3. Tick **Write by Address** (below the buttons). **Without this tick RKDevTool closes by
   itself**, with no message, just before writing.
4. **Run**. The progress scrolls on the right; at the end `Download image OK` appears and the
   VRX reboots by itself.
5. Unplug the USB-C cable from the PC and power the VRX as usual. The first boot takes about
   one minute longer.

## 3. After the first boot (image to share)

1. **Link key**: the VRX has created a new one. Copy it to the air unit as in step 3.3 of
   [INSTALLATION.md](INSTALLATION.md) (`/etc/drone.key` of the VRX → `/etc/drone.key` of the
   air unit). Until it is copied, there is no video.
2. **PC SSH key**: the VRX SSH keys are new, so the first connection asks you to confirm the
   new fingerprint. If the PC already knew a VRX at that address, `ssh` warns
   "host key changed": remove the old line with `ssh-keygen -R 192.168.1.18` (only if you are
   sure it is your own VRX, just reinstalled).
3. **Password**: it is the one of the starting image (Radxa/Ruby). Change it right away:
   `passwd`.
4. **Channel**: 161 by default, like the air unit installed with the guide. Change it from the
   menu (AIR UNIT → LINK → CHANNEL), on the ground.

> **If you saved the settings to the microSD before reinstalling** (SYSTEM → SETTINGS BACKUP),
> steps 1 and 4 are not needed: RESTORE FROM MICROSD puts keys and channel back.

With the **full** image none of this is needed: everything is as before.

---

## 4. Rebuilding the images (for developers)

The images are made from a VRX that is already installed and working, without removing it
from its place: the memory is read **over the network**, with the VRX system read-only.
(RKDevTool in maskrom mode can write but not read: "device did not support to read".)

You need WSL with Ubuntu on the PC (`e2fsprogs`, `fdisk`, `gdisk`, `xz-utils`).

1. On the VRX, from the PC (Git Bash): clean up, then stop the services and make the system
   read-only:

   ```bash
   ssh radxa@192.168.1.18 'sudo apt-get clean; sudo truncate -s 0 /var/log/pixelpilot.log'
   ssh radxa@192.168.1.18 'sudo systemctl stop getty@tty1 alink_gs wifibroadcast@gs systemd-timesyncd haveged; sudo pkill -x pixelpilot-ichn; sudo systemctl stop user@0; sync; sudo mount -o remount,ro / && findmnt -no OPTIONS /'
   ```

   The last line must start with `ro`.

2. Copy to the PC (about 30 minutes: the VRX does the compression itself):

   ```bash
   mkdir -p ~/Desktop/ichnusa-immagini-vrx/lavoro && cd ~/Desktop/ichnusa-immagini-vrx/lavoro
   ssh radxa@192.168.1.18 'sudo dd if=/dev/mmcblk0 bs=1M count=332 status=none | gzip -1' > head.img.gz
   ssh radxa@192.168.1.18 'sudo /sbin/e2image -ra /dev/mmcblk0p3 - | gzip -1' > rootfs.img.gz
   ssh radxa@192.168.1.18 'sudo reboot'
   ```

   `head.img.gz` is the first 332 MB of the memory (GPT table, loader, U-Boot, `config` and
   `boot` partitions); `rootfs.img.gz` is the system partition.

3. Building the images (PowerShell, from the project folder):

   ```powershell
   wsl -u root -- bash vrx/immagine/crea-immagini.sh /mnt/c/Users/NAME/Desktop/ichnusa-immagini-vrx/lavoro /mnt/c/Users/NAME/Desktop/ichnusa-immagini-vrx
   ```

   The script:
   - shrinks the system to the used space, plus 256 MB free (and checks that it stays under
     8 GiB, to be safe);
   - adds the first-boot service (`vrx/immagine/ichnusa-primo-avvio`);
   - in the image to share removes keys, SSH keys, Wi-Fi passwords, histories, logs and Ichnusa
     settings;
   - writes a GPT table with the same identifiers as the original (U-Boot and the loader stay
     identical: the script checks this);
   - compresses with `xz` and writes the `.sha256` file next to it.
