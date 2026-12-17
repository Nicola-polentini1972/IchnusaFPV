# Crea build\Ichnusa-Installer-VTX-<versione>.exe (e la versione per Linux,
# build\ichnusa-installer-vtx-<versione>-linux.sh): installa il firmware Ichnusa
# sull'unità aria (VTX) e la abbina al VRX (tools\installer-vtx\ichnusa-installer-vtx.ps1).
#
# Usa IExpress, che c'è già in Windows. L'exe si estrae in una cartella temporanea e
# apre la finestra; non installa niente sul PC (alla chiusura i file temporanei spariscono).
# Copie della flash e registro restano in Documenti\Ichnusa FPV.
#
# -Firmware <file.tgz>: mette dentro l'exe anche il firmware dell'unità aria
# (unit-air-ssc338q-AAAAMMGG.tgz, creato con air/crea-firmware.sh), così chi lo usa
# non deve cercarlo. Senza, l'installer lo cerca accanto a sé, in Download e sul desktop.
# Uso:  tools\crea-installer-vtx.cmd [percorso\unit-air-ssc338q-AAAAMMGG.tgz]
param([string]$Firmware)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

$m = Select-String -Path (Join-Path $root 'CMakeLists.txt') -Pattern 'project\(\S+ VERSION ([0-9.]+)' | Select-Object -First 1
$versione = $m.Matches[0].Groups[1].Value

# cartella di lavoro senza spazi (IExpress non li ama)
$stage = Join-Path $env:TEMP 'ichnusa-installer-vtx'
Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'installer-vtx\ichnusa-installer-vtx.ps1'), (Join-Path $root 'logo.png') $stage
Set-Content -LiteralPath (Join-Path $stage 'versione.txt') -Value $versione -Encoding ascii
if ($Firmware) {
    if ((Split-Path -Leaf $Firmware) -notlike 'unit-air-ssc338q-*.tgz') { throw "Il firmware deve chiamarsi unit-air-ssc338q-AAAAMMGG.tgz: $Firmware" }
    Copy-Item -LiteralPath $Firmware -Destination $stage
}

# icona della finestra: il logo come .ico (immagine PNG 256x256 dentro un file ICO)
Add-Type -AssemblyName System.Drawing
$src = [System.Drawing.Image]::FromFile((Join-Path $root 'logo.png'))
$bmp = New-Object System.Drawing.Bitmap 256, 256
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.InterpolationMode = 'HighQualityBicubic'
$g.DrawImage($src, 0, 0, 256, 256); $g.Dispose(); $src.Dispose()
$ms = New-Object System.IO.MemoryStream
$bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
$png = $ms.ToArray()
$ico = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $ico
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)
$w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0)
$w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$png.Length); $w.Write([uint32]22)
$w.Write($png); $w.Flush()
[IO.File]::WriteAllBytes((Join-Path $stage 'ichnusa.ico'), $ico.ToArray())

$file = Get-ChildItem -LiteralPath $stage | Select-Object -ExpandProperty Name
$exe = Join-Path $stage "Ichnusa-Installer-VTX-$versione.exe"
$sed = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=1
HideExtractAnimation=1
UseLongFileName=1
InsideCompressed=0
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=%InstallPrompt%
DisplayLicense=%DisplayLicense%
FinishMessage=%FinishMessage%
TargetName=%TargetName%
FriendlyName=%FriendlyName%
AppLaunched=%AppLaunched%
PostInstallCmd=%PostInstallCmd%
AdminQuietInstCmd=%AdminQuietInstCmd%
UserQuietInstCmd=%UserQuietInstCmd%
SourceFiles=SourceFiles
[Strings]
InstallPrompt=
DisplayLicense=
FinishMessage=
TargetName=$exe
FriendlyName=Ichnusa Installer VTX $versione
AppLaunched=powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File ichnusa-installer-vtx.ps1
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
"@
$sed += "`r`n"
$i = 0
foreach ($f in $file) { $sed += "FILE$i=`"$f`"`r`n"; $i++ }
$sed += "[SourceFiles]`r`nSourceFiles0=$stage\`r`n[SourceFiles0]`r`n"
for ($j = 0; $j -lt $i; $j++) { $sed += "%FILE$j%=`r`n" }
$sedPath = Join-Path $env:TEMP 'ichnusa-installer-vtx.sed'
Set-Content -LiteralPath $sedPath -Value $sed -Encoding ascii

& "$env:SystemRoot\System32\iexpress.exe" /N /Q $sedPath | Out-Null
$t = 0; while (-not (Test-Path $exe) -and $t -lt 60) { Start-Sleep 1; $t++ }   # iexpress finisce in sottofondo
Start-Sleep 2
if (-not (Test-Path $exe)) { throw 'IExpress non ha creato il file' }
$out = Join-Path $root "build\Ichnusa-Installer-VTX-$versione.exe"
Copy-Item $exe $out -Force
# versione per Linux: lo stesso script con la versione scritta dentro (righe Unix)
$sh = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'installer-vtx\ichnusa-installer-vtx.sh'))
$sh = $sh.Replace("`r`n", "`n").Replace("`nVERSIONE=dev`n", "`nVERSIONE=$versione`n")
$outSh = Join-Path $root "build\ichnusa-installer-vtx-$versione-linux.sh"
[IO.File]::WriteAllText($outSh, $sh, (New-Object System.Text.UTF8Encoding $false))
Write-Host "Creato: $outSh (Linux: bash $(Split-Path -Leaf $outSh))"
Write-Host "Creato: $out ($([int]((Get-Item $out).Length / 1KB)) KB)$(if ($Firmware) { ', con il firmware dentro' })"
