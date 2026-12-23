# Ichnusa Installer VTX - installa il firmware Ichnusa sull'unità aria (VTX) e la
# abbina al VRX, da Windows, senza OpenIPC Companion e senza Git Bash.
#
# Fa gli stessi passi della guida (docs/INSTALLAZIONE.md, punto 3):
#   1. trova unità aria (SSH dropbear) e VRX (SSH OpenSSH) nella rete di casa;
#   2. entra con una chiave SSH tutta sua (in %LOCALAPPDATA%\Ichnusa FPV\installer-vtx):
#      la prima volta la password si scrive in una finestra nera, poi non serve più;
#   3. controlla che l'unità aria sia una SSC338Q (RunCam WiFiLink);
#   4. salva sul PC la copia completa della flash (Documenti\Ichnusa FPV);
#   5. carica il firmware, ne controlla l'MD5 e lo scrive (caso 1: kernel + rootfs;
#      caso 2, flash "split": corregge una volta il bootloader e usa firmware.bin);
#   6. ritrova l'unità aria dopo il riavvio (di solito cambia IP) e apre la sua pagina nel
#      browser: lì il proprietario accetta la licenza e sceglie la password;
#   7. copia la chiave di collegamento (drone.key) dal VRX e aspetta che si colleghino.
# "Solo abbina" fa solo il punto 7 (unità aria già installata).
#
# Usa ssh.exe di Windows (OpenSSH, c'è in Windows 10 1809 e successivi).
# Prova senza scrivere niente: -Prova (si ferma prima di scrivere firmware e chiave).
# Per gli sviluppatori: -SoloFunzioni carica le funzioni senza aprire la finestra;
# ICHNUSA_INSTALLER_KEY / ICHNUSA_INSTALLER_KNOWN usano un'altra chiave / altri host noti,
# ICHNUSA_INSTALLER_DIR un'altra cartella per dati, copie e registro.
param([switch]$Prova, [switch]$SoloFunzioni)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$Titolo = 'Ichnusa Installer VTX'
$Qui = $PSScriptRoot
$Versione = (Get-Content -LiteralPath (Join-Path $Qui 'versione.txt') -ErrorAction SilentlyContinue | Select-Object -First 1)
if (-not $Versione) { $Versione = 'dev' }
$script:IT = [Globalization.CultureInfo]::CurrentUICulture.TwoLetterISOLanguageName -eq 'it'
function L([string]$it, [string]$en) { if ($script:IT) { $it } else { $en } }

# --- cartelle e chiave SSH dell'installer -----------------------------------
$Dati = Join-Path $env:LOCALAPPDATA 'Ichnusa FPV\installer-vtx'
$Documenti = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Ichnusa FPV'
if ($env:ICHNUSA_INSTALLER_DIR) { $Dati = $env:ICHNUSA_INSTALLER_DIR; $Documenti = $env:ICHNUSA_INSTALLER_DIR }
New-Item -ItemType Directory -Force -Path $Dati | Out-Null
$FileLingua = Join-Path $Dati 'lingua.txt'           # scelta nella finestra: it / en
$l = Get-Content -LiteralPath $FileLingua -ErrorAction SilentlyContinue | Select-Object -First 1
if ($l -eq 'it') { $script:IT = $true } elseif ($l -eq 'en') { $script:IT = $false }
$Chiave = Join-Path $Dati 'id_ed25519'
$Noti = Join-Path $Dati 'known_hosts'
if ($env:ICHNUSA_INSTALLER_KEY) { $Chiave = $env:ICHNUSA_INSTALLER_KEY }
if ($env:ICHNUSA_INSTALLER_KNOWN) { $Noti = $env:ICHNUSA_INSTALLER_KNOWN }
New-Item -ItemType Directory -Force -Path $Documenti | Out-Null
$Registro = Join-Path $Documenti 'installer-vtx.log'

$SshDir = Join-Path $env:SystemRoot 'System32\OpenSSH'
$Ssh = Join-Path $SshDir 'ssh.exe'
$SshKeygen = Join-Path $SshDir 'ssh-keygen.exe'
$Tar = Join-Path $env:SystemRoot 'System32\tar.exe'

# --- finestra ----------------------------------------------------------------
$form = New-Object System.Windows.Forms.Form
$form.Text = "$Titolo $Versione"
$form.Size = New-Object System.Drawing.Size(780, 680)
$form.StartPosition = 'CenterScreen'
$form.FormBorderStyle = 'FixedSingle'
$form.MaximizeBox = $false
$form.Font = New-Object System.Drawing.Font('Segoe UI', 10)
$icoFile = Join-Path $Qui 'ichnusa.ico'
if (Test-Path $icoFile) { $form.Icon = New-Object System.Drawing.Icon $icoFile }

$logo = New-Object System.Windows.Forms.PictureBox
$logo.Location = New-Object System.Drawing.Point(16, 12)
$logo.Size = New-Object System.Drawing.Size(72, 72)
$logo.SizeMode = 'Zoom'
$logoFile = Join-Path $Qui 'logo.png'
if (-not (Test-Path $logoFile)) { $logoFile = Join-Path $Qui '..\..\logo.png' }   # dalla cartella del progetto
if (Test-Path $logoFile) { $logo.Image = [System.Drawing.Image]::FromFile($logoFile) }
$form.Controls.Add($logo)

$lblTit = New-Object System.Windows.Forms.Label
$lblTit.Text = $Titolo
$lblTit.Font = New-Object System.Drawing.Font('Segoe UI', 16, [System.Drawing.FontStyle]::Bold)
$lblTit.Location = New-Object System.Drawing.Point(100, 14)
$lblTit.AutoSize = $true
$form.Controls.Add($lblTit)
$lblSub = New-Object System.Windows.Forms.Label
$lblSub.Text = L "Firmware Ichnusa sull'unità aria e abbinamento al VRX. Unità aria e VRX accesi e collegati al router con il cavo di rete." "Ichnusa firmware on the air unit and pairing with the VRX. Air unit and VRX switched on and connected to the router with a network cable."
$lblSub.Location = New-Object System.Drawing.Point(102, 50)
$lblSub.Size = New-Object System.Drawing.Size(650, 40)
$form.Controls.Add($lblSub)

