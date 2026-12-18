#!/bin/sh
# Ichnusa FPV - crea il firmware dell'unità aria da distribuire (installabile
# con OpenIPC Companion o con sysupgrade).
#
# Parte da un firmware OpenIPC wfb-ng per la RunCam WiFiLink con kernel dell'8
# dicembre 2026 o più nuovo (un nightly, oppure un firmware Ichnusa già fatto,
# per esempio unit-air-ssc338q-20261211.tgz: gli script vengono rimessi nuovi)
# e aggiunge nel rootfs solo:
#   - /usr/bin/ichnusa-cmd, /usr/bin/ichnusa-txpower, /usr/bin/ichnusa-files, /etc/init.d/S99ichnusa-txpower
#   - /usr/bin/wifibroadcast: mavfwd con "-a 0" (telemetria nei due sensi, byte così come sono)
#   - /etc/wfb.yaml: router della telemetria "mavfwd"
#   - /etc/ichnusa-versione: versione di Ichnusa (da CMakeLists.txt), la legge l'installer
# Nel pacchetto ci sono sia kernel e rootfs separati (unità con la disposizione
# della flash a posti fissi) sia firmware.bin.ssc338q = kernel completato con
# zeri a blocchi di 64 KiB + rootfs (disposizione "split" degli OpenIPC recenti).
# Kernel, chiavi (drone.key di serie), password e chiavi SSH restano quelli di
# serie: niente di personale. Il resto (video, link adattivo, potenza) lo
# imposta il primo avvio di OpenIPC.
#
# ATTENZIONE: con un kernel più vecchio (per esempio ssc338q_wfbng_runcam-wifilink-nor.tgz
# del 20 novembre 2026) l'unità con la flash "split" si avvia a metà e non resta in
# rete (provato il 17/12/2026): lo script lo rifiuta.
#
# Serve Linux (va bene WSL) con squashfs-tools e fakeroot. Dalla cartella del progetto:
#   sh air/crea-firmware.sh unit-air-ssc338q-20261211.tgz unit-air-ssc338q-AAAAMMGG.tgz
set -e

IN=$1; OUT=$2
[ -f "$IN" ] && [ -n "$OUT" ] || { echo "uso: $0 firmware-di-serie.tgz firmware-ichnusa.tgz"; exit 1; }
AIR=$(cd "$(dirname "$0")" && pwd)
OUT_ABS=$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")
ROOTFS_MAX=8388608      # partizione rootfs della WiFiLink: 8 MiB
VER=$(sed -n 's/^project([^ ]* VERSION \([0-9.]*\).*/\1/p' "$AIR/../CMakeLists.txt" | head -n 1)
[ -n "$VER" ] || { echo "versione non trovata in CMakeLists.txt"; exit 1; }

W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
cd "$W"
tar xzf "$IN"
[ -f uImage.ssc338q ] && [ -f rootfs.squashfs.ssc338q ] || { echo "nel .tgz mancano uImage.ssc338q o rootfs.squashfs.ssc338q"; exit 1; }
md5sum -c uImage.ssc338q.md5sum rootfs.squashfs.ssc338q.md5sum

# data del kernel (intestazione uImage, byte 8-11): almeno 8 dicembre 2026
KMIN=$(date -u -d 2026-12-08 +%s)
ktime=$(od -An -tu1 -j8 -N4 uImage.ssc338q | awk '{ print $1 * 16777216 + $2 * 65536 + $3 * 256 + $4 }')
if [ "$ktime" -lt "$KMIN" ]; then
    echo "kernel troppo vecchio: $(date -u -d @$ktime +%F) (serve 2026-12-08 o più nuovo)."
    echo "Con la flash \"split\" l'unità non ripartirebbe. Usa un nightly recente o unit-air-ssc338q-20261211.tgz."
    exit 1
fi
echo "kernel del $(date -u -d @$ktime +%F): va bene"

for f in ichnusa-cmd ichnusa-txpower ichnusa-files S99ichnusa-txpower; do
    if grep -q "$(printf '\r')" "$AIR/$f"; then echo "$f ha la fine riga Windows (CRLF)"; exit 1; fi
done

# tutto dentro fakeroot: proprietari e file speciali restano quelli di serie
fakeroot -s fr.state sh -e -c "
    unsquashfs -q -d root rootfs.squashfs.ssc338q >/dev/null
    install -m 755 -o 0 -g 0 '$AIR/ichnusa-cmd' root/usr/bin/ichnusa-cmd
    install -m 755 -o 0 -g 0 '$AIR/ichnusa-txpower' root/usr/bin/ichnusa-txpower
    install -m 755 -o 0 -g 0 '$AIR/ichnusa-files' root/usr/bin/ichnusa-files
    install -m 755 -o 0 -g 0 '$AIR/S99ichnusa-txpower' root/etc/init.d/S99ichnusa-txpower
    sed -i 's/ -a 15 -t / -a 0 -t /' root/usr/bin/wifibroadcast   # già -a 0 in un firmware Ichnusa: resta così
    sed -i 's/^  router: msposd\$/  router: mavfwd/' root/etc/wfb.yaml
    echo '$VER' > root/etc/ichnusa-versione
    rm rootfs.squashfs.ssc338q
    mksquashfs root rootfs.squashfs.ssc338q -comp xz -b 131072 -noappend -quiet -no-xattrs >/dev/null
"
grep -q -- "-a 0 -t" root/usr/bin/wifibroadcast || { echo "wifibroadcast: riga di mavfwd non trovata"; exit 1; }
grep -q "^  router: mavfwd" root/etc/wfb.yaml || { echo "wfb.yaml: router non trovato"; exit 1; }
size=$(wc -c < rootfs.squashfs.ssc338q)
[ "$size" -le $ROOTFS_MAX ] || { echo "rootfs troppo grande: $size byte (massimo $ROOTFS_MAX)"; exit 1; }

# firmware.bin: kernel completato con zeri fino al blocco di 64 KiB, poi il rootfs
ksize=$(od -An -tu1 -j12 -N4 uImage.ssc338q | awk '{ print $1 * 16777216 + $2 * 65536 + $3 * 256 + $4 }')
blocks=$(( (64 + ksize + 65535) / 65536 ))
cp uImage.ssc338q firmware.bin.ssc338q
truncate -s $((blocks * 65536)) firmware.bin.ssc338q
cat rootfs.squashfs.ssc338q >> firmware.bin.ssc338q

md5sum uImage.ssc338q > uImage.ssc338q.md5sum
md5sum rootfs.squashfs.ssc338q > rootfs.squashfs.ssc338q.md5sum
md5sum firmware.bin.ssc338q > firmware.bin.ssc338q.md5sum
tar czf "$OUT_ABS" --owner=0 --group=0 firmware.bin.ssc338q.md5sum uImage.ssc338q.md5sum \
    rootfs.squashfs.ssc338q.md5sum firmware.bin.ssc338q uImage.ssc338q rootfs.squashfs.ssc338q
echo "fatto: $OUT_ABS (rootfs $size di $ROOTFS_MAX byte)"
