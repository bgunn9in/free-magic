param([ValidateSet('clean', 'update', 'uninstall')][string]$Mode)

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

try {
    $initial = Read-Profile
    $exe = Join-Path $program 'FreeMagic.exe'
    if ($Mode -eq 'clean') {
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