function New-Group([string]$testo, [int]$y, [int]$h) {
    $g = New-Object System.Windows.Forms.GroupBox
    $g.Text = $testo
    $g.Location = New-Object System.Drawing.Point(16, $y)
    $g.Size = New-Object System.Drawing.Size(732, $h)
    $form.Controls.Add($g)
    $g
}
$g1 = New-Group (L '1. Firmware' '1. Firmware') 96 62
$txtFw = New-Object System.Windows.Forms.TextBox
$txtFw.Location = New-Object System.Drawing.Point(12, 24)
$txtFw.Size = New-Object System.Drawing.Size(590, 26)
$g1.Controls.Add($txtFw)
$btnFw = New-Object System.Windows.Forms.Button
$btnFw.Text = L 'Sfoglia...' 'Browse...'
$btnFw.Location = New-Object System.Drawing.Point(610, 22)
$btnFw.Size = New-Object System.Drawing.Size(108, 30)
$g1.Controls.Add($btnFw)

$g2 = New-Group (L '2. Unità aria e VRX nella rete' '2. Air unit and VRX on the network') 166 96
$lA = New-Object System.Windows.Forms.Label
$lA.Text = L 'Unità aria (IP):' 'Air unit (IP):'
$lA.Location = New-Object System.Drawing.Point(12, 28); $lA.AutoSize = $true
$g2.Controls.Add($lA)
$cbAria = New-Object System.Windows.Forms.ComboBox
$cbAria.Location = New-Object System.Drawing.Point(140, 24); $cbAria.Size = New-Object System.Drawing.Size(200, 26)
$g2.Controls.Add($cbAria)
$lV = New-Object System.Windows.Forms.Label
$lV.Text = 'VRX (IP):'
$lV.Location = New-Object System.Drawing.Point(12, 62); $lV.AutoSize = $true
$g2.Controls.Add($lV)
$cbVrx = New-Object System.Windows.Forms.ComboBox
$cbVrx.Location = New-Object System.Drawing.Point(140, 58); $cbVrx.Size = New-Object System.Drawing.Size(200, 26)
$g2.Controls.Add($cbVrx)
$btnCerca = New-Object System.Windows.Forms.Button
$btnCerca.Text = L 'Cerca in rete' 'Search network'
$btnCerca.Location = New-Object System.Drawing.Point(360, 22); $btnCerca.Size = New-Object System.Drawing.Size(160, 32)
$g2.Controls.Add($btnCerca)
$lCerca = New-Object System.Windows.Forms.Label
$lCerca.Text = L "Se non li trova, scrivi l'IP che vedi nella pagina del router." "If not found, type the IP from your router page."
$lCerca.Location = New-Object System.Drawing.Point(360, 60); $lCerca.Size = New-Object System.Drawing.Size(360, 30)
$lCerca.ForeColor = [System.Drawing.Color]::DimGray
$g2.Controls.Add($lCerca)

$btnInstalla = New-Object System.Windows.Forms.Button
$btnInstalla.Text = L '3. INSTALLA E ABBINA' '3. INSTALL AND PAIR'
$btnInstalla.Font = New-Object System.Drawing.Font('Segoe UI', 11, [System.Drawing.FontStyle]::Bold)
$btnInstalla.Location = New-Object System.Drawing.Point(16, 272); $btnInstalla.Size = New-Object System.Drawing.Size(360, 44)
$btnInstalla.BackColor = [System.Drawing.Color]::FromArgb(47, 125, 246); $btnInstalla.ForeColor = [System.Drawing.Color]::White
$btnInstalla.FlatStyle = 'Flat'
$form.Controls.Add($btnInstalla)
$btnAbbina = New-Object System.Windows.Forms.Button
$btnAbbina.Text = L 'Solo abbina' 'Pair only'
$btnAbbina.Location = New-Object System.Drawing.Point(388, 272); $btnAbbina.Size = New-Object System.Drawing.Size(170, 44)
$form.Controls.Add($btnAbbina)
$btnCartella = New-Object System.Windows.Forms.Button
$btnCartella.Text = L 'Copie e registro' 'Backups and log'
$btnCartella.Location = New-Object System.Drawing.Point(570, 272); $btnCartella.Size = New-Object System.Drawing.Size(178, 44)
$form.Controls.Add($btnCartella)

$bar = New-Object System.Windows.Forms.ProgressBar
$bar.Location = New-Object System.Drawing.Point(16, 328); $bar.Size = New-Object System.Drawing.Size(732, 18)
$bar.Maximum = 100
$form.Controls.Add($bar)
$lblStato = New-Object System.Windows.Forms.Label
$lblStato.Location = New-Object System.Drawing.Point(16, 350); $lblStato.Size = New-Object System.Drawing.Size(732, 24)
$lblStato.Font = New-Object System.Drawing.Font('Segoe UI', 10, [System.Drawing.FontStyle]::Bold)
$form.Controls.Add($lblStato)
$log = New-Object System.Windows.Forms.TextBox
$log.Multiline = $true; $log.ReadOnly = $true; $log.ScrollBars = 'Vertical'
$log.Location = New-Object System.Drawing.Point(16, 378); $log.Size = New-Object System.Drawing.Size(732, 216)
$log.Font = New-Object System.Drawing.Font('Consolas', 9)
$log.BackColor = [System.Drawing.Color]::White
$form.Controls.Add($log)
$lblAvviso = New-Object System.Windows.Forms.Label
$lblAvviso.Text = L "⚠ Durante l'installazione NON staccare la corrente dell'unità aria." "⚠ During the installation do NOT unplug the air unit power."
$lblAvviso.ForeColor = [System.Drawing.Color]::Firebrick
$lblAvviso.Location = New-Object System.Drawing.Point(16, 604); $lblAvviso.Size = New-Object System.Drawing.Size(732, 24)
$form.Controls.Add($lblAvviso)

