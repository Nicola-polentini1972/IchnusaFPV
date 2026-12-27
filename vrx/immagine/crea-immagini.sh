#!/bin/bash
# Ichnusa FPV - crea le immagini del VRX da installare con RKDevTool.
# Si lancia in WSL (Ubuntu) da root:
#   wsl -u root -- bash vrx/immagine/crea-immagini.sh LAVORO USCITA
# LAVORO contiene i due file copiati dal VRX con il sistema in sola lettura
# (vedi docs/IMMAGINE-VRX.md):
#   head.img.gz    i primi 332 MB della memoria: GPT, U-Boot, config, boot
#   rootfs.img.gz  la partizione del sistema (e2image -ra: solo i dati usati)
# In USCITA scrive:
#   ichnusa-vrx-completa.img(.xz)  copia identica, chiavi e impostazioni comprese
#   ichnusa-vrx-X.Y.Z.img(.xz)     da distribuire (X.Y.Z = versione di Ichnusa, da
#                                  CMakeLists.txt): niente chiavi, password Wi-Fi,
#                                  chiavi SSH autorizzate, cronologie; chiavi
#                                  nuove al primo avvio
# Tutte e due al primo avvio allargano il sistema a tutta la memoria.
set -euo pipefail

LAVORO=$1
USCITA=$2
QUI=$(cd "$(dirname "$0")" && pwd)
# versione: quella di project(... VERSION x.y.z ...) in CMakeLists.txt
VERSIONE=${VERSIONE:-$(sed -n 's/^project(ichnusa_ui VERSION \([0-9.]*\).*/\1/p' "$QUI/../../CMakeLists.txt")}
[ -n "$VERSIONE" ] || { echo "versione non trovata in CMakeLists.txt" >&2; exit 1; }
DISTRIBUIRE=ichnusa-vrx-$VERSIONE   # nome dell'immagine da distribuire
T=/root/ichnusa-img
HEAD_SECT=679936            # inizio della partizione 3 (rootfs)
DISCO_SECT=61472768         # memoria del VRX (eMMC da 32 GB del Radxa Zero 3)
MARGINE_BLOCCHI=65536       # 256 MiB liberi in più nel sistema (blocchi da 4 KiB)
# RKDevTool (programma a 32 bit) si chiude da solo, senza errori, con immagini
# da 8 GiB in su (2^24 settori): l'immagine deve restare sotto
MAX_SECT=16777216   # 8 GiB, per prudenza (RKDevTool si chiudeva per "Write by Address" non spuntato, non per la misura)

mkdir -p "$T" "$USCITA"
cd "$T"

# SOLO_ASSEMBLA=1: riusa rootfs-completa.img e rootfs-pulita.img già fatti
if [ "${SOLO_ASSEMBLA:-0}" != 1 ]; then
    echo "== estraggo"
    gunzip -c "$LAVORO/head.img.gz" > head.img
    test "$(stat -c %s head.img)" -eq $((HEAD_SECT * 512))
    gunzip -c "$LAVORO/rootfs.img.gz" | cp --sparse=always /dev/stdin rootfs.img
    e2fsck -f -y rootfs.img || [ $? -le 1 ]
fi

# rimpicciolisce il sistema allo spazio usato + MARGINE_BLOCCHI
rimpicciolisci() {
    local img=$1 blocchi
    e2fsck -f -y "$img" || [ $? -le 1 ]
    resize2fs -M "$img"
    blocchi=$(dumpe2fs -h "$img" 2>/dev/null | awk -F: '/^Block count/ { print $2 + 0 }')
    resize2fs "$img" $((blocchi + MARGINE_BLOCCHI))
    blocchi=$(dumpe2fs -h "$img" 2>/dev/null | awk -F: '/^Block count/ { print $2 + 0 }')
    truncate -s $((blocchi * 4096)) "$img"
}

# modifiche comuni: servizio del primo avvio
comune() {
    local m=$1
    install -m 755 "$QUI/ichnusa-primo-avvio" "$m/usr/local/bin/ichnusa-primo-avvio"
    install -m 644 "$QUI/ichnusa-primo-avvio.service" "$m/etc/systemd/system/ichnusa-primo-avvio.service"
    mkdir -p "$m/etc/systemd/system/sysinit.target.wants"
    ln -sf ../ichnusa-primo-avvio.service "$m/etc/systemd/system/sysinit.target.wants/ichnusa-primo-avvio.service"
    touch "$m/etc/ichnusa/primo-avvio"
}

