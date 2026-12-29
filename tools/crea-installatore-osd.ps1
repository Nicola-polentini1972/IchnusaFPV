# Crea l'installatore di Ichnusa OSD: build\Ichnusa-OSD-<versione>.exe
#
# Usa IExpress, che c'è già in Windows: niente da scaricare. L'exe si estrae in
# una cartella temporanea e lancia installa.ps1 (installazione per l'utente,
# senza permessi di amministratore). Il nome non contiene "setup"/"install":
# Windows altrimenti chiederebbe i permessi di amministratore.
#
# Prima serve build\ichnusa-osd-render.exe (tools\build-sim.cmd -NoRun).
# Uso:  tools\crea-installatore-osd.cmd
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$render = Join-Path $root 'build\ichnusa-osd-render.exe'
if (-not (Test-Path $render)) { throw "Manca $render : compila prima (tools\build-sim.cmd -NoRun)" }

# Deve partire anche dove le DLL di MSYS2 non ci sono: senza argomenti, con il
# solo Windows nel PATH, scrive come si usa ed esce con 2.
$pathPrima = $env:Path
$env:Path = "$env:SystemRoot\System32"
$prova = Start-Process -FilePath $render -Wait -PassThru -WindowStyle Hidden
$env:Path = $pathPrima
if ($prova.ExitCode -ne 2) { throw "$render non parte da solo (codice $($prova.ExitCode)): manca una DLL?" }

$m = Select-String -Path (Join-Path $root 'CMakeLists.txt') -Pattern 'project\(\S+ VERSION ([0-9.]+)' | Select-Object -First 1
$versione = $m.Matches[0].Groups[1].Value

# cartella di lavoro senza spazi (IExpress non li ama)
$stage = Join-Path $env:TEMP 'ichnusa-osd-installatore'
Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'ichnusa-osd.ps1'), (Join-Path $PSScriptRoot 'video-vrx-tempo-zero.ps1'),
          (Join-Path $PSScriptRoot 'installatore-osd\installa.ps1'), (Join-Path $PSScriptRoot 'installatore-osd\disinstalla.ps1'),
          $render, (Join-Path $root 'logo.png') $stage
Copy-Item (Join-Path $root 'docs\ICHNUSA-OSD.md') (Join-Path $stage 'LEGGIMI.md')
Copy-Item (Join-Path $root 'docs\ICHNUSA-OSD-EN.md') (Join-Path $stage 'README-EN.md')
Set-Content -LiteralPath (Join-Path $stage 'versione.txt') -Value $versione -Encoding ascii

# icona: il logo come .ico (immagine PNG 256x256 dentro un file ICO)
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
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)          # intestazione: 1 immagine
$w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0)   # 256x256, niente palette
$w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$png.Length); $w.Write([uint32]22)
$w.Write($png); $w.Flush()
[IO.File]::WriteAllBytes((Join-Path $stage 'ichnusa-osd.ico'), $ico.ToArray())

$file = Get-ChildItem -LiteralPath $stage | Select-Object -ExpandProperty Name
$exe = Join-Path $stage "Ichnusa-OSD-$versione.exe"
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
FriendlyName=Ichnusa OSD $versione
AppLaunched=powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File installa.ps1
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
"@
$sed += "`r`n"
$i = 0
foreach ($f in $file) { $sed += "FILE$i=`"$f`"`r`n"; $i++ }
$sed += "[SourceFiles]`r`nSourceFiles0=$stage\`r`n[SourceFiles0]`r`n"
for ($j = 0; $j -lt $i; $j++) { $sed += "%FILE$j%=`r`n" }
$sedPath = Join-Path $env:TEMP 'ichnusa-osd.sed'
Set-Content -LiteralPath $sedPath -Value $sed -Encoding ascii

& "$env:SystemRoot\System32\iexpress.exe" /N /Q $sedPath | Out-Null
$t = 0; while (-not (Test-Path $exe) -and $t -lt 60) { Start-Sleep 1; $t++ }   # iexpress finisce in sottofondo
Start-Sleep 2
if (-not (Test-Path $exe)) { throw 'IExpress non ha creato il file' }
$out = Join-Path $root "build\Ichnusa-OSD-$versione.exe"
Copy-Item $exe $out -Force
Write-Host "Creato: $out ($([int]((Get-Item $out).Length / 1KB)) KB)"