# lingua della finestra: Italiano / English (si ricorda per la volta dopo)
$lLingua = New-Object System.Windows.Forms.Label
$lLingua.Location = New-Object System.Drawing.Point(560, 18); $lLingua.Size = New-Object System.Drawing.Size(80, 24)
$lLingua.TextAlign = 'MiddleRight'
$form.Controls.Add($lLingua)
$cbLingua = New-Object System.Windows.Forms.ComboBox
$cbLingua.DropDownStyle = 'DropDownList'
[void]$cbLingua.Items.Add('Italiano'); [void]$cbLingua.Items.Add('English')
$cbLingua.Location = New-Object System.Drawing.Point(644, 16); $cbLingua.Size = New-Object System.Drawing.Size(104, 26)
$form.Controls.Add($cbLingua)
function Testi {
    $lblSub.Text = L "Firmware Ichnusa sull'unità aria e abbinamento al VRX. Unità aria e VRX accesi e collegati al router con il cavo di rete." "Ichnusa firmware on the air unit and pairing with the VRX. Air unit and VRX switched on and connected to the router with a network cable."
    $btnFw.Text = L 'Sfoglia...' 'Browse...'
    $lA.Text = L 'Unità aria (IP):' 'Air unit (IP):'
    $btnCerca.Text = L 'Cerca in rete' 'Search network'
    $lCerca.Text = L "Se non li trova, scrivi l'IP che vedi nella pagina del router." "If not found, type the IP from your router page."
    $btnInstalla.Text = L '3. INSTALLA E ABBINA' '3. INSTALL AND PAIR'
    $btnAbbina.Text = L 'Solo abbina' 'Pair only'
    $btnCartella.Text = L 'Copie e registro' 'Backups and log'
    $lblAvviso.Text = L "⚠ Durante l'installazione NON staccare la corrente dell'unità aria." "⚠ During the installation do NOT unplug the air unit power."
    $g1.Text = L '1. Firmware' '1. Firmware'
    $g2.Text = L '2. Unità aria e VRX nella rete' '2. Air unit and VRX on the network'
    $lLingua.Text = L 'Lingua:' 'Language:'
}
Testi
$cbLingua.SelectedIndex = if ($script:IT) { 0 } else { 1 }
$cbLingua.Add_SelectedIndexChanged({
    $script:IT = $cbLingua.SelectedIndex -eq 0
    Set-Content -LiteralPath $FileLingua -Value $(if ($script:IT) { 'it' } else { 'en' }) -Encoding ascii
    Testi
})

# --- registro e attese -------------------------------------------------------
function Scrivi([string]$testo) {
    $riga = "$(Get-Date -Format 'HH:mm:ss')  $testo"
    $log.AppendText($riga + "`r`n")
    Add-Content -LiteralPath $Registro -Value $riga -Encoding UTF8
    [System.Windows.Forms.Application]::DoEvents()
}
function Stato([string]$testo, [int]$perc = -1) {
    $lblStato.Text = $testo
    if ($perc -ge 0) { $bar.Value = [Math]::Min(100, $perc) }
    Scrivi $testo
}
function Aspetta([double]$secondi) {
    $fine = (Get-Date).AddSeconds($secondi)
    while ((Get-Date) -lt $fine) { Start-Sleep -Milliseconds 100; [System.Windows.Forms.Application]::DoEvents() }
}
function Chiedi([string]$testo, [string]$icona = 'Question') {
    [System.Windows.Forms.MessageBox]::Show($form, $testo, $Titolo, 'YesNo', $icona) -eq 'Yes'
}
function Avvisa([string]$testo, [string]$icona = 'Information') {
    [void][System.Windows.Forms.MessageBox]::Show($form, $testo, $Titolo, 'OK', $icona)
}
class Errore : Exception { Errore([string]$m) : base($m) {} }
function Ferma([string]$m) { throw [Errore]::new($m) }

# --- SSH ---------------------------------------------------------------------
# opzioni comuni: chiave dell'installer, niente domande, host noti in un file tutto suo
function OpzioniSsh {
    "-i `"$Chiave`" -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new " +
    "-o `"UserKnownHostsFile=\`"$Noti\`"`" -o ConnectTimeout=8 -o ServerAliveInterval=5 " +
    "-o ServerAliveCountMax=3 -o LogLevel=ERROR"
}

# Comando sul dispositivo. $Script: testo mandato a "sh -s" (righe Unix), per i comandi
# con virgolette; $Dentro: file da mandare sullo stdin; $Fuori: file dove salvare lo stdout.
function Remoto([string]$dest, [string]$comando, [string]$Script = $null, [string]$Dentro = $null,
                [string]$Fuori = $null, [int]$Timeout = 120) {
    if ($Script) { $comando = 'sh -s' }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Ssh
    $psi.Arguments = "$(OpzioniSsh) -o BatchMode=yes $dest `"$comando`""
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardInput = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $p = [System.Diagnostics.Process]::Start($psi)
    $tIn = $null; $fIn = $null; $fOut = $null
    if ($Script) {
        $b = [Text.Encoding]::UTF8.GetBytes(($Script -replace "`r`n", "`n") + "`n")
        $p.StandardInput.BaseStream.Write($b, 0, $b.Length); $p.StandardInput.Close()
    } elseif ($Dentro) {
        $fIn = [IO.File]::OpenRead($Dentro)
        $tIn = $fIn.CopyToAsync($p.StandardInput.BaseStream)
    } else { $p.StandardInput.Close() }
    if ($Fuori) {
        $fOut = [IO.File]::Create($Fuori)
        $tOut = $p.StandardOutput.BaseStream.CopyToAsync($fOut)
    } else { $tOut = $p.StandardOutput.ReadToEndAsync() }
    $tErr = $p.StandardError.ReadToEndAsync()
    $fine = (Get-Date).AddSeconds($Timeout)
    $chiuso = $false
    while (-not $p.HasExited) {
        if ($tIn -and $tIn.IsCompleted -and -not $chiuso) { $p.StandardInput.Close(); $chiuso = $true }
        if ((Get-Date) -gt $fine) { try { $p.Kill() } catch {}; break }
        Start-Sleep -Milliseconds 50
        [System.Windows.Forms.Application]::DoEvents()
    }
    $p.WaitForExit()
    try { $tOut.Wait(5000) | Out-Null } catch {}
    if ($fIn) { $fIn.Dispose() }
    if ($fOut) { $fOut.Dispose() }
    $out = if ($Fuori) { '' } else { $tOut.Result }
    [pscustomobject]@{ Ok = ($p.ExitCode -eq 0); Codice = $p.ExitCode; Out = "$out".Trim(); Err = "$($tErr.Result)".Trim() }
}

function ChiaveInstaller {
    if (Test-Path $Chiave) { return }
    Scrivi (L 'Creo la chiave SSH dell''installer' 'Creating the installer SSH key')
    $p = Start-Process -FilePath $SshKeygen -ArgumentList "-q -t ed25519 -N `"`" -C ichnusa-installer-vtx -f `"$Chiave`"" -NoNewWindow -Wait -PassThru
    if ($p.ExitCode -ne 0 -or -not (Test-Path $Chiave)) { Ferma (L 'Non riesco a creare la chiave SSH.' 'Cannot create the SSH key.') }
}

