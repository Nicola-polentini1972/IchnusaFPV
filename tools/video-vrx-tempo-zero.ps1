# Rimette il tempo a zero nei video registrati dal VRX (ichnusa_*.mp4).
#
# PixelPilot scrive i tempi interni a partire da quando ha cominciato a
# ricevere il video, non da zero: un video di 30 s puo' dire di iniziare a
# 4 minuti, e alcuni programmi di montaggio mostrano minuti vuoti all'inizio.
# L'audio inoltre parte qualche secondo prima del primo fotogramma.
#
# Per ogni video crea una copia <nome>_zero.mp4 che parte da 0 s, con video e
# audio insieme (si toglie il pezzo di solo audio iniziale). Non ricodifica:
# qualita' identica, pochi secondi a file. Gli originali non si toccano.
# Se accanto al video c'e' il suo .osd.csv, scrive anche <nome>_zero.osd.csv
# (e .osd.conf) spostato degli stessi secondi: l'OSD resta a tempo col video.
#
# Uso:  .\tools\video-vrx-tempo-zero.ps1                  video nella cartella attuale
#       .\tools\video-vrx-tempo-zero.ps1 D:\Video         video in un'altra cartella
#
# Serve ffmpeg: nel PATH oppure installato con  winget install Gyan.FFmpeg
#       .\tools\video-vrx-tempo-zero.ps1 D:\Video -Nome ichnusa_2026-12-14_21-43-16   solo quel video
#       ... -Destinazione E:\Montaggio     le copie vanno li' invece che accanto al video
#       ... -Lingua en                     messaggi in inglese
param([string]$Cartella = '.', [string]$Nome = '', [string]$Destinazione = '', [string]$Lingua = 'it')

$ErrorActionPreference = 'Stop'
$inv = [cultureinfo]::InvariantCulture
function L([string]$it, [string]$en) { if ($Lingua -eq 'en') { $en } else { $it } }

# ffmpeg: prima nel PATH, poi quello di WinGet
$ffmpeg = (Get-Command ffmpeg.exe -ErrorAction SilentlyContinue).Source
if ($ffmpeg) {
    $bin = Split-Path $ffmpeg
} else {
    $bin = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Gyan.FFmpeg*\*\bin" -Directory -ErrorAction SilentlyContinue |
           Select-Object -First 1 -ExpandProperty FullName
}
if (-not $bin -or -not (Test-Path "$bin\ffprobe.exe")) {
    throw (L 'ffmpeg non trovato: installalo con  winget install Gyan.FFmpeg' 'ffmpeg not found: install it with  winget install Gyan.FFmpeg')
}

$filtro = 'ichnusa_*.mp4'
if ($Nome) { $filtro = "$Nome.mp4" }
$video = Get-ChildItem -Path $Cartella -Filter $filtro | Where-Object { $_.Name -notlike '*_zero.mp4' }
if (-not $video) { Write-Host "$(L 'Nessun video ichnusa_*.mp4 in' 'No ichnusa_*.mp4 videos in') $((Resolve-Path $Cartella).Path)"; exit 0 }

foreach ($f in $video) {
    $dove = if ($Destinazione) { (Resolve-Path -LiteralPath $Destinazione).ProviderPath } else { $f.DirectoryName }
    $out = Join-Path $dove ($f.BaseName + '_zero.mp4')
    if (Test-Path $out) { Write-Host "$($f.Name): $(L "gia' fatto, salto" 'already done, skipped')"; continue }
    # inizio del file (di solito l'audio) e inizio del video
    $p = & "$bin\ffprobe.exe" -v error -show_entries format=start_time -of csv=p=0 $f.FullName
    $v = & "$bin\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=start_time -of csv=p=0 $f.FullName
    $ss = 0.0
    if ($p -and $v) { $ss = [double]::Parse($v, $inv) - [double]::Parse($p, $inv) }
    if ($ss -lt 0) { $ss = 0.0 }
    & "$bin\ffmpeg.exe" -v error -y -ss $ss.ToString($inv) -i $f.FullName -map 0 -c copy `
        -avoid_negative_ts make_zero -movflags +faststart $out
    if ($LASTEXITCODE -ne 0) { Write-Host "$($f.Name): $(L 'ERRORE' 'ERROR')"; continue }
    $d = & "$bin\ffprobe.exe" -v error -show_entries format=duration -of csv=p=0 $out
    Write-Host ((L "{0} -> {1}  ({2:N1} s, tolti {3:N1} s di solo audio)" "{0} -> {1}  ({2:N1} s, {3:N1} s of audio only removed)") -f $f.Name, (Split-Path $out -Leaf), [double]::Parse($d, $inv), $ss)

    # OSD per il montaggio: il .osd.csv parte con il file (t_ms 0 = inizio
    # dell'audio). Se c'e', se ne scrive una copia _zero.osd.csv spostata degli
    # stessi secondi tolti al video, con il suo .osd.conf: poi
    # ichnusa-osd-render <nome>_zero.osd.csv da' un .mov da mettere all'inizio.
    $csv = Join-Path $f.DirectoryName ($f.BaseName + '.osd.csv')
    if (Test-Path $csv) {
        $cut = [long][math]::Round($ss * 1000)
        $righe = New-Object System.Collections.Generic.List[string]
        $prima = $null                     # ultima riga prima del taglio: diventa t_ms 0
        foreach ($r in [IO.File]::ReadAllLines($csv)) {
            if ($r -match '^(\d+),(.*)$') {
                $t = [long]$Matches[1] - $cut
                if ($t -lt 0) { $prima = $Matches[2]; continue }
                if ($null -ne $prima -and $t -gt 0) { $righe.Add("0,$prima") }
                $prima = $null
                $righe.Add("$t,$($Matches[2])")
            } else {
                $righe.Add($r)              # intestazione e commenti
            }
        }
        $csvOut = Join-Path $dove ($f.BaseName + '_zero.osd.csv')
        [IO.File]::WriteAllText($csvOut, (($righe -join "`n") + "`n"))   # a capo come sul VRX
        $conf = Join-Path $f.DirectoryName ($f.BaseName + '.osd.conf')
        if (Test-Path $conf) { Copy-Item $conf (Join-Path $dove ($f.BaseName + '_zero.osd.conf')) -Force }
        Write-Host "    OSD: $(Split-Path $csvOut -Leaf)"
    }
}
