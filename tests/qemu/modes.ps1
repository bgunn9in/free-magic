param(
    [Parameter(Mandatory)]
    [ValidateSet('clean', 'clean-testmode-off', 'detach', 'base', 'enable', 'disable', 'restore', 'check-base', 'check-driver', 'upgrade')]
    [string]$Case
)
$ErrorActionPreference = 'Stop'
if ($env:COMPUTERNAME -ne 'FREEMAGIC-PARIT') { throw 'Run this test in the Free Magic QA guest.' }
$setup = Join-Path $PSScriptRoot 'FreeMagicSetup.exe'
$machine = Join-Path $env:ProgramFiles 'Free Magic A1843'
$user = Join-Path $env:LOCALAPPDATA 'Programs\Free Magic'
$driverKey = 'HKLM:\SYSTEM\CurrentControlSet\Services\FreeMagicFilter'
$modeKey = 'HKLM:\SOFTWARE\FreeMagic\DriverMode'
$profileKey = 'HKCU:\Software\FreeMagic\KeyboardA1843'
$saved = Join-Path $env:LOCALAPPDATA 'FreeMagicModeTest.profile'
$administrator = [Security.Principal.WindowsPrincipal]::new(
    [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

function Read-Profile {
    [byte[]](Get-ItemPropertyValue $profileKey 'Profile')
}

function Assert-Profile {
    if ([Convert]::ToBase64String((Read-Profile)) -cne ((Get-Content -Raw $saved).Trim())) { throw 'Profile bytes changed.' }
}

function Write-ModeStatus {
    $signing = (Get-ItemPropertyValue 'HKLM:\SYSTEM\CurrentControlSet\Control' SystemStartOptions) -match '(?i)\bTESTSIGNING\b'
    $pending = (Get-ItemProperty -LiteralPath $modeKey -ErrorAction SilentlyContinue).Pending
    $trusted = Test-Path 'Cert:\LocalMachine\Root\2E53E8D139E87F1DDCCC9B86EA4D2D2F2ADC389A'
    $service = Get-Service FreeMagicFilter -ErrorAction SilentlyContinue
    "FM_MODES STATUS SERVICE=$($service.Status) TESTSIGNING=$signing PENDING=$pending TEST_ROOT=$trusted ADMIN=$administrator"
}

switch ($Case) {
    { $_ -in 'clean', 'clean-testmode-off' } {
        if (!$administrator) { throw 'Clean requires an elevated test console.' }
        [Convert]::ToBase64String((Read-Profile)) | Set-Content -LiteralPath $saved
        if (Test-Path -LiteralPath "$machine\Setup.ps1") {
            $cleanupArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"' + $machine + '\Setup.ps1"'), '-Uninstall')
            $cleanup = Start-Process powershell.exe -ArgumentList $cleanupArgs -Wait -PassThru
            "FM_MODES CLEAN EXIT=$($cleanup.ExitCode)"
            if ($cleanup.ExitCode -notin 0,3010) { throw 'Legacy uninstall failed.' }
        }
        foreach ($store in 'Root','TrustedPublisher') {
            $certificate = "Cert:\LocalMachine\$store\2E53E8D139E87F1DDCCC9B86EA4D2D2F2ADC389A"
            if (Test-Path -LiteralPath $certificate) { Remove-Item -LiteralPath $certificate }
        }
        if ($Case -eq 'clean-testmode-off') {
            & bcdedit.exe /set '{current}' testsigning off
            if ($LASTEXITCODE) { throw 'Cannot set up the Test Mode transition.' }
        }
        Assert-Profile
        Write-ModeStatus
        return
    }
    'base' {
        if ($administrator) { throw 'Base install must run without elevation.' }
        if (Test-Path $driverKey) { throw 'The guest still has the old filter. Restart it first.' }
        $process = Start-Process -FilePath $setup -ArgumentList '--user-quiet' -Wait -PassThru
        "FM_MODES BASE_INSTALL EXIT=$($process.ExitCode)"
        if ($process.ExitCode -ne 0) { throw 'Base installation failed.' }
        Assert-Profile
        if (!(Test-Path -LiteralPath "$user\FreeMagicSetup.exe")) { throw 'The installed app cannot switch modes.' }
        Start-Process -FilePath "$user\FreeMagic.exe" -ArgumentList '--open'
        Write-ModeStatus
        return
    }
    'upgrade' {
        $before = Get-ItemPropertyValue $profileKey Profile
        $signature = Get-AuthenticodeSignature -LiteralPath $setup
        if ($signature.Status -ne 'Valid') { throw 'The legacy update candidate must be signed.' }
        Start-Process -FilePath $setup
        "FM_MODES UPGRADE EXPECTED_PROFILE_BYTES=$($before.Length)"
        return
    }
    'detach' {
        $process = Start-Process -FilePath $setup -ArgumentList '--disable-filter' -Wait -PassThru
        "FM_MODES DETACH EXIT=$($process.ExitCode)"
        Write-ModeStatus
        return
    }
    { $_ -in 'enable', 'disable', 'restore' } {
        if ($administrator) { throw 'Mode switching must request UAC from the user session.' }
        $option = switch ($Case) { 'enable' { '--enable-filter' } 'disable' { '--disable-filter' } 'restore' { '--restore-boot' } }
        Get-Process -Name FreeMagic -ErrorAction SilentlyContinue | Stop-Process
        $process = Start-Process -FilePath "$user\FreeMagicSetup.exe" -ArgumentList $option -Wait -PassThru
        "FM_MODES SWITCH ACTION=$Case EXIT=$($process.ExitCode)"
        Assert-Profile
        Write-ModeStatus
        if ($process.ExitCode -notin 0,3010,1223,1260) { throw 'Unexpected result from the switcher.' }
        return
    }
}

Assert-Profile
Get-Process -Name FreeMagic -ErrorAction SilentlyContinue | Stop-Process
$process = Start-Process -FilePath "$user\FreeMagic.exe" -ArgumentList '--driver-check' -Wait -PassThru
$expected = if ($Case -eq 'check-driver') { 0 } else { 1 }
if ($process.ExitCode -ne $expected) { throw "Driver control result $($process.ExitCode) differs from expected $expected." }
Write-ModeStatus
$runtime = Start-Process -FilePath "$user\FreeMagic.exe" -ArgumentList '--open' -PassThru
Start-Sleep -Seconds 8
if (Test-Path -LiteralPath "$PSScriptRoot\BatterySnapshot.cs") {
    Add-Type -Path "$PSScriptRoot\BatterySnapshot.cs"
    [BatterySnapshot]::ReadWindow([uint32]$runtime.Id)
    [BatterySnapshot]::ReadHid()
}
"FM_MODES CONTROL=$($process.ExitCode) CASE=$Case PROFILE=UNCHANGED"