# Entra con la chiave; se non va, apre la finestra nera per la password e mette la chiave
# nel dispositivo.
function Accesso([string]$dest, [string]$nome, [string]$spiega) {
    $r = Remoto $dest 'echo ok' -Timeout 20
    if ($r.Ok) { return }
    $pub = (Get-Content -LiteralPath "$Chiave.pub" -Raw).Trim()
    $b64 = [Convert]::ToBase64String([Text.Encoding]::ASCII.GetBytes($pub + "`n"))
    if ($dest -like 'root@*') {
        $metti = "mkdir -p /root/.ssh; f=/root/.ssh/authorized_keys; echo $b64 | base64 -d > /tmp/k.pub; grep -qf /tmp/k.pub `$f 2>/dev/null || cat /tmp/k.pub >> `$f; rm -f /tmp/k.pub; cp `$f /etc/dropbear/authorized_keys 2>/dev/null; echo CHIAVE-OK"
    } else {
        $metti = "mkdir -p ~/.ssh; chmod 700 ~/.ssh; f=~/.ssh/authorized_keys; echo $b64 | base64 -d > /tmp/k.pub; grep -qf /tmp/k.pub `$f 2>/dev/null || cat /tmp/k.pub >> `$f; rm -f /tmp/k.pub; chmod 600 `$f; echo CHIAVE-OK"
    }
    for ($prova = 1; $prova -le 3; $prova++) {
        Avvisa $spiega
        Scrivi (L "Finestra nera per la password $nome" "Black window for the $nome password")
        $p = Start-Process -FilePath $Ssh -ArgumentList "$(OpzioniSsh) -t $dest `"$metti`"" -Wait -PassThru
        $r = Remoto $dest 'echo ok' -Timeout 20
        if ($r.Ok) { Scrivi (L "Accesso con la chiave ${nome}: OK" "Key access to ${nome}: OK"); return }
        if (-not (Chiedi (L "Accesso $nome non riuscito (password sbagliata?). Riprovo?" "Cannot log in to $nome (wrong password?). Try again?") 'Warning')) { break }
    }
    Ferma (L "Accesso $nome non riuscito." "Login to $nome failed.")
}

# --- ricerca in rete ---------------------------------------------------------
function ReteLocale {
    $ip = @()
    foreach ($ni in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
        if ($ni.OperationalStatus -ne 'Up' -or $ni.NetworkInterfaceType -eq 'Loopback') { continue }
        foreach ($u in $ni.GetIPProperties().UnicastAddresses) {
            if ($u.Address.AddressFamily -ne 'InterNetwork') { continue }
            $s = $u.Address.ToString()
            if ($s -like '169.254.*' -or $s -like '10.5.0.*') { continue }    # 10.5.0.x: tunnel wfb-ng
            $ip += $s
        }
    }
    $ip | ForEach-Object { ($_ -split '\.')[0..2] -join '.' } | Select-Object -Unique
}

# porta 22 aperta: dropbear = unità aria OpenIPC, OpenSSH Debian = VRX
function Cerca {
    $trovati = @()
    foreach ($rete in ReteLocale) {
        $prove = @()
        for ($i = 1; $i -le 254; $i++) {
            $c = New-Object System.Net.Sockets.TcpClient
            $prove += [pscustomobject]@{ Ip = "$rete.$i"; C = $c; T = $c.ConnectAsync("$rete.$i", 22) }
        }
        $fine = (Get-Date).AddMilliseconds(1500)
        while ((Get-Date) -lt $fine) { Start-Sleep -Milliseconds 50; [System.Windows.Forms.Application]::DoEvents() }
        foreach ($p in $prove) {
            if ($p.T.IsCompleted -and -not $p.T.IsFaulted -and $p.C.Connected) {
                $banner = ''
                try {
                    $st = $p.C.GetStream(); $st.ReadTimeout = 1500
                    $buf = New-Object byte[] 128
                    $n = $st.Read($buf, 0, $buf.Length)
                    $banner = [Text.Encoding]::ASCII.GetString($buf, 0, $n).Trim()
                } catch {}
                $tipo = if ($banner -match 'dropbear') { 'aria' } elseif ($banner -match 'OpenSSH') { 'vrx' } else { '' }
                if ($tipo) { $trovati += [pscustomobject]@{ Ip = $p.Ip; Tipo = $tipo } }
            }
            $p.C.Dispose()
        }
    }
    $trovati
}

function Aperta([string]$ip) {
    $c = New-Object System.Net.Sockets.TcpClient
    try { $c.ConnectAsync($ip, 22).Wait(1500) -and $c.Connected } catch { $false } finally { $c.Dispose() }
}

# --- firmware ----------------------------------------------------------------
function TrovaFirmware {
    $dove = @($Qui, (Join-Path $env:USERPROFILE 'Downloads'), [Environment]::GetFolderPath('Desktop'))
    foreach ($d in $dove) {
        $f = Get-ChildItem -LiteralPath $d -Filter 'unit-air-ssc338q-*.tgz' -ErrorAction SilentlyContinue |
             Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($f) { return $f.FullName }
    }
    ''
}

function ControllaFirmware([string]$fw) {
    if (-not $fw -or -not (Test-Path -LiteralPath $fw)) { Ferma (L 'Scegli il file del firmware (unit-air-ssc338q-....tgz).' 'Choose the firmware file (unit-air-ssc338q-....tgz).') }
    $elenco = & $Tar -tzf $fw 2>$null
    foreach ($n in 'uImage.ssc338q', 'rootfs.squashfs.ssc338q', 'firmware.bin.ssc338q') {
        if ($elenco -notcontains $n) { Ferma ((L "Nel firmware manca $n : non è il pacchetto giusto." "$n is missing from the firmware: wrong package.")) }
    }
    # data del kernel (intestazione uImage, byte 8-11): con un kernel più vecchio dell'8/12/2026
    # l'unità con la flash "split" non riparte (provato il 17/12/2026)
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("ichnusa-fw-" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    try {
        & $Tar -xzf $fw -C $tmp uImage.ssc338q 2>$null
        $k = Join-Path $tmp 'uImage.ssc338q'
        if (-not (Test-Path -LiteralPath $k)) { Ferma (L 'Non riesco a leggere il kernel nel firmware.' 'Cannot read the kernel in the firmware.') }
        $b = [IO.File]::ReadAllBytes($k)
        $sec = ([long]$b[8] -shl 24) + ([long]$b[9] -shl 16) + ([long]$b[10] -shl 8) + [long]$b[11]
        $data = [DateTimeOffset]::FromUnixTimeSeconds($sec).UtcDateTime
        if ($data -lt [datetime]'2026-12-08') {
            Ferma (L "Il kernel del firmware è troppo vecchio ($($data.ToString('yyyy-MM-dd'))): l'unità aria non ripartirebbe. Usa un firmware Ichnusa più recente." "The firmware kernel is too old ($($data.ToString('yyyy-MM-dd'))): the air unit would not restart. Use a newer Ichnusa firmware.")
        }
    } finally { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue }
    Scrivi ((L 'Firmware: ' 'Firmware: ') + [IO.Path]::GetFileName($fw) + " ($([Math]::Round((Get-Item -LiteralPath $fw).Length / 1MB, 1)) MB)")
}

# --- passi -------------------------------------------------------------------
function Identifica([string]$dest) {
    $s = @'
echo "SOC=$(fw_printenv -n soc 2>/dev/null)"
echo "SENSOR=$(fw_printenv -n sensor 2>/dev/null)"
grep -q firmware /proc/mtd && echo SPLIT=1 || echo SPLIT=0
if [ -f /etc/ichnusa-versione ]; then echo "ICHNUSA=$(cat /etc/ichnusa-versione)"; elif [ -x /usr/bin/ichnusa-cmd ]; then echo ICHNUSA=si; else echo ICHNUSA=; fi
echo "MAC=$(cat /sys/class/net/eth0/address 2>/dev/null)"
'@
    $r = Remoto $dest '' -Script $s -Timeout 30
    if (-not $r.Ok) { Ferma (L "Non riesco a leggere l'unità aria: $($r.Err)" "Cannot read the air unit: $($r.Err)") }
    $v = @{}
    foreach ($riga in ($r.Out -split "`n")) { $k, $x = $riga.Trim() -split '=', 2; if ($k) { $v[$k] = $x } }
    $v
}

function CopiaFlash([string]$dest) {
    $dir = Join-Path $Documenti ("copia-flash-unita-aria-" + (Get-Date -Format 'yyyy-MM-dd_HH-mm'))
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $r = Remoto $dest 'cat /proc/mtd' -Timeout 20
    if (-not $r.Ok) { Ferma (L 'Non riesco a leggere le partizioni della flash.' 'Cannot read the flash partitions.') }
    Set-Content -LiteralPath (Join-Path $dir 'mtd.txt') -Value $r.Out -Encoding ASCII
    $part = @()
    foreach ($riga in ($r.Out -split "`n")) {
        if ($riga -match '^mtd(\d+):\s+([0-9a-f]+)\s+[0-9a-f]+\s+"([^"]+)"') {
            $part += [pscustomobject]@{ N = [int]$matches[1]; Dim = [Convert]::ToInt64($matches[2], 16); Nome = $matches[3] }
        }
    }
    # la partizione "firmware" contiene kernel e rootfs: si salvano le altre (bastano per riscriverla)
    $salva = $part | Where-Object { $_.Nome -ne 'firmware' }
    if (-not $salva) { Ferma (L 'Partizioni della flash non riconosciute.' 'Flash partitions not recognised.') }
    foreach ($p in $salva) {
        Scrivi ((L 'Copia flash: ' 'Flash backup: ') + "mtd$($p.N) $($p.Nome) ($([Math]::Round($p.Dim / 1KB)) KB)")
        $file = Join-Path $dir "mtd$($p.N)-$($p.Nome).bin"
        $r = Remoto $dest "cat /dev/mtdblock$($p.N)" -Fuori $file -Timeout 300
        $dim = (Get-Item -LiteralPath $file).Length
        if (-not $r.Ok -or $dim -ne $p.Dim) { Ferma (L "Copia di mtd$($p.N) incompleta ($dim di $($p.Dim) byte)." "Backup of mtd$($p.N) incomplete ($dim of $($p.Dim) bytes).") }
    }
    Scrivi ((L 'Copia della flash salvata in ' 'Flash backup saved in ') + $dir)
}

function ScriviFirmware([string]$dest, [string]$fw, [bool]$split) {
    # caso 2 (flash split): una volta sola il bootloader vuole il numero al posto di ${rootmtd}
    if ($split) {
        $s = @'
b=$(fw_printenv -n bootargs)
case "$b" in
*'${rootmtd}(rootfs)'*)
    r=$(fw_printenv -n rootmtd)
    [ "$r" = 8192k ] || { echo "ERR rootmtd=$r"; exit 1; }
    fw_setenv bootargs "$(echo "$b" | sed 's/\${rootmtd}(rootfs)/8192k(rootfs)/')"
    echo CORRETTO ;;
esac
fw_printenv -n bootargs
'@
        $r = Remoto $dest '' -Script $s -Timeout 30
        if (-not $r.Ok) { Ferma (L "Correzione del bootloader non riuscita: $($r.Out) $($r.Err)" "Bootloader fix failed: $($r.Out) $($r.Err)") }
        if ($r.Out -match 'CORRETTO') { Scrivi (L 'Bootloader corretto (rootmtd -> 8192k)' 'Bootloader fixed (rootmtd -> 8192k)') }
    }
    Stato (L 'Carico il firmware sull''unità aria...' 'Uploading the firmware to the air unit...') 45
    $r = Remoto $dest 'cat > /tmp/fw.tgz' -Dentro $fw -Timeout 300
    if (-not $r.Ok) { Ferma (L "Caricamento non riuscito: $($r.Err)" "Upload failed: $($r.Err)") }
    $md5 = (Get-FileHash -LiteralPath $fw -Algorithm MD5).Hash.ToLower()
    $r = Remoto $dest 'md5sum /tmp/fw.tgz' -Timeout 30
    if (-not $r.Out.StartsWith($md5)) { Ferma (L 'Il firmware caricato è rovinato (MD5 diverso): riprova.' 'The uploaded firmware is damaged (MD5 mismatch): try again.') }
    Scrivi (L 'Firmware caricato, MD5 giusto' 'Firmware uploaded, MD5 correct')
    if (-not $split) {
        $r = Remoto $dest 'cd /tmp && tar xzf fw.tgz && md5sum -c uImage.ssc338q.md5sum rootfs.squashfs.ssc338q.md5sum' -Timeout 60
        if (-not $r.Ok) { Ferma (L 'Firmware non estratto correttamente.' 'Firmware not extracted correctly.') }
    }
    if ($Prova) { Scrivi 'PROVA: firmware NON scritto'; return }
    if (-not (Chiedi (L "Ora scrivo il firmware nell'unità aria.`r`n`r`nCi vogliono alcuni minuti: NON staccare la corrente finché l'installer non dice che ha finito.`r`n`r`nContinuo?" "Now I write the firmware to the air unit.`r`n`r`nIt takes a few minutes: do NOT unplug the power until the installer says it is done.`r`n`r`nContinue?") 'Warning')) {
        Ferma (L 'Installazione annullata: niente è stato scritto.' 'Installation cancelled: nothing was written.')
    }
    $script:Scrivendo = $true
    Stato (L 'Scrivo il firmware: NON staccare la corrente...' 'Writing the firmware: do NOT unplug the power...') 55
    if ($split) { $c = 'sysupgrade --archive=/tmp/fw.tgz --force_ver -n -z' }
    else { $c = 'cd /tmp && sysupgrade --kernel=/tmp/uImage.ssc338q --rootfs=/tmp/rootfs.squashfs.ssc338q -n -z' }
    # scrive dalla RAM: la connessione si chiude, poi l'unità si riavvia da sola
    $r = Remoto $dest $c -Timeout 900
    $ultime = @($r.Out -split "`n" | Select-Object -Last 3) -join ' / '
    Scrivi "sysupgrade: $ultime"
}

