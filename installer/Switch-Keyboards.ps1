[CmdletBinding()]
param(
    [ValidateSet('FreeMagic','MagicUtilities','DisableFreeMagic','DisableMagicUtilities','Off','Status')]
    [string]$Action,
    [string]$BundleDirectory,
    [switch]$Lab,
    [switch]$Worker,
    [string]$OriginSid
)

$ErrorActionPreference = 'Stop'
$native = Join-Path $env:SystemRoot 'System32'
$windowsPowerShell = Join-Path $native 'WindowsPowerShell\v1.0\powershell.exe'
$stateDirectory = Join-Path $native 'FreeMagicA1843Switch'
$pendingPath = Join-Path $stateDirectory 'pending.json'
$caller = [Security.Principal.WindowsIdentity]::GetCurrent()
$sid = $caller.User.Value
$drivers = 'HKLM:\SYSTEM\CurrentControlSet\Services'
$vendorService = 'MagicUtilitiesService'
$vendorDirectory = Join-Path $env:ProgramFiles 'MagicUtilities'
$apps = @{
    FreeMagic = @{ Driver = 'FreeMagicFilter'; Inf = 'FreeMagicFilter.inf'; Provider = 'Free Magic';
        Exe = Join-Path $env:ProgramFiles 'Free Magic A1843\FreeMagic.exe'; Entry = 'Free Magic'; Argument = ' --startup' }
    MagicUtilities = @{ Driver = 'MagicKeyboard'; Inf = 'MagicKeyboard.inf'; Provider = 'Magic Utilities Pty Ltd';
        Exe = Join-Path $vendorDirectory 'MagicKeyboardUtilities.exe'; Entry = 'Magic Keyboard Utilities'; Argument = '' }
}
if (!$BundleDirectory) {
    $BundleDirectory = $PSScriptRoot
    $adjacent = Join-Path $PSScriptRoot 'payload'
    if (Test-Path -LiteralPath (Join-Path $adjacent 'Setup.ps1') -PathType Leaf) { $BundleDirectory = $adjacent }
}

function Get-Plan([string]$Mode) {
    switch ($Mode) {
        'FreeMagic' { @{ Off = @('MagicUtilities'); On = 'FreeMagic' } }
        'MagicUtilities' { @{ Off = @('FreeMagic'); On = 'MagicUtilities' } }
        'DisableFreeMagic' { @{ Off = @('FreeMagic'); On = '' } }
        'DisableMagicUtilities' { @{ Off = @('MagicUtilities'); On = '' } }
        'Off' { @{ Off = @('FreeMagic','MagicUtilities'); On = '' } }
        default { throw "Unsupported switch action: $Mode" }
    }
}

function Get-BootMarker {
    'boot-' + (Get-CimInstance Win32_OperatingSystem).LastBootUpTime.ToUniversalTime().Ticks
}

function Get-PendingSwitch {
    if (Test-Path -LiteralPath $pendingPath -PathType Leaf) {
        Get-Content -LiteralPath $pendingPath -Raw | ConvertFrom-Json
    }
}

function Save-PendingSwitch {
    $temporary = Join-Path $stateDirectory 'pending.new'
    @{ Action = $Action; Boot = Get-BootMarker; Bundle = $BundleDirectory; Lab = [bool]$Lab } |
        ConvertTo-Json | Set-Content -LiteralPath $temporary
    if (Test-Path -LiteralPath $pendingPath) {
        $previous = Join-Path $stateDirectory 'pending.previous'
        [IO.File]::Replace($temporary, $pendingPath, $previous)
        Remove-Item -LiteralPath $previous
    }
    else { [IO.File]::Move($temporary, $pendingPath) }
}

function Get-KeyboardNodes {
    Get-PnpDevice -PresentOnly | Where-Object {
        $_.InstanceId -like 'USB\VID_05AC&PID_026C&MI_01\*' -or
        $_.InstanceId -like 'BTHENUM\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\*'
    }
}

