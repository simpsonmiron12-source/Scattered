# OCR Audio - LICENSE SETUP window (opened from the Scattered Builder).
# Everything for the Base44 license system in one place:
#   your Base44 address + links, the signing key (make / load / back up / copy for Base44),
#   writing the plugin's LicenseServerConfig.h, the Base44 kit (.zip + AI prompt) and live tests.
# Works in Windows PowerShell 5.1 (built into Windows 10/11) - nothing to install.

$script:LicRoot     = Split-Path -Parent $PSScriptRoot
$script:LicSettings = Join-Path $script:LicRoot "license-settings.json"          # no secrets in here
$script:KeyDir      = Join-Path $env:APPDATA "OCR Audio\license-keys"             # outside the project: never zipped or uploaded
$script:KeyFile     = Join-Path $script:KeyDir "OCR-Audio-license-keys-BACKUP.json"
$script:HeaderFile  = Join-Path $script:LicRoot "Source\ocr_licensing\LicenseServerConfig.h"
$script:Utf8        = New-Object System.Text.UTF8Encoding($false)

# ============================================================================ crypto helpers
function Join-Bytes {
    $list = New-Object 'System.Collections.Generic.List[byte]'
    foreach ($a in $args) { if ($null -ne $a) { $list.AddRange([byte[]]$a) } }
    return ,$list.ToArray()
}

function New-DerTlv([byte]$tag, [byte[]]$content) {
    $list = New-Object 'System.Collections.Generic.List[byte]'
    $list.Add($tag)
    $len = $content.Length
    if ($len -lt 128)      { $list.Add([byte]$len) }
    elseif ($len -lt 256)  { $list.Add([byte]0x81); $list.Add([byte]$len) }
    else                   { $list.Add([byte]0x82); $list.Add([byte](($len -shr 8) -band 0xFF)); $list.Add([byte]($len -band 0xFF)) }
    $list.AddRange($content)
    return ,$list.ToArray()
}

function New-DerInt([byte[]]$bigEndian) {
    $i = 0
    while ($i -lt ($bigEndian.Length - 1) -and $bigEndian[$i] -eq 0) { $i++ }
    $list = New-Object 'System.Collections.Generic.List[byte]'
    if (($bigEndian[$i] -band 0x80) -ne 0) { $list.Add([byte]0) }
    for ($j = $i; $j -lt $bigEndian.Length; $j++) { $list.Add($bigEndian[$j]) }
    return ,(New-DerTlv 0x02 $list.ToArray())
}

function ConvertTo-Hex([byte[]]$bytes) {
    $sb = New-Object System.Text.StringBuilder
    foreach ($b in $bytes) { [void]$sb.Append($b.ToString("x2")) }
    $h = $sb.ToString().TrimStart('0')
    if ($h.Length -eq 0) { $h = "0" }
    return $h
}

function ConvertFrom-Hex([string]$hex) {
    if ($hex.Length % 2 -ne 0) { $hex = "0" + $hex }
    $bytes = New-Object byte[] ($hex.Length / 2)
    for ($i = 0; $i -lt $bytes.Length; $i++) { $bytes[$i] = [Convert]::ToByte($hex.Substring($i * 2, 2), 16) }
    return ,$bytes
}

function ConvertFrom-B64Url([string]$s) {
    $s = $s.Replace('-', '+').Replace('_', '/')
    while ($s.Length % 4 -ne 0) { $s += "=" }
    return ,[Convert]::FromBase64String($s)
}

