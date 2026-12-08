# Scattered Builder - one window for the Windows build and the Mac cloud build.
# Launched by Scattered-Builder.bat in the project folder.

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$Root  = Split-Path -Parent $PSScriptRoot
$Tools = $PSScriptRoot
$LogDir = Join-Path $Root "build-logs"
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir | Out-Null }

# ---- Colours ---------------------------------------------------------------
$cBlack  = [System.Drawing.Color]::FromArgb(7, 6, 11)
$cPanel  = [System.Drawing.Color]::FromArgb(18, 12, 28)
$cEdge   = [System.Drawing.Color]::FromArgb(42, 25, 64)
$cDeep   = [System.Drawing.Color]::FromArgb(74, 20, 140)
$cPurple = [System.Drawing.Color]::FromArgb(123, 44, 191)
$cGlow   = [System.Drawing.Color]::FromArgb(199, 125, 255)
$cText   = [System.Drawing.Color]::FromArgb(232, 220, 255)
$cDim    = [System.Drawing.Color]::FromArgb(140, 122, 168)

# ---- Window ----------------------------------------------------------------
$form = New-Object System.Windows.Forms.Form
$form.Text = "OCR Audio - Scattered Builder"
$form.Size = New-Object System.Drawing.Size(900, 920)
$form.MinimumSize = New-Object System.Drawing.Size(780, 900)
$form.StartPosition = "CenterScreen"
$form.BackColor = $cBlack
$form.ForeColor = $cText
$form.Font = New-Object System.Drawing.Font("Segoe UI", 9.5)

$logoPath = Join-Path $Root "assets\ocr_crown_purple.png"
if (Test-Path $logoPath) {
    $logoBox = New-Object System.Windows.Forms.PictureBox
    $logoBox.Image = [System.Drawing.Image]::FromFile($logoPath)
    $logoBox.SizeMode = "Zoom"
    $logoBox.Size = New-Object System.Drawing.Size(64, 64)
    $logoBox.Location = New-Object System.Drawing.Point(16, 10)
    $logoBox.BackColor = $cBlack
    $form.Controls.Add($logoBox)
}

$title = New-Object System.Windows.Forms.Label
$title.Text = "Scattered"
$title.Font = New-Object System.Drawing.Font("Segoe UI", 24, [System.Drawing.FontStyle]::Bold)
$title.ForeColor = $cGlow
$title.AutoSize = $true
$title.Location = New-Object System.Drawing.Point(86, 12)
$form.Controls.Add($title)

$subtitle = New-Object System.Windows.Forms.Label
$subtitle.Text = "OCR AUDIO  -  BUILDER  -  Windows build  +  Mac cloud build  +  Licensing"
$subtitle.ForeColor = $cDim
$subtitle.AutoSize = $true
$subtitle.Location = New-Object System.Drawing.Point(90, 58)
$form.Controls.Add($subtitle)

# ---- Log box ---------------------------------------------------------------
$log = New-Object System.Windows.Forms.TextBox
$log.Multiline = $true
$log.ReadOnly = $true
$log.ScrollBars = "Vertical"
$log.WordWrap = $false
$log.BackColor = $cPanel
$log.ForeColor = $cText
$log.BorderStyle = "FixedSingle"
$log.Font = New-Object System.Drawing.Font("Consolas", 9.5)
$log.Location = New-Object System.Drawing.Point(290, 92)
$log.Size = New-Object System.Drawing.Size(580, 660)
$log.Anchor = "Top, Bottom, Left, Right"
$form.Controls.Add($log)

$status = New-Object System.Windows.Forms.Label
$status.Text = "Ready."
$status.ForeColor = $cDim
$status.AutoSize = $false
$status.Size = New-Object System.Drawing.Size(420, 22)
$status.Location = New-Object System.Drawing.Point(290, 762)
$status.Anchor = "Bottom, Left"
$form.Controls.Add($status)

$progress = New-Object System.Windows.Forms.ProgressBar
$progress.Style = "Marquee"
$progress.MarqueeAnimationSpeed = 0
$progress.Size = New-Object System.Drawing.Size(150, 14)
$progress.Location = New-Object System.Drawing.Point(720, 766)
$progress.Anchor = "Bottom, Right"
$form.Controls.Add($progress)

function Write-Log([string]$text) {
    $log.AppendText(($text -replace "`r?`n", "`r`n"))
}

# ---- Job runner: runs a .bat hidden, streams its log into the window ----------
$script:job = $null
$script:logFile = $null
$script:logPos = 0
$script:buttons = @()

function Set-Busy([bool]$busy, [string]$message) {
    foreach ($b in $script:buttons) { $b.Enabled = -not $busy }
    $progress.MarqueeAnimationSpeed = $(if ($busy) { 30 } else { 0 })
    $status.Text = $message
}

