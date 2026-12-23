#!/usr/bin/env bash
# Ichnusa Installer VTX per Linux - installa il firmware Ichnusa sull'unità aria
# (VTX) e la abbina al VRX. Stessi passi della versione Windows
# (ichnusa-installer-vtx.ps1) e della guida (docs/INSTALLAZIONE.md, punto 3):
#   1. trova unità aria (SSH dropbear) e VRX (SSH OpenSSH) nella rete di casa;
#   2. entra con una chiave SSH tutta sua (~/.local/share/ichnusa-fpv/installer-vtx):
#      la password si scrive una volta sola, qui nel terminale;
#   3. controlla che l'unità aria sia una SSC338Q (RunCam WiFiLink);
#   4. salva la copia completa della flash (Documenti/Ichnusa FPV);
#   5. carica il firmware, controlla l'MD5 e lo scrive (caso 1: kernel + rootfs;
#      caso 2, flash "split": corregge una volta il bootloader e usa firmware.bin);
#   6. ritrova l'unità aria dopo il riavvio (di solito cambia IP) e apre la sua pagina nel
#      browser: lì il proprietario accetta la licenza e sceglie la password;
#   7. copia la chiave di collegamento (drone.key) dal VRX e aspetta che si colleghino.
#
# Uso:   bash ichnusa-installer-vtx.sh [--prova] [firmware.tgz]
#   --prova  arriva fino in fondo senza scrivere firmware e chiave
# Serve: bash, ssh, ssh-keygen, tar, md5sum, timeout (ci sono in tutte le distribuzioni).
# Per gli sviluppatori: ICHNUSA_INSTALLER_KEY / _KNOWN / _DIR come nella versione Windows,
# ICHNUSA_RETE=192.168.1 per scegliere la rete da cercare; "source" carica solo le funzioni.

VERSIONE=dev
QUI=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
[ -f "$QUI/versione.txt" ] && VERSIONE=$(head -n 1 "$QUI/versione.txt")

DATI=${XDG_DATA_HOME:-$HOME/.local/share}/ichnusa-fpv/installer-vtx
DOC=$(xdg-user-dir DOCUMENTS 2>/dev/null)
[ -d "$DOC" ] && [ "$DOC" != "$HOME" ] || DOC=$HOME
DOCUMENTI="$DOC/Ichnusa FPV"
if [ -n "$ICHNUSA_INSTALLER_DIR" ]; then DATI=$ICHNUSA_INSTALLER_DIR; DOCUMENTI=$ICHNUSA_INSTALLER_DIR; fi
CHIAVE=${ICHNUSA_INSTALLER_KEY:-$DATI/id_ed25519}
NOTI=${ICHNUSA_INSTALLER_KNOWN:-$DATI/known_hosts}
REGISTRO="$DOCUMENTI/installer-vtx.log"
PROVA=0

# --- lingua --------------------------------------------------------------------
LINGUA=en
case "${LANG:-}${LC_ALL:-}" in it*|*it_IT*) LINGUA=it ;; esac
[ -f "$DATI/lingua.txt" ] && LINGUA=$(head -n 1 "$DATI/lingua.txt")
L() { if [ "$LINGUA" = it ]; then printf '%s' "$1"; else printf '%s' "$2"; fi; }

# --- scritte -------------------------------------------------------------------
if [ -t 1 ]; then B=$'\e[1m'; R=$'\e[31m'; G=$'\e[32m'; Y=$'\e[33m'; C=$'\e[36m'; N=$'\e[0m'; else B= R= G= Y= C= N=; fi
scrivi() {
    local riga
    riga="$(date +%H:%M:%S)  $*"
    echo "$riga" >> "$REGISTRO" 2>/dev/null
    echo "  $*"
}
passo() { echo; echo "${B}${C}== $* ==${N}"; echo "$(date +%H:%M:%S)  == $*" >> "$REGISTRO" 2>/dev/null; }
ok()    { echo "  ${G}✔ $*${N}"; echo "$(date +%H:%M:%S)  OK $*" >> "$REGISTRO" 2>/dev/null; }
ferma() {
    echo; echo "  ${R}${B}✘ $*${N}"; echo "$(date +%H:%M:%S)  FERMATO $*" >> "$REGISTRO" 2>/dev/null
    echo "  $(L 'Registro' 'Log'): $REGISTRO"
    exit 1
}
chiedi() {   # sì/no, predefinito no
    local r
    read -r -p "  ${Y}$* [$(L 's/N' 'y/N')] ${N}" r
    case "$r" in s|S|si|sì|SI|y|Y|yes|YES) return 0 ;; *) return 1 ;; esac
}
avviso() { echo; echo "  ${Y}${B}$*${N}"; }

