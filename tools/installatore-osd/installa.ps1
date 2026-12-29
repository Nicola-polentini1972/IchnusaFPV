# Ichnusa OSD - installazione (lanciata dall'exe creato da crea-installatore-osd.ps1).
# Copia i file in %LOCALAPPDATA%\Programs\Ichnusa OSD (solo per questo utente,
# senza permessi di amministratore), crea le icone nel menu Start e sul desktop
# e la voce in Impostazioni -> App per disinstallare.
# -Prova: installa in -Dest senza icone e senza voce nelle App (per provarlo).
param([string]$Dest = (Join-Path $env:LOCALAPPDATA 'Programs\Ichnusa OSD'), [switch]$Prova)

Add-Type -AssemblyName System.Windows.Forms
$titolo = 'Ichnusa OSD'
# italiano se Windows è in italiano, altrimenti inglese
$italiano = [cultureinfo]::CurrentUICulture.TwoLetterISOLanguageName -eq 'it'
function L([string]$it, [string]$en) { if ($italiano) { $it } else { $en } }
$src = $PSScriptRoot
$versione = (Get-Content -LiteralPath (Join-Path $src 'versione.txt') -ErrorAction SilentlyContinue | Select-Object -First 1)
if (-not $versione) { $versione = '?' }

if (-not $Prova) {
    $r = [System.Windows.Forms.MessageBox]::Show(
        (L "Installo Ichnusa OSD $versione in`r`n$Dest`r`n`r`nCrea l'OSD trasparente (.osd.mov) dei voli per il montaggio." `
           "Installing Ichnusa OSD $versione in`r`n$Dest`r`n`r`nIt creates the transparent OSD (.osd.mov) of your flights for video editing."),
        $titolo, 'OKCancel', 'Information')
    if ($r -ne 'OK') { exit 1 }
}

try {
    New-Item -ItemType Directory -Force -Path $Dest | Out-Null
    $file = 'ichnusa-osd.ps1', 'video-vrx-tempo-zero.ps1', 'ichnusa-osd-render.exe', 'logo.png',
            'ichnusa-osd.ico', 'disinstalla.ps1', 'versione.txt', 'LEGGIMI.md', 'README-EN.md'
    foreach ($f in $file) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $Dest -Force }
} catch {
    [void][System.Windows.Forms.MessageBox]::Show((L 'Installazione non riuscita:' 'Installation failed:') + "`r`n$($_.Exception.Message)", $titolo, 'OK', 'Error')
    exit 1
}

$ps = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$argomenti = "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$Dest\ichnusa-osd.ps1`""
$ico = Join-Path $Dest 'ichnusa-osd.ico'

if (-not $Prova) {
    # icone: menu Start e desktop
    $sh = New-Object -ComObject WScript.Shell
    $dove = @([Environment]::GetFolderPath('Programs'), [Environment]::GetFolderPath('Desktop'))
    foreach ($d in $dove) {
        $l = $sh.CreateShortcut((Join-Path $d 'Ichnusa OSD.lnk'))
        $l.TargetPath = $ps
        $l.Arguments = $argomenti
        $l.WorkingDirectory = $Dest
        $l.IconLocation = "$ico,0"
        $l.WindowStyle = 7                    # finestra della console ridotta a icona
        $l.Description = L "Crea l'OSD trasparente dei voli per il montaggio" 'Creates the transparent OSD of your flights for video editing'
        $l.Save()
    }
    # Impostazioni -> App: disinstallazione
    $k = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\IchnusaOSD'
    New-Item -Path $k -Force | Out-Null
    $kb = [int]((Get-ChildItem -LiteralPath $Dest | Measure-Object Length -Sum).Sum / 1024)
    $val = @{
        DisplayName = 'Ichnusa OSD'; DisplayVersion = $versione; Publisher = 'Ichnusa FPV'
        DisplayIcon = $ico; InstallLocation = $Dest
        UninstallString = "`"$ps`" -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$Dest\disinstalla.ps1`""
    }
    foreach ($n in $val.Keys) { New-ItemProperty -Path $k -Name $n -Value $val[$n] -PropertyType String -Force | Out-Null }
    foreach ($n in 'NoModify', 'NoRepair') { New-ItemProperty -Path $k -Name $n -Value 1 -PropertyType DWord -Force | Out-Null }
    New-ItemProperty -Path $k -Name EstimatedSize -Value $kb -PropertyType DWord -Force | Out-Null
}

# ffmpeg serve al renderer per scrivere il .mov
$ff = Get-Command ffmpeg.exe -ErrorAction SilentlyContinue
if (-not $ff) {
    $ff = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Gyan.FFmpeg*\*\bin\ffmpeg.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
}
if (-not $ff -and -not $Prova) {
    $r = [System.Windows.Forms.MessageBox]::Show(
        (L "Per creare i video dell'OSD serve ffmpeg (gratuito), che su questo PC non c'è.`r`n`r`nLo installo adesso con winget (Gyan.FFmpeg, circa 100 MB)?`r`nSi apre una finestra: se chiede di accettare le condizioni, rispondi tu." `
           "Creating the OSD videos needs ffmpeg (free), which is not on this PC.`r`n`r`nInstall it now with winget (Gyan.FFmpeg, about 100 MB)?`r`nA window opens: if it asks you to accept the terms, you answer."),
        $titolo, 'YesNo', 'Question')
    if ($r -eq 'Yes') {
        try { Start-Process winget -ArgumentList 'install', '--id', 'Gyan.FFmpeg', '-e' -Wait }
        catch { [void][System.Windows.Forms.MessageBox]::Show((L 'winget non trovato. Installa ffmpeg a mano:' 'winget not found. Install ffmpeg by hand:') + "`r`nwinget install Gyan.FFmpeg", $titolo) }
    }
}

if ($Prova) { Write-Host "installato in $Dest"; exit 0 }
$r = [System.Windows.Forms.MessageBox]::Show(
    (L "Ichnusa OSD $versione installato.`r`nLo trovi nel menu Start e sul desktop.`r`n`r`nAprirlo adesso?" `
       "Ichnusa OSD $versione installed.`r`nYou find it in the Start menu and on the desktop.`r`n`r`nOpen it now?"), $titolo, 'YesNo', 'Information')
if ($r -eq 'Yes') { Start-Process $ps -ArgumentList $argomenti -WorkingDirectory $Dest -WindowStyle Hidden }