# modifiche dell'immagine pulita: via tutto ciò che è personale
pulita() {
    local m=$1
    rm -f "$m"/etc/gs.key* "$m"/etc/drone.key*      # anche le copie .prima-abbinamento
    rm -f "$m"/etc/ssh/ssh_host_*
    rm -f "$m/home/radxa/.ssh/authorized_keys" "$m/root/.ssh/authorized_keys"
    rm -f "$m/home/radxa/.bash_history" "$m/root/.bash_history" "$m/home/radxa/.python_history"
    rm -f "$m"/etc/NetworkManager/system-connections/*
    : > "$m/etc/machine-id"
    rm -f "$m/var/lib/dbus/machine-id"
    # impostazioni Ichnusa di serie (le ricrea l'interfaccia)
    rm -f "$m"/etc/ichnusa/ichnusa*.conf*
    rm -f "$m"/etc/ichnusa/prima-del-ripristino*    # vrx/ichnusa-copia: contiene le chiavi
    rm -f "$m"/etc/ichnusa/ichnusa*.posizioni*      # dove si è volato: coordinate GPS
    sed -i 's/^wifi_channel = .*/wifi_channel = 161     # scelto dal menu Ichnusa (COLLEGAMENTO -> CANALE)/' "$m/etc/wifibroadcast.cfg"
    # registri
    find "$m/var/log" -type f \( -name '*.log' -o -name '*.gz' -o -name '*.1' \) -delete
    : > "$m/var/log/wtmp"; : > "$m/var/log/btmp"; : > "$m/var/log/lastlog"
    rm -rf "$m/home/radxa/Video"/* "$m/tmp"/* "$m/var/tmp"/*
}

monta() { mkdir -p "$2"; mount -o loop "$1" "$2"; }
smonta() { sync; umount "$1"; }

# immagine finale: inizio della memoria + sistema + 1 MiB per la GPT di riserva
assembla() {
    local rootfs=$1 out=$2
    local rsect=$(( $(stat -c %s "$rootfs") / 512 ))
    local totale=$((HEAD_SECT + rsect + 2048))
    if [ "$totale" -ge "$MAX_SECT" ]; then
        echo "ERRORE: $out sarebbe di $totale settori, RKDevTool accetta meno di $MAX_SECT" >&2
        exit 1
    fi
    rm -f "$out"
    truncate -s $((totale * 512)) "$out"
    dd if=head.img of="$out" bs=4M conv=notrunc status=none
    dd if="$rootfs" of="$out" bs=4M seek=$((HEAD_SECT * 512)) oflag=seek_bytes conv=notrunc,sparse status=none
    # GPT nuova con gli stessi identificatori: la partizione 3 finisce dove
    # finisce il sistema rimpicciolito (al primo avvio si allarga di nuovo)
    # (head.img da solo è troppo corto perché sfdisk legga la GPT: la si legge
    #  da una copia vuota grande come la memoria del VRX)
    if [ ! -f tabella-vrx.txt ]; then
        truncate -s $((DISCO_SECT * 512)) pieno.img
        dd if=head.img of=pieno.img bs=4M conv=notrunc status=none
        sfdisk -d pieno.img 2>/dev/null > tabella-vrx.txt
        rm -f pieno.img
        grep -q '^label: gpt' tabella-vrx.txt
    fi
    grep -v -E '^(last-lba|device):' tabella-vrx.txt |
        awk -v s="$rsect" -v h="$HEAD_SECT" '
            { sub(/^[^ ]+ : /, "") }
            $0 ~ "start= *" h "," { sub(/size= *[0-9]+/, "size=" s) }
            { print }' > tabella.txt
    sfdisk --no-reread --wipe never "$out" < tabella.txt >/dev/null
    sgdisk -v "$out"
    # oltre la tabella (settori 0-33) l'inizio della memoria deve essere
    # identico all'originale: lì ci sono il caricatore e U-Boot
    cmp <(dd if=head.img bs=512 skip=34 status=none) \
        <(dd if="$out" bs=512 skip=34 count=$((HEAD_SECT - 34)) status=none)
}

echo "== immagine completa"
if [ "${SOLO_ASSEMBLA:-0}" != 1 ]; then
    cp --sparse=always rootfs.img rootfs-completa.img
    monta rootfs-completa.img mnt
    comune mnt
    smonta mnt
fi
rimpicciolisci rootfs-completa.img
assembla rootfs-completa.img ichnusa-vrx-completa.img

echo "== immagine pulita"
if [ "${SOLO_ASSEMBLA:-0}" != 1 ]; then
    cp --sparse=always rootfs.img rootfs-pulita.img
    monta rootfs-pulita.img mnt
    comune mnt
    pulita mnt
    smonta mnt
fi
rimpicciolisci rootfs-pulita.img
assembla rootfs-pulita.img "$DISTRIBUIRE.img"

echo "== comprimo"
for f in ichnusa-vrx-completa "$DISTRIBUIRE"; do
    xz -T0 -6 -k -f "$f.img"
    cp "$f.img.xz" "$USCITA/"
    (cd "$USCITA" && sha256sum "$f.img.xz" > "$f.img.xz.sha256")
done
cp ichnusa-vrx-completa.img "$USCITA/"
ls -la "$USCITA"
echo "== fatto"
