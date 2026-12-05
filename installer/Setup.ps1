[CmdletBinding()]
param(
    [switch]$Uninstall,
    [switch]$Lab,
    [switch]$User,
    [switch]$NoDriver,
    [string]$PackagedInstaller,
    [ValidateSet('Enable', 'Disable', 'RestoreBoot')][string]$DriverAction
)

$ErrorActionPreference = 'Stop'
$windowsPowerShell = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
if ($User) {
    $install = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Programs\Free Magic'
    $application = Join-Path $install 'FreeMagic.exe'
    $shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'Free Magic A1843.lnk'
    $entry = 'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\FreeMagicA1843'
    $runKey = 'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run'
    $startup = (Get-ItemProperty -LiteralPath $runKey -ErrorAction SilentlyContinue).'Free Magic'
    $mutex = [Threading.Mutex]::new($false, 'Local\FreeMagicUserSetup')
    $locked = $false
    try {
        try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
        if (!$locked) { throw 'Free Magic setup is already running.' }
        if (!$Uninstall -and (!(Test-Path -LiteralPath $PackagedInstaller -PathType Leaf) -or
                !(Test-Path -LiteralPath (Join-Path $PSScriptRoot 'FreeMagic.exe') -PathType Leaf))) {
            throw 'Open FreeMagicSetup.exe to install Free Magic.'
        }
        $processes = @(Get-Process FreeMagic -ErrorAction SilentlyContinue | Where-Object Path -eq $application)
        foreach ($process in $processes) {
            Stop-Process -InputObject $process
            if (!$process.WaitForExit(5000)) { throw 'The running Free Magic application did not close.' }
        }
        if ($Uninstall) {
            $mode = Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\FreeMagic\DriverMode' -ErrorAction SilentlyContinue
            if ($mode.Enabled -or (Test-Path 'HKLM:\SYSTEM\CurrentControlSet\Services\FreeMagicFilter')) {
                Add-Type -AssemblyName System.Windows.Forms
                [void][Windows.Forms.MessageBox]::Show(
                    'Select Without driver in Free Magic before uninstalling. / Перед удалением выберите режим «Без драйвера».',
                    'Free Magic')
                exit 170
            }
            foreach ($name in 'FreeMagic.exe', 'Version.txt', 'FreeMagicSetup.exe', 'Setup.ps1') {
                Remove-Item -LiteralPath (Join-Path $install $name) -ErrorAction SilentlyContinue
            }
            if ($startup -eq ('"' + $application + '" --startup')) {
                Remove-ItemProperty -LiteralPath $runKey -Name 'Free Magic' -ErrorAction SilentlyContinue
            }
            Remove-Item -LiteralPath $entry, $shortcut -ErrorAction SilentlyContinue
            exit 0
        }
        $version = (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'Version.txt') -Raw).Trim()
        if ($version -notmatch '^\d+\.\d+\.\d+\.\d+$') { throw 'Invalid bundle version.' }
        New-Item -ItemType Directory -Force $install | Out-Null
        $newFiles = [ordered]@{
            'FreeMagicSetup.exe' = $PackagedInstaller
            'Setup.ps1' = $PSCommandPath
            'Version.txt' = Join-Path $PSScriptRoot 'Version.txt'
            'FreeMagic.exe' = Join-Path $PSScriptRoot 'FreeMagic.exe'
        }
        $staged = [Collections.Generic.List[object]]::new()
        $published = [Collections.Generic.List[object]]::new()
        try {
            foreach ($name in $newFiles.Keys) {
                $destination = Join-Path $install $name
                if ($newFiles[$name] -eq $destination) { continue }
                $temporary = $destination + '.' + [Guid]::NewGuid().ToString('N')
                $file = @{ Target = $destination; Source = $temporary; Backup = $temporary + '.bak' }
                $staged.Add($file)
                Copy-Item -LiteralPath $newFiles[$name] -Destination $temporary
                (Get-Item -LiteralPath $temporary -Force).IsReadOnly = $false
            }
            foreach ($file in $staged) {
                if (Test-Path -LiteralPath $file.Target) { [IO.File]::Replace($file.Source, $file.Target, $file.Backup) }
                else { [IO.File]::Move($file.Source, $file.Target) }
                $published.Add($file)
            }
        } catch {
            for ($index = $published.Count - 1; $index -ge 0; --$index) {
                $file = $published[$index]
                if (Test-Path -LiteralPath $file.Backup) {
                    [IO.File]::Replace($file.Backup, $file.Target, $file.Source)
                } else { Remove-Item -LiteralPath $file.Target }
            }
            throw
        } finally {
            foreach ($file in $staged) {
                Remove-Item -LiteralPath $file.Source -ErrorAction SilentlyContinue
            }
        }
        foreach ($file in $published) {
            Remove-Item -LiteralPath $file.Backup -ErrorAction SilentlyContinue
        }
        $link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
        $link.TargetPath = $application
        $link.WorkingDirectory = $install
        $link.Save()
        if (!(Test-Path -LiteralPath $entry)) { New-Item -Path $entry -Force | Out-Null }
        $command = '"' + $windowsPowerShell + '" -NoProfile -ExecutionPolicy Bypass -File "' +
            (Join-Path $install 'Setup.ps1') + '" -User -Uninstall'
        foreach ($value in @{
            DisplayName = 'Free Magic A1843'; DisplayVersion = $version; Publisher = 'Free Magic'
            InstallLocation = $install; DisplayIcon = $application; UninstallString = $command
        }.GetEnumerator()) {
            Set-ItemProperty -LiteralPath $entry -Name $value.Key -Value $value.Value
        }
        if ($startup -eq ('"' + $application + '" --startup')) { Start-Process -FilePath $application -ArgumentList '--after-update' }
        exit 0
    } finally {
        if ($locked) { $mutex.ReleaseMutex() }
        $mutex.Dispose()
    }
}
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
if (!([Security.Principal.WindowsPrincipal]::new($identity)).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)) {
    if ($DriverAction) { exit 740 }
    $options = if ($Uninstall) { ' -Uninstall' } elseif ($Lab) { ' -Lab' } else { '' }
    $arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '"' + $options
    exit (Start-Process -FilePath $windowsPowerShell -ArgumentList $arguments -Verb RunAs -Wait -PassThru).ExitCode
}
$install = Join-Path $env:ProgramFiles 'Free Magic A1843'
$program = Join-Path $install 'FreeMagic.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Free Magic A1843.lnk'
$entry = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\FreeMagicA1843'
$startup = '"' + $program + '" --startup'
$reboot = $false

