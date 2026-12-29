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

# ---------------------------------------------------------------- finestra
$form = New-Object System.Windows.Forms.Form
$form.Text = 'Ichnusa OSD - crea l''OSD per il montaggio'
$form.Size = New-Object System.Drawing.Size(860, 600)
$form.MinimumSize = New-Object System.Drawing.Size(700, 480)
$form.StartPosition = 'CenterScreen'
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9.5)
$form.AllowDrop = $true
$logo = Join-Path $PSScriptRoot 'logo.png'
if (-not (Test-Path $logo)) { $logo = Join-Path $root 'logo.png' }
if (Test-Path $logo) {
    try { $form.Icon = [System.Drawing.Icon]::FromHandle(([System.Drawing.Bitmap]::FromFile($logo)).GetHicon()) } catch {}
}

$lblDir = New-Object System.Windows.Forms.Label
$lblDir.Text = 'Cartella:'
$lblDir.Location = New-Object System.Drawing.Point(12, 16)
$lblDir.AutoSize = $true
$form.Controls.Add($lblDir)

$txtDir = New-Object System.Windows.Forms.TextBox
$txtDir.Location = New-Object System.Drawing.Point(80, 12)
$txtDir.Size = New-Object System.Drawing.Size(520, 26)
$txtDir.Anchor = 'Top, Left, Right'
$form.Controls.Add($txtDir)

$btnBrowse = New-Object System.Windows.Forms.Button
$btnBrowse.Text = 'Sfoglia...'
$btnBrowse.Location = New-Object System.Drawing.Point(610, 10)
$btnBrowse.Size = New-Object System.Drawing.Size(100, 30)
$btnBrowse.Anchor = 'Top, Right'
$form.Controls.Add($btnBrowse)

$btnOpen = New-Object System.Windows.Forms.Button
$btnOpen.Text = 'Apri cartella'
$btnOpen.Location = New-Object System.Drawing.Point(718, 10)
$btnOpen.Size = New-Object System.Drawing.Size(115, 30)
$btnOpen.Anchor = 'Top, Right'
$form.Controls.Add($btnOpen)

$hint = New-Object System.Windows.Forms.Label
$hint.Text = 'Trascina qui la cartella con i file copiati dalla microSD del VRX (.osd.csv, .osd.conf e i video .mp4).'
$hint.Location = New-Object System.Drawing.Point(12, 46)
$hint.AutoSize = $true
$hint.ForeColor = [System.Drawing.Color]::DimGray
$form.Controls.Add($hint)

$list = New-Object System.Windows.Forms.ListView
$list.Location = New-Object System.Drawing.Point(12, 70)
$list.Size = New-Object System.Drawing.Size(821, 250)
$list.Anchor = 'Top, Bottom, Left, Right'
$list.View = 'Details'
$list.CheckBoxes = $true
$list.FullRowSelect = $true
$list.GridLines = $true
[void]$list.Columns.Add('Registrazione', 260)
[void]$list.Columns.Add('Durata', 80)
[void]$list.Columns.Add('Video VRX', 110)
[void]$list.Columns.Add('OSD .mov', 340)
$form.Controls.Add($list)

$chkAlign = New-Object System.Windows.Forms.CheckBox
$chkAlign.Text = 'Allinea al video del VRX (tempo a zero) quando c''è il video'
$chkAlign.Checked = $true
$chkAlign.Location = New-Object System.Drawing.Point(12, 330)
$chkAlign.AutoSize = $true
$chkAlign.Anchor = 'Bottom, Left'
$form.Controls.Add($chkAlign)

$lblFps = New-Object System.Windows.Forms.Label
$lblFps.Text = 'Fotogrammi al secondo:'
$lblFps.Location = New-Object System.Drawing.Point(12, 362)
$lblFps.AutoSize = $true
$lblFps.Anchor = 'Bottom, Left'
$form.Controls.Add($lblFps)