# dopo la scrittura: aspetta che l'unità si spenga e torni (di solito con un IP nuovo)
function AspettaRitorno([string]$ipVecchio, [string[]]$altri) {
    Stato (L "Aspetto il riavvio dell'unità aria (fino a 10 minuti)..." 'Waiting for the air unit to reboot (up to 10 minutes)...') 65
    $fine = (Get-Date).AddMinutes(10)
    $giu = $false
    while ((Get-Date) -lt $fine) {
        if (-not (Aperta $ipVecchio)) { $giu = $true; break }
        Aspetta 5
    }
    if ($giu) { Scrivi (L 'Unità aria in riavvio' 'Air unit rebooting') }
    Aspetta 40
    while ((Get-Date) -lt $fine) {
        if (Aperta $ipVecchio) { return $ipVecchio }
        $nuovi = Cerca | Where-Object { $_.Tipo -eq 'aria' -and $altri -notcontains $_.Ip }
        if (@($nuovi).Count -eq 1) { return $nuovi[0].Ip }
        if (@($nuovi).Count -gt 1) { Scrivi ((L 'Più unità aria nuove: ' 'Several new air units: ') + ($nuovi.Ip -join ', ')); break }
        Aspetta 10
    }
    $ip = [Microsoft.VisualBasic.Interaction]::InputBox(
        (L "Non ritrovo l'unità aria dopo il riavvio (di solito cambia IP).`r`nGuarda nella pagina del router e scrivi il suo IP:" "I cannot find the air unit after the reboot (its IP usually changes).`r`nCheck your router page and type its IP:"),
        $Titolo, $ipVecchio)
    if (-not $ip) { Ferma (L "Unità aria non ritrovata. Quando la trovi usa 'Solo abbina'." "Air unit not found. When you find it use 'Pair only'.") }
    $ip.Trim()
}

