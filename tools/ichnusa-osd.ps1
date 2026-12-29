# Ichnusa OSD: finestra per creare l'OSD trasparente (.osd.mov) dei voli.
#
# Si sceglie (o si trascina) la cartella con i file copiati dalla microSD del
# VRX: ichnusa_*.osd.csv (+ .osd.conf) e, se ci sono, i video ichnusa_*.mp4.
# Per ogni registrazione spuntata crea il .osd.mov con ichnusa-osd-render.
# Con "Allinea al video del VRX" prima rimette il video a tempo zero
# (video-vrx-tempo-zero.ps1) e crea l'OSD del file _zero, che va a tempo.
#
# Avvio: tools\ichnusa-osd.cmd (doppio clic), oppure l'icona dopo l'installazione
# (tools\crea-installatore-osd.cmd). Serve ffmpeg (winget install Gyan.FFmpeg)
# e build\ichnusa-osd-render.exe (si compila col simulatore).
param([string]$Cartella = '')

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$root   = Split-Path -Parent $PSScriptRoot
# renderer: accanto allo script (versione installata) o in build\ (progetto)
$render = Join-Path $PSScriptRoot 'ichnusa-osd-render.exe'
if (-not (Test-Path -LiteralPath $render)) { $render = Join-Path $root 'build\ichnusa-osd-render.exe' }
$zero   = Join-Path $PSScriptRoot 'video-vrx-tempo-zero.ps1'
$inv    = [cultureinfo]::InvariantCulture

# ffmpeg: il renderer lo cerca nel PATH; se manca si aggiunge quello di WinGet
if (-not (Get-Command ffmpeg.exe -ErrorAction SilentlyContinue)) {
    $bin = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Gyan.FFmpeg*\*\bin" -Directory -ErrorAction SilentlyContinue |
           Select-Object -First 1 -ExpandProperty FullName
    if ($bin) { $env:Path = "$bin;$env:Path" }
}

# ---------------------------------------------------------------- lingua e impostazioni
# Italiano se Windows è in italiano, altrimenti inglese; la scelta fatta nella
# finestra, le scritte dell'OSD e la destinazione si ricordano per la volta dopo.
$fileImp = Join-Path $env:LOCALAPPDATA 'Ichnusa OSD\impostazioni.txt'
$script:imp = @{ lingua = ''; osd = ''; destinazione = '' }
foreach ($r in @(Get-Content -LiteralPath $fileImp -Encoding UTF8 -ErrorAction SilentlyContinue)) {
    if ($r -match '^(\w+)=(.*)$' -and $script:imp.ContainsKey($Matches[1])) { $script:imp[$Matches[1]] = $Matches[2].Trim() }
}
if ($script:imp.lingua -notin 'it', 'en') {
    $script:imp.lingua = if ([cultureinfo]::CurrentUICulture.TwoLetterISOLanguageName -eq 'it') { 'it' } else { 'en' }
}
if ($script:imp.osd -notin 'it', 'en') { $script:imp.osd = $script:imp.lingua }

function L([string]$it, [string]$en) { if ($script:imp.lingua -eq 'it') { $it } else { $en } }

function Save-Settings {
    try {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $fileImp) | Out-Null
        [IO.File]::WriteAllLines($fileImp, [string[]]@($script:imp.Keys | Sort-Object | ForEach-Object { "$_=$($script:imp[$_])" }))
    } catch {}                                 # senza, si perde solo la scelta
}

# ---------------------------------------------------------------- finestra
$form = New-Object System.Windows.Forms.Form
$form.Size = New-Object System.Drawing.Size(860, 640)
$form.MinimumSize = New-Object System.Drawing.Size(840, 540)
$form.StartPosition = 'CenterScreen'
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9.5)
$form.AllowDrop = $true
$logo = Join-Path $PSScriptRoot 'logo.png'
if (-not (Test-Path $logo)) { $logo = Join-Path $root 'logo.png' }
if (Test-Path $logo) {
    try { $form.Icon = [System.Drawing.Icon]::FromHandle(([System.Drawing.Bitmap]::FromFile($logo)).GetHicon()) } catch {}
}