$cmbFps = New-Object System.Windows.Forms.ComboBox
$cmbFps.DropDownStyle = 'DropDownList'
[void]$cmbFps.Items.AddRange(@('60', '50', '30', '25'))
$cmbFps.SelectedIndex = 0
$cmbFps.Location = New-Object System.Drawing.Point(170, 358)
$cmbFps.Size = New-Object System.Drawing.Size(60, 26)
$cmbFps.Anchor = 'Bottom, Left'
$form.Controls.Add($cmbFps)

$lblFps2 = New-Object System.Windows.Forms.Label
$lblFps2.Text = '(come il video su cui va: 60 per VRX e SD aria a 60 fps)'
$lblFps2.Location = New-Object System.Drawing.Point(238, 362)
$lblFps2.AutoSize = $true
$lblFps2.ForeColor = [System.Drawing.Color]::DimGray
$lblFps2.Anchor = 'Bottom, Left'
$form.Controls.Add($lblFps2)

$btnHelp = New-Object System.Windows.Forms.Button
$btnHelp.Text = 'Guida'
$btnHelp.Location = New-Object System.Drawing.Point(753, 352)
$btnHelp.Size = New-Object System.Drawing.Size(80, 30)
$btnHelp.Anchor = 'Bottom, Right'
$form.Controls.Add($btnHelp)

$btnAll = New-Object System.Windows.Forms.Button
$btnAll.Text = 'Seleziona tutto'
$btnAll.Location = New-Object System.Drawing.Point(12, 394)
$btnAll.Size = New-Object System.Drawing.Size(130, 34)
$btnAll.Anchor = 'Bottom, Left'
$form.Controls.Add($btnAll)

$btnGo = New-Object System.Windows.Forms.Button
$btnGo.Text = 'Crea OSD'
$btnGo.Location = New-Object System.Drawing.Point(150, 394)
$btnGo.Size = New-Object System.Drawing.Size(150, 34)
$btnGo.Anchor = 'Bottom, Left'
$btnGo.Font = New-Object System.Drawing.Font('Segoe UI', 10, [System.Drawing.FontStyle]::Bold)
$form.Controls.Add($btnGo)

$bar = New-Object System.Windows.Forms.ProgressBar
$bar.Location = New-Object System.Drawing.Point(310, 400)
$bar.Size = New-Object System.Drawing.Size(523, 22)
$bar.Anchor = 'Bottom, Left, Right'
$form.Controls.Add($bar)

$log = New-Object System.Windows.Forms.TextBox
$log.Multiline = $true
$log.ReadOnly = $true
$log.ScrollBars = 'Vertical'
$log.Location = New-Object System.Drawing.Point(12, 436)
$log.Size = New-Object System.Drawing.Size(821, 110)
$log.Anchor = 'Bottom, Left, Right'
$log.BackColor = [System.Drawing.Color]::White
$form.Controls.Add($log)

function Write-Log([string]$t) { $log.AppendText($t + "`r`n") }

# ---------------------------------------------------------------- elenco
function Get-CsvSeconds([string]$csv) {
    $last = Get-Content -LiteralPath $csv -Tail 1 -ErrorAction SilentlyContinue
    if ($last -match '^(\d+),') { return [double]$Matches[1] / 1000 }
    return 0
}

# Schede e chiavette: si lavora su una copia nella cartella Video del PC. L'OSD è
# grande (1 GB al minuto) e FAT32, cioè le microSD fino a 32 GB, si ferma a 4 GB.
function Get-WorkFolder([string]$dir) {
    try { $d = New-Object System.IO.DriveInfo ([IO.Path]::GetPathRoot($dir)); $fmt = $d.DriveFormat } catch { return $dir }
    if ($d.DriveType -ne 'Removable' -and $fmt -notlike 'FAT*') { return $dir }
    return Join-Path ([Environment]::GetFolderPath('MyVideos')) 'Ichnusa OSD'
}