function Abbina([string]$aria, [string]$vrx) {
    Stato (L 'Abbinamento: leggo la chiave dal VRX...' 'Pairing: reading the key from the VRX...') 85
    $tmp = Join-Path $Dati 'drone.key.tmp'
    try {
        $r = Remoto "radxa@$vrx" 'sudo -n cat /etc/drone.key' -Fuori $tmp -Timeout 30
        if (-not $r.Ok -or (Get-Item -LiteralPath $tmp).Length -ne 64) { Ferma (L "Non riesco a leggere la chiave del VRX: $($r.Err)" "Cannot read the VRX key: $($r.Err)") }
        if ($Prova) { Scrivi 'PROVA: chiave letta, NON scritta'; return }
        $r = Remoto "root@$aria" '[ -f /etc/drone.key.predefinita ] || cp /etc/drone.key /etc/drone.key.predefinita; cat > /etc/drone.key.nuova && [ $(wc -c < /etc/drone.key.nuova) = 64 ] && mv /etc/drone.key.nuova /etc/drone.key && chmod 600 /etc/drone.key && echo OK' -Dentro $tmp -Timeout 30
        if ($r.Out -notmatch 'OK') { Ferma (L "Chiave non scritta nell'unità aria: $($r.Err)" "Key not written to the air unit: $($r.Err)") }
    } finally { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue }
    Scrivi (L "Chiave del VRX copiata nell'unità aria (quella di prima in /etc/drone.key.predefinita)" 'VRX key copied to the air unit (old one in /etc/drone.key.predefinita)')
    Stato (L "Riavvio l'unità aria e aspetto il collegamento radio (fino a 3 minuti)..." 'Rebooting the air unit and waiting for the radio link (up to 3 minutes)...') 90
    Remoto "root@$aria" 'reboot' -Timeout 15 | Out-Null
    Aspetta 30
    $fine = (Get-Date).AddMinutes(3)
    while ((Get-Date) -lt $fine) {
        $r = Remoto "radxa@$vrx" 'ping -c 2 -W 2 10.5.0.10 >/dev/null && echo SU' -Timeout 20
        if ($r.Out -match 'SU') { return $true }
        Aspetta 5
    }
    $false
}

# --- pulsanti ----------------------------------------------------------------
$script:Occupato = $false
$script:Scrivendo = $false
function Occupa([bool]$si) {
    $script:Occupato = $si
    foreach ($b in $btnInstalla, $btnAbbina, $btnCerca, $btnFw) { $b.Enabled = -not $si }
    $form.Cursor = if ($si) { [System.Windows.Forms.Cursors]::AppStarting } else { [System.Windows.Forms.Cursors]::Default }
}

function IpDa($cb) {
    $t = "$($cb.Text)".Trim()
    if ($t -match '^\d{1,3}(\.\d{1,3}){3}') { $matches[0] } else { '' }
}

function FaiCerca {
    Stato (L 'Cerco unità aria e VRX nella rete...' 'Searching the network for air unit and VRX...') 0
    $t = Cerca
    $cbAria.Items.Clear(); $cbVrx.Items.Clear()
    foreach ($x in $t) { if ($x.Tipo -eq 'aria') { [void]$cbAria.Items.Add($x.Ip) } else { [void]$cbVrx.Items.Add($x.Ip) } }
    if ($cbAria.Items.Count -gt 0 -and -not (IpDa $cbAria)) { $cbAria.SelectedIndex = 0 }
    if ($cbVrx.Items.Count -gt 0 -and -not (IpDa $cbVrx)) { $cbVrx.SelectedIndex = 0 }
    Stato ((L 'Trovati: ' 'Found: ') + "$($cbAria.Items.Count) " + (L 'unità aria, ' 'air unit(s), ') + "$($cbVrx.Items.Count) VRX") 0
    if ($cbAria.Items.Count -gt 1 -or $cbVrx.Items.Count -gt 1) { Scrivi (L 'Più di uno: controlla gli IP nella pagina del router.' 'More than one: check the IPs in your router page.') }
}