# Makes an RSA-2048 key the same way OCR-License-Keys.html does (PKCS#8 for Base44, modulus/exponent for plugins)
function New-OcrKeyPair {
    $rsa = New-Object System.Security.Cryptography.RSACryptoServiceProvider(2048)
    $rsa.PersistKeyInCsp = $false
    $p = $rsa.ExportParameters($true)
    $rsaPrivateKey = New-DerTlv 0x30 (Join-Bytes (New-DerInt ([byte[]]@(0))) (New-DerInt $p.Modulus) (New-DerInt $p.Exponent) `
                                                 (New-DerInt $p.D) (New-DerInt $p.P) (New-DerInt $p.Q) `
                                                 (New-DerInt $p.DP) (New-DerInt $p.DQ) (New-DerInt $p.InverseQ))
    [byte[]]$rsaAlgorithm = 0x30, 0x0D, 0x06, 0x09, 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01, 0x05, 0x00
    $pkcs8 = New-DerTlv 0x30 (Join-Bytes (New-DerInt ([byte[]]@(0))) $rsaAlgorithm (New-DerTlv 0x04 $rsaPrivateKey))
    $rsa.Dispose()
    return [ordered]@{
        what              = "OCR Audio license signing key - KEEP PRIVATE"
        created           = (Get-Date).ToString("o")
        activate_url      = ""
        private_key_pkcs8 = [Convert]::ToBase64String($pkcs8)
        modulus_hex       = ConvertTo-Hex $p.Modulus
        exponent_hex      = ConvertTo-Hex $p.Exponent
    }
}

function Get-KeyFingerprint($key) {
    if (-not $key) { return "" }
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $h = $sha.ComputeHash([System.Text.Encoding]::ASCII.GetBytes([string]$key.modulus_hex))
    return (ConvertTo-Hex $h).Substring(0, 12).ToUpper()
}

function Test-TokenSignature([string]$token, $key) {
    $parts = $token.Split('.')
    if ($parts.Length -ne 2) { return $false }
    $rsa = New-Object System.Security.Cryptography.RSACryptoServiceProvider
    $prm = New-Object System.Security.Cryptography.RSAParameters
    $prm.Modulus  = ConvertFrom-Hex ([string]$key.modulus_hex)
    $prm.Exponent = ConvertFrom-Hex ([string]$key.exponent_hex)
    $rsa.ImportParameters($prm)
    $ok = $rsa.VerifyData([System.Text.Encoding]::ASCII.GetBytes($parts[0]), "SHA256", (ConvertFrom-B64Url $parts[1]))
    $rsa.Dispose()
    return $ok
}

# ============================================================================ files
function Read-LicSettings {
    $s = [ordered]@{ appUrl = ""; plugin = "Scattered"; website = ""; winLink = ""; macLink = "" }
    if (Test-Path $script:LicSettings) {
        try {
            $j = Get-Content -Raw -Path $script:LicSettings | ConvertFrom-Json
            foreach ($k in @($s.Keys)) { if ($j.$k) { $s[$k] = [string]$j.$k } }
        } catch { }
    }
    return $s
}

function Save-LicSettings($s) {
    [System.IO.File]::WriteAllText($script:LicSettings, ($s | ConvertTo-Json), $script:Utf8)
}

function Read-OcrKey([string]$path) {
    if (-not (Test-Path $path)) { return $null }
    try {
        $j = Get-Content -Raw -Path $path | ConvertFrom-Json
        if ($j.private_key_pkcs8 -and $j.modulus_hex -and $j.exponent_hex) { return $j }
    } catch { }
    return $null
}

function Save-OcrKey($key, [string]$path) {
    $dir = Split-Path -Parent $path
    if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    [System.IO.File]::WriteAllText($path, ($key | ConvertTo-Json), $script:Utf8)
}

function Get-HeaderState {
    if (-not (Test-Path $script:HeaderFile)) { return "missing" }
    $t = [System.IO.File]::ReadAllText($script:HeaderFile)
    if ($t -match 'publicKeyModulusHex\s*=\s*"([0-9a-fA-F]+)"') { return $Matches[1] }
    return "placeholder"
}

function Get-ActivateUrl([string]$appUrl) { return ($appUrl.Trim().TrimEnd('/') + "/functions/activateLicense") }
function Get-IssueUrl([string]$appUrl)    { return ($appUrl.Trim().TrimEnd('/') + "/functions/getFreeLicense") }

