[CmdletBinding()]
param(
    [ValidateSet('FreeMagic','FreeMagicWithoutDriver','MagicUtilities','DisableFreeMagic','DisableMagicUtilities','Off','Status')]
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
$userProfile = if ($Worker -and $OriginSid -match '^S-1-\d+(?:-\d+)+$') {
    $profileRegistry = "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList\$OriginSid"
    (Get-ItemProperty -LiteralPath $profileRegistry -ErrorAction SilentlyContinue).ProfileImagePath
} else { $env:USERPROFILE }
$userApp = if ($userProfile) { Join-Path $userProfile 'AppData\Local\Programs\Free Magic\FreeMagic.exe' }
if (!$BundleDirectory) {
    $BundleDirectory = $PSScriptRoot
}

$keyboardNodes = $null
$driverStore = $null
$labPublisher = 'EF241F6BB9CE26BC3E34973ED183D2078C372C30699569085293A06C45C4F5F1'

function Get-Plan([string]$Mode) {
    switch ($Mode) {
        'FreeMagic' { @{ Off = @('MagicUtilities'); On = 'FreeMagic' } }
        'FreeMagicWithoutDriver' { @{ Off = @('FreeMagic','MagicUtilities'); On = '' } }
        'MagicUtilities' { @{ Off = @('FreeMagic'); On = 'MagicUtilities' } }
        'DisableFreeMagic' { @{ Off = @('FreeMagic'); On = '' } }
        'DisableMagicUtilities' { @{ Off = @('MagicUtilities'); On = '' } }
        'Off' { @{ Off = @('FreeMagic','MagicUtilities'); On = '' } }
        default { throw "Unsupported switch action: $Mode" }
    }
}

function Test-UacCancellation([Exception]$Exception) {
    for (; $Exception; $Exception = $Exception.InnerException) {
        if ($Exception -is [ComponentModel.Win32Exception] -and $Exception.NativeErrorCode -eq 1223) { return $true }
    }
    return $false
}

function Get-BootMarker {
    'boot-' + (Get-CimInstance Win32_OperatingSystem).LastBootUpTime.ToUniversalTime().Ticks
}

function Get-PendingSwitch {
    if (Test-Path -LiteralPath $pendingPath -PathType Leaf) {
        Get-Content -LiteralPath $pendingPath -Raw | ConvertFrom-Json
    }
}

function Save-PendingSwitch([string]$Mode = $Action) {
    $temporary = Join-Path $stateDirectory 'pending.new'
    @{ Action = $Mode; Boot = Get-BootMarker; Bundle = $BundleDirectory; Lab = [bool]$Lab } |
        ConvertTo-Json | Set-Content -LiteralPath $temporary
    if (Test-Path -LiteralPath $pendingPath) {
        $previous = Join-Path $stateDirectory 'pending.previous'
        [IO.File]::Replace($temporary, $pendingPath, $previous)
        Remove-Item -LiteralPath $previous
    }
    else { [IO.File]::Move($temporary, $pendingPath) }
}

function Get-KeyboardNodes {
    if ($null -eq $script:keyboardNodes) {
        $watch = [Diagnostics.Stopwatch]::StartNew()
        $script:keyboardNodes = @(Get-PnpDevice -PresentOnly | Where-Object {
            $_.InstanceId -like 'USB\VID_05AC&PID_026C&MI_01\*' -or
            $_.InstanceId -like 'BTHENUM\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\*'
        })
        Write-Verbose "PnP device snapshot: $($watch.ElapsedMilliseconds) ms."
    }
    $script:keyboardNodes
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
    if ($null -eq $script:driverStore) {
        $watch = [Diagnostics.Stopwatch]::StartNew()
        $script:driverStore = @(Get-WindowsDriver -Online)
        Write-Verbose "Driver Store snapshot: $($watch.ElapsedMilliseconds) ms."
    }
    $script:driverStore | Where-Object {
        $_.Driver -match '^oem\d+\.inf$' -and $_.ProviderName -eq $app.Provider -and
        [IO.Path]::GetFileName($_.OriginalFileName) -eq $app.Inf
    }
}

function Clear-PnpSnapshot {
    $script:keyboardNodes = $null
    $script:driverStore = $null
}

function Invoke-Pnp([string[]]$Arguments, [switch]$AllowAlreadyStaged) {
    & (Join-Path $native 'pnputil.exe') @Arguments | Out-Host
    $result = $LASTEXITCODE
    if ($Arguments[0] -ne '/export-driver') { Clear-PnpSnapshot }
    switch ($result) {
        0 { }
        3010 { $script:restartNeeded = $true }
        259 { if (!$AllowAlreadyStaged) { throw "PnPUtil returned 259 for $Arguments" } }
        default { throw "PnPUtil returned $result for $Arguments" }
    }
}

function Invoke-Sc([string[]]$Arguments) {
    & (Join-Path $native 'sc.exe') @Arguments | Out-Host
    if ($LASTEXITCODE) { throw "Service control returned $LASTEXITCODE for $Arguments" }
}

function Get-PackageIdentity([string]$Inf) {
    $root = Split-Path -Parent $Inf
    $files = @(Get-ChildItem -LiteralPath $root -Recurse -File | Where-Object Extension -ne '.pnf' |
        Sort-Object FullName)
    if (!(Test-Path -LiteralPath $Inf -PathType Leaf) -or !($files | Where-Object Extension -eq '.cat') -or
        !($files | Where-Object Extension -eq '.sys')) { throw "Incomplete driver package: $root" }
    $entries = foreach ($file in $files) {
        $name = $file.FullName.Substring($root.Length + 1).ToLowerInvariant()
        $digest = (Get-FileHash -LiteralPath $file.FullName).Hash
        "$digest $name"
    }
    $hash = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($entries -join "`n"))).Replace('-', '') }
    finally { $hash.Dispose() }
}