function Update-List {
    $list.Items.Clear()
    $dir = $txtDir.Text.Trim().Trim('"')
    if (-not $dir -or -not (Test-Path -LiteralPath $dir -PathType Container)) { return }
    $csvs = Get-ChildItem -LiteralPath $dir -Filter 'ichnusa_*.osd.csv' | Where-Object { $_.Name -notlike '*_zero.osd.csv' } | Sort-Object Name
    foreach ($c in $csvs) {
        $base = $c.Name -replace '\.osd\.csv$', ''
        $sec = Get-CsvSeconds $c.FullName
        $hasMp4 = Test-Path -LiteralPath (Join-Path $dir "$base.mp4")
        $movs = @()
        foreach ($m in @("$base.osd.mov", "${base}_zero.osd.mov")) {
            if (Test-Path -LiteralPath (Join-Path $dir $m)) { $movs += $m }
        }
        $it = New-Object System.Windows.Forms.ListViewItem($base)
        [void]$it.SubItems.Add(('{0}:{1:00}' -f [int][math]::Floor($sec / 60), [int]($sec % 60)))
        if ($hasMp4) { [void]$it.SubItems.Add('si') } else { [void]$it.SubItems.Add('no') }
        if ($movs.Count) { [void]$it.SubItems.Add('fatto: ' + ($movs -join ', ')) } else { [void]$it.SubItems.Add('-') }
        $it.Tag = $base
        $it.Checked = ($movs.Count -eq 0)
        [void]$list.Items.Add($it)
    }
    if ($list.Items.Count -eq 0) { Write-Log "Nessun file ichnusa_*.osd.csv in $dir" }
}

function Set-Folder([string]$p) {
    if (Test-Path -LiteralPath $p -PathType Leaf) { $p = Split-Path -Parent $p }
    $txtDir.Text = $p
    Update-List
}