function Prepara([bool]$serveFw) {
    if (-not (Test-Path $Ssh)) { Ferma (L "Manca l'SSH di Windows (ssh.exe). Installalo da Impostazioni -> App -> Funzionalità facoltative -> Client OpenSSH." "Windows SSH (ssh.exe) is missing. Install it from Settings -> Apps -> Optional features -> OpenSSH Client.") }
    if ($serveFw) { ControllaFirmware $txtFw.Text }
    $aria = IpDa $cbAria; $vrx = IpDa $cbVrx
    if (-not $aria) { Ferma (L "Scrivi l'IP dell'unità aria (o premi Cerca in rete)." 'Type the air unit IP (or press Search network).') }
    if (-not $vrx) { Ferma (L "Scrivi l'IP del VRX (o premi Cerca in rete)." 'Type the VRX IP (or press Search network).') }
    ChiaveInstaller
    @($aria, $vrx)
}

function AccessoVrx([string]$vrx) {
    Accesso "radxa@$vrx" (L 'del VRX' 'the VRX') (L "Si apre una finestra nera: scrivi la password del VRX (utente radxa, quella scelta al primo avvio) e premi Invio.`r`n`r`nMentre scrivi le lettere non si vedono: è normale." "A black window opens: type the VRX password (user radxa, the one chosen at first boot) and press Enter.`r`n`r`nThe letters are not shown while you type: that is normal.")
    $r = Remoto "radxa@$vrx" 'sudo -n test -f /etc/drone.key && echo OK' -Timeout 20
    if ($r.Out -notmatch 'OK') { Ferma (L 'Il VRX non ha la chiave di collegamento (/etc/drone.key) o non permette sudo.' 'The VRX has no link key (/etc/drone.key) or does not allow sudo.') }
}

# In che stato è l'unità aria, senza bisogno di password:
#   nuova  = OpenIPC con le impostazioni azzerate: finché il proprietario non accetta la
#            licenza e sceglie una password rifiuta ogni comando, dicendolo (openipc-claim);
#   pronta = accetta la chiave o chiede la password;   muta = non risponde (si sta avviando)
function StatoAria([string]$aria) {
    $r = Remoto "root@$aria" 'echo ok' -Timeout 20
    if ("$($r.Out) $($r.Err)" -match 'has not been set up yet') { 'nuova' }
    elseif ($r.Ok -or $r.Err -match 'Permission denied') { 'pronta' }
    else { 'muta' }
}

# Prima configurazione: la licenza e la password sono del proprietario, quindi l'installer apre
# solo la pagina dell'unità aria e aspetta che abbia finito. Vero se c'era da configurare.
function PrimaConfigurazione([string]$aria) {
    $st = StatoAria $aria
    for ($n = 0; $st -eq 'muta' -and $n -lt 5; $n++) { Aspetta 3; $st = StatoAria $aria }   # si sta avviando
    if ($st -ne 'nuova') { return $false }
    $url = "http://$aria/"
    Scrivi ((L "Unità aria da configurare: apro " 'Air unit to be set up: opening ') + $url)
    Avvisa (L "L'unità aria è nuova o appena azzerata: va configurata una volta sola.`r`n`r`nPremi OK: si apre la sua pagina nel browser ($url).`r`n`r`n1. Leggi la licenza di Majestic (il programma del video) e, se sei d'accordo, accettala.`r`n2. Scegli la TUA password per l'unità aria e segnatela.`r`n`r`nPoi torna qui: l'installer se ne accorge da solo e continua." "The air unit is new or has just been erased: it must be set up once.`r`n`r`nPress OK: its page opens in the browser ($url).`r`n`r`n1. Read the licence of Majestic (the video software) and, if you agree, accept it.`r`n2. Choose YOUR air unit password and write it down.`r`n`r`nThen come back here: the installer notices by itself and goes on.")
    try { Start-Process $url } catch { Scrivi ((L 'Apri tu questa pagina nel browser: ' 'Open this page in the browser yourself: ') + $url) }
    Stato ((L "Aspetto che tu finisca la configurazione nella pagina " 'Waiting for you to finish the setup on the page ') + $url)
    $fine = (Get-Date).AddMinutes(15)
    while ($true) {
        Aspetta 3
        if ((StatoAria $aria) -eq 'pronta') { break }
        if ((Get-Date) -gt $fine) {
            if (-not (Chiedi (L "L'unità aria non è ancora configurata ($url).`r`n`r`nAspetto ancora?" "The air unit is not set up yet ($url).`r`n`r`nKeep waiting?") 'Warning')) {
                Ferma (L "Configurazione non finita. Completa la pagina $url, poi usa 'Solo abbina'." "Setup not finished. Complete the page $url, then use 'Pair only'.")
            }
            $fine = (Get-Date).AddMinutes(15)
        }
    }
    Scrivi (L 'Unità aria configurata' 'Air unit set up')
    $true
}

function AccessoAria([string]$aria) {
    if (PrimaConfigurazione $aria) {
        $spiega = L "Unità aria configurata!`r`n`r`nOra si apre una finestra nera: scrivi la password che hai appena scelto nella pagina e premi Invio. Serve una volta sola.`r`n`r`nMentre scrivi le lettere non si vedono: è normale." "Air unit set up!`r`n`r`nNow a black window opens: type the password you have just chosen on the page and press Enter. It is needed only once.`r`n`r`nThe letters are not shown while you type: that is normal."
    } else {
        $spiega = L "Si apre una finestra nera: scrivi la password dell'unità aria (utente root) e premi Invio. È quella che hai scelto tu; con un OpenIPC vecchio, mai configurato, può essere 12345.`r`n`r`nMentre scrivi le lettere non si vedono: è normale." "A black window opens: type the air unit password (user root) and press Enter. It is the one you chose; with an old OpenIPC, never set up, it may be 12345.`r`n`r`nThe letters are not shown while you type: that is normal."
    }
    Accesso "root@$aria" (L "dell'unità aria" 'the air unit') $spiega
}

function Esegui([scriptblock]$lavoro) {
    if ($script:Occupato) { return }
    Occupa $true
    try { & $lavoro }
    catch [Errore] { Stato ((L 'FERMATO: ' 'STOPPED: ') + $_.Exception.Message); Avvisa $_.Exception.Message 'Warning' }
    catch { Stato ((L 'ERRORE: ' 'ERROR: ') + $_.Exception.Message); Avvisa ((L "Errore inatteso:`r`n" "Unexpected error:`r`n") + $_.Exception.Message + (L "`r`n`r`nRegistro: " "`r`n`r`nLog: ") + $Registro) 'Error' }
    finally { $script:Scrivendo = $false; Occupa $false }
}