function Get-DriverSetting([string]$Kind) {
    Get-ItemProperty -LiteralPath (Join-Path $drivers $apps[$Kind].Driver) -ErrorAction SilentlyContinue
}

function Get-DriverService([string]$Kind) {
    Get-Service -Name $apps[$Kind].Driver -ErrorAction SilentlyContinue
}

function Test-KeyboardFilter([string]$Kind) {
    $name = $apps[$Kind].Driver
    $setting = Get-DriverSetting $Kind
    if ($setting.Start -eq 4 -or $setting.DeleteFlag -eq 1) { return $false }
    $attached = @(Get-KeyboardNodes)
    if (!$attached.Count) { return [bool](Get-Packages $Kind) }
    if ((Get-DriverService $Kind).Status -ne 'Running') { return $false }
    foreach ($node in $attached) {
        $stack = (Get-PnpDeviceProperty -InstanceId $node.InstanceId -KeyName DEVPKEY_Device_Stack).Data
        if ($node.Status -ne 'OK' -or !($stack -match "(?:^|\\)$name$")) { return $false }
    }
    return $true
}

function Get-Packages([string]$Kind) {
    $app = $apps[$Kind]
    Get-WindowsDriver -Online | Where-Object {
        $_.Driver -match '^oem\d+\.inf$' -and $_.ProviderName -eq $app.Provider -and
        [IO.Path]::GetFileName($_.OriginalFileName) -eq $app.Inf
    }
}

function Invoke-Pnp([string[]]$Arguments, [switch]$AllowAlreadyStaged) {
    & (Join-Path $native 'pnputil.exe') @Arguments | Out-Host
    switch ($LASTEXITCODE) {
        0 { }
        3010 { $script:restartNeeded = $true }
        259 { if (!$AllowAlreadyStaged) { throw "PnPUtil returned 259 for $Arguments" } }
        default { throw "PnPUtil returned $LASTEXITCODE for $Arguments" }
    }
}

function Invoke-Sc([string[]]$Arguments) {
    & (Join-Path $native 'sc.exe') @Arguments | Out-Host
    if ($LASTEXITCODE) { throw "Service control returned $LASTEXITCODE for $Arguments" }
}

function Backup-Packages([string]$Kind, [object[]]$Packages) {
    foreach ($package in $Packages) {
        $hash = (Get-FileHash -LiteralPath $package.OriginalFileName).Hash
        $folder = Join-Path $stateDirectory "$Kind\$hash"
        if (!(Test-Path -LiteralPath $folder)) { New-Item -ItemType Directory -Path $folder | Out-Null }
        $copy = @(Get-ChildItem -LiteralPath $folder -Recurse -File -Filter $apps[$Kind].Inf)
        if (!$copy.Count) {
            Invoke-Pnp @('/export-driver', $package.Driver, $folder)
            $copy = @(Get-ChildItem -LiteralPath $folder -Recurse -File -Filter $apps[$Kind].Inf)
        }
        if ($copy.Count -ne 1 -or (Get-FileHash -LiteralPath $copy[0].FullName).Hash -ne $hash) {
            throw "Could not verify the $Kind rollback package."
        }
        $source = Split-Path -Parent $package.OriginalFileName
        $catalogs = @(Get-ChildItem -LiteralPath $source -File -Filter '*.cat')
        foreach ($catalog in $catalogs) {
            $saved = Join-Path $copy[0].DirectoryName $catalog.Name
            if (!(Test-Path -LiteralPath $saved -PathType Leaf) -or
                (Get-FileHash -LiteralPath $saved).Hash -ne (Get-FileHash -LiteralPath $catalog.FullName).Hash) {
                throw "Could not verify the $Kind rollback catalog."
            }
        }
        if (!$catalogs.Count) { throw "No rollback catalog was found for $Kind." }
    }
}