function Add-Control([string]$tipo, [int]$x, [int]$y, [int]$w, [int]$h, [string]$anchor) {
    $k = New-Object "System.Windows.Forms.$tipo"
    $k.Location = New-Object System.Drawing.Point($x, $y)
    if ($w) { $k.Size = New-Object System.Drawing.Size($w, $h) } else { $k.AutoSize = $true }
    $k.Anchor = $anchor
    $form.Controls.Add($k)
    return $k
}

$lblDir    = Add-Control Label 12 16 0 0 'Top, Left'
$txtDir    = Add-Control TextBox 90 12 510 26 'Top, Left, Right'
$btnBrowse = Add-Control Button 610 10 100 30 'Top, Right'
$cmbLang   = Add-Control ComboBox 718 12 115 26 'Top, Right'
$hint      = Add-Control Label 90 42 0 0 'Top, Left'
$hint.ForeColor = [System.Drawing.Color]::DimGray

$lblDest    = Add-Control Label 12 72 0 0 'Top, Left'
$txtDest    = Add-Control TextBox 90 68 510 26 'Top, Left, Right'
$btnBrowse2 = Add-Control Button 610 66 100 30 'Top, Right'
$btnOpen    = Add-Control Button 718 66 115 30 'Top, Right'
$hint2      = Add-Control Label 90 98 0 0 'Top, Left'
$hint2.ForeColor = [System.Drawing.Color]::DimGray

$list = Add-Control ListView 12 124 821 236 'Top, Bottom, Left, Right'
$list.View = 'Details'
$list.CheckBoxes = $true
$list.FullRowSelect = $true
$list.GridLines = $true
foreach ($w in 260, 80, 110, 340) { [void]$list.Columns.Add('', $w) }

$chkAlign = Add-Control CheckBox 12 370 0 0 'Bottom, Left'
$chkAlign.Checked = $true
$lblOsd = Add-Control Label 540 372 130 24 'Bottom, Left'
$lblOsd.TextAlign = 'TopRight'
$cmbOsd = Add-Control ComboBox 674 368 100 26 'Bottom, Left'

$lblFps = Add-Control Label 12 402 0 0 'Bottom, Left'
$cmbFps = Add-Control ComboBox 170 398 60 26 'Bottom, Left'
$cmbFps.DropDownStyle = 'DropDownList'
[void]$cmbFps.Items.AddRange(@('60', '50', '30', '25'))
$cmbFps.SelectedIndex = 0
$lblFps2 = Add-Control Label 238 402 0 0 'Bottom, Left'
$lblFps2.ForeColor = [System.Drawing.Color]::DimGray
$btnHelp = Add-Control Button 753 400 80 30 'Bottom, Right'

$btnAll = Add-Control Button 12 434 130 34 'Bottom, Left'
$btnGo  = Add-Control Button 150 434 150 34 'Bottom, Left'
$btnGo.Font = New-Object System.Drawing.Font('Segoe UI', 10, [System.Drawing.FontStyle]::Bold)
$bar = Add-Control ProgressBar 310 440 523 22 'Bottom, Left, Right'

$log = Add-Control TextBox 12 476 821 110 'Bottom, Left, Right'
$log.Multiline = $true
$log.Size = New-Object System.Drawing.Size(821, 110)
$log.ReadOnly = $true
$log.ScrollBars = 'Vertical'
$log.BackColor = [System.Drawing.Color]::White

foreach ($k in $cmbLang, $cmbOsd) {
    $k.DropDownStyle = 'DropDownList'
    [void]$k.Items.AddRange(@('Italiano', 'English'))
}
$cmbLang.SelectedIndex = [int]($script:imp.lingua -eq 'en')
$cmbOsd.SelectedIndex = [int]($script:imp.osd -eq 'en')