function Read-RegistryValue($path, $name) {
    $key = Get-Item -LiteralPath $path -ErrorAction SilentlyContinue
    if ($key) {
        try { $key.GetValue($name) }
        finally { $key.Dispose() }
    }
}

function Remove-InstalledAutostart {
    foreach ($hive in Get-ChildItem -LiteralPath 'Registry::HKEY_USERS') {
        if ($hive.PSChildName -notmatch '^S-1-\d+(?:-\d+)+$') { continue }
        $run = Join-Path $hive.PSPath 'Software\Microsoft\Windows\CurrentVersion\Run'
        if ((Read-RegistryValue $run 'Free Magic') -eq $startup) {
            Remove-ItemProperty -LiteralPath $run -Name 'Free Magic'
        }
    }
}

function Get-FreeMagicDriver {
    Get-WindowsDriver -Online | Where-Object {
        $_.Driver -match '^oem\d+\.inf$' -and $_.ProviderName -eq 'Free Magic' -and
        [IO.Path]::GetFileName($_.OriginalFileName) -eq 'FreeMagicFilter.inf'
    }
}

function Confirm-UnchangedFreeMagicDriver([string]$inf) {
    $source = Split-Path -Parent $inf
    $names = 'FreeMagicFilter.inf', 'FreeMagicFilter.cat', 'FreeMagicFilter.sys'
    $hashes = @{}
    foreach ($name in $names) { $hashes[$name] = (Get-FileHash -LiteralPath (Join-Path $source $name)).Hash }
    $matching = @(Get-FreeMagicDriver | Where-Object {
        $directory = Split-Path -Parent $_.OriginalFileName
        foreach ($name in $names) {
            $path = Join-Path $directory $name
            if (!(Test-Path -LiteralPath $path -PathType Leaf) -or
                (Get-FileHash -LiteralPath $path).Hash -ne $hashes[$name]) { return $false }
        }
        return $true
    })
    if (!$matching.Count) { return $false }
    $attached = @(Get-PnpDevice -PresentOnly | Where-Object {
        $_.InstanceId -like 'USB\VID_05AC&PID_026C&MI_01\*' -or
        $_.InstanceId -like 'BTHENUM\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\*'
    })
    if (!$attached.Count) { return $true }
    $running = Get-CimInstance Win32_SystemDriver -Filter "Name='FreeMagicFilter'"
    if (!$running -or $running.State -ne 'Running') { return $false }
    $path = [Environment]::ExpandEnvironmentVariables($running.PathName.Trim('"'))
    if ($path.StartsWith('\SystemRoot\', [StringComparison]::OrdinalIgnoreCase)) {
        $path = Join-Path $env:SystemRoot $path.Substring(12)
    } elseif ($path.StartsWith('\??\', [StringComparison]::Ordinal)) { $path = $path.Substring(4) }
    if (![IO.Path]::IsPathRooted($path)) { $path = Join-Path $env:SystemRoot $path }
    if (!($matching | Where-Object { (Join-Path (Split-Path $_.OriginalFileName -Parent) 'FreeMagicFilter.sys') -eq $path })) {
        return $false
    }
    foreach ($device in $attached) {
        $stack = (Get-PnpDeviceProperty -InstanceId $device.InstanceId -KeyName DEVPKEY_Device_Stack).Data
        if ($device.Status -ne 'OK' -or !($stack -match '(?:^|\\)FreeMagicFilter$')) { return $false }
    }
    return $true
}

function Invoke-PnpUtil([string[]]$arguments, [string]$verifyUnchangedInf) {
    & "$env:SystemRoot\System32\pnputil.exe" @arguments | Out-Host
    $result = $LASTEXITCODE
    if ($result -eq 3010) { $script:reboot = $true }
    elseif ($result -eq 259 -and $verifyUnchangedInf -and (Confirm-UnchangedFreeMagicDriver $verifyUnchangedInf)) {
        Write-Host 'The supplied driver package is already staged and active on connected A1843 devices.'
    }
    elseif ($result -ne 0) { throw "PnPUtil failed with exit code $result." }
}

function Confirm-DriverControl([string]$application) {
    $attached = Get-PnpDevice -PresentOnly | Where-Object {
        $_.InstanceId -like 'USB\VID_05AC&PID_026C&MI_01\*' -or
        $_.InstanceId -like 'BTHENUM\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\*'
    }
    if (!$attached) { return }
    $probe = Start-Process -FilePath $application -ArgumentList '--driver-check' -WindowStyle Hidden -PassThru
    if (!$probe.WaitForExit(10000)) {
        Stop-Process -InputObject $probe -ErrorAction SilentlyContinue
        throw 'The Free Magic control interface timed out.'
    }
    if ($probe.ExitCode) { throw 'Free Magic could not exchange a profile with the driver.' }
}

$mutex = [Threading.Mutex]::new($false, 'Global\FreeMagicA1843Setup')
$locked = $false
try {
    try { $locked = $mutex.WaitOne(0) }
    catch [Threading.AbandonedMutexException] { $locked = $true }
    if (!$locked) { throw 'Another Free Magic setup is running.' }
    if ($DriverAction) {
        . (Join-Path $PSScriptRoot 'DriverMode.ps1')
        exit (Invoke-DriverMode $DriverAction)
    } elseif ($Uninstall) {
        Get-Process -Name FreeMagic -ErrorAction SilentlyContinue | Where-Object Path -eq $program | Stop-Process
        foreach ($driver in Get-FreeMagicDriver) {
            Invoke-PnpUtil @('/delete-driver', $driver.Driver, '/uninstall')
        }
        $mode = 'HKLM:\SOFTWARE\FreeMagic\DriverMode'
        if ($null -ne (Get-ItemProperty -LiteralPath $mode -ErrorAction SilentlyContinue).Enabled) {
            Remove-ItemProperty -LiteralPath $mode -Name Enabled
        }
        Remove-InstalledAutostart
        foreach ($path in @($program, (Join-Path $install 'Setup.ps1'), (Join-Path $install 'Version.txt'),
                (Join-Path $install 'FreeMagicSetup.exe'), $shortcut, $entry)) {
            if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
        }
        if ((Test-Path -LiteralPath $install) -and !(Get-ChildItem -LiteralPath $install -Force)) {
            Remove-Item -LiteralPath $install
        }
        Write-Host 'Free Magic removed. The user profile was retained.'
    } else {
        if ($env:PROCESSOR_ARCHITECTURE -ne 'AMD64' -or [Environment]::OSVersion.Version.Build -lt 22000) {
            throw '64-bit Windows 11 is required.'
        }
        if (!$NoDriver -and (Test-Path 'HKLM:\SYSTEM\CurrentControlSet\Services\MagicKeyboard')) {
            throw 'Magic Keyboard Utilities driver is present. Uninstall Magic Keyboard Utilities and restart Windows before installing Free Magic.'
        }
        $source = Join-Path $PSScriptRoot 'FreeMagic.exe'
        $versionFile = Join-Path $PSScriptRoot 'Version.txt'
        $inf = Join-Path $PSScriptRoot 'Driver\FreeMagicFilter.inf'
        $catalog = Join-Path $PSScriptRoot 'Driver\FreeMagicFilter.cat'
        $version = (Get-Content -LiteralPath $versionFile -Raw).Trim()
        if ($version -notmatch '^\d+\.\d+\.\d+\.\d+$') { throw 'Invalid bundle version.' }
        if ((!$NoDriver -and !(Test-Path -LiteralPath $inf -PathType Leaf)) -or !(Test-Path -LiteralPath $source -PathType Leaf)) {
            throw 'The application or driver package is missing.'
        }
        $signed = if (!$NoDriver) { Get-AuthenticodeSignature -LiteralPath $catalog }
        if ($Lab -and !$NoDriver) {
            $cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new(
                (Join-Path $PSScriptRoot 'Driver\FreeMagic-Test.cer'))
            if (!$signed.SignerCertificate -or $signed.SignerCertificate.Thumbprint -ne $cert.Thumbprint -or
                !(Test-Path "Cert:\LocalMachine\Root\$($cert.Thumbprint)") -or
                !(Test-Path "Cert:\LocalMachine\TrustedPublisher\$($cert.Thumbprint)")) {
                throw 'Trust the matching lab certificate in the isolated test Windows first.'
            }
        } elseif (!$NoDriver -and ($signed.Status -ne 'Valid' -or $signed.SignerCertificate.Subject -notmatch
            '(?:^|,\s*)CN=Microsoft Windows Hardware Compatibility Publisher(?:,|$)')) {
            throw 'A Microsoft-signed release driver is required. Use -Lab only in the test Windows.'
        }
        $previous = @(Get-FreeMagicDriver | ForEach-Object Driver)
        $oldShortcut = if (Test-Path -LiteralPath $shortcut) { [IO.File]::ReadAllBytes($shortcut) }
        $oldEntryExists = Test-Path -LiteralPath $entry
        $command = '"' + $windowsPowerShell +
            '" -NoProfile -ExecutionPolicy Bypass -File "' + (Join-Path $install 'Setup.ps1') + '" -Uninstall'
        $entryValues = @{
            DisplayName = 'Free Magic A1843'; DisplayVersion = $version; Publisher = 'Free Magic'
            InstallLocation = $install; DisplayIcon = $program; UninstallString = $command
        }
        $oldEntry = @{}
        foreach ($name in $entryValues.Keys) { $oldEntry[$name] = Read-RegistryValue $entry $name }
        $files = @('FreeMagic.exe', 'Setup.ps1', 'Version.txt')
        if ($PackagedInstaller) { $files += 'FreeMagicSetup.exe' }
        New-Item -Path $install -ItemType Directory -Force | Out-Null
        $stage = New-Item -Path (Join-Path $install ([Guid]::NewGuid().ToString('N'))) -ItemType Directory
        $published = [Collections.Generic.List[string]]::new()
        $changedEntryValues = @()
        $shortcutAttempted = $false
        $entryAttempted = $false
        $driverAttempted = $false
        try {
            foreach ($name in $files) {
                $candidate = Join-Path $stage.FullName $name
                $origin = if ($name -eq 'FreeMagicSetup.exe') { $PackagedInstaller } else { Join-Path $PSScriptRoot $name }
                Copy-Item -LiteralPath $origin -Destination $candidate
                (Get-Item -LiteralPath $candidate -Force).IsReadOnly = $false
            }
            Get-Process -Name FreeMagic -ErrorAction SilentlyContinue | Where-Object Path -eq $program | ForEach-Object {
                Stop-Process -InputObject $_
                if (!$_.WaitForExit(5000)) { throw 'The running Free Magic application did not close.' }
            }
            if (!$NoDriver) {
                $driverAttempted = $true
                Invoke-PnpUtil @('/add-driver', $inf, '/install') -verifyUnchangedInf $inf
                if (!$reboot) { Confirm-DriverControl (Join-Path $stage.FullName 'FreeMagic.exe') }
            }
            foreach ($name in $files) {
                $target = Join-Path $install $name
                $candidate = Join-Path $stage.FullName $name
                if (Test-Path -LiteralPath $target) {
                    (Get-Item -LiteralPath $target -Force).IsReadOnly = $false
                    [IO.File]::Replace($candidate, $target, "$candidate.old")
                } else { [IO.File]::Move($candidate, $target) }
                $published.Add($name)
            }
            $shell = New-Object -ComObject WScript.Shell
            $link = $shell.CreateShortcut($shortcut)
            $link.TargetPath = $program
            $link.WorkingDirectory = $install
            $shortcutAttempted = $true
            $link.Save()
            $entryAttempted = $true
            New-Item -Path $entry -Force | Out-Null
            foreach ($property in $entryValues.GetEnumerator()) {
                New-ItemProperty -LiteralPath $entry -Name $property.Key -Value $property.Value -PropertyType String -Force | Out-Null
                $changedEntryValues += $property.Key
            }
        } catch {
            $failure = $_
            $rollbackErrors = [Collections.Generic.List[string]]::new()
            $published.Reverse()
            foreach ($name in $published) {
                try {
                    $target = Join-Path $install $name
                    $backup = Join-Path $stage.FullName "$name.old"
                    if (Test-Path -LiteralPath $backup) { [IO.File]::Replace($backup, $target, "$backup.failed") }
                    else { Remove-Item -LiteralPath $target -Force }
                } catch { $rollbackErrors.Add("${name}: $_") }
            }
            if ($shortcutAttempted) {
                try {
                    if ($oldShortcut) { [IO.File]::WriteAllBytes($shortcut, $oldShortcut) }
                    elseif (Test-Path -LiteralPath $shortcut) { Remove-Item -LiteralPath $shortcut }
                } catch { $rollbackErrors.Add("Start menu shortcut: $_") }
            }
            if ($entryAttempted) {
                if ($oldEntryExists) {
                    foreach ($name in $changedEntryValues) {
                        try {
                            if ($null -eq $oldEntry[$name]) { Remove-ItemProperty -LiteralPath $entry -Name $name }
                            else { Set-ItemProperty -LiteralPath $entry -Name $name -Value $oldEntry[$name] }
                        } catch { $rollbackErrors.Add("Uninstall entry ${name}: $_") }
                    }
                } else {
                    try { if (Test-Path -LiteralPath $entry) { Remove-Item -LiteralPath $entry } }
                    catch { $rollbackErrors.Add("Uninstall entry: $_") }
                }
            }
            if ($driverAttempted) {
                try {
                    $newDrivers = @(Get-FreeMagicDriver | Where-Object Driver -NotIn $previous)
                    foreach ($driver in $newDrivers) {
                        try { Invoke-PnpUtil @('/delete-driver', $driver.Driver, '/uninstall') }
                        catch { $rollbackErrors.Add("$($driver.Driver): $_") }
                    }
                    if ($newDrivers.Count -and $previous.Count) { Invoke-PnpUtil @('/scan-devices') }
                } catch { $rollbackErrors.Add("Driver recovery: $_") }
            }
            if ($rollbackErrors.Count) {
                throw "Installation failed: $failure. Rollback failed: $($rollbackErrors -join ' | '). Backup directory: $($stage.FullName)"
            }
            Get-ChildItem -LiteralPath $stage.FullName -Force | Remove-Item -Force
            Remove-Item -LiteralPath $stage.FullName
            throw $failure
        }
        Get-ChildItem -LiteralPath $stage.FullName -Force | Remove-Item -Force
        Remove-Item -LiteralPath $stage.FullName
        Write-Host "Free Magic $version installed. Open Free Magic A1843 from Start."
    }
    if ($reboot) { Write-Host 'Restart Windows to complete the driver change.'; exit 3010 }
} finally {
    if ($locked) { $mutex.ReleaseMutex() }
    $mutex.Dispose()
}