function Find-CachedInf([string]$Kind) {
    $folder = Join-Path $stateDirectory $Kind
    if (Test-Path -LiteralPath $folder) {
        Get-ChildItem -LiteralPath $folder -Recurse -File -Filter $apps[$Kind].Inf |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
    }
}

function Test-StartupCommand([string]$Kind, [string]$Command) {
    $file = [IO.Path]::GetFileName($apps[$Kind].Exe)
    $Command -match ('(?i)(?:^|[\\/" ])' + [regex]::Escape($file) + '(?:"|\s|$)')
}

function Set-Autostart([string]$Kind, [bool]$Enable) {
    $app = $apps[$Kind]
    $currentRun = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
    $roots = @('HKLM:\Software','HKLM:\Software\WOW6432Node','HKCU:\Software')
    foreach ($hive in Get-ChildItem 'Registry::HKEY_USERS') {
        if ($hive.PSChildName -match '^S-1-\d+(?:-\d+)+$' -and $hive.PSChildName -ne $sid) {
            $roots += "Registry::HKEY_USERS\$($hive.PSChildName)\Software"
        }
    }
    foreach ($root in $roots) {
        foreach ($leaf in 'Run','RunOnce') {
            $path = Join-Path $root "Microsoft\Windows\CurrentVersion\$leaf"
            $values = Get-ItemProperty -LiteralPath $path -ErrorAction SilentlyContinue
            foreach ($value in $values.PSObject.Properties) {
                if ($value.Name -notmatch '^PS(Path|ParentPath|ChildName|Drive|Provider)$' -and
                    (Test-StartupCommand $Kind ([string]$value.Value))) {
                    Remove-ItemProperty -LiteralPath $path -Name $value.Name
                }
            }
        }
    }
    $shell = New-Object -ComObject WScript.Shell
    foreach ($location in 'Startup','CommonStartup') {
        $folder = [Environment]::GetFolderPath($location)
        if (!$folder -or !(Test-Path -LiteralPath $folder)) { continue }
        foreach ($link in Get-ChildItem -LiteralPath $folder -File -Filter '*.lnk') {
            $target = $shell.CreateShortcut($link.FullName).TargetPath
            if (!(Test-StartupCommand $Kind $target)) { continue }
            $saved = Join-Path $stateDirectory "$Kind-$sid-$location"
            if (!(Test-Path -LiteralPath $saved)) { New-Item -ItemType Directory -Path $saved | Out-Null }
            Copy-Item -LiteralPath $link.FullName -Destination (Join-Path $saved $link.Name)
            Remove-Item -LiteralPath $link.FullName
        }
    }
    $taskBackup = Join-Path $stateDirectory "$Kind-tasks.json"
    $savedTasks = @()
    if (Test-Path -LiteralPath $taskBackup) { $savedTasks = @(Get-Content -LiteralPath $taskBackup -Raw | ConvertFrom-Json) }
    $matching = @(Get-ScheduledTask | Where-Object { $_.Actions | Where-Object { Test-StartupCommand $Kind $_.Execute } })
    if (!$Enable) {
        $active = @($matching | Where-Object State -ne 'Disabled')
        if ($active.Count) {
            @($savedTasks; $active | Select-Object TaskName,TaskPath) | Sort-Object TaskPath,TaskName -Unique |
                ConvertTo-Json | Set-Content -LiteralPath $taskBackup
            foreach ($task in $active) { Disable-ScheduledTask -TaskName $task.TaskName -TaskPath $task.TaskPath | Out-Null }
        }
    } else {
        foreach ($task in $matching | Where-Object State -eq 'Disabled') {
            if ($savedTasks | Where-Object { $_.TaskName -eq $task.TaskName -and $_.TaskPath -eq $task.TaskPath }) {
                Enable-ScheduledTask -TaskName $task.TaskName -TaskPath $task.TaskPath | Out-Null
            }
        }
        if (Test-Path -LiteralPath $taskBackup) { Remove-Item -LiteralPath $taskBackup }
    }
    if ($Enable) {
        $restored = $false
        foreach ($location in 'Startup','CommonStartup') {
            $saved = Join-Path $stateDirectory "$Kind-$sid-$location"
            if (!(Test-Path -LiteralPath $saved)) { continue }
            $folder = [Environment]::GetFolderPath($location)
            if (!$folder -or !(Test-Path -LiteralPath $folder)) { continue }
            foreach ($link in Get-ChildItem -LiteralPath $saved -File -Filter '*.lnk') {
                $destination = Join-Path $folder $link.Name
                if (Test-Path -LiteralPath $destination) { continue }
                Copy-Item -LiteralPath $link.FullName -Destination $destination
                foreach ($root in 'HKCU:','HKLM:') {
                    $approved = "$root\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\StartupFolder"
                    if ((Get-ItemProperty -LiteralPath $approved -ErrorAction SilentlyContinue).PSObject.Properties[$link.Name]) {
                        Remove-ItemProperty -LiteralPath $approved -Name $link.Name
                    }
                }
                $restored = $true
            }
        }
        if ($restored) { return }
        if (!(Test-Path -LiteralPath $currentRun)) { New-Item -Path $currentRun | Out-Null }
        $approved = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run'
        if ((Get-ItemProperty -LiteralPath $approved -ErrorAction SilentlyContinue).PSObject.Properties[$app.Entry]) {
            Remove-ItemProperty -LiteralPath $approved -Name $app.Entry
        }
        New-ItemProperty -LiteralPath $currentRun -Name $app.Entry -PropertyType String `
            -Value ('"' + $app.Exe + '"' + $app.Argument) -Force | Out-Null
    }
}

function Disable-Program([string]$Kind, [object[]]$Packages) {
    $app = $apps[$Kind]
    Set-Autostart $Kind $false
    if ($Kind -eq 'MagicUtilities' -and (Get-Service -Name $vendorService -ErrorAction SilentlyContinue)) {
        Set-Service -Name $vendorService -StartupType Disabled
        Stop-Service -Name $vendorService
    }
    $known = @($app.Exe)
    if ($Kind -eq 'FreeMagic') { $known += Join-Path $BundleDirectory 'FreeMagic.exe' }
    $hashes = @($known | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } |
        ForEach-Object { (Get-FileHash -LiteralPath $_).Hash })
    $processes = Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($app.Exe)) -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and ($_.Path -in $known -or
            (Test-Path -LiteralPath $_.Path -PathType Leaf) -and (Get-FileHash -LiteralPath $_.Path).Hash -in $hashes) }
    foreach ($process in $processes) {
        if (!$process.HasExited) { Stop-Process -InputObject $process }
        if (!$process.WaitForExit(5000)) { throw "$Kind still has a running process." }
    }
    $setting = Get-DriverSetting $Kind
    if ($setting -and $setting.Start -ne 4 -and $setting.DeleteFlag -ne 1) {
        Invoke-Sc @('config', $app.Driver, 'start=', 'disabled')
    }
    foreach ($package in $Packages) { Invoke-Pnp @('/delete-driver', $package.Driver, '/uninstall') }
    if ($Packages.Count) { Invoke-Pnp @('/scan-devices') }
    if ((Get-DriverSetting $Kind).DeleteFlag -eq 1) { $script:restartNeeded = $true }
    if (!$restartNeeded -and (Get-DriverService $Kind).Status -eq 'Running') {
        throw "Windows still reports $($app.Driver) running. Check SetupAPI and the device stack."
    }
    if (!$restartNeeded) {
        if ($Packages.Count -and @(Get-Packages $Kind).Count) { throw "$($app.Inf) is still staged." }
        foreach ($node in Get-KeyboardNodes) {
            $stack = (Get-PnpDeviceProperty -InstanceId $node.InstanceId -KeyName DEVPKEY_Device_Stack).Data
            if ($stack -match "(?:^|\\)$($app.Driver)$") { throw "$($app.Driver) is still attached to A1843." }
        }
    }
}

function Get-BundleSetup {
    $setup = Join-Path $BundleDirectory 'Setup.ps1'
    foreach ($name in 'Setup.ps1','FreeMagic.exe','Version.txt','Driver\FreeMagicFilter.inf','Driver\FreeMagicFilter.sys','Driver\FreeMagicFilter.cat') {
        if (!(Test-Path -LiteralPath (Join-Path $BundleDirectory $name) -PathType Leaf)) {
            throw "A Free Magic install bundle is required. Put it beside the switcher or specify -BundleDirectory. Missing: $name."
        }
    }
    $signature = Get-AuthenticodeSignature -LiteralPath (Join-Path $BundleDirectory 'Driver\FreeMagicFilter.cat')
    $signer = $signature.SignerCertificate
    if ($Lab) {
        $certificatePath = Join-Path $BundleDirectory 'Driver\FreeMagic-Test.cer'
        $certificate = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certificatePath)
        if (!$signer -or $signer.Thumbprint -ne $certificate.Thumbprint) { throw 'The lab bundle and certificate do not match.' }
        Add-Type -AssemblyName System.Security
        $cms = [Security.Cryptography.Pkcs.SignedCms]::new()
        $cms.Decode([IO.File]::ReadAllBytes((Join-Path $BundleDirectory 'Driver\FreeMagicFilter.cat')))
        $cms.CheckSignature($true)
        Assert-TestSigning
    } elseif ($signature.Status -ne 'Valid' -or $signer.Subject -notmatch '(?:^|,\s*)CN=Microsoft Windows Hardware Compatibility Publisher(?:,|$)') {
        throw 'Use a Microsoft-signed package or explicitly accept the local lab certificate with -Lab.'
    }
    $setup
}

function Assert-TestSigning {
    $options = (Get-ItemProperty -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Control').SystemStartOptions
    if ($options -notmatch '(?i)\bTESTSIGNING\b') { throw 'Start Windows in test-signing mode before using this lab bundle.' }
}

function Find-LabCertificate([string]$Inf) {
    $catalog = Join-Path (Split-Path -Parent $Inf) 'FreeMagicFilter.cat'
    $signature = Get-AuthenticodeSignature -LiteralPath $catalog
    if ($signature.Status -eq 'Valid') { return }
    $thumb = $signature.SignerCertificate.Thumbprint
    if ($thumb -notmatch '^[0-9A-Fa-f]{40}$') { throw 'The saved Free Magic catalog has no verifiable signer.' }
    $saved = Join-Path $stateDirectory "publisher-$thumb.cer"
    if (!(Test-Path -LiteralPath $saved -PathType Leaf)) { throw 'The saved Free Magic catalog is untrusted. Supply a matching install bundle.' }
    Assert-TestSigning
    $saved
}

function Set-LabTrust([string]$CertificatePath) {
    $certificate = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certificatePath)
    $saved = Join-Path $stateDirectory "publisher-$($certificate.Thumbprint).cer"
    if (!(Test-Path -LiteralPath $saved)) { [IO.File]::WriteAllBytes($saved, $certificate.RawData) }
    foreach ($store in 'Root','TrustedPublisher') {
        $thumb = $certificate.Thumbprint
        if (Test-Path "Cert:\LocalMachine\$store\$thumb") { continue }
        $ownership = Join-Path $stateDirectory "lab-$store-$thumb.txt"
        Set-Content -LiteralPath $ownership -Value $thumb
        & (Join-Path $native 'certutil.exe') -f -addstore $store $certificatePath | Out-Host
        if ($LASTEXITCODE) { throw "Could not trust the lab certificate in $store." }
    }
}

function Remove-LabTrust {
    foreach ($ownership in Get-ChildItem -LiteralPath $stateDirectory -File -Filter 'lab-*.txt') {
        if ($ownership.Name -notmatch '^lab-(Root|TrustedPublisher)-([0-9A-Fa-f]{40})\.txt$') { continue }
        $store, $thumb = $Matches[1], $Matches[2]
        if (Test-Path "Cert:\LocalMachine\$store\$thumb") {
            & (Join-Path $native 'certutil.exe') -delstore $store $thumb | Out-Host
            if ($LASTEXITCODE) { throw "Could not remove the lab certificate from $store." }
        }
        Remove-Item -LiteralPath $ownership.FullName
    }
}

function Enable-Program([string]$Kind, [string]$Inf, [string]$Setup, [string]$CertificatePath) {
    if ($CertificatePath) { Set-LabTrust $CertificatePath }
    if ($Setup) {
        $setupArguments = @('-NoProfile','-ExecutionPolicy','Bypass','-File',$Setup)
        if ($CertificatePath) { $setupArguments += '-Lab' }
        & $windowsPowerShell @setupArguments | Out-Host
        if ($LASTEXITCODE -eq 3010) { $script:restartNeeded = $true }
        elseif ($LASTEXITCODE) { throw "Free Magic setup returned $LASTEXITCODE." }
    } elseif (!(Test-KeyboardFilter $Kind)) {
        if ((Get-DriverSetting $Kind).Start -eq 4) { Invoke-Sc @('config', $apps[$Kind].Driver, 'start=', 'demand') }
        Invoke-Pnp @('/add-driver', $Inf, '/install') -AllowAlreadyStaged
        Invoke-Pnp @('/scan-devices')
        $hash = (Get-FileHash -LiteralPath $Inf).Hash
        if (!(Get-Packages $Kind | Where-Object { (Get-FileHash -LiteralPath $_.OriginalFileName).Hash -eq $hash })) {
            throw "The chosen $Kind package was not staged."
        }
    }
    if (!$restartNeeded -and !(Test-KeyboardFilter $Kind)) { throw "The $Kind driver did not attach to the connected A1843." }
    if (!$restartNeeded) {
        if ($Kind -eq 'MagicUtilities') {
            Set-Service -Name $vendorService -StartupType Automatic
            Start-Service -Name $vendorService
        }
        Set-Autostart $Kind $true
    }
}

function Invoke-SwitchAction([string]$Mode) {
    $plan = Get-Plan $Mode
    $inf = $null
    $setup = $null
    $certificate = $null
    if ($plan.On) {
        $kind = $plan.On
        if ($kind -eq 'MagicUtilities' -and (!(Test-Path -LiteralPath $apps[$kind].Exe) -or
            !(Get-Service -Name $vendorService -ErrorAction SilentlyContinue))) { throw 'Install Magic Keyboard Utilities first.' }
        $inf = Get-Packages $kind | Select-Object -First 1 -ExpandProperty OriginalFileName
        if (!$inf) { $inf = Find-CachedInf $kind }
        if ($kind -eq 'FreeMagic') {
            if (!(Test-Path -LiteralPath $apps[$kind].Exe) -or !$inf) {
                $setup = Get-BundleSetup
                if ($Lab) { $certificate = Join-Path $BundleDirectory 'Driver\FreeMagic-Test.cer' }
            } else { $certificate = Find-LabCertificate $inf }
        } elseif (!$inf) { throw "No saved $kind package is available." }
        if ((Get-DriverSetting $kind).DeleteFlag -eq 1) { $script:restartNeeded = $true; return }
    }
    $outgoing = @{}
    foreach ($kind in $plan.Off) {
        $outgoing[$kind] = @(Get-Packages $kind)
        Backup-Packages $kind $outgoing[$kind]
    }
    $script:changesStarted = $true
    foreach ($kind in $plan.Off) { Disable-Program $kind $outgoing[$kind] }
    if ($restartNeeded) { return }
    if ($plan.Off -contains 'FreeMagic') { Remove-LabTrust }
    if ($setup -and (Get-DriverSetting MagicUtilities)) {
        Invoke-Sc @('delete', $apps.MagicUtilities.Driver)
        if (Get-DriverSetting MagicUtilities) { $script:restartNeeded = $true; return }
    }
    if ($plan.On) { Enable-Program $plan.On $inf $setup $certificate }
}

function Show-Status {
    $startup = @()
    foreach ($path in 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run',
        'HKLM:\Software\Microsoft\Windows\CurrentVersion\Run') {
        $startup += @( (Get-ItemProperty -LiteralPath $path -ErrorAction SilentlyContinue).PSObject.Properties |
            Where-Object Name -notmatch '^PS(Path|ParentPath|ChildName|Drive|Provider)$' | ForEach-Object Value )
    }
    $shell = New-Object -ComObject WScript.Shell
    foreach ($location in 'Startup','CommonStartup') {
        $folder = [Environment]::GetFolderPath($location)
        if (!$folder -or !(Test-Path -LiteralPath $folder)) { continue }
        $startup += @(Get-ChildItem -LiteralPath $folder -File -Filter '*.lnk' |
            ForEach-Object { $shell.CreateShortcut($_.FullName).TargetPath })
    }
    foreach ($kind in 'FreeMagic','MagicUtilities') {
        $setting = Get-DriverSetting $kind
        $process = Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($apps[$kind].Exe)) -ErrorAction SilentlyContinue
        $state = if (!$setting) { 'absent' } elseif ($setting.DeleteFlag -eq 1) { 'pending removal' }
                 elseif ($setting.Start -eq 4) { 'disabled' } else { (Get-DriverService $kind).Status }
        $signIn = if ($startup | Where-Object { Test-StartupCommand $kind ([string]$_) }) { 'registered' } else { 'none' }
        '{0,-15} app: {1,-7} sign-in: {2,-10} driver: {3}' -f $kind, $(if ($process) {'running'} else {'stopped'}), $signIn, $state
    }
    $pending = Get-PendingSwitch
    if ($pending) { "Pending action: $($pending.Action)" }
}

if ($Action -eq 'Status') { Show-Status; exit 0 }

if (!$Worker) {
    Show-Status
    $pending = Get-PendingSwitch
    if (!$Action) {
        $choices = [ordered]@{
            '1' = 'FreeMagic'; '2' = 'MagicUtilities'; '3' = 'DisableFreeMagic'; '4' = 'DisableMagicUtilities'; '5' = 'Off'
        }
        Write-Host "`n1  Enable Free Magic`n2  Enable Magic Utilities`n3  Disable Free Magic`n4  Disable Magic Utilities`n5  Disable both`n0  Exit"
        if ($pending) { Write-Host 'Press Enter to continue the pending action.' }
        do { $selected = Read-Host 'Action' } until ($choices.Contains($selected) -or $selected -eq '0' -or (!$selected -and $pending))
        if ($selected -eq '0') { exit 0 }
        $Action = if ($selected) { $choices[$selected] } else { $pending.Action }
    }
    if ($pending -and $pending.Action -eq $Action) {
        if ($pending.Bundle) { $BundleDirectory = $pending.Bundle }
        if ($pending.Lab) { $Lab = $true }
    }
    if ($Action -eq 'FreeMagic' -and !$Lab -and !(Test-Path -LiteralPath $apps.FreeMagic.Exe) -and
        (Test-Path -LiteralPath (Join-Path $BundleDirectory 'Driver\FreeMagic-Test.cer'))) {
        if ((Read-Host 'Trust the local lab certificate while Free Magic is enabled? [y/N]') -notmatch '^(y|yes)$') { exit 0 }
        $Lab = $true
    }
    $BundleDirectory = (Resolve-Path -LiteralPath $BundleDirectory).Path
    if ($BundleDirectory.EndsWith('\')) { $BundleDirectory = Join-Path $BundleDirectory '.' }
    $parameters = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Worker -OriginSid {1} -Action {2} -BundleDirectory "{3}"' -f
        $PSCommandPath, $sid, $Action, $BundleDirectory
    if ($Lab) { $parameters += ' -Lab' }
    try {
        $result = Start-Process -FilePath $windowsPowerShell -ArgumentList $parameters -Verb RunAs -WindowStyle Hidden -Wait -PassThru
    } catch [ComponentModel.Win32Exception] {
        if ($_.Exception.NativeErrorCode -eq 1223) { Write-Host 'Cancelled at UAC.'; exit 1223 }
        throw
    }
    if ($result.ExitCode -eq 3010) {
        Write-Host 'Windows requires a restart. Open this switcher again after signing in to continue.'
        if ((Read-Host 'Save your work, then restart now? [y/N]') -match '^(y|yes)$') {
            & (Join-Path $native 'shutdown.exe') /r /t 0
            if ($LASTEXITCODE) { exit $LASTEXITCODE }
        }
        exit 3010
    }
    if ($result.ExitCode) { Write-Host "Switch stopped. See $stateDirectory\switch.log"; exit $result.ExitCode }
    $plan = Get-Plan $Action
    if ($plan.On) {
        $app = $apps[$plan.On]
        if ($plan.On -eq 'FreeMagic') { Start-Process -FilePath $app.Exe -ArgumentList '--open' }
        else { Start-Process -FilePath $app.Exe -WindowStyle Minimized }
    }
    Show-Status
    exit 0
}

if ($OriginSid -ne $sid -or !([Security.Principal.WindowsPrincipal]::new($caller)).IsInRole('Administrator')) {
    throw 'Use the same Windows account for the switch and its UAC prompt.'
}
if (![Environment]::Is64BitProcess -or [Environment]::OSVersion.Version.Build -lt 22000) { throw '64-bit Windows 11 is required.' }
if (!(Test-Path -LiteralPath $stateDirectory)) { New-Item -ItemType Directory -Path $stateDirectory | Out-Null }
if ((Get-Item -LiteralPath $stateDirectory).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Unexpected switch data directory.' }
$mutex = [Threading.Mutex]::new($false, 'Global\FreeMagicA1843Switch')
$locked = $false
try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (!$locked) { throw 'Another keyboard switch is already running.' }
    Start-Transcript -LiteralPath (Join-Path $stateDirectory 'switch.log') -Append | Out-Null
    try {
        $pending = Get-PendingSwitch
        if ($pending -and $pending.Boot -eq (Get-BootMarker)) { exit 3010 }
        $restartNeeded = $false
        $changesStarted = $false
        $active = @('FreeMagic','MagicUtilities' | Where-Object { Test-KeyboardFilter $_ })
        try { Invoke-SwitchAction $Action }
        catch {
            $failure = $_
            Write-Warning $failure.Exception.Message
            if ($changesStarted -and $active.Count -eq 1 -and $active[0] -ne $Action) {
                $Action = $active[0]
                if ($restartNeeded) { Save-PendingSwitch; exit 3010 }
                try {
                    Invoke-SwitchAction $Action
                    if ($restartNeeded) { Save-PendingSwitch; exit 3010 }
                    if (Test-Path -LiteralPath $pendingPath) { Remove-Item -LiteralPath $pendingPath }
                    Write-Host "Restored $Action."
                } catch { throw "Switch failed: $failure. Recovery failed: $_. Driver backups are in $stateDirectory." }
            }
            throw $failure
        }
        if ($restartNeeded) { Save-PendingSwitch; exit 3010 }
        if (Test-Path -LiteralPath $pendingPath) { Remove-Item -LiteralPath $pendingPath }
        Show-Status
    } catch {
        Write-Host $_.Exception.Message
        throw
    } finally { Stop-Transcript | Out-Null }
} finally {
    if ($locked) { $mutex.ReleaseMutex() }
    $mutex.Dispose()
}