function Read-NewLog {
    if (-not $script:logFile -or -not (Test-Path $script:logFile)) { return }
    try {
        $fs = [System.IO.File]::Open($script:logFile, 'Open', 'Read', 'ReadWrite')
        $fs.Seek($script:logPos, 'Begin') | Out-Null
        $reader = New-Object System.IO.StreamReader($fs, [System.Text.Encoding]::Default)
        $new = $reader.ReadToEnd()
        $script:logPos = $fs.Position
        $reader.Close()
        if ($new.Length -gt 0) { Write-Log $new }
    } catch { }
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 300
$timer.Add_Tick({
    Read-NewLog
    if ($script:job -and $script:job.HasExited) {
        Start-Sleep -Milliseconds 200
        Read-NewLog
        $code = $script:job.ExitCode
        $script:job = $null
        $timer.Stop()
        if ($code -eq 0) {
            Write-Log "`r`n--- Finished OK ---`r`n`r`n"
            Set-Busy $false "Done."
        } else {
            Write-Log "`r`n--- Finished with errors (code $code) ---`r`n`r`n"
            Set-Busy $false "Something went wrong - see the log above."
        }
    }
})

function Start-Step([string]$label, [string]$bat, [string]$arg = "", [bool]$admin = $false) {
    if ($script:job) { return }
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $script:logFile = Join-Path $LogDir "$stamp.log"
    $script:logPos = 0
    New-Item -ItemType File -Path $script:logFile -Force | Out-Null
    Write-Log "=== $label ===`r`n"

    $batPath = Join-Path $Tools $bat
    $cmdLine = "/c `"`"$batPath`" $arg > `"$($script:logFile)`" 2>&1`""
    try {
        if ($admin) {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -Verb RunAs -WindowStyle Hidden -PassThru
        } else {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -WorkingDirectory $Root -WindowStyle Hidden -PassThru
        }
    } catch {
        Write-Log "Could not start: $($_.Exception.Message)`r`n"
        return
    }
    Set-Busy $true "$label ..."
    $timer.Start()
}

# Steps that need you to type or click in a browser run in a normal console window.
function Start-Interactive([string]$label, [string]$bat) {
    Write-Log "=== $label ===`r`nA separate window opened - follow the steps there.`r`n`r`n"
    $batPath = Join-Path $Tools $bat
    Start-Process -FilePath "cmd.exe" -ArgumentList "/c `"`"$batPath`"`"" -WorkingDirectory $Root
}

# ---- Buttons ---------------------------------------------------------------
function New-Section([string]$text, [int]$y) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $text
    $l.ForeColor = $cGlow
    $l.Font = New-Object System.Drawing.Font("Segoe UI", 9, [System.Drawing.FontStyle]::Bold)
    $l.AutoSize = $true
    $l.Location = New-Object System.Drawing.Point(20, $y)
    $form.Controls.Add($l)
}

function New-Button([string]$text, [int]$y, [scriptblock]$onClick, [bool]$primary = $false) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text
    $b.Size = New-Object System.Drawing.Size(250, 34)
    $b.Location = New-Object System.Drawing.Point(20, $y)
    $b.FlatStyle = "Flat"
    $b.FlatAppearance.BorderColor = $(if ($primary) { $cGlow } else { $cEdge })
    $b.FlatAppearance.MouseOverBackColor = $cPurple
    $b.FlatAppearance.MouseDownBackColor = $cDeep
    $b.BackColor = $(if ($primary) { $cDeep } else { $cPanel })
    $b.ForeColor = [System.Drawing.Color]::White
    $b.TextAlign = "MiddleLeft"
    $b.Padding = New-Object System.Windows.Forms.Padding(8, 0, 0, 0)
    $b.Cursor = [System.Windows.Forms.Cursors]::Hand
    $b.Add_Click($onClick)
    $form.Controls.Add($b)
    $script:buttons += $b
    return $b
}

$big = New-Button "BUILD EVERYTHING  (Windows + Mac)" 92 { Start-Step "BUILD EVERYTHING (Windows + installer + Mac)" "build-all.bat" } $true
$big.Size = New-Object System.Drawing.Size(250, 46)
$big.Font = New-Object System.Drawing.Font("Segoe UI", 10.5, [System.Drawing.FontStyle]::Bold)
$big.TextAlign = "MiddleCenter"

New-Section "WINDOWS" 150
New-Button "Check tools"                      172 { Start-Step "Checking tools" "check-tools.bat" } | Out-Null
New-Button "Build Windows (VST3 + app)"       210 { Start-Step "Building for Windows" "build-windows.bat" } $true | Out-Null
New-Button "Install VST3 into Windows"        248 { Start-Step "Installing VST3" "install-windows.bat" "" $true } | Out-Null
New-Button "Build Windows installer (.exe)"   286 { Start-Step "Building Windows installer" "build-installer-windows.bat" } | Out-Null
New-Button "Clean build"                      324 { Start-Step "Cleaning" "build-windows.bat" "clean" } | Out-Null
New-Button "Open output folder"               362 {
    $d = Join-Path $Root "dist"
    if (-not (Test-Path $d)) { New-Item -ItemType Directory -Path $d | Out-Null }
    Start-Process explorer.exe $d
} | Out-Null

