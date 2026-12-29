# Ichnusa OSD - disinstallazione (Impostazioni -> App, oppure a mano).
# Toglie icone, voce nelle App e la cartella del programma. I video e gli OSD
# creati restano dove sono.
Add-Type -AssemblyName System.Windows.Forms
$titolo = 'Ichnusa OSD'
# italiano se Windows è in italiano, altrimenti inglese
$italiano = [cultureinfo]::CurrentUICulture.TwoLetterISOLanguageName -eq 'it'
function L([string]$it, [string]$en) { if ($italiano) { $it } else { $en } }
$dir = $PSScriptRoot
$r = [System.Windows.Forms.MessageBox]::Show(
    (L "Disinstallo Ichnusa OSD?`r`n`r`nI tuoi video e i file .osd.mov non vengono toccati." `
       "Uninstall Ichnusa OSD?`r`n`r`nYour videos and .osd.mov files are not touched."), $titolo, 'YesNo', 'Question')
if ($r -ne 'Yes') { exit 1 }

foreach ($d in @([Environment]::GetFolderPath('Programs'), [Environment]::GetFolderPath('Desktop'))) {
    Remove-Item -LiteralPath (Join-Path $d 'Ichnusa OSD.lnk') -ErrorAction SilentlyContinue
}
Remove-Item -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\IchnusaOSD' -Recurse -ErrorAction SilentlyContinue

# lingua e destinazione ricordate dalla finestra
Remove-Item -LiteralPath (Join-Path $env:LOCALAPPDATA 'Ichnusa OSD') -Recurse -Force -ErrorAction SilentlyContinue

# solo i file messi dall'installazione, poi la cartella se è rimasta vuota
Set-Location $env:TEMP
foreach ($f in 'ichnusa-osd.ps1', 'video-vrx-tempo-zero.ps1', 'ichnusa-osd-render.exe', 'logo.png',
               'ichnusa-osd.ico', 'versione.txt', 'disinstalla.ps1', 'LEGGIMI.md', 'README-EN.md') {
    Remove-Item -LiteralPath (Join-Path $dir $f) -Force -ErrorAction SilentlyContinue
}
if (-not (Get-ChildItem -LiteralPath $dir -Force -ErrorAction SilentlyContinue)) { Remove-Item -LiteralPath $dir -Force -ErrorAction SilentlyContinue }
[void][System.Windows.Forms.MessageBox]::Show((L 'Ichnusa OSD disinstallato.' 'Ichnusa OSD uninstalled.'), $titolo)