function Set-Texts {
    $form.Text = L 'Ichnusa OSD - crea l''OSD per il montaggio' 'Ichnusa OSD - create the OSD for video editing'
    $lblDir.Text = L 'Cartella:' 'Folder:'
    $btnBrowse.Text = L 'Sfoglia...' 'Browse...'
    $btnBrowse2.Text = $btnBrowse.Text
    $hint.Text = L 'Trascina qui la cartella con i file del VRX (.osd.csv, .osd.conf e i video .mp4), anche dalla microSD.' `
                   'Drag here the folder with the VRX files (.osd.csv, .osd.conf and .mp4 videos), also from the microSD.'
    $lblDest.Text = L 'Salva in:' 'Save to:'
    $btnOpen.Text = L 'Apri cartella' 'Open folder'
    $hint2.Text = L 'Vuoto = automatico: accanto ai file; se sono su una scheda, in Video\Ichnusa OSD.' `
                    'Empty = automatic: next to the files; if they are on a card, in Videos\Ichnusa OSD.'
    $list.Columns[0].Text = L 'Registrazione' 'Recording'
    $list.Columns[1].Text = L 'Durata' 'Duration'
    $list.Columns[2].Text = L 'Video VRX' 'VRX video'
    $list.Columns[3].Text = 'OSD .mov'
    $chkAlign.Text = L 'Allinea al video del VRX (tempo a zero) quando c''è il video' 'Align to the VRX video (time to zero) when there is one'
    $lblOsd.Text = L 'Scritte dell''OSD:' 'OSD language:'
    $lblFps.Text = L 'Fotogrammi al secondo:' 'Frames per second:'
    $lblFps2.Text = L '(come il video su cui va: 60 per VRX e SD aria a 60 fps)' '(same as the video it goes on: 60 for VRX and air SD at 60 fps)'
    $btnHelp.Text = L 'Guida' 'Guide'
    $btnAll.Text = L 'Seleziona tutto' 'Select all'
    $btnGo.Text = L 'Crea OSD' 'Create OSD'
}
Set-Texts

function Write-Log([string]$t) { $log.AppendText($t + "`r`n") }

# ---------------------------------------------------------------- elenco
function Get-CsvSeconds([string]$csv) {
    $last = Get-Content -LiteralPath $csv -Tail 1 -ErrorAction SilentlyContinue
    if ($last -match '^(\d+),') { return [double]$Matches[1] / 1000 }
    return 0
}

function Get-Drive([string]$dir) {
    try { return New-Object System.IO.DriveInfo ([IO.Path]::GetPathRoot($dir)) } catch { return $null }   # cartella di rete
}

function Test-Card([string]$dir) {
    $d = Get-Drive $dir
    return [bool]($d -and ($d.DriveType -eq 'Removable' -or $d.DriveFormat -like 'FAT*'))
}

# Dove salvare se non si sceglie: accanto ai file; per schede e chiavette nella
# cartella Video del PC, perché l'OSD è grande (quasi 1 GB al minuto) e FAT32,
# cioè le microSD fino a 32 GB, si ferma a 4 GB per file.
function Get-AutoDest([string]$dir) {
    if (Test-Card $dir) { return Join-Path ([Environment]::GetFolderPath('MyVideos')) 'Ichnusa OSD' }
    return $dir
}

