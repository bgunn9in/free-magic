[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$DriverDirectory,
    [string]$SignTool
)

$ErrorActionPreference = 'Stop'
$driver = (Resolve-Path -LiteralPath $DriverDirectory).Path
$inf = Join-Path $driver 'FreeMagicFilter.inf'
$sys = Join-Path $driver 'FreeMagicFilter.sys'
$cat = Join-Path $driver 'FreeMagicFilter.cat'
foreach ($file in @($inf, $sys, $cat)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing driver file: $file" }
}

$signature = Get-AuthenticodeSignature -LiteralPath $cat
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch
    '(?:^|,\s*)CN=Microsoft Windows Hardware Compatibility Publisher(?:,|$)') {
    throw 'The catalog must have a valid Microsoft hardware publisher signature.'
}

if (!$SignTool) {
    $kit = Get-ItemPropertyValue 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' KitsRoot10
    $SignTool = Join-Path $kit 'bin\10.0.26100.0\x64\signtool.exe'
}
if (!(Test-Path -LiteralPath $SignTool -PathType Leaf)) { throw 'Supply the Windows SDK SignTool path.' }
foreach ($file in @($inf, $sys)) {
    & $SignTool verify /kp /v /c $cat $file
    if ($LASTEXITCODE -ne 0) { throw "Kernel-mode catalog verification failed for $file." }
}

if (!(Confirm-SecureBootUEFI)) { throw 'Secure Boot is disabled on the test system.' }
$guard = Get-CimInstance -Namespace root\Microsoft\Windows\DeviceGuard -ClassName Win32_DeviceGuard
if ($guard.VirtualizationBasedSecurityStatus -ne 2 -or !(2 -in $guard.SecurityServicesRunning)) {
    throw 'Memory integrity (HVCI) is not running on the test system.'
}
$boot = & bcdedit.exe /enum '{current}'
if ($LASTEXITCODE -ne 0) { throw 'Run the release check from an elevated PowerShell.' }
if ($boot -match '(?i)^\s*(testsigning|nointegritychecks)\s+(?!(?:No|Off|Нет|Выкл)\s*$)\S+') {
    throw 'The current boot entry changes driver signature enforcement.'
}

$loaded = Get-CimInstance Win32_SystemDriver -Filter "Name='FreeMagicFilter'"
if (!$loaded -or $loaded.State -ne 'Running') { throw 'FreeMagicFilter is not loaded.' }
$systemDriver = [Environment]::ExpandEnvironmentVariables($loaded.PathName.Trim('"'))
if ($systemDriver.StartsWith('\SystemRoot\', [StringComparison]::OrdinalIgnoreCase)) {
    $systemDriver = Join-Path $env:SystemRoot $systemDriver.Substring(12)
}
if ($systemDriver.StartsWith('\??\', [StringComparison]::Ordinal)) {
    $systemDriver = $systemDriver.Substring(4)
}
if (![IO.Path]::IsPathRooted($systemDriver)) {
    $systemDriver = Join-Path $env:SystemRoot $systemDriver
}
$hash = (Get-FileHash -LiteralPath $sys).Hash
if ((Get-FileHash -LiteralPath $systemDriver).Hash -ne $hash) { throw 'The loaded driver path has a different SYS hash.' }

[pscustomobject]@{
    Package = $driver
    Signer = $signature.SignerCertificate.Subject
    SHA256 = $hash
    SecureBoot = $true
    MemoryIntegrity = $true
    DriverRunning = $true
}