$btnFw.Add_Click({
    $d = New-Object System.Windows.Forms.OpenFileDialog
    $d.Filter = (L 'Firmware unità aria' 'Air unit firmware') + ' (unit-air-ssc338q-*.tgz)|unit-air-ssc338q-*.tgz|*.tgz|*.tgz'
    if ($d.ShowDialog($form) -eq 'OK') { $txtFw.Text = $d.FileName }
})
$btnCerca.Add_Click({ Esegui { FaiCerca } })
$btnCartella.Add_Click({ Start-Process explorer.exe "`"$Documenti`"" })

$btnInstalla.Add_Click({ Esegui {
    $aria, $vrx = Prepara $true
    Scrivi "---- $(L 'INSTALLA E ABBINA' 'INSTALL AND PAIR') ($aria, VRX $vrx) ----"
    Stato (L 'Controllo il VRX...' 'Checking the VRX...') 5
    AccessoVrx $vrx
    Stato (L "Controllo l'unità aria..." 'Checking the air unit...') 10
    AccessoAria $aria
    $id = Identifica "root@$aria"
    Scrivi "SoC $($id['SOC']), sensore $($id['SENSOR']), flash split $($id['SPLIT']), Ichnusa '$($id['ICHNUSA'])', MAC $($id['MAC'])"
    if ($id['SOC'] -ne 'ssc338q') { Ferma (L "Questa unità aria non è una SSC338Q (RunCam WiFiLink): è '$($id['SOC'])'. Il firmware non è adatto, non scrivo niente." "This air unit is not an SSC338Q (RunCam WiFiLink): it is '$($id['SOC'])'. The firmware does not fit, nothing written.") }
    if ($id['ICHNUSA']) {
        if (-not (Chiedi (L "Su questa unità aria c'è già Ichnusa ($($id['ICHNUSA'])).`r`n`r`nSì = reinstallo il firmware (le impostazioni dell'unità aria si cancellano)`r`nNo = faccio solo l'abbinamento" "This air unit already has Ichnusa ($($id['ICHNUSA'])).`r`n`r`nYes = reinstall the firmware (air unit settings are erased)`r`nNo = pair only"))) {
            if (Abbina $aria $vrx) { Stato (L 'FATTO: unità aria e VRX collegati. Il video deve comparire negli occhiali.' 'DONE: air unit and VRX linked. The video must appear in the goggles.') 100; Avvisa (L 'Fatto! Il video deve comparire negli occhiali.' 'Done! The video must appear in the goggles.') }
            else { Ferma (L 'Chiave copiata, ma il VRX non vede ancora l''unità aria. Controlla le antenne e aspetta un minuto.' 'Key copied, but the VRX does not see the air unit yet. Check the antennas and wait a minute.') }
            return
        }
    }
    Stato (L 'Salvo la copia della flash sul PC...' 'Saving the flash backup on the PC...') 20
    CopiaFlash "root@$aria"
    $altri = @(Cerca | Where-Object { $_.Tipo -eq 'aria' -and $_.Ip -ne $aria } | ForEach-Object { $_.Ip })
    ScriviFirmware "root@$aria" $txtFw.Text ($id['SPLIT'] -eq '1')
    if ($Prova) { Stato 'PROVA finita: niente scritto.' 100; return }
    $nuovo = AspettaRitorno $aria $altri
    $script:Scrivendo = $false
    Scrivi ((L "Unità aria di nuovo in rete: " 'Air unit back on the network: ') + $nuovo)
    $cbAria.Text = $nuovo
    & $SshKeygen -R $nuovo -f $Noti 2>$null | Out-Null       # chiavi nuove dopo l'installazione
    if ($nuovo -ne $aria) { & $SshKeygen -R $aria -f $Noti 2>$null | Out-Null }
    Stato (L "Prima configurazione dell'unità aria..." 'First setup of the air unit...') 80
    AccessoAria $nuovo
    if (Abbina $nuovo $vrx) {
        Stato (L 'FATTO: firmware installato, unità aria e VRX collegati. Il video deve comparire negli occhiali.' 'DONE: firmware installed, air unit and VRX linked. The video must appear in the goggles.') 100
        Avvisa (L "Fatto! Il video deve comparire negli occhiali.`r`n`r`nOra puoi staccare il cavo di rete." "Done! The video must appear in the goggles.`r`n`r`nYou can now unplug the network cable.")
    } else { Ferma (L 'Firmware installato e chiave copiata, ma il VRX non vede ancora l''unità aria. Controlla le antenne e aspetta un minuto.' 'Firmware installed and key copied, but the VRX does not see the air unit yet. Check the antennas and wait a minute.') }
} })

$btnAbbina.Add_Click({ Esegui {
    $aria, $vrx = Prepara $false
    Scrivi "---- $(L 'SOLO ABBINA' 'PAIR ONLY') ($aria, VRX $vrx) ----"
    Stato (L 'Controllo il VRX...' 'Checking the VRX...') 10
    AccessoVrx $vrx
    Stato (L "Controllo l'unità aria..." 'Checking the air unit...') 30
    AccessoAria $aria
    if (Abbina $aria $vrx) { Stato (L 'FATTO: unità aria e VRX collegati. Il video deve comparire negli occhiali.' 'DONE: air unit and VRX linked. The video must appear in the goggles.') 100; Avvisa (L 'Fatto! Il video deve comparire negli occhiali.' 'Done! The video must appear in the goggles.') }
    else { Ferma (L 'Chiave copiata, ma il VRX non vede ancora l''unità aria. Controlla le antenne e aspetta un minuto.' 'Key copied, but the VRX does not see the air unit yet. Check the antennas and wait a minute.') }
} })

$form.Add_FormClosing({
    param($s, $e)
    if ($script:Scrivendo) {
        Avvisa (L "Sto scrivendo il firmware: aspetta che finisca prima di chiudere." 'Writing the firmware: wait until it finishes before closing.') 'Warning'
        $e.Cancel = $true
    } elseif ($script:Occupato) {
        $e.Cancel = -not (Chiedi (L 'Sto lavorando. Chiudo lo stesso?' 'Still working. Close anyway?'))
    }
})

Add-Type -AssemblyName Microsoft.VisualBasic
if ($SoloFunzioni) { return }
$txtFw.Text = TrovaFirmware
$form.Add_Shown({
    Scrivi "$Titolo $Versione$(if ($Prova) { ' - PROVA' })"
    Esegui { FaiCerca }
})
[void]$form.ShowDialog()