# --- SSH -----------------------------------------------------------------------
sshopt() {
    SSHOPT=(-i "$CHIAVE" -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new
            -o "UserKnownHostsFile=\"$NOTI\"" -o ConnectTimeout=8 -o ServerAliveInterval=5
            -o ServerAliveCountMax=3 -o LogLevel=ERROR)
}
# comando sul dispositivo senza domande (con la chiave dell'installer)
remoto() { local dest=$1; shift; ssh "${SSHOPT[@]}" -o BatchMode=yes "$dest" "$@"; }

chiave_installer() {
    [ -f "$CHIAVE" ] && return
    scrivi "$(L "Creo la chiave SSH dell'installer" 'Creating the installer SSH key')"
    ssh-keygen -q -t ed25519 -N '' -C ichnusa-installer-vtx -f "$CHIAVE" || ferma "$(L 'Non riesco a creare la chiave SSH.' 'Cannot create the SSH key.')"
}

# entra con la chiave; se non va chiede la password qui e mette la chiave nel
# dispositivo
accesso() {
    local dest=$1 nome=$2 spiega=$3 b64 metti prova
    if remoto "$dest" 'echo ok' >/dev/null 2>&1; then return; fi
    b64=$(base64 -w0 < "$CHIAVE.pub" 2>/dev/null || base64 < "$CHIAVE.pub" | tr -d '\n')
    if [[ $dest == root@* ]]; then
        metti="mkdir -p /root/.ssh; f=/root/.ssh/authorized_keys; echo $b64 | base64 -d > /tmp/k.pub; grep -qf /tmp/k.pub \$f 2>/dev/null || cat /tmp/k.pub >> \$f; rm -f /tmp/k.pub; cp \$f /etc/dropbear/authorized_keys 2>/dev/null; echo CHIAVE-OK"
    else
        metti="mkdir -p ~/.ssh; chmod 700 ~/.ssh; f=~/.ssh/authorized_keys; echo $b64 | base64 -d > /tmp/k.pub; grep -qf /tmp/k.pub \$f 2>/dev/null || cat /tmp/k.pub >> \$f; rm -f /tmp/k.pub; chmod 600 \$f; echo CHIAVE-OK"
    fi
    for prova in 1 2 3; do
        avviso "$spiega"
        ssh "${SSHOPT[@]}" -t "$dest" "$metti"
        if remoto "$dest" 'echo ok' >/dev/null 2>&1; then ok "$(L "Accesso con la chiave $nome" "Key access to $nome")"; return; fi
        chiedi "$(L "Accesso $nome non riuscito (password sbagliata?). Riprovo?" "Cannot log in to $nome (wrong password?). Try again?")" || break
    done
    ferma "$(L "Accesso $nome non riuscito." "Login to $nome failed.")"
}