function Backup-Packages([string]$Kind, [object[]]$Packages) {
    foreach ($package in $Packages) {
        $hash = Get-PackageIdentity $package.OriginalFileName
        $folder = Join-Path $stateDirectory "$Kind\pkg-$hash"
        if (!(Test-Path -LiteralPath $folder)) { New-Item -ItemType Directory -Path $folder | Out-Null }
        $copy = @(Get-ChildItem -LiteralPath $folder -Recurse -File -Filter $apps[$Kind].Inf)
        if (!$copy.Count) {
            Invoke-Pnp @('/export-driver', $package.Driver, $folder)
            $copy = @(Get-ChildItem -LiteralPath $folder -Recurse -File -Filter $apps[$Kind].Inf)
        }
        if ($copy.Count -ne 1 -or (Get-PackageIdentity $copy[0].FullName) -ne $hash) {
            throw "Could not verify the $Kind rollback package."
        }
        (Get-Item -LiteralPath $folder).LastWriteTimeUtc = [datetime]::UtcNow
    }
}

function Find-CachedInf([string]$Kind) {
    $folder = Join-Path $stateDirectory $Kind
    if (Test-Path -LiteralPath $folder) {
        foreach ($entry in Get-ChildItem -LiteralPath $folder -Directory -Filter 'pkg-*' | Sort-Object LastWriteTimeUtc -Descending) {
            $copy = @(Get-ChildItem -LiteralPath $entry.FullName -Recurse -File -Filter $apps[$Kind].Inf)
            if ($copy.Count -ne 1 -or $entry.Name -ne ('pkg-' + (Get-PackageIdentity $copy[0].FullName))) {
                throw "Could not verify the $Kind rollback package: $($entry.FullName)"
            }
            return $copy[0].FullName
        }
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
    if ($Kind -eq 'FreeMagic' -and $userApp) { $known += $userApp }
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
    if (!$restartNeeded -and $Kind -eq 'FreeMagic') {
        $mode = 'HKLM:\SOFTWARE\FreeMagic\DriverMode'
        if ($null -ne (Get-ItemProperty -LiteralPath $mode -ErrorAction SilentlyContinue).Enabled) {
            Remove-ItemProperty -LiteralPath $mode -Name Enabled
        }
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
    foreach ($name in 'Setup.ps1','FreeMagic.exe') {
        if (Test-Path -LiteralPath (Join-Path $BundleDirectory $name)) {
            throw 'Use the signed FreeMagicSetup.exe bundle. Loose setup and application files are rejected.'
        }
    }
    if (!$Lab) { throw 'Accept the Free Magic Local Test certificate to install the lab bundle.' }
    $source = Join-Path $BundleDirectory 'FreeMagicSetup.exe'
    $certificatePath = Join-Path $BundleDirectory 'FreeMagic-Test.cer'
    if (!(Test-Path -LiteralPath $source -PathType Leaf) -or !(Test-Path -LiteralPath $certificatePath -PathType Leaf)) {
        throw 'Put FreeMagicSetup.exe and FreeMagic-Test.cer beside the switcher or specify -BundleDirectory.'
    }
    Assert-TestSigning
    $certificate = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certificatePath)
    $hash = [Security.Cryptography.SHA256]::Create()
    try { $publisher = [BitConverter]::ToString($hash.ComputeHash($certificate.RawData)).Replace('-', '') }
    finally { $hash.Dispose() }
    if ($publisher -ne $labPublisher) { throw 'The lab certificate is not from this release publisher.' }

    $setup = Join-Path $stateDirectory ('setup-' + [guid]::NewGuid() + '.exe')
    $lock = $null
    $previousTrust = @(Get-ChildItem -LiteralPath $stateDirectory -File -Filter 'lab-*.txt' | ForEach-Object FullName)
    try {
        Copy-Item -LiteralPath $source -Destination $setup
        [IO.File]::SetAttributes($setup, [IO.FileAttributes]::Normal)
        $lock = [IO.File]::Open($setup, 'Open', 'Read', 'Read')
        $signature = Get-AuthenticodeSignature -LiteralPath $setup
        if ($signature.SignerCertificate.Thumbprint -ne $certificate.Thumbprint) { throw 'Unexpected installer publisher.' }
        Set-LabTrust $certificate
        $signature = Get-AuthenticodeSignature -LiteralPath $setup
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Thumbprint -ne $certificate.Thumbprint) {
            throw "The installer signature is invalid: $($signature.Status)."
        }
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($setup).FileVersion
        if ([version]$version -lt [version]'0.1.0.22') { throw 'Use installer version 0.1.0.22 or later for unattended switching.' }
        @{ Path = $setup; Lock = $lock; PriorTrust = $previousTrust; Version = [version]$version }
    } catch {
        if ($lock) { $lock.Dispose() }
        if (Test-Path -LiteralPath $setup) { Remove-Item -LiteralPath $setup }
        Remove-LabTrust -Keep $previousTrust
        throw
    }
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

function Set-LabTrust([Security.Cryptography.X509Certificates.X509Certificate2]$certificate) {
    $saved = Join-Path $stateDirectory "publisher-$($certificate.Thumbprint).cer"
    [IO.File]::WriteAllBytes($saved, $certificate.RawData)
    foreach ($store in 'Root','TrustedPublisher') {
        $thumb = $certificate.Thumbprint
        if (Test-Path "Cert:\LocalMachine\$store\$thumb") { continue }
        $ownership = Join-Path $stateDirectory "lab-$store-$thumb.txt"
        Set-Content -LiteralPath $ownership -Value $thumb
        & (Join-Path $native 'certutil.exe') -f -addstore $store $saved | Out-Host
        if ($LASTEXITCODE) { throw "Could not trust the lab certificate in $store." }
    }
}

function Remove-LabTrust([string[]]$Keep) {
    foreach ($ownership in Get-ChildItem -LiteralPath $stateDirectory -File -Filter 'lab-*.txt') {
        if ($ownership.FullName -in $Keep) { continue }
        if ($ownership.Name -notmatch '^lab-(Root|TrustedPublisher)-([0-9A-Fa-f]{40})\.txt$') { continue }
        $store, $thumb = $Matches[1], $Matches[2]
        if (Test-Path "Cert:\LocalMachine\$store\$thumb") {
            & (Join-Path $native 'certutil.exe') -delstore $store $thumb | Out-Host
            if ($LASTEXITCODE) { throw "Could not remove the lab certificate from $store." }
        }
        Remove-Item -LiteralPath $ownership.FullName
    }
}

function Enable-Program([string]$Kind, [string]$Inf, $Setup, [string]$CertificatePath) {
    if ($CertificatePath) { Set-LabTrust ([Security.Cryptography.X509Certificates.X509Certificate2]::new($CertificatePath)) }
    if ($Setup) {
        $installed = Start-Process -FilePath $Setup.Path -ArgumentList '--quiet' -WindowStyle Hidden -Wait -PassThru
        Clear-PnpSnapshot
        if ($installed.ExitCode -eq 3010) { $script:restartNeeded = $true }
        elseif ($installed.ExitCode) { throw "Free Magic setup returned $($installed.ExitCode). See Free Magic Lab Update.log in Program Files." }
    } elseif (!(Test-KeyboardFilter $Kind)) {
        if ((Get-DriverSetting $Kind).Start -eq 4) { Invoke-Sc @('config', $apps[$Kind].Driver, 'start=', 'demand') }
        Invoke-Pnp @('/add-driver', $Inf, '/install') -AllowAlreadyStaged
        Invoke-Pnp @('/scan-devices')
        $hash = Get-PackageIdentity $Inf
        if (!(Get-Packages $Kind | Where-Object { (Get-PackageIdentity $_.OriginalFileName) -eq $hash })) {
            throw "The chosen $Kind package was not staged."
        }
    }
    if (!$restartNeeded -and !(Test-KeyboardFilter $Kind)) { throw "The $Kind driver did not attach to the connected A1843." }
    if (!$restartNeeded) {
        if ($Kind -eq 'FreeMagic' -and @(Get-KeyboardNodes).Count -and !$Setup) {
            $application = $apps.FreeMagic.Exe
            Get-Process -Name FreeMagic -ErrorAction SilentlyContinue | Where-Object Path -eq $application | ForEach-Object {
                Stop-Process -InputObject $_
                if (!$_.WaitForExit(5000)) { throw 'The running Free Magic application did not close.' }
            }
            $probe = Start-Process -FilePath $application -ArgumentList '--driver-check' -WindowStyle Hidden -PassThru
            if (!$probe.WaitForExit(10000)) {
                Stop-Process -InputObject $probe -ErrorAction SilentlyContinue
                throw 'The Free Magic control interface timed out.'
            }
            if ($probe.ExitCode) { throw 'Free Magic could not exchange a profile with the driver.' }
            Write-Host 'Free Magic profile exchange succeeded.'
        }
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
    $install = $null
    $certificate = $null
    $completed = $false
    try {
        if ($plan.On) {
            $kind = $plan.On
            if ($kind -eq 'MagicUtilities' -and (!(Test-Path -LiteralPath $apps[$kind].Exe) -or
                !(Get-Service -Name $vendorService -ErrorAction SilentlyContinue))) { throw 'Install Magic Keyboard Utilities first.' }
            $inf = Get-Packages $kind | Select-Object -First 1 -ExpandProperty OriginalFileName
            if (!$inf) { $inf = Find-CachedInf $kind }
            if ($kind -eq 'FreeMagic') {
                $hasBundle = $BundleDirectory -and @('FreeMagicSetup.exe','Setup.ps1','FreeMagic.exe' | Where-Object {
                    Test-Path -LiteralPath (Join-Path $BundleDirectory $_)
                }).Count
                $installed = Test-Path -LiteralPath $apps[$kind].Exe
                if ($hasBundle -or !$installed -or !$inf) {
                    $setup = Get-BundleSetup
                    $version = if ($installed) { Get-Content -LiteralPath (Join-Path (Split-Path -Parent $apps[$kind].Exe) 'Version.txt') -ErrorAction SilentlyContinue }
                    if (!$inf -or !$version -or [version]$version -lt $setup.Version) { $install = $setup }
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
        if ($install -and (Get-DriverSetting MagicUtilities)) {
            Invoke-Sc @('delete', $apps.MagicUtilities.Driver)
            if (Get-DriverSetting MagicUtilities) { $script:restartNeeded = $true; return }
        }
        if ($plan.On) {
            $script:activationStarted = $plan.On
            Enable-Program $plan.On $inf $install $certificate
        }
        $completed = $true
    } finally {
        if ($setup) {
            $setup.Lock.Dispose()
            Remove-Item -LiteralPath $setup.Path
            if (!$completed) { Remove-LabTrust -Keep $setup.PriorTrust }
        }
    }
}

function Invoke-SwitchWithRecovery([string[]]$Active) {
    $script:activationStarted = $null
    try { Invoke-SwitchAction $Action }
    catch {
        $failure = $_
        Write-Warning $failure.Exception.Message
        $restore = if ($changesStarted -and $Active.Count -eq 1 -and $Active[0] -ne $Action) {
            $Active[0]
        } elseif (!$Active.Count -and $activationStarted) {
            "Disable$activationStarted"
        }
        if ($restore) {
            if (!$restartNeeded) {
                try { Invoke-SwitchAction $restore }
                catch { throw "Switch failed: $failure. Recovery failed: $_. Driver backups are in $stateDirectory." }
            }
            if ($restartNeeded) {
                Save-PendingSwitch -Mode $restore
                return
            }
            if (Test-Path -LiteralPath $pendingPath) { Remove-Item -LiteralPath $pendingPath }
            if ($Active.Count) { Write-Host "Restored $restore." }
            else { Write-Host "Rolled back the failed activation with $restore." }
        }
        throw $failure
    }
    if ($restartNeeded) { Save-PendingSwitch }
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
            '6' = 'FreeMagicWithoutDriver'
        }
        Write-Host "`n1  Enable Free Magic with driver`n2  Enable Magic Utilities`n3  Disable Free Magic`n4  Disable Magic Utilities`n5  Disable both`n6  Enable Free Magic without driver`n0  Exit"
        if ($pending) { Write-Host 'Press Enter to continue the pending action.' }
        do { $selected = Read-Host 'Action' } until ($choices.Contains($selected) -or $selected -eq '0' -or (!$selected -and $pending))
        if ($selected -eq '0') { exit 0 }
        $Action = if ($selected) { $choices[$selected] } else { $pending.Action }
    }
    if ($pending -and $pending.Action -eq $Action) {
        if ($pending.Bundle) { $BundleDirectory = $pending.Bundle }
        if ($pending.Lab) { $Lab = $true }
    }
    if ($Action -eq 'FreeMagic' -and !$Lab -and
        (Test-Path -LiteralPath (Join-Path $BundleDirectory 'FreeMagic-Test.cer'))) {
        if ((Read-Host 'Trust the local lab certificate while Free Magic is enabled? [y/N]') -notmatch '^(y|yes)$') { exit 0 }
        $Lab = $true
    }
    $BundleDirectory = (Resolve-Path -LiteralPath $BundleDirectory).Path
    if ($BundleDirectory.EndsWith('\')) { $BundleDirectory = Join-Path $BundleDirectory '.' }
    $parameters = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Worker -OriginSid {1} -Action {2} -BundleDirectory "{3}"' -f
        $PSCommandPath, $sid, $Action, $BundleDirectory
    if ($Lab) { $parameters += ' -Lab' }
    if ($VerbosePreference -eq 'Continue') { $parameters += ' -Verbose' }
    $launch = [Diagnostics.ProcessStartInfo]::new($windowsPowerShell, $parameters)
    $launch.UseShellExecute = $true
    $launch.Verb = 'runas'
    $launch.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    try {
        $process = [Diagnostics.Process]::Start($launch)
        try {
            $process.WaitForExit()
            $result = $process.ExitCode
        } finally { $process.Dispose() }
    } catch {
        if (Test-UacCancellation $_.Exception) { Write-Host 'Cancelled at UAC.'; exit 1223 }
        throw
    }
    if ($result -eq 3010) {
        Write-Host 'Windows requires a restart. Open this switcher again after signing in to continue.'
        if ((Read-Host 'Save your work, then restart now? [y/N]') -match '^(y|yes)$') {
            & (Join-Path $native 'shutdown.exe') /r /t 0
            if ($LASTEXITCODE) { exit $LASTEXITCODE }
        }
        exit 3010
    }
    if ($result) { Write-Host "Switch stopped. See $stateDirectory\switch.log"; exit $result }
    $plan = Get-Plan $Action
    if ($Action -eq 'FreeMagicWithoutDriver') {
        $application = if (Test-Path -LiteralPath $apps.FreeMagic.Exe -PathType Leaf) { $apps.FreeMagic.Exe } else { $userApp }
        if (!(Test-Path -LiteralPath $application -PathType Leaf)) {
            $setup = Join-Path $BundleDirectory 'FreeMagicSetup.exe'
            if (!(Test-Path -LiteralPath $setup -PathType Leaf)) { throw 'FreeMagicSetup.exe is missing.' }
            $lockedSetup = [IO.File]::Open($setup, 'Open', 'Read', 'Read')
            try {
                $signature = Get-AuthenticodeSignature -LiteralPath $setup
                if ($signature.Status -notin 'Valid','NotTrusted','UnknownError' -or !$signature.SignerCertificate) {
                    throw 'FreeMagicSetup.exe has an invalid signature.'
                }
                $hasher = [Security.Cryptography.SHA256]::Create()
                try { $actual = [BitConverter]::ToString($hasher.ComputeHash($signature.SignerCertificate.RawData)).Replace('-', '') }
                finally { $hasher.Dispose() }
                if ($actual -cne $labPublisher) { throw 'FreeMagicSetup.exe has an unexpected publisher.' }
                $installed = Start-Process -FilePath $setup -ArgumentList '--user-quiet' -Wait -PassThru
                if ($installed.ExitCode) { throw "Free Magic base setup returned $($installed.ExitCode)." }
            } finally { $lockedSetup.Dispose() }
        }
        $run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
        if (!(Test-Path -LiteralPath $run)) { New-Item -Path $run -Force | Out-Null }
        Set-ItemProperty -LiteralPath $run -Name 'Free Magic' -Value ('"' + $application + '" --startup')
        Start-Process -FilePath $application -ArgumentList '--open'
    } elseif ($plan.On) {
        $app = $apps[$plan.On]
        if ($plan.On -eq 'FreeMagic') { Start-Process -FilePath $app.Exe -ArgumentList '--open' }
        else { Start-Process -FilePath $app.Exe -WindowStyle Minimized }
    }
    Show-Status
    exit 0
}

if ($OriginSid -ne $sid -or !([Security.Principal.WindowsPrincipal]::new($caller)).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)) {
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
        Invoke-SwitchWithRecovery $active
        if ($restartNeeded) { exit 3010 }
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