New-Section "MAC  (BUILT IN THE CLOUD)" 408
New-Button "1. Connect GitHub (first time)"   430 { Start-Interactive "Connecting GitHub" "cloud-setup.bat" } | Out-Null
New-Button "2. Send to cloud and build"       468 { Start-Step "Sending to the cloud build" "cloud-build.bat" } $true | Out-Null
New-Button "3. Check cloud status"            506 { Start-Step "Checking cloud status" "cloud-status.bat" } | Out-Null
New-Button "4. Download builds + installers" 544 { Start-Step "Downloading cloud builds" "cloud-download.bat" } | Out-Null

# ---- DEV MODE: the GUI builder inside the plugin ----------------------------------
New-Section "DEV MODE  (GUI BUILDER)" 592
New-Button "Build + open DEV MODE"            614 { Start-Step "Building DEV MODE app" "dev-mode.bat" } $true | Out-Null
New-Button "Open DEV MODE (last dev build)"   652 { Start-Step "Opening DEV MODE" "dev-mode.bat" "open" } | Out-Null
New-Button "Reset layout to code defaults"    690 {
    $f = Join-Path $Root "Source\gui\Layout.json"
    $ans = [System.Windows.Forms.MessageBox]::Show("Clear every saved position in Source\gui\Layout.json? (Your AppData dev copy is cleared too.)", "Reset layout", "YesNo", "Warning")
    if ($ans -eq "Yes") {
        Set-Content -Path $f -Value "{`n  `"version`": 1,`n  `"canvas`": [1280, 800],`n  `"items`": {}`n}" -Encoding UTF8
        $u = Join-Path $env:APPDATA "OCR Audio\Scattered\DevLayout.json"
        if (Test-Path $u) { Remove-Item $u }
        Write-Log "Layout reset to the code defaults. Rebuild to apply.`r`n"
    }
} | Out-Null

# ---- Licensing (Base44) -------------------------------------------------------
. (Join-Path $Tools "LicenseSetup.ps1")

New-Section "LICENSING  (BASE44)" 736
$licStatus = New-Object System.Windows.Forms.Label
$licStatus.AutoSize = $false
$licStatus.Size = New-Object System.Drawing.Size(250, 20)
$licStatus.Location = New-Object System.Drawing.Point(20, 758)
$licStatus.Font = New-Object System.Drawing.Font("Segoe UI", 9, [System.Drawing.FontStyle]::Bold)
$form.Controls.Add($licStatus)

function Update-LicStatus {
    if ((Get-HeaderState) -match '^[0-9a-fA-F]+$') {
        $licStatus.Text = "ON - trial + OCRA licenses"
        $licStatus.ForeColor = [System.Drawing.Color]::FromArgb(125, 255, 176)
    } else {
        $licStatus.Text = "OFF - builds are DEVELOPER BUILDS"
        $licStatus.ForeColor = [System.Drawing.Color]::FromArgb(255, 122, 154)
    }
}
Update-LicStatus
New-Button "LICENSE SETUP  (keys, Base44 kit, test)" 780 { Show-LicenseSetup; Update-LicStatus } $true | Out-Null

$help = New-Object System.Windows.Forms.Label
$help.Text = "The cloud builds macOS (VST3 + AU + app + .pkg), Windows (+ Setup.exe) and Linux. No Mac needed."
$help.ForeColor = $cDim
$help.Size = New-Object System.Drawing.Size(250, 40)
$help.Location = New-Object System.Drawing.Point(20, 824)
$form.Controls.Add($help)

Write-Log "Welcome to the Scattered Builder.`r`n"
Write-Log "Project folder: $Root`r`n`r`n"
Write-Log "One click: BUILD EVERYTHING makes the Windows plugin + Setup.exe and (once GitHub is connected) the Mac .pkg.`r`n"
Write-Log "First time? Click 'Check tools'. You need CMake, Git and Visual Studio Build Tools (C++), plus Inno Setup 6 for the installer.`r`n"
Write-Log "GUI layout: DEV MODE builds a developer copy of the app where you can drag and resize every control, then SAVE.`r`n"
Write-Log "For Mac builds you also need the GitHub CLI (https://cli.github.com) and a free GitHub account.`r`n`r`n"
if ((Get-HeaderState) -notmatch '^[0-9a-fA-F]+$') {
    Write-Log "LICENSING IS OFF: builds have no trial and no license check. Click LICENSE SETUP (bottom left) to switch it on.`r`n`r`n"
}

$form.Add_FormClosing({ $timer.Stop() })
[void]$form.ShowDialog()