# --- ricerca in rete -----------------------------------------------------------
reti() {
    if [ -n "$ICHNUSA_RETE" ]; then echo "$ICHNUSA_RETE"; return; fi
    { ip -4 -o addr show scope global 2>/dev/null | awk '{ print $4 }' | cut -d/ -f1
      hostname -I 2>/dev/null | tr ' ' '\n'; } |
        grep -E '^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$' | grep -v -e '^10\.5\.0\.' -e '^169\.254\.' |
        cut -d. -f1-3 | sort -u
}
# righe "IP aria" / "IP vrx": dropbear = unità aria OpenIPC, OpenSSH = VRX
cerca() {
    local rete i d
    d=$(mktemp -d)
    for rete in $(reti); do
        for i in $(seq 1 254); do
            ( b=$(timeout 2 bash -c "exec 3<>/dev/tcp/$rete.$i/22 && head -n 1 <&3" 2>/dev/null | tr -d '\r\0')
              case "$b" in *dropbear*) echo "$rete.$i aria" > "$d/$i-$rete" ;; *OpenSSH*) echo "$rete.$i vrx" > "$d/$i-$rete" ;; esac ) &
        done
        wait
    done
    cat "$d"/* 2>/dev/null | sort -t. -k4 -n
    rm -rf "$d"
}
aperta() { timeout 2 bash -c "exec 3<>/dev/tcp/$1/22" 2>/dev/null; }

# --- firmware ------------------------------------------------------------------
trova_firmware() {
    local d f dl
    dl=$(xdg-user-dir DOWNLOAD 2>/dev/null); [ -d "$dl" ] || dl=$HOME/Downloads
    for d in "$QUI" "$dl" "$HOME/Desktop" "$HOME/Scrivania" "$PWD"; do
        f=$(ls -t "$d"/unit-air-ssc338q-*.tgz 2>/dev/null | head -n 1)
        [ -n "$f" ] && { echo "$f"; return; }
    done
}
controlla_firmware() {
    local fw=$1 n
    [ -f "$fw" ] || ferma "$(L "Firmware non trovato: $fw" "Firmware not found: $fw")"
    for n in uImage.ssc338q rootfs.squashfs.ssc338q firmware.bin.ssc338q; do
        tar -tzf - < "$fw" 2>/dev/null | grep -qx "$n" || ferma "$(L "Nel firmware manca $n: non è il pacchetto giusto." "$n is missing from the firmware: wrong package.")"
    done
    # data del kernel (intestazione uImage, byte 8-11): con un kernel più vecchio dell'8/12/2026
    # l'unità con la flash "split" non riparte (provato il 17/12/2026)
    local kt
    kt=$(tar -xzOf - uImage.ssc338q < "$fw" 2>/dev/null | head -c 12 | od -An -tu1 -j8 -N4 | awk '{ print $1 * 16777216 + $2 * 65536 + $3 * 256 + $4 }')
    [ -n "$kt" ] || ferma "$(L 'Non riesco a leggere il kernel nel firmware.' 'Cannot read the kernel in the firmware.')"
    [ "$kt" -ge 1796688000 ] || ferma "$(L "Il kernel del firmware è troppo vecchio ($(date -u -d @$kt +%F 2>/dev/null)): l'unità aria non ripartirebbe. Usa un firmware Ichnusa più recente." "The firmware kernel is too old ($(date -u -d @$kt +%F 2>/dev/null)): the air unit would not restart. Use a newer Ichnusa firmware.")"
    ok "$(L 'Firmware' 'Firmware'): $(basename "$fw") ($(( $(wc -c < "$fw") / 1024 )) KB)"
}

# --- passi ---------------------------------------------------------------------
# riempie SOC SENSOR SPLIT ICHNUSA MAC
identifica() {
    local out
    out=$(remoto "$1" sh -s <<'EOF'
echo "SOC=$(fw_printenv -n soc 2>/dev/null)"
echo "SENSOR=$(fw_printenv -n sensor 2>/dev/null)"
grep -q firmware /proc/mtd && echo SPLIT=1 || echo SPLIT=0
if [ -f /etc/ichnusa-versione ]; then echo "ICHNUSA=$(cat /etc/ichnusa-versione)"; elif [ -x /usr/bin/ichnusa-cmd ]; then echo ICHNUSA=si; else echo ICHNUSA=; fi
echo "MAC=$(cat /sys/class/net/eth0/address 2>/dev/null)"
EOF
) || ferma "$(L "Non riesco a leggere l'unità aria." 'Cannot read the air unit.')"
    SOC=$(echo "$out" | sed -n 's/^SOC=//p'); SENSOR=$(echo "$out" | sed -n 's/^SENSOR=//p')
    SPLIT=$(echo "$out" | sed -n 's/^SPLIT=//p'); ICHNUSA=$(echo "$out" | sed -n 's/^ICHNUSA=//p')
    MAC=$(echo "$out" | sed -n 's/^MAC=//p')
}

copia_flash() {
    local dest=$1 dir n dim nome hex f
    dir="$DOCUMENTI/copia-flash-unita-aria-$(date +%Y-%m-%d_%H-%M)"
    mkdir -p "$dir"
    remoto "$dest" 'cat /proc/mtd' > "$dir/mtd.txt" || ferma "$(L 'Non riesco a leggere le partizioni della flash.' 'Cannot read the flash partitions.')"
    # la partizione "firmware" contiene kernel e rootfs: si salvano le altre
    while read -r n hex _ nome; do
        n=${n#mtd}; n=${n%:}; nome=${nome//\"/}
        [ "$nome" = firmware ] && continue
        dim=$((16#$hex))
        f="$dir/mtd$n-$nome.bin"
        scrivi "$(L 'Copia flash' 'Flash backup'): mtd$n $nome ($((dim / 1024)) KB)"
        remoto "$dest" "cat /dev/mtdblock$n" < /dev/null > "$f"   # ssh non deve leggere l'elenco
        [ "$(wc -c < "$f")" = "$dim" ] || ferma "$(L "Copia di mtd$n incompleta." "Backup of mtd$n incomplete.")"
    done < <(grep '^mtd' "$dir/mtd.txt")
    ok "$(L 'Copia della flash salvata in' 'Flash backup saved in') $dir"
}

scrivi_firmware() {
    local dest=$1 fw=$2 split=$3 out md5
    if [ "$split" = 1 ]; then
        # caso 2: una volta sola il bootloader vuole il numero al posto di ${rootmtd}
        out=$(remoto "$dest" sh -s <<'EOF'
b=$(fw_printenv -n bootargs)
case "$b" in
*'${rootmtd}(rootfs)'*)
    r=$(fw_printenv -n rootmtd)
    [ "$r" = 8192k ] || { echo "ERR rootmtd=$r"; exit 1; }
    fw_setenv bootargs "$(echo "$b" | sed 's/\${rootmtd}(rootfs)/8192k(rootfs)/')"
    echo CORRETTO ;;
esac
fw_printenv -n bootargs
EOF
) || ferma "$(L "Correzione del bootloader non riuscita: $out" "Bootloader fix failed: $out")"
        case "$out" in *CORRETTO*) ok "$(L 'Bootloader corretto (rootmtd -> 8192k)' 'Bootloader fixed (rootmtd -> 8192k)')" ;; esac
    fi
    scrivi "$(L "Carico il firmware sull'unità aria..." 'Uploading the firmware to the air unit...')"
    remoto "$dest" 'cat > /tmp/fw.tgz' < "$fw" || ferma "$(L 'Caricamento non riuscito.' 'Upload failed.')"
    md5=$(md5sum < "$fw" | cut -d' ' -f1)
    [ "$(remoto "$dest" 'md5sum /tmp/fw.tgz' | cut -d' ' -f1)" = "$md5" ] ||
        ferma "$(L 'Il firmware caricato è rovinato (MD5 diverso): riprova.' 'The uploaded firmware is damaged (MD5 mismatch): try again.')"
    ok "$(L 'Firmware caricato, MD5 giusto' 'Firmware uploaded, MD5 correct')"
    if [ "$split" != 1 ]; then
        remoto "$dest" 'cd /tmp && tar xzf fw.tgz && md5sum -c uImage.ssc338q.md5sum rootfs.squashfs.ssc338q.md5sum' >/dev/null ||
            ferma "$(L 'Firmware non estratto correttamente.' 'Firmware not extracted correctly.')"
    fi
    if [ "$PROVA" = 1 ]; then scrivi "PROVA: firmware NON scritto"; return; fi
    avviso "$(L "Ora scrivo il firmware nell'unità aria. Ci vogliono alcuni minuti: NON staccare la corrente finché non ho finito." 'Now I write the firmware to the air unit. It takes a few minutes: do NOT unplug the power until I am done.')"
    chiedi "$(L 'Continuo?' 'Continue?')" || ferma "$(L 'Installazione annullata: niente è stato scritto.' 'Installation cancelled: nothing was written.')"
    passo "$(L 'Scrivo il firmware: NON staccare la corrente' 'Writing the firmware: do NOT unplug the power')"
    trap 'echo; echo "  ${R}$(L "Sto scrivendo il firmware: aspetta che finisca." "Writing the firmware: wait until it finishes.")${N}"' INT
    # scrive dalla RAM: la connessione si chiude, poi l'unità si riavvia da sola
    if [ "$split" = 1 ]; then
        remoto "$dest" 'sysupgrade --archive=/tmp/fw.tgz --force_ver -n -z' 2>&1 | tail -n 3 | sed 's/^/    /'
    else
        remoto "$dest" 'cd /tmp && sysupgrade --kernel=/tmp/uImage.ssc338q --rootfs=/tmp/rootfs.squashfs.ssc338q -n -z' 2>&1 | tail -n 3 | sed 's/^/    /'
    fi
}

# dopo la scrittura: aspetta che l'unità si spenga e torni (di solito con un IP nuovo)
aspetta_ritorno() {
    local vecchio=$1 altri=$2 fine nuovi ip
    passo "$(L "Aspetto il riavvio dell'unità aria (fino a 10 minuti)" 'Waiting for the air unit to reboot (up to 10 minutes)')"
    fine=$(( $(date +%s) + 600 ))
    while [ "$(date +%s)" -lt "$fine" ] && aperta "$vecchio"; do sleep 5; done
    scrivi "$(L 'Unità aria in riavvio' 'Air unit rebooting')"
    sleep 40
    while [ "$(date +%s)" -lt "$fine" ]; do
        if aperta "$vecchio"; then RITORNO=$vecchio; return; fi
        nuovi=$(cerca | awk '$2 == "aria" { print $1 }')
        for ip in $altri; do nuovi=$(echo "$nuovi" | grep -vxF "$ip"); done
        if [ "$(echo "$nuovi" | grep -c .)" = 1 ]; then RITORNO=$nuovi; return; fi
        sleep 10
    done
    echo
    read -r -p "  ${Y}$(L "Non ritrovo l'unità aria (di solito cambia IP). Scrivi il suo IP dalla pagina del router: " "I cannot find the air unit (its IP usually changes). Type its IP from your router page: ")${N}" ip
    [ -n "$ip" ] || ferma "$(L "Unità aria non ritrovata. Quando la trovi usa 'Solo abbina'." "Air unit not found. When you find it use 'Pair only'.")"
    RITORNO=$ip
}

abbina() {
    local aria=$1 vrx=$2 tmp fine
    passo "$(L 'Abbinamento' 'Pairing')"
    tmp=$(mktemp)
    remoto "radxa@$vrx" 'sudo -n cat /etc/drone.key' > "$tmp"
    if [ "$(wc -c < "$tmp")" != 64 ]; then rm -f "$tmp"; ferma "$(L 'Non riesco a leggere la chiave del VRX.' 'Cannot read the VRX key.')"; fi
    if [ "$PROVA" = 1 ]; then rm -f "$tmp"; scrivi "PROVA: chiave letta, NON scritta"; return 0; fi
    remoto "root@$aria" '[ -f /etc/drone.key.predefinita ] || cp /etc/drone.key /etc/drone.key.predefinita; cat > /etc/drone.key.nuova && [ $(wc -c < /etc/drone.key.nuova) = 64 ] && mv /etc/drone.key.nuova /etc/drone.key && chmod 600 /etc/drone.key && echo OK' < "$tmp" | grep -q OK
    local r=$?
    rm -f "$tmp"
    [ $r = 0 ] || ferma "$(L "Chiave non scritta nell'unità aria." 'Key not written to the air unit.')"
    ok "$(L "Chiave del VRX copiata nell'unità aria (quella di prima in /etc/drone.key.predefinita)" 'VRX key copied to the air unit (old one in /etc/drone.key.predefinita)')"
    scrivi "$(L "Riavvio l'unità aria e aspetto il collegamento radio (fino a 3 minuti)..." 'Rebooting the air unit and waiting for the radio link (up to 3 minutes)...')"
    remoto "root@$aria" reboot >/dev/null 2>&1
    sleep 30
    fine=$(( $(date +%s) + 180 ))
    while [ "$(date +%s)" -lt "$fine" ]; do
        remoto "radxa@$vrx" 'ping -c 2 -W 2 10.5.0.10 >/dev/null' 2>/dev/null && return 0
        sleep 5
    done
    return 1
}

accesso_vrx() {
    accesso "radxa@$1" "$(L 'del VRX' 'to the VRX')" \
        "$(L 'Scrivi la password del VRX (utente radxa, quella scelta al primo avvio). Mentre scrivi le lettere non si vedono: è normale.' 'Type the VRX password (user radxa, the one chosen at first boot). The letters are not shown while you type: that is normal.')"
    remoto "radxa@$1" 'sudo -n test -f /etc/drone.key && echo OK' 2>/dev/null | grep -q OK ||
        ferma "$(L 'Il VRX non ha la chiave di collegamento (/etc/drone.key) o non permette sudo.' 'The VRX has no link key (/etc/drone.key) or does not allow sudo.')"
}
# In che stato è l'unità aria, senza bisogno di password:
#   nuova  = OpenIPC con le impostazioni azzerate: finché il proprietario non accetta la
#            licenza e sceglie una password rifiuta ogni comando, dicendolo (openipc-claim);
#   pronta = accetta la chiave o chiede la password;   muta = non risponde (si sta avviando)
stato_aria() {
    local out r
    out=$(remoto "root@$1" 'echo ok' 2>&1 < /dev/null); r=$?
    case "$out" in
        *"has not been set up yet"*) echo nuova ;;
        *"Permission denied"*) echo pronta ;;
        *) if [ $r = 0 ]; then echo pronta; else echo muta; fi ;;
    esac
}
# Prima configurazione: la licenza e la password sono del proprietario, quindi l'installer apre
# solo la pagina dell'unità aria e aspetta che abbia finito. Vero se c'era da configurare.
prima_configurazione() {
    local url="http://$1/" fine st n
    st=$(stato_aria "$1")
    for n in 1 2 3 4 5; do [ "$st" = muta ] || break; sleep 3; st=$(stato_aria "$1"); done   # si sta avviando
    [ "$st" = nuova ] || return 1
    avviso "$(L "L'unità aria è nuova o appena azzerata: va configurata una volta sola, nel browser:" 'The air unit is new or has just been erased: it must be set up once, in the browser:') $url"
    echo "  $(L "1. Leggi la licenza di Majestic (il programma del video) e, se sei d'accordo, accettala." '1. Read the licence of Majestic (the video software) and, if you agree, accept it.')"
    echo "  $(L "2. Scegli la TUA password per l'unità aria e segnatela." '2. Choose YOUR air unit password and write it down.')"
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v xdg-open >/dev/null; then
        (xdg-open "$url" >/dev/null 2>&1 &)
    fi
    scrivi "$(L 'Aspetto che tu finisca nella pagina: poi continuo da solo...' 'Waiting for you to finish on the page: then I go on by myself...')"
    fine=$(( $(date +%s) + 900 ))
    while [ "$(stato_aria "$1")" != pronta ]; do
        if [ "$(date +%s)" -ge "$fine" ]; then
            chiedi "$(L "L'unità aria non è ancora configurata. Aspetto ancora?" 'The air unit is not set up yet. Keep waiting?')" ||
                ferma "$(L "Configurazione non finita. Completa la pagina $url, poi scegli 'Solo abbina'." "Setup not finished. Complete the page $url, then choose 'Pair only'.")"
            fine=$(( $(date +%s) + 900 ))
        fi
        sleep 3
    done
    ok "$(L 'Unità aria configurata' 'Air unit set up')"
}
accesso_aria() {
    local spiega
    if prima_configurazione "$1"; then
        spiega=$(L "Scrivi la password che hai appena scelto nella pagina (serve una volta sola). Le lettere non si vedono: è normale." 'Type the password you have just chosen on the page (needed only once). The letters are not shown: that is normal.')
    else
        spiega=$(L "Scrivi la password dell'unità aria (utente root): è quella che hai scelto tu; con un OpenIPC vecchio, mai configurato, può essere 12345. Le lettere non si vedono: è normale." 'Type the air unit password (user root): it is the one you chose; with an old OpenIPC, never set up, it may be 12345. The letters are not shown: that is normal.')
    fi
    accesso "root@$1" "$(L "dell'unità aria" 'to the air unit')" "$spiega"
}

fatto() {
    if [ "$PROVA" = 1 ]; then echo; scrivi "PROVA finita: niente scritto."; return; fi
    echo; echo "  ${G}${B}$(L 'FATTO: unità aria e VRX collegati. Il video deve comparire negli occhiali.' 'DONE: air unit and VRX linked. The video must appear in the goggles.')${N}"
    echo "$(date +%H:%M:%S)  FATTO" >> "$REGISTRO" 2>/dev/null
}
non_collegati() { ferma "$(L "Chiave copiata, ma il VRX non vede ancora l'unità aria. Controlla le antenne e aspetta un minuto." 'Key copied, but the VRX does not see the air unit yet. Check the antennas and wait a minute.')"; }

scegli_ip() {   # $1 tipo (aria/vrx), $2 domanda; risultato in IP
    local trovati n d
    trovati=$(echo "$CERCATI" | awk -v t="$1" '$2 == t { print $1 }')
    n=$(echo "$trovati" | grep -c .)
    d=$(echo "$trovati" | head -n 1)
    [ "$n" -gt 1 ] && scrivi "$(L 'Trovati più di uno:' 'More than one found:') $(echo $trovati)"
    read -r -p "  $2 [${d:-?}]: " IP
    IP=${IP:-$d}
    [[ $IP =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]] || ferma "$(L 'IP non valido.' 'Invalid IP.')"
}

principale() {
    local fw="" scelta aria vrx altri
    for a in "$@"; do case "$a" in --prova) PROVA=1 ;; *) fw=$a ;; esac; done
    mkdir -p "$DATI" "$DOCUMENTI"
    sshopt
    echo "${B}Ichnusa Installer VTX $VERSIONE${N}$([ $PROVA = 1 ] && echo ' - PROVA')"
    read -r -p "  Lingua / Language: 1 Italiano, 2 English [$([ "$LINGUA" = it ] && echo 1 || echo 2)]: " scelta
    case "$scelta" in 1) LINGUA=it ;; 2) LINGUA=en ;; esac
    echo "$LINGUA" > "$DATI/lingua.txt"
    echo "$(date '+%Y-%m-%d %H:%M:%S')  Ichnusa Installer VTX $VERSIONE" >> "$REGISTRO"
    echo "  $(L "Unità aria e VRX accesi e collegati al router con il cavo di rete." 'Air unit and VRX switched on and connected to the router with a network cable.')"
    for c in ssh ssh-keygen tar md5sum timeout; do
        command -v $c >/dev/null || ferma "$(L "Manca il comando $c: installalo (pacchetto openssh-client / coreutils)." "Command $c is missing: install it (openssh-client / coreutils package).")"
    done

    echo
    echo "  1) $(L 'INSTALLA E ABBINA (firmware + chiave)' 'INSTALL AND PAIR (firmware + key)')"
    echo "  2) $(L 'SOLO ABBINA (unità aria già installata)' 'PAIR ONLY (air unit already installed)')"
    read -r -p "  $(L 'Scegli' 'Choose') [1]: " scelta
    scelta=${scelta:-1}
    [ "$scelta" = 1 ] || [ "$scelta" = 2 ] || exit 0

    if [ "$scelta" = 1 ]; then
        passo "$(L 'Firmware' 'Firmware')"
        [ -n "$fw" ] || fw=$(trova_firmware)
        read -r -p "  $(L 'File del firmware' 'Firmware file') [${fw:-?}]: " a
        fw=${a:-$fw}
        controlla_firmware "$fw"
    fi

    passo "$(L 'Cerco unità aria e VRX nella rete' 'Searching the network for air unit and VRX')"
    CERCATI=$(cerca)
    scrivi "$(L 'Trovati' 'Found'): $(echo "$CERCATI" | awk '$2=="aria"' | grep -c .) $(L 'unità aria' 'air unit(s)'), $(echo "$CERCATI" | awk '$2=="vrx"' | grep -c .) VRX"
    scegli_ip aria "$(L "IP dell'unità aria" 'Air unit IP')"; aria=$IP
    scegli_ip vrx "$(L 'IP del VRX' 'VRX IP')"; vrx=$IP
    chiave_installer

    passo "$(L 'Controllo il VRX' 'Checking the VRX')"
    accesso_vrx "$vrx"
    passo "$(L "Controllo l'unità aria" 'Checking the air unit')"
    accesso_aria "$aria"

    if [ "$scelta" = 2 ]; then
        if abbina "$aria" "$vrx"; then fatto; else non_collegati; fi
        return
    fi

    identifica "root@$aria"
    scrivi "SoC $SOC, sensor $SENSOR, split $SPLIT, Ichnusa '$ICHNUSA', MAC $MAC"
    [ "$SOC" = ssc338q ] || ferma "$(L "Questa unità aria non è una SSC338Q (RunCam WiFiLink): è '$SOC'. Il firmware non è adatto, non scrivo niente." "This air unit is not an SSC338Q (RunCam WiFiLink): it is '$SOC'. The firmware does not fit, nothing written.")"
    if [ -n "$ICHNUSA" ]; then
        avviso "$(L "Su questa unità aria c'è già Ichnusa ($ICHNUSA)." "This air unit already has Ichnusa ($ICHNUSA).")"
        if ! chiedi "$(L "Reinstallo il firmware? (le impostazioni dell'unità aria si cancellano; No = solo abbinamento)" 'Reinstall the firmware? (air unit settings are erased; No = pair only)')"; then
            if abbina "$aria" "$vrx"; then fatto; else non_collegati; fi
            return
        fi
    fi
    passo "$(L 'Copia della flash sul PC' 'Flash backup on the PC')"
    copia_flash "root@$aria"
    altri=$(echo "$CERCATI" | awk -v a="$aria" '$2 == "aria" && $1 != a { print $1 }')
    passo "$(L 'Firmware' 'Firmware')"
    scrivi_firmware "root@$aria" "$fw" "$SPLIT"
    if [ "$PROVA" = 1 ]; then echo; scrivi "PROVA finita: niente scritto."; return; fi
    aspetta_ritorno "$aria" "$altri"
    trap - INT
    ok "$(L 'Unità aria di nuovo in rete:' 'Air unit back on the network:') $RITORNO"
    ssh-keygen -R "$RITORNO" -f "$NOTI" >/dev/null 2>&1     # chiavi nuove dopo l'installazione
    [ "$RITORNO" != "$aria" ] && ssh-keygen -R "$aria" -f "$NOTI" >/dev/null 2>&1
    passo "$(L "Prima configurazione dell'unità aria" 'First setup of the air unit')"
    accesso_aria "$RITORNO"
    if abbina "$RITORNO" "$vrx"; then
        fatto
        echo "  $(L 'Ora puoi staccare il cavo di rete.' 'You can now unplug the network cable.')"
    else non_collegati; fi
}

# eseguito (non "source"): parte
if [ "${BASH_SOURCE[0]}" = "$0" ]; then principale "$@"; fi
