param(
    [ValidateSet('clean', 'update', 'uninstall', 'audit', 'audit-uninstall')][string]$Mode,
    [string]$ExpectedProfile
)

$ErrorActionPreference = 'Stop'
$program = Join-Path $env:ProgramFiles 'Free Magic A1843'
$profile = 'HKCU:\Software\FreeMagic\KeyboardA1843'
$entry = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\FreeMagicA1843'
$stdout = "$env:TEMP\FreeMagicSetup-out.txt"
$stderr = "$env:TEMP\FreeMagicSetup-err.txt"

function Write-Marker($marker) { cmd /c "echo $marker >COM1" }
function Read-Profile { [Convert]::ToBase64String((Get-ItemPropertyValue $profile Profile)) }
function Run-Setup($directory, $action) {
    $script = Join-Path $directory 'Setup.ps1'
    $command = '-NoProfile -ExecutionPolicy Bypass -File "' + $script + '" ' + $action
    $output = @{ RedirectStandardOutput = $stdout; RedirectStandardError = $stderr }
    (Start-Process -FilePath powershell.exe -ArgumentList $command -Wait -PassThru -NoNewWindow @output).ExitCode
}
function Get-DriverCount {
    @(Get-WindowsDriver -Online | Where-Object {
        $_.ProviderName -eq 'Free Magic' -and $_.OriginalFileName -like '*\FreeMagicFilter.inf'
    }).Count
}

function Test-InstallerRollback {
    foreach ($directory in @('D:\Old', 'D:\New')) {
        $cert = Join-Path $directory 'Driver\FreeMagic-Test.cer'
        foreach ($store in @('Root','TrustedPublisher')) {
            Import-Certificate -FilePath $cert -CertStoreLocation "Cert:\LocalMachine\$store" | Out-Null
        }
    }
    if ((Run-Setup 'D:\Old' '-Uninstall') -notin @(0,3010) -or (Get-DriverCount) -ne 0 -or
        (Run-Setup 'D:\Old' '-Lab') -notin @(0,3010) -or (Get-DriverCount) -ne 1) {
        throw 'Clean installation failed'
    }
    Write-Marker 'FM_CLEAN_INSTALL_OK'
    $exe = Join-Path $program 'FreeMagic.exe'
    $oldHash = (Get-FileHash $exe).Hash
    $oldVersion = (Get-ItemPropertyValue $entry DisplayVersion)
    $fixture = Join-Path $env:TEMP ('FreeMagicRollback-' + [guid]::NewGuid().ToString('N'))
    Copy-Item -LiteralPath 'D:\New' -Destination $fixture -Recurse
    $setup = Join-Path $fixture 'Setup.ps1'
    (Get-Item -LiteralPath $setup).IsReadOnly = $false
    $source = Get-Content -LiteralPath $setup -Raw
    $anchor = '            $link.Save()'
    if (@($source.Split("`n") | Where-Object { $_.TrimEnd() -eq $anchor }).Count -ne 1) {
        throw 'Setup rollback injection point changed'
    }
    $fault = @'
            $fixtureLock = [IO.File]::Open((Join-Path $install 'Version.txt'), 'Open', 'Read', 'Read')
            throw 'Injected setup failure after opening the rollback lock'
'@
    Set-Content -LiteralPath $setup -Value ($source.Replace($anchor, $fault)) -Encoding UTF8
    if ((Run-Setup $fixture '-Lab') -in @(0,3010) -or
        (Get-Content -LiteralPath $stderr -Raw) -notmatch 'Rollback failed:\s+Version\.txt:' -or
        (Get-DriverCount) -ne 1 -or (Get-FileHash $exe).Hash -ne $oldHash -or
        (Get-ItemPropertyValue $entry DisplayVersion) -ne $oldVersion) {
        throw 'A failed file restore prevented another rollback step'
    }
    if (!(Get-ChildItem -LiteralPath $program -Filter 'Version.txt.old' -Recurse)) {
        throw 'Failed file restore discarded the backup'
    }
    Write-Marker 'FM_PARTIAL_ROLLBACK_OK'
    if ((Run-Setup 'D:\New' '-Lab') -notin @(0,3010) -or (Get-DriverCount) -ne 2 -or
        (Get-ItemPropertyValue $entry DisplayVersion) -ne (Get-Content -LiteralPath 'D:\New\Version.txt').Trim()) {
        throw 'Update after rollback failed'
    }
    Write-Marker 'FM_UPGRADE_OK'
}