function Write-PluginHeader($key, $s) {
    $text = "#pragma once`n`n" +
            "// OCR Audio licensing - written by Scattered Builder > LICENSE SETUP. Shared by every OCR Audio plugin.`n" +
            "// The public key can only CHECK licenses, never create them, so it is safe inside the plugins.`n`n" +
            "namespace OCRLicenseServer`n{`n" +
            "    inline constexpr const char* activateUrl = `"$(Get-ActivateUrl $s.appUrl)`";`n" +
            "    inline constexpr const char* publicKeyModulusHex = `"$($key.modulus_hex)`";`n" +
            "    inline constexpr const char* publicKeyExponentHex = `"$($key.exponent_hex)`";`n" +
            "    inline constexpr const char* websiteUrl = `"$($s.website.Trim())`";`n" +
            "}`n"
    [System.IO.File]::WriteAllText($script:HeaderFile, $text, $script:Utf8)
}

function Read-Text([string]$path) { return [System.IO.File]::ReadAllText($path, $script:Utf8) }
function Write-Text([string]$path, [string]$text) {
    $dir = Split-Path -Parent $path
    if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    [System.IO.File]::WriteAllText($path, $text, $script:Utf8)
}

function Get-FilledFunctionCode([string]$name, $s) {
    $code = Read-Text (Join-Path $script:LicRoot "website\base44\functions\$name\entry.ts")
    if ($name -eq "getFreeLicense" -and $s.website.Trim()) {
        $code = $code.Replace('const DOWNLOAD_PAGE = "";', "const DOWNLOAD_PAGE = `"$($s.website.Trim())`";")
    }
    return $code
}

function Get-FilledPrompt($s) {
    $site = $(if ($s.appUrl.Trim()) { $s.appUrl.Trim().TrimEnd('/') } else { "https://YOUR-APP.base44.app" })
    $plugin = $(if ($s.plugin.Trim()) { $s.plugin.Trim() } else { "Scattered" })
    $win    = $(if ($s.winLink.Trim()) { $s.winLink.Trim() } else { "WINDOWS_DOWNLOAD_LINK" })
    $mac    = $(if ($s.macLink.Trim()) { $s.macLink.Trim() } else { "MAC_DOWNLOAD_LINK" })
    $t = Read-Text (Join-Path $script:LicRoot "website\base44-prompt-template.txt")
    $t = $t.Replace("{{GET_FUNCTION_CODE}}", (Get-FilledFunctionCode "getFreeLicense" $s).TrimEnd())
    $t = $t.Replace("{{ACTIVATE_FUNCTION_CODE}}", (Get-FilledFunctionCode "activateLicense" $s).TrimEnd())
    $t = $t.Replace("{{SITE}}", $site).Replace("{{PLUGIN}}", $plugin).Replace("{{WIN}}", $win).Replace("{{MAC}}", $mac)
    return $t
}

function Get-FilledWidget($s) {
    $w = Read-Text (Join-Path $script:LicRoot "website\free-download-widget.html")
    if ($s.appUrl.Trim()) { $w = $w.Replace("https://YOUR-APP.base44.app/functions/getFreeLicense", (Get-IssueUrl $s.appUrl)) }
    if ($s.plugin.Trim()) { $w = $w.Replace('plugin:    "Scattered",', "plugin:    `"$($s.plugin.Trim())`",") }
    $w = $w.Replace('windows: "https://YOUR-SITE/Scattered-Setup.exe"', "windows: `"$($s.winLink.Trim())`"")
    $w = $w.Replace('mac: "https://YOUR-SITE/Scattered.pkg"', "mac: `"$($s.macLink.Trim())`"")
    return $w
}

# ============================================================================ HTTP
function Invoke-Json([string]$url, $bodyObject) {
    try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 } catch { }
    try {
        $r = Invoke-WebRequest -Uri $url -Method Post -UseBasicParsing -TimeoutSec 30 -ContentType "application/json" `
                               -Body ($bodyObject | ConvertTo-Json -Compress)
        return @{ status = [int]$r.StatusCode; body = [string]$r.Content }
    } catch {
        $resp = $_.Exception.Response
        if ($resp) {
            $body = ""
            try { $sr = New-Object System.IO.StreamReader($resp.GetResponseStream()); $body = $sr.ReadToEnd(); $sr.Close() } catch { }
            return @{ status = [int]$resp.StatusCode; body = $body }
        }
        return @{ status = 0; body = $_.Exception.Message }
    }
}

function ConvertFrom-JsonSafe([string]$text) { try { return ($text | ConvertFrom-Json) } catch { return $null } }

# ============================================================================ window
function Show-LicenseSetup {
    $s = Read-LicSettings
    $script:licKey = Read-OcrKey $script:KeyFile

    $f = New-Object System.Windows.Forms.Form
    $f.Text = "OCR Audio - License Setup (Base44)"
    $f.Size = New-Object System.Drawing.Size(860, 780)
    $f.StartPosition = "CenterParent"
    $f.BackColor = $cBlack; $f.ForeColor = $cText
    $f.Font = New-Object System.Drawing.Font("Segoe UI", 9.5)
    $f.FormBorderStyle = "FixedDialog"; $f.MaximizeBox = $false

    $lbl = {
        param([string]$text, [int]$x, [int]$y, [bool]$head = $false, [int]$w = 0)
        $l = New-Object System.Windows.Forms.Label
        $l.Text = $text
        $l.Location = New-Object System.Drawing.Point($x, $y)
        if ($w -gt 0) { $l.Size = New-Object System.Drawing.Size($w, 18) } else { $l.AutoSize = $true }
        if ($head) { $l.ForeColor = $cGlow; $l.Font = New-Object System.Drawing.Font("Segoe UI", 10, [System.Drawing.FontStyle]::Bold) }
        else { $l.ForeColor = $cDim }
        $f.Controls.Add($l); $l
    }
    $box = {
        param([string]$value, [int]$x, [int]$y, [int]$w, [string]$hint)
        $t = New-Object System.Windows.Forms.TextBox
        $t.Text = $value
        $t.Location = New-Object System.Drawing.Point($x, $y)
        $t.Size = New-Object System.Drawing.Size($w, 24)
        $t.BackColor = $cPanel; $t.ForeColor = [System.Drawing.Color]::White; $t.BorderStyle = "FixedSingle"
        $f.Controls.Add($t); $t
    }
    $btn = {
        param([string]$text, [int]$x, [int]$y, [int]$w, [scriptblock]$click, [bool]$primary = $false)
        $b = New-Object System.Windows.Forms.Button
        $b.Text = $text
        $b.Location = New-Object System.Drawing.Point($x, $y)
        $b.Size = New-Object System.Drawing.Size($w, 32)
        $b.FlatStyle = "Flat"
        $b.FlatAppearance.BorderColor = $(if ($primary) { $cGlow } else { $cEdge })
        $b.FlatAppearance.MouseOverBackColor = $cPurple
        $b.BackColor = $(if ($primary) { $cDeep } else { $cPanel })
        $b.ForeColor = [System.Drawing.Color]::White
        $b.Cursor = [System.Windows.Forms.Cursors]::Hand
        $b.Add_Click($click)
        $f.Controls.Add($b); $b
    }

    # ---- 1. site + links
    & $lbl "1.  YOUR BASE44 SITE" 20 14 $true | Out-Null
    & $lbl "Base44 app address (use the .base44.app one - it never changes):" 20 42 | Out-Null
    $tApp = & $box $s.appUrl 20 62 520
    & $lbl "e.g. https://ocr-audio.base44.app" 548 66 | Out-Null
    & $lbl "Plugin name:" 20 96 | Out-Null
    $tPlugin = & $box $s.plugin 20 116 160
    & $lbl "Download page on your site (optional - 'Get a free key' button + email link):" 200 96 | Out-Null
    $tSite = & $box $s.website 200 116 620
    & $lbl "Windows installer link:" 20 148 | Out-Null
    $tWin = & $box $s.winLink 20 168 395
    & $lbl "Mac installer link:" 425 148 | Out-Null
    $tMac = & $box $s.macLink 425 168 395

    $collect = {
        $s.appUrl = $tApp.Text.Trim().TrimEnd('/'); $s.plugin = $tPlugin.Text.Trim(); $s.website = $tSite.Text.Trim()
        $s.winLink = $tWin.Text.Trim(); $s.macLink = $tMac.Text.Trim()
        Save-LicSettings $s
    }

    # ---- 2. key
    & $lbl "2.  YOUR SIGNING KEY  (makes your licenses impossible to fake)" 20 210 $true | Out-Null
    $keyState = & $lbl "" 20 238 $false 800
    $keyState.Font = New-Object System.Drawing.Font("Segoe UI", 9.5, [System.Drawing.FontStyle]::Bold)

    # ---- log
    $out = New-Object System.Windows.Forms.TextBox
    $out.Multiline = $true; $out.ReadOnly = $true; $out.ScrollBars = "Vertical"
    $out.BackColor = $cPanel; $out.ForeColor = $cText; $out.BorderStyle = "FixedSingle"
    $out.Font = New-Object System.Drawing.Font("Consolas", 9)
    $out.Location = New-Object System.Drawing.Point(20, 520)
    $out.Size = New-Object System.Drawing.Size(800, 200)
    $f.Controls.Add($out)
    $say = { param([string]$t) $out.AppendText(($t -replace "`r?`n", "`r`n") + "`r`n") }

    $refresh = {
        if ($script:licKey) {
            $keyState.Text = "KEY READY - fingerprint " + (Get-KeyFingerprint $script:licKey) + "   (saved in " + $script:KeyFile + ")"
            $keyState.ForeColor = [System.Drawing.Color]::FromArgb(125, 255, 176)
        } else {
            $keyState.Text = "NO KEY YET - press MAKE MY KEY (first time) or LOAD BACKUP (if you made one before)"
            $keyState.ForeColor = [System.Drawing.Color]::FromArgb(255, 122, 154)
        }
    }

    & $btn "MAKE MY KEY" 20 262 190 {
        if ($script:licKey) {
            $ans = [System.Windows.Forms.MessageBox]::Show(
                "You already have a key.`r`n`r`nA NEW key means plugins you've already released can't be activated any more " +
                "(they only accept the old key).`r`n`r`nOnly do this if you haven't released anything yet. Make a new key?",
                "Replace your key?", "YesNo", "Warning")
            if ($ans -ne "Yes") { return }
            $old = $script:KeyFile.Replace(".json", "-replaced-" + (Get-Date -Format "yyyyMMdd-HHmmss") + ".json")
            Copy-Item $script:KeyFile $old -ErrorAction SilentlyContinue
            & $say "Old key kept as $old"
        }
        & $collect
        & $say "Making your RSA-2048 key..."
        $k = New-OcrKeyPair
        $k.activate_url = Get-ActivateUrl $s.appUrl
        Save-OcrKey $k $script:KeyFile
        $script:licKey = Read-OcrKey $script:KeyFile
        & $refresh
        & $say "Done. Saved to $($script:KeyFile)`r`nNEXT: press 'SAVE A BACKUP COPY' and keep it on a USB stick / password manager."
    } $true | Out-Null

    & $btn "LOAD BACKUP..." 220 262 190 {
        $dlg = New-Object System.Windows.Forms.OpenFileDialog
        $dlg.Filter = "OCR Audio key backup (*.json)|*.json"
        $dlg.Title = "Pick your OCR-Audio-license-keys-BACKUP.json"
        if ($dlg.ShowDialog() -ne "OK") { return }
        $k = Read-OcrKey $dlg.FileName
        if (-not $k) { [System.Windows.Forms.MessageBox]::Show("That isn't an OCR Audio key backup.", "Load backup") | Out-Null; return }
        Save-OcrKey $k $script:KeyFile
        $script:licKey = $k
        if (-not $tApp.Text.Trim() -and $k.activate_url) { $tApp.Text = ([string]$k.activate_url).Replace("/functions/activateLicense", "") }
        & $refresh
        & $say "Loaded key $(Get-KeyFingerprint $k) from $($dlg.FileName)"
    } | Out-Null

    & $btn "SAVE A BACKUP COPY..." 420 262 190 {
        if (-not $script:licKey) { & $say "Make or load a key first."; return }
        $dlg = New-Object System.Windows.Forms.SaveFileDialog
        $dlg.FileName = "OCR-Audio-license-keys-BACKUP.json"
        $dlg.Filter = "JSON (*.json)|*.json"
        if ($dlg.ShowDialog() -ne "OK") { return }
        Copy-Item $script:KeyFile $dlg.FileName -Force
        & $say "Backup saved to $($dlg.FileName). Keep it private - never upload it."
    } | Out-Null

    & $btn "COPY SECRET FOR BASE44" 620 262 200 {
        if (-not $script:licKey) { & $say "Make or load a key first."; return }
        [System.Windows.Forms.Clipboard]::SetText([string]$script:licKey.private_key_pkcs8)
        & $say ("Copied. In Base44: Dashboard -> Secrets -> add secret`r`n" +
                "   Name:  OCRA_PRIVATE_KEY`r`n   Value: paste (Ctrl+V)`r`n" +
                "Then clear your clipboard by copying something else.")
    } | Out-Null

    # ---- 3. apply + kit
    & $lbl "3.  SET IT UP" 20 312 $true | Out-Null

    & $btn "APPLY TO SCATTERED (plugin file)" 20 340 260 {
        & $collect
        if (-not $script:licKey) { & $say "Make or load a key first (step 2)."; return }
        if ($s.appUrl -notmatch '^https://[^/]+$') { & $say "Enter your Base44 app address first, like https://your-app.base44.app"; return }
        Write-PluginHeader $script:licKey $s
        & $say ("Wrote Source\ocr_licensing\LicenseServerConfig.h`r`n" +
                "   Activation: $(Get-ActivateUrl $s.appUrl)`r`n   Key:        $(Get-KeyFingerprint $script:licKey)`r`n" +
                "Now BUILD EVERYTHING - the plugin will show 'TRIAL - 30 DAYS LEFT' instead of DEVELOPER BUILD.")
    } $true | Out-Null

    & $btn "MAKE BASE44 KIT (.zip)" 290 340 260 {
        & $collect
        $kitName = "OCR-Audio-Base44-License-Kit"
        $kitDir = Join-Path $script:LicRoot "dist\$kitName"
        if (Test-Path $kitDir) { Remove-Item $kitDir -Recurse -Force }
        New-Item -ItemType Directory -Path $kitDir -Force | Out-Null
        Write-Text (Join-Path $kitDir "1 - PASTE INTO BASE44 AI CHAT.txt") (Get-FilledPrompt $s)
        Write-Text (Join-Path $kitDir "2 - ADD THE SECRET.txt") ("In Base44: Dashboard -> Secrets -> Add secret`r`n`r`n" +
            "   Name:   OCRA_PRIVATE_KEY`r`n   Value:  click COPY SECRET FOR BASE44 in the Scattered Builder (LICENSE SETUP), then paste.`r`n`r`n" +
            "The secret is NOT in this kit on purpose - this kit is safe to upload or share; the secret is not.`r`n")
        Write-Text (Join-Path $kitDir "3 - free-download-widget.html") (Get-FilledWidget $s)
        Write-Text (Join-Path $kitDir "base44\entities\ocr-license.jsonc") (Read-Text (Join-Path $script:LicRoot "website\base44\entities\ocr-license.jsonc"))
        foreach ($fn in @("getFreeLicense", "activateLicense")) {
            Write-Text (Join-Path $kitDir "base44\functions\$fn\entry.ts") (Get-FilledFunctionCode $fn $s)
        }
        Copy-Item (Join-Path $script:LicRoot "website\OCR-License-Keys.html") (Join-Path $kitDir "OCR-License-Keys.html")
        $readme = "OCR AUDIO - BASE44 LICENSE KIT`r`n" + ("=" * 30) + "`r`n`r`n" +
            "1. Open your Base44 app's AI chat and paste everything in '1 - PASTE INTO BASE44 AI CHAT.txt'.`r`n" +
            "   It creates the license table, the two backend functions and the FREE DOWNLOAD section.`r`n" +
            "   (Prefer doing it yourself? The code is in the base44 folder - entities + functions, ready for the Base44 CLI.)`r`n`r`n" +
            "2. Add the secret - see '2 - ADD THE SECRET.txt'.`r`n`r`n" +
            "3. Optional: instead of the AI-made section, drag an Embed/HTML block onto any page and paste`r`n" +
            "   '3 - free-download-widget.html' (already filled in with your addresses).`r`n`r`n" +
            "4. Back in the Scattered Builder > LICENSE SETUP press TEST BASE44, then FULL TEST.`r`n`r`n" +
            "Manage licenses in Base44 -> Data -> OcrLicense: clear machine_id to move a customer to a new computer,`r`n" +
            "set revoked = true to disable a key.`r`n`r`n" +
            "Activation address for your plugins: $(Get-ActivateUrl $s.appUrl)`r`n"
        Write-Text (Join-Path $kitDir "README.txt") $readme
        $zip = Join-Path $script:LicRoot "dist\$kitName.zip"
        if (Test-Path $zip) { Remove-Item $zip -Force }
        Compress-Archive -Path (Join-Path $kitDir "*") -DestinationPath $zip
        & $say "Kit ready: $zip`r`n(Folder version: $kitDir)"
        Start-Process explorer.exe "/select,`"$zip`""
    } | Out-Null

    & $btn "COPY BASE44 AI PROMPT" 560 340 260 {
        & $collect
        [System.Windows.Forms.Clipboard]::SetText((Get-FilledPrompt $s))
        & $say "Prompt copied (with both functions and your links). Paste it into your Base44 app's AI chat."
    } | Out-Null

    # ---- 4. test
    & $lbl "4.  TEST IT  (after Base44 is set up)" 20 392 $true | Out-Null

    & $btn "TEST BASE44" 20 420 260 {
        & $collect
        if ($s.appUrl -notmatch '^https://[^/]+$') { & $say "Enter your Base44 app address first."; return }
        $f.Cursor = [System.Windows.Forms.Cursors]::WaitCursor
        & $say "Testing $(Get-IssueUrl $s.appUrl) ..."
        $r = Invoke-Json (Get-IssueUrl $s.appUrl) @{ email = "not-an-email" }
        $j = ConvertFrom-JsonSafe $r.body
        if ($r.status -eq 400 -and $j -and $j.message -like "*valid email*") { & $say "   OK - getFreeLicense is live." }
        else { & $say "   PROBLEM - got HTTP $($r.status): $($r.body.Substring(0, [Math]::Min(200, $r.body.Length)))`r`n   -> Is the function created, published and allowed without login?" }

        & $say "Testing $(Get-ActivateUrl $s.appUrl) ..."
        $r = Invoke-Json (Get-ActivateUrl $s.appUrl) @{ license_key = "OCRA-TEST-TEST-TEST"; machine_id = "0123456789abcdef"; product = "builder-test" }
        $j = ConvertFrom-JsonSafe $r.body
        if ($j -and $j.error -eq "invalid_key")         { & $say "   OK - activateLicense is live and the secret OCRA_PRIVATE_KEY is set." }
        elseif ($j -and $j.error -eq "not_configured")  { & $say "   PROBLEM - the secret OCRA_PRIVATE_KEY is missing in Base44 (step 2 -> COPY SECRET FOR BASE44)." }
        elseif ($r.status -eq 0)                        { & $say "   PROBLEM - can't reach it: $($r.body)" }
        else { & $say "   PROBLEM - got HTTP $($r.status): $($r.body.Substring(0, [Math]::Min(200, $r.body.Length)))`r`n   -> Is the function created, published and allowed without login?" }
        $f.Cursor = [System.Windows.Forms.Cursors]::Default
    } $true | Out-Null

    & $btn "FULL TEST (makes a test license)" 290 420 260 {
        & $collect
        if (-not $script:licKey) { & $say "Make or load a key first."; return }
        if ($s.appUrl -notmatch '^https://[^/]+$') { & $say "Enter your Base44 app address first."; return }
        $f.Cursor = [System.Windows.Forms.Cursors]::WaitCursor
        & $say "Full test: getting a license for builder-test@ocraudio.invalid ..."
        $r = Invoke-Json (Get-IssueUrl $s.appUrl) @{ email = "builder-test@ocraudio.invalid"; name = "Builder Test" }
        $j = ConvertFrom-JsonSafe $r.body
        if (-not ($j -and $j.ok)) { & $say "   FAILED at getFreeLicense: HTTP $($r.status) $($r.body)"; $f.Cursor = [System.Windows.Forms.Cursors]::Default; return }
        & $say "   got $($j.license_key)"
        $r = Invoke-Json (Get-ActivateUrl $s.appUrl) @{ license_key = $j.license_key; machine_id = "0cb0cb0cb0cb0cb0ffff000000000001"; machine_name = "Builder test"; product = "builder-test" }
        $a = ConvertFrom-JsonSafe $r.body
        if (-not ($a -and $a.ok)) { & $say "   FAILED at activateLicense: HTTP $($r.status) $($r.body)"; $f.Cursor = [System.Windows.Forms.Cursors]::Default; return }
        if (Test-TokenSignature ([string]$a.token) $script:licKey) {
            & $say ("   PASSED - Base44 signs licenses with YOUR key ($(Get-KeyFingerprint $script:licKey)). Plugins built with`r`n" +
                    "   'APPLY TO SCATTERED' will accept them. (You can delete the builder-test row in Data -> OcrLicense.)")
        } else {
            & $say ("   FAILED - Base44 is signing with a DIFFERENT key than this builder has.`r`n" +
                    "   Press COPY SECRET FOR BASE44 and replace the OCRA_PRIVATE_KEY secret in Base44, then test again.")
        }
        $f.Cursor = [System.Windows.Forms.Cursors]::Default
    } | Out-Null

    & $btn "OPEN BASE44 DASHBOARD" 560 420 260 {
        & $collect
        Start-Process "https://app.base44.com"
    } | Out-Null

    & $lbl "Order: 1 fill in -> 2 MAKE MY KEY + SAVE A BACKUP COPY -> 3 MAKE BASE44 KIT / COPY PROMPT, paste into Base44, add the secret -> APPLY TO SCATTERED -> 4 TEST -> BUILD EVERYTHING" 20 470 $false 800 | Out-Null

    $hs = Get-HeaderState
    & $refresh
    & $say "Settings file: $($script:LicSettings)"
    if ($hs -match '^[0-9a-fA-F]+$') {
        $match = $(if ($script:licKey -and $hs.ToLower() -eq ([string]$script:licKey.modulus_hex).ToLower()) { "matches your key" } else { "does NOT match the key loaded here - press APPLY TO SCATTERED" })
        & $say "Plugin file: licensing ON ($match)."
    } else {
        & $say "Plugin file: licensing OFF (developer build) - finish the steps and press APPLY TO SCATTERED."
    }

    $f.Add_FormClosing({ & $collect })
    [void]$f.ShowDialog()
}