function Get-CleanPath([string]$p) {
    $p = $p.Trim().Trim('"')
    if ($p.Length -gt 3) { $p = $p.TrimEnd('\') }
    return $p
}
function Get-Source { return Get-CleanPath $txtDir.Text }
function Get-Dest { if ($script:imp.destinazione) { return $script:imp.destinazione } else { return Get-AutoDest (Get-Source) } }

function Update-List {
    $list.Items.Clear()
    $dir = Get-Source
    if (-not $dir -or -not (Test-Path -LiteralPath $dir -PathType Container)) { $txtDest.Text = $script:imp.destinazione; return }
    $dest = Get-Dest
    $txtDest.Text = $dest
    $csvs = Get-ChildItem -LiteralPath $dir -Filter 'ichnusa_*.osd.csv' | Where-Object { $_.Name -notlike '*_zero.osd.csv' } | Sort-Object Name
    foreach ($c in $csvs) {
        $base = $c.Name -replace '\.osd\.csv$', ''
        $sec = Get-CsvSeconds $c.FullName
        $hasMp4 = Test-Path -LiteralPath (Join-Path $dir "$base.mp4")
        $movs = @()
        foreach ($m in @("$base.osd.mov", "${base}_zero.osd.mov")) {
            if (Test-Path -LiteralPath "$dest\$m") { $movs += $m }
        }
        $it = New-Object System.Windows.Forms.ListViewItem($base)
        [void]$it.SubItems.Add(('{0}:{1:00}' -f [int][math]::Floor($sec / 60), [int][math]::Floor($sec % 60)))
        if ($hasMp4) { [void]$it.SubItems.Add((L 'si' 'yes')) } else { [void]$it.SubItems.Add('no') }
        if ($movs.Count) { [void]$it.SubItems.Add((L 'fatto: ' 'done: ') + ($movs -join ', ')) } else { [void]$it.SubItems.Add('-') }
        $it.Tag = $base
        $it.Checked = ($movs.Count -eq 0)
        [void]$list.Items.Add($it)
    }
    if ($list.Items.Count -eq 0) { Write-Log ((L 'Nessun file ichnusa_*.osd.csv in ' 'No ichnusa_*.osd.csv files in ') + $dir) }
}

function Set-Folder([string]$p) {
    if (Test-Path -LiteralPath $p -PathType Leaf) { $p = Split-Path -Parent $p }
    $txtDir.Text = $p
    Update-List
}

# destinazione scelta a mano; vuota, o uguale a quella automatica = automatica
function Set-Dest([string]$p) {
    $p = Get-CleanPath $p
    if ($p -and -not [IO.Path]::IsPathRooted($p)) {
        Write-Log ((L 'Destinazione non valida: ' 'Invalid destination: ') + $p)
        $p = $script:imp.destinazione
    }
    if ($p -and (Get-Source) -and $p -eq (Get-AutoDest (Get-Source))) { $p = '' }
    if ($p -ne $script:imp.destinazione) { $script:imp.destinazione = $p; Save-Settings }
    Update-List
}

$btnBrowse.Add_Click({
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = L 'Cartella con i file .osd.csv e i video del VRX' 'Folder with the .osd.csv files and the VRX videos'
    if ($txtDir.Text -and (Test-Path -LiteralPath $txtDir.Text)) { $dlg.SelectedPath = $txtDir.Text }
    if ($dlg.ShowDialog() -eq 'OK') { Set-Folder $dlg.SelectedPath }
})
$btnBrowse2.Add_Click({
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = L 'Dove salvare l''OSD' 'Where to save the OSD'
    if ($txtDest.Text -and (Test-Path -LiteralPath $txtDest.Text)) { $dlg.SelectedPath = $txtDest.Text }
    if ($dlg.ShowDialog() -eq 'OK') { Set-Dest $dlg.SelectedPath }
})
$btnOpen.Add_Click({
    if ($txtDest.Text -and (Test-Path -LiteralPath $txtDest.Text)) { Start-Process explorer.exe "`"$($txtDest.Text)`"" }
    elseif ($txtDest.Text) { Write-Log (L 'La cartella si crea con il primo OSD.' 'The folder is created with the first OSD.') }
})
$txtDir.Add_KeyDown({ if ($_.KeyCode -eq 'Enter') { Update-List; $_.SuppressKeyPress = $true } })
$txtDest.Add_KeyDown({ if ($_.KeyCode -eq 'Enter') { Set-Dest $txtDest.Text; $_.SuppressKeyPress = $true } })
$txtDest.Add_Leave({ if ((Get-CleanPath $txtDest.Text) -ne (Get-Dest)) { Set-Dest $txtDest.Text } })
$cmbLang.Add_SelectedIndexChanged({
    $script:imp.lingua = @('it', 'en')[$cmbLang.SelectedIndex]
    Set-Texts
    $cmbOsd.SelectedIndex = $cmbLang.SelectedIndex     # poi si può cambiare da solo
    Save-Settings
    if ($btnGo.Enabled) { Update-List }
})
$cmbOsd.Add_SelectedIndexChanged({ $script:imp.osd = @('it', 'en')[$cmbOsd.SelectedIndex]; Save-Settings })
# guida: LEGGIMI.md accanto allo script (installato) o docs\ICHNUSA-OSD.md (progetto)
$btnHelp.Add_Click({
    $g = Join-Path $PSScriptRoot (L 'LEGGIMI.md' 'README-EN.md')
    if (-not (Test-Path $g)) { $g = Join-Path $root (L 'docs\ICHNUSA-OSD.md' 'docs\ICHNUSA-OSD-EN.md') }
    if (Test-Path $g) { Start-Process notepad.exe -ArgumentList "`"$g`"" }
})
$btnAll.Add_Click({ foreach ($it in $list.Items) { $it.Checked = $true } })
$form.Add_DragEnter({ if ($_.Data.GetDataPresent([Windows.Forms.DataFormats]::FileDrop)) { $_.Effect = 'Copy' } })
$form.Add_DragDrop({ $f = $_.Data.GetData([Windows.Forms.DataFormats]::FileDrop); if ($f -and $btnGo.Enabled) { Set-Folder $f[0] } })

# ---------------------------------------------------------------- lavoro
# I programmi girano uno alla volta in sottofondo; un timer legge il loro
# avanzamento (il renderer scrive "N s" su stderr) senza bloccare la finestra.
$script:jobs = New-Object System.Collections.Queue
$script:proc = $null
$script:job = $null
$script:errFile = Join-Path $env:TEMP 'ichnusa-osd-err.txt'

function Start-NextJob {
    if ($script:jobs.Count -eq 0) {
        $btnGo.Enabled = $true; $bar.Value = 0
        Write-Log ((L 'Finito. I file sono in ' 'Done. The files are in ') + $script:workDir)
        foreach ($k in $txtDir, $txtDest, $btnBrowse, $btnBrowse2) { $k.Enabled = $true }
        Update-List
        return
    }
    $script:job = $script:jobs.Dequeue()
    Remove-Item -LiteralPath $script:errFile -ErrorAction SilentlyContinue
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.WorkingDirectory = $script:job.Dir
    if ($script:job.Kind -eq 'copia') {
        Write-Log "$($script:job.Base): $(L 'copio i file...' 'copying the files...')"
        $psi.FileName = 'robocopy.exe'
        # il punto finale evita che "D:\" chiuda male le virgolette
        $psi.Arguments = "`"$($script:job.From.TrimEnd('\'))\.`" `"$($script:job.Dir.TrimEnd('\'))\.`" $($script:job.Files) /R:1 /W:1 /NP /NJH /NJS /NFL /NDL"
    } elseif ($script:job.Kind -eq 'zero') {
        Write-Log "$($script:job.Base): $(L 'video a tempo zero...' 'setting the video time to zero...')"
        $psi.FileName = 'powershell.exe'
        $psi.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$zero`" `"$($script:job.From.TrimEnd('\'))\.`" -Nome `"$($script:job.Base)`" " +
                         "-Destinazione `"$($script:job.Dir.TrimEnd('\'))\.`" -Lingua $($script:imp.lingua)"
    } else {
        $mov = $script:job.Csv -replace '\.csv$', '.mov'
        Write-Log "$($script:job.Base): $(L 'creo' 'creating') $mov ..."
        # il percorso intero serve solo se i dati non sono nella destinazione
        $csv = $script:job.Csv
        if ($script:job.From -ne $script:job.Dir) { $csv = Join-Path $script:job.From $csv }
        $psi.FileName = $render
        $psi.Arguments = "`"$csv`" --fps $($script:job.Fps) --lang $($script:job.Osd) --msg $($script:imp.lingua) --out `"$mov`""
        # durata del file che si disegna (il _zero esiste solo dopo il passo precedente)
        $script:job.Seconds = Get-CsvSeconds (Join-Path $script:job.From $script:job.Csv)
    }
    $psi.RedirectStandardError = $true
    $psi.RedirectStandardOutput = $true
    $script:proc = New-Object System.Diagnostics.Process
    $script:proc.StartInfo = $psi
    [void]$script:proc.Start()
    # stderr letto a pezzi: il renderer aggiorna "N s" sulla stessa riga
    $script:errBuf = New-Object System.Text.StringBuilder
    $script:outTask = $script:proc.StandardOutput.ReadToEndAsync()
    $script:errChars = New-Object char[] 256
    $script:errRead = $script:proc.StandardError.ReadAsync($script:errChars, 0, 256)
    $bar.Value = 0
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 200
$timer.Add_Tick({
    if (-not $script:proc) { return }
    # avanzamento: "\rN s" dal renderer
    while ($script:errRead -and $script:errRead.IsCompleted) {
        $n = $script:errRead.Result
        if ($n -le 0) { $script:errRead = $null; break }
        [void]$script:errBuf.Append($script:errChars, 0, $n)
        $script:errRead = $script:proc.StandardError.ReadAsync($script:errChars, 0, 256)
    }
    if ($script:job.Kind -eq 'render' -and $script:job.Seconds -gt 0) {
        $parts = $script:errBuf.ToString() -split "`r"
        for ($i = $parts.Count - 1; $i -ge 0; $i--) {
            if ($parts[$i] -match '^(\d+) s\s*$') {
                $bar.Value = [math]::Min(100, [int](100 * [double]$Matches[1] / $script:job.Seconds)); break
            }
        }
    }
    if (-not $script:proc.HasExited) { return }
    $script:proc.WaitForExit()
    while ($script:errRead -and -not $script:errRead.Wait(500)) {}
    if ($script:errRead -and $script:errRead.Result -gt 0) { [void]$script:errBuf.Append($script:errChars, 0, $script:errRead.Result) }
    $rest = $script:proc.StandardError.ReadToEnd(); [void]$script:errBuf.Append($rest)
    $out = $script:outTask.Result
    $msg = (($script:errBuf.ToString() -split "[`r`n]") + ($out -split "`n") |
            ForEach-Object { $_.Trim() } | Where-Object { $_ -and $_ -notmatch '^\d+ s$' })
    foreach ($m in $msg) { Write-Log "    $m" }
    $ok = $script:proc.ExitCode -eq 0
    if ($script:job.Kind -eq 'copia') { $ok = $script:proc.ExitCode -lt 8 }   # robocopy: da 8 in su è un errore
    if (-not $ok) { Write-Log ((L '    ERRORE (codice {0})' '    ERROR (code {0})') -f $script:proc.ExitCode) }
    $bar.Value = 100
    $script:proc = $null
    Start-NextJob
})
$timer.Start()

$btnGo.Add_Click({
    $dir = Get-Source
    if (-not (Test-Path -LiteralPath $render)) {
        [void][System.Windows.Forms.MessageBox]::Show((L "Non trovo $render`r`nCompila il simulatore (tools\build-sim.cmd)." "Cannot find $render`r`nBuild the simulator (tools\build-sim.cmd)."), 'Ichnusa OSD'); return
    }
    if (-not (Get-Command ffmpeg.exe -ErrorAction SilentlyContinue)) {
        [void][System.Windows.Forms.MessageBox]::Show((L "ffmpeg non trovato.`r`nInstallalo con:  winget install Gyan.FFmpeg" "ffmpeg not found.`r`nInstall it with:  winget install Gyan.FFmpeg"), 'Ichnusa OSD'); return
    }
    $sel = @($list.CheckedItems)
    if ($sel.Count -eq 0) { Write-Log (L 'Spunta almeno una registrazione.' 'Tick at least one recording.'); return }
    $fps = $cmbFps.SelectedItem
    $osd = $script:imp.osd
    $dest = Get-Dest
    try { New-Item -ItemType Directory -Force -Path $dest -ErrorAction Stop | Out-Null }
    catch { [void][System.Windows.Forms.MessageBox]::Show((L "Non posso scrivere in`r`n$dest" "Cannot write to`r`n$dest"), 'Ichnusa OSD', 'OK', 'Warning'); return }

    # spazio: circa 15 MB al secondo a 60 fps, più i video da copiare
    $copia = (Test-Card $dir) -and $dest -ne $dir
    $totale = 0.0; $massimo = 0.0
    foreach ($it in $sel) {
        $mov = 15e6 * [double]$fps / 60 * (Get-CsvSeconds (Join-Path $dir "$($it.Tag).osd.csv"))
        $massimo = [math]::Max($massimo, $mov); $totale += $mov
        $mp4 = Get-Item -LiteralPath (Join-Path $dir "$($it.Tag).mp4") -ErrorAction SilentlyContinue
        if ($mp4) { $totale += $mp4.Length * ([int]$copia + [int]$chkAlign.Checked) }
    }
    $d = Get-Drive $dest
    if ($d -and $d.DriveFormat -like 'FAT*' -and $massimo -gt 4e9) {
        [void][System.Windows.Forms.MessageBox]::Show((L "$dest è su un disco FAT32, che non accetta file oltre 4 GB (circa 4 minuti di OSD).`r`n`r`nScegli una cartella del PC in `"Salva in`"." `
            "$dest is on a FAT32 disk, which does not accept files over 4 GB (about 4 minutes of OSD).`r`n`r`nChoose a folder of the PC in `"Save to`"."), 'Ichnusa OSD', 'OK', 'Warning'); return
    }
    if ($d -and $d.AvailableFreeSpace -lt $totale) {
        $serve = [math]::Ceiling($totale / 1e9); $c = [math]::Floor($d.AvailableFreeSpace / 1e9)
        [void][System.Windows.Forms.MessageBox]::Show((L "Spazio insufficiente in`r`n$dest`r`n`r`nServono circa $serve GB, liberi $c GB." `
            "Not enough space in`r`n$dest`r`n`r`nAbout $serve GB needed, $c GB free."), 'Ichnusa OSD', 'OK', 'Warning'); return
    }

    $script:workDir = $dest
    $log.Clear()
    if ($copia) { Write-Log ((L 'I file sono su una scheda: li copio in ' 'The files are on a card: copying them to ') + $dest) }
    foreach ($it in $sel) {
        $base = $it.Tag
        $csv = "$base.osd.csv"
        $files = "`"$base.mp4`" `"$base.osd.csv`" `"$base.osd.conf`""
        $from = if ($copia) { $dest } else { $dir }        # dove si leggono i dati
        $csvDir = $from
        $zeroJob = $null
        if ($chkAlign.Checked -and (Test-Path -LiteralPath (Join-Path $dir "$base.mp4"))) {
            $csv = "${base}_zero.osd.csv"
            if (Test-Path -LiteralPath (Join-Path $dest $csv)) { $csvDir = $dest }
            elseif (Test-Path -LiteralPath (Join-Path $dir $csv)) {
                $files += " `"${base}_zero.mp4`" `"${base}_zero.osd.csv`" `"${base}_zero.osd.conf`""
            } else {
                $zeroJob = @{ Kind = 'zero'; From = $from; Dir = $dest; Base = $base }
                $csvDir = $dest
            }
        }
        if ($copia) { $script:jobs.Enqueue(@{ Kind = 'copia'; From = $dir; Dir = $dest; Base = $base; Files = $files }) }
        if ($zeroJob) { $script:jobs.Enqueue($zeroJob) }
        $script:jobs.Enqueue(@{ Kind = 'render'; From = $csvDir; Dir = $dest; Base = $base; Csv = $csv; Fps = $fps; Osd = $osd; Seconds = 0 })
    }
    foreach ($k in $btnGo, $txtDir, $txtDest, $btnBrowse, $btnBrowse2) { $k.Enabled = $false }
    Start-NextJob
})

# un disco esterno scelto la volta prima può non esserci: si torna all'automatica
if ($script:imp.destinazione -and -not (Test-Path -LiteralPath $script:imp.destinazione)) { $script:imp.destinazione = '' }
$txtDest.Text = $script:imp.destinazione
$form.Add_Shown({ if ($Cartella) { Set-Folder $Cartella } })
$form.Add_FormClosing({
    if ($script:proc -and -not $script:proc.HasExited) {
        $r = [System.Windows.Forms.MessageBox]::Show((L 'Sto ancora creando un OSD. Chiudere e fermarlo?' 'An OSD is still being created. Close and stop it?'), 'Ichnusa OSD', 'YesNo')
        if ($r -ne 'Yes') { $_.Cancel = $true; return }
        try { $script:proc.Kill() } catch {}
    }
    $timer.Stop()
})
[void]$form.ShowDialog()