function Test-OtherUserUninstall {
    $name = 'FreeMagicQA-' + [guid]::NewGuid().ToString('N').Substring(0, 8)
    $password = ConvertTo-SecureString ('!aB4' + [guid]::NewGuid().ToString('N')) -AsPlainText -Force
    $account = New-LocalUser -Name $name -Password $password
    $hiveFile = Join-Path $env:TEMP "$name.dat"
    $hive = "HKU\$($account.SID)"
    $loaded = $false
    try {
        $run = 'Software\Microsoft\Windows\CurrentVersion\Run'
        $path = "Registry::HKEY_USERS\$($account.SID)\$run"
        $expected = '"' + (Join-Path $program 'FreeMagic.exe') + '" --startup'
        $profileList = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList'
        $template = [Environment]::ExpandEnvironmentVariables((Get-ItemPropertyValue $profileList Default))
        Copy-Item -LiteralPath (Join-Path $template 'NTUSER.DAT') -Destination $hiveFile -Force
        (Get-Item -LiteralPath $hiveFile -Force).IsReadOnly = $false
        & reg.exe load $hive $hiveFile | Write-Host
        if ($LASTEXITCODE -ne 0) { throw 'Could not load the standard-user test hive' }
        $loaded = $true
        (New-Item -Path $path -Force).Dispose()
        New-ItemProperty -LiteralPath $path -Name 'Free Magic' -Value $expected -PropertyType String -Force | Out-Null
        New-ItemProperty -LiteralPath $path -Name 'Free Magic Test Other App' -Value 'test' -PropertyType String -Force | Out-Null
        if ((Run-Setup $program '-Uninstall') -notin @(0,3010) -or (Get-DriverCount) -ne 0 -or
            (Test-Path -LiteralPath $entry) -or (Test-Path -LiteralPath (Join-Path $program 'FreeMagic.exe')) -or
            (Get-ItemProperty -LiteralPath $path -ErrorAction SilentlyContinue).'Free Magic' -or
            (Get-ItemPropertyValue -LiteralPath $path -Name 'Free Magic Test Other App') -ne 'test') {
            throw 'Uninstall did not remove only the installed autostart entry'
        }
        Write-Marker 'FM_CROSS_USER_UNINSTALL_OK'
    } finally {
        if ($loaded) {
            & reg.exe unload $hive | Write-Host
            if ($LASTEXITCODE -ne 0) { Write-Warning 'Could not unload the standard-user test hive' }
        }
        if (Test-Path -LiteralPath $hiveFile) { Remove-Item -LiteralPath $hiveFile -Force -ErrorAction SilentlyContinue }
        Remove-LocalUser -SID $account.SID
    }
}

try {
    if ($Mode -eq 'audit' -and $null -eq (Get-ItemProperty -LiteralPath $profile -ErrorAction SilentlyContinue).Profile) {
        New-Item -Path $profile -Force | Out-Null
        New-ItemProperty -Path $profile -Name Profile -PropertyType Binary -Value ([byte[]](1, 0, 0, 0, 0, 0, 0)) | Out-Null
    }
    $initial = Read-Profile
    if ($ExpectedProfile -and $ExpectedProfile -ne $initial) { throw 'Profile changed before uninstall' }
    $exe = Join-Path $program 'FreeMagic.exe'
    if ($Mode -eq 'audit') {
        Test-InstallerRollback
        Test-OtherUserUninstall
    } elseif ($Mode -eq 'audit-uninstall') {
        Test-OtherUserUninstall
    } elseif ($Mode -eq 'clean') {
        if ((Run-Setup 'D:\Old' '-Uninstall') -notin @(0,3010) -or (Get-DriverCount) -ne 0) {
            throw 'Starting cleanup failed'
        }
        if ((Run-Setup 'D:\Old' '-Lab') -notin @(0,3010) -or (Get-DriverCount) -ne 1 -or
            (Get-ItemPropertyValue $entry DisplayVersion) -ne '0.1.0.7') {
            throw 'Baseline setup failed'
        }
        Write-Marker 'FM_CLEAN_INSTALL_OK'
    } elseif ($Mode -eq 'update') {
        $oldHash = (Get-FileHash $exe).Hash
        $lock = [IO.File]::Open((Join-Path $program 'Version.txt'), 'Open', 'Read', 'Read')
        try { $blocked = Run-Setup 'D:\New' '-Lab' }
        finally { $lock.Dispose() }
        if ((Get-DriverCount) -ne 1 -or !$blocked -or (Get-FileHash $exe).Hash -ne $oldHash -or
            (Get-ItemPropertyValue $entry DisplayVersion) -ne '0.1.0.7') {
            throw 'Rollback did not preserve the previous package'
        }
        Write-Marker 'FM_ROLLBACK_OK'
        if ((Run-Setup 'D:\New' '-Lab') -notin @(0,3010) -or (Get-DriverCount) -ne 2 -or
            (Get-ItemPropertyValue $entry DisplayVersion) -ne '0.1.0.8' -or (Get-FileHash $exe).Hash -eq $oldHash) {
            throw 'Update failed'
        }
        Write-Marker 'FM_UPGRADE_OK'
    } else {
        if ((Run-Setup $program '-Uninstall') -notin @(0,3010) -or (Get-DriverCount) -ne 0 -or
            (Test-Path $entry) -or (Test-Path $exe)) {
            throw 'Uninstall failed'
        }
        Write-Marker 'FM_UNINSTALL_OK'
    }
    if ((Read-Profile) -ne $initial) { throw 'Profile modified' }
    Write-Marker 'FM_PROFILE_UNCHANGED'
} catch {
    Write-Marker 'FM_SETUP_FAILED'
    Write-Host $_.Exception.Message
    Get-Content -LiteralPath $stdout, $stderr -ErrorAction SilentlyContinue | Write-Host
    exit 1
}