$btnBrowse.Add_Click({
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = 'Cartella con i file .osd.csv e i video del VRX'
    if ($txtDir.Text -and (Test-Path -LiteralPath $txtDir.Text)) { $dlg.SelectedPath = $txtDir.Text }
    if ($dlg.ShowDialog() -eq 'OK') { Set-Folder $dlg.SelectedPath }
})
$btnOpen.Add_Click({ if ($txtDir.Text -and (Test-Path -LiteralPath $txtDir.Text)) { Start-Process explorer.exe $txtDir.Text } })
$txtDir.Add_KeyDown({ if ($_.KeyCode -eq 'Enter') { Update-List; $_.SuppressKeyPress = $true } })
# guida: LEGGIMI.md accanto allo script (installato) o docs\ICHNUSA-OSD.md (progetto)
$btnHelp.Add_Click({
    # in italiano se Windows è in italiano, altrimenti in inglese
    $it = [cultureinfo]::CurrentUICulture.TwoLetterISOLanguageName -eq 'it'
    if ($it) { $g = Join-Path $PSScriptRoot 'LEGGIMI.md' } else { $g = Join-Path $PSScriptRoot 'README-EN.md' }
    if (-not (Test-Path $g)) {
        if ($it) { $g = Join-Path $root 'docs\ICHNUSA-OSD.md' } else { $g = Join-Path $root 'docs\ICHNUSA-OSD-EN.md' }
    }
    if (Test-Path $g) { Start-Process notepad.exe -ArgumentList "`"$g`"" }
})
$btnAll.Add_Click({ foreach ($it in $list.Items) { $it.Checked = $true } })
$form.Add_DragEnter({ if ($_.Data.GetDataPresent([Windows.Forms.DataFormats]::FileDrop)) { $_.Effect = 'Copy' } })
$form.Add_DragDrop({ $f = $_.Data.GetData([Windows.Forms.DataFormats]::FileDrop); if ($f) { Set-Folder $f[0] } })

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
        Write-Log 'Finito.'
        if ($script:workDir -ne $txtDir.Text) { Write-Log "I file sono in $($script:workDir)"; Set-Folder $script:workDir }
        else { Update-List }
        return
    }
    $script:job = $script:jobs.Dequeue()
    Remove-Item -LiteralPath $script:errFile -ErrorAction SilentlyContinue
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.WorkingDirectory = $script:job.Dir
    if ($script:job.Kind -eq 'copia') {
        Write-Log "$($script:job.Base): copio i file sul PC..."
        $psi.FileName = 'robocopy.exe'
        # il punto finale evita che "D:\" chiuda male le virgolette
        $psi.Arguments = "`"$($script:job.From.TrimEnd('\'))\.`" `"$($script:job.Dir)`" $($script:job.Files) /R:1 /W:1 /NP /NJH /NJS /NFL /NDL"
    } elseif ($script:job.Kind -eq 'zero') {
        Write-Log "$($script:job.Base): video a tempo zero..."
        $psi.FileName = 'powershell.exe'
        $psi.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$zero`" `"$($script:job.Dir)`" -Nome `"$($script:job.Base)`""
    } else {
        Write-Log "$($script:job.Base): creo $($script:job.Csv -replace '\.csv$', '.mov') ..."
        $psi.FileName = $render
        $psi.Arguments = "`"$($script:job.Csv)`" --fps $($script:job.Fps)"
    }
    if ($script:job.Kind -eq 'render') {
        # durata del file che si disegna (il _zero esiste solo dopo il passo precedente)
        $script:job.Seconds = Get-CsvSeconds (Join-Path $script:job.Dir $script:job.Csv)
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
    if (-not $ok) { Write-Log "    ERRORE (codice $($script:proc.ExitCode))" }
    $bar.Value = 100
    $script:proc = $null
    Start-NextJob
})
$timer.Start()

$btnGo.Add_Click({
    $dir = $txtDir.Text.Trim().Trim('"')
    if (-not (Test-Path -LiteralPath $render)) {
        [void][System.Windows.Forms.MessageBox]::Show("Non trovo $render`r`nCompila il simulatore (tools\build-sim.cmd).", 'Ichnusa OSD'); return
    }
    if (-not (Get-Command ffmpeg.exe -ErrorAction SilentlyContinue)) {
        [void][System.Windows.Forms.MessageBox]::Show("ffmpeg non trovato.`r`nInstallalo con:  winget install Gyan.FFmpeg", 'Ichnusa OSD'); return
    }
    $sel = @($list.CheckedItems)
    if ($sel.Count -eq 0) { Write-Log 'Spunta almeno una registrazione.'; return }
    $fps = $cmbFps.SelectedItem
    $work = Get-WorkFolder $dir
    $script:workDir = $work
    $log.Clear()
    if ($work -ne $dir) {
        New-Item -ItemType Directory -Force -Path $work | Out-Null
        Write-Log "I file sono su una scheda: li copio sul PC, in $work"
    }
    foreach ($it in $sel) {
        $base = $it.Tag
        $csv = "$base.osd.csv"
        $files = "`"$base.mp4`" `"$base.osd.csv`" `"$base.osd.conf`""
        $zeroJob = $null
        if ($chkAlign.Checked -and (Test-Path -LiteralPath (Join-Path $dir "$base.mp4"))) {
            $files += " `"${base}_zero.mp4`" `"${base}_zero.osd.csv`" `"${base}_zero.osd.conf`""
            if (-not (Test-Path -LiteralPath (Join-Path $dir "${base}_zero.osd.csv"))) {
                $zeroJob = @{ Kind = 'zero'; Dir = $work; Base = $base }
            }
            $csv = "${base}_zero.osd.csv"
        }
        if ($work -ne $dir) { $script:jobs.Enqueue(@{ Kind = 'copia'; From = $dir; Dir = $work; Base = $base; Files = $files }) }
        if ($zeroJob) { $script:jobs.Enqueue($zeroJob) }
        $script:jobs.Enqueue(@{ Kind = 'render'; Dir = $work; Base = $base; Csv = $csv; Fps = $fps; Seconds = 0 })
    }
    $btnGo.Enabled = $false
    Start-NextJob
})

$form.Add_Shown({ if ($Cartella) { Set-Folder $Cartella } })
$form.Add_FormClosing({
    if ($script:proc -and -not $script:proc.HasExited) {
        $r = [System.Windows.Forms.MessageBox]::Show('Sto ancora creando un OSD. Chiudere e fermarlo?', 'Ichnusa OSD', 'YesNo')
        if ($r -ne 'Yes') { $_.Cancel = $true; return }
        try { $script:proc.Kill() } catch {}
    }
    $timer.Stop()
})
[void]$form.ShowDialog()
