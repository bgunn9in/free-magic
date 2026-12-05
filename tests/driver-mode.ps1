$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\installer\DriverMode.ps1')

# Exercise the boot transaction without touching BCD or the registry.
$bcd = 'Invoke-TestBcd'
$state = @{}
$boot = [datetime]'2026-01-01'
$secure = $false
$firmwareReadFails = $false
$signing = $false
$enabled = $false
$magic = $false
$commands = [Collections.Generic.List[string]]::new()
function Get-CimInstance { @{ LastBootUpTime = $script:boot } }
function Get-ModeValue([string]$Name) { $script:state[$Name] }
function Test-ModeTestSigning { $script:signing }
function Get-ItemProperty { param($LiteralPath, $ErrorAction) @{} }
function Confirm-SecureBootUEFI {
    [CmdletBinding()]
    param()
    if ($script:firmwareReadFails) {
        $errorRecord = [Management.Automation.ErrorRecord]::new(
            [InvalidOperationException]::new('Variable is undefined'), 'GetFWVarFailed', 'ResourceUnavailable', $null)
        $PSCmdlet.ThrowTerminatingError($errorRecord)
    }
    $script:secure
}
function Get-FreeMagicDriver { if ($script:enabled) { @{ Driver = 'oem17.inf' } } }
function Test-Path { param($LiteralPath) ($LiteralPath -eq $modeKey -and $script:state.Count -gt 0) -or
    ($LiteralPath -eq $service -and $script:enabled) -or
    ($LiteralPath -eq 'HKLM:\SYSTEM\CurrentControlSet\Services\MagicKeyboard' -and $script:magic) }
function New-Item {
    param($Path, [switch]$Force)
    if ($Force) { $script:state.Clear() }
}
function Set-ItemProperty { param($LiteralPath, $Name, $Value) $script:state[$Name] = $Value }
function Remove-ItemProperty {
    param($LiteralPath, $Name, $ErrorAction)
    foreach ($item in $Name) { $script:state.Remove($item) }
}
function Invoke-TestBcd {
    $script:commands.Add(($args -join ' '))
    $script:LASTEXITCODE = 0
    if ($args[0] -eq '/enum') { 'testsigning No' }
}
function Assert-Equal($Actual, $Expected) {
    if ($Actual -cne $Expected) { throw "Expected [$Expected], got [$Actual]." }
}

$secure = $true
Assert-Equal (Test-ModeSecureBoot) $true
$secure = $false
Assert-Equal (Test-ModeSecureBoot) $false
$firmwareReadFails = $true
Assert-Equal (Test-ModeSecureBoot) $false
$firmwareReadFails = $false

$secure = $true
Assert-Equal (Invoke-DriverMode 'Enable') 1260
$secure = $false
$magic = $true
Assert-Equal (Invoke-DriverMode 'Enable') 183
$magic = $false
Assert-Equal $state.Count 0
Assert-Equal $commands.Count 0

$state['OriginalTestSigning'] = 'off'
Assert-Equal (Invoke-DriverMode 'RestoreBoot') 3010
Assert-Equal $state.Pending 'RestoreBoot'
Assert-Equal $commands[0] '/set {current} testsigning off'
Assert-Equal (Invoke-DriverMode 'RestoreBoot') 3010
Assert-Equal $commands.Count 1
$boot = $boot.AddDays(1)
Assert-Equal (Invoke-DriverMode 'RestoreBoot') 0
Assert-Equal $state.ContainsKey('Pending') $false
Assert-Equal $state.ContainsKey('OriginalTestSigning') $false

$enabled = $true
$state['OriginalTestSigning'] = 'absent'
Assert-Equal (Invoke-DriverMode 'RestoreBoot') 170
Assert-Equal $commands.Count 1
$enabled = $false
Assert-Equal (Invoke-DriverMode 'RestoreBoot') 3010
Assert-Equal $commands[1] '/deletevalue {current} testsigning'

'Driver mode boot ownership, reboot and restore tests passed.'
