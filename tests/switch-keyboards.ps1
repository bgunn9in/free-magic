# Exercises the switch plan with mocked Windows operations. No elevation is used.
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot '..\installer\Switch-Keyboards.ps1'
$tokens = $null
$errors = $null
$scriptAst = [Management.Automation.Language.Parser]::ParseFile((Resolve-Path $source).Path, [ref]$tokens, [ref]$errors)
if ($errors) { throw ($errors -join "`n") }

foreach ($name in 'Get-Plan','Test-StartupCommand','Get-PendingSwitch','Save-PendingSwitch','Invoke-SwitchAction',
    'Invoke-SwitchWithRecovery','Get-PackageIdentity','Find-CachedInf','Get-BundleSetup',
    'Get-KeyboardNodes','Clear-PnpSnapshot','Test-UacCancellation') {
    $definition = $scriptAst.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $false)
    if (!$definition) { throw "Missing function: $name" }
    . ([scriptblock]::Create($definition.Extent.Text))
}

function Assert-Equal($Actual, $Expected) {
    if ($Actual -cne $Expected) { throw "Expected [$Expected], got [$Actual]." }
}

Assert-Equal (Test-UacCancellation ([InvalidOperationException]::new('cancelled', [ComponentModel.Win32Exception]::new(1223)))) $true
Assert-Equal (Test-UacCancellation ([ComponentModel.Win32Exception]::new(5))) $false

$apps = @{
    FreeMagic = @{ Exe = Join-Path $PSHOME 'powershell.exe'; Driver = 'FreeMagicFilter' }
    MagicUtilities = @{ Exe = Join-Path $PSHOME 'powershell.exe'; Driver = 'MagicKeyboard' }
}
$vendorService = 'MagicUtilitiesService'
$Lab = $false
$script:calls = [Collections.Generic.List[string]]::new()
$script:restartNeeded = $false
$script:changesStarted = $false
$script:requireRestart = $false
$script:requireRollbackRestart = $false
$script:failBackup = $false
$script:leavePending = $false
$script:failEnable = $false

function Get-Service { param($Name, $ErrorAction) @{ Status = 'Running' } }
function Get-Packages([string]$Kind) { [pscustomobject]@{ OriginalFileName = "$Kind.inf" } }
function Get-DriverSetting([string]$Kind) { @{ DeleteFlag = [int]$script:leavePending } }
function Find-LabCertificate([string]$Inf) { $null }
function Backup-Packages([string]$Kind) {
    $script:calls.Add("backup $Kind")
    if ($script:failBackup) { throw 'backup failed' }
}
function Disable-Program([string]$Kind) {
    $script:calls.Add("off $Kind")
    if ($script:requireRestart -or ($script:requireRollbackRestart -and $Kind -eq 'MagicUtilities')) {
        $script:restartNeeded = $true
    }
}
function Remove-LabTrust { $script:calls.Add('remove test trust') }
function Enable-Program([string]$Kind) {
    $script:calls.Add("on $Kind")
    if ($script:failEnable) { throw "control exchange failed for $Kind" }
}

if (!(Test-Path -LiteralPath $apps.FreeMagic.Exe)) {
    $apps.FreeMagic.Exe = (Get-Process -Id $PID).Path
    $apps.MagicUtilities.Exe = $apps.FreeMagic.Exe
}

foreach ($case in @(
    @('FreeMagic','backup MagicUtilities,off MagicUtilities,on FreeMagic'),
    @('MagicUtilities','backup FreeMagic,off FreeMagic,remove test trust,on MagicUtilities'),
    @('DisableFreeMagic','backup FreeMagic,off FreeMagic,remove test trust'),
    @('DisableMagicUtilities','backup MagicUtilities,off MagicUtilities'),
    @('Off','backup FreeMagic,backup MagicUtilities,off FreeMagic,off MagicUtilities,remove test trust')
)) {
    $script:calls.Clear()
    Invoke-SwitchAction $case[0]
    Assert-Equal ($script:calls -join ',') $case[1]
}

$script:calls.Clear()
$script:requireRestart = $true
Invoke-SwitchAction FreeMagic
Assert-Equal ($script:calls -join ',') 'backup MagicUtilities,off MagicUtilities'
Assert-Equal $script:restartNeeded $true

$script:calls.Clear()
$script:restartNeeded = $false
$script:requireRestart = $false
$script:leavePending = $true
Invoke-SwitchAction FreeMagic
Assert-Equal $script:calls.Count 0
Assert-Equal $script:restartNeeded $true

$script:calls.Clear()
$script:changesStarted = $false
$script:leavePending = $false
$script:failBackup = $true
try { Invoke-SwitchAction Off; throw 'missing backup error' }
catch { Assert-Equal $_.Exception.Message 'backup failed' }
Assert-Equal ($script:calls -join ',') 'backup FreeMagic'
Assert-Equal $script:changesStarted $false

$script:calls.Clear()
$script:failBackup = $false
$script:failEnable = $true
$script:restartNeeded = $false
$Action = 'FreeMagic'
try { Invoke-SwitchWithRecovery @('MagicUtilities'); throw 'missing rollback error' }
catch {
    if ($_.Exception.Message -notmatch 'Switch failed: control exchange failed for FreeMagic. Recovery failed: control exchange failed for MagicUtilities.') {
        throw
    }
}
Assert-Equal ($script:calls -join ',') 'backup MagicUtilities,off MagicUtilities,on FreeMagic,backup FreeMagic,off FreeMagic,remove test trust,on MagicUtilities'

$apps.FreeMagic.Exe = 'C:\Program Files\Free Magic A1843\FreeMagic.exe'
Assert-Equal (Test-StartupCommand FreeMagic '"C:\Program Files\Free Magic A1843\FreeMagic.exe" --startup') $true
Assert-Equal (Test-StartupCommand FreeMagic 'C:\Tools\myFreeMagic.exe') $false

$stateDirectory = Join-Path ([IO.Path]::GetTempPath()) ('FreeMagicSwitchTest-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stateDirectory | Out-Null
$pendingPath = Join-Path $stateDirectory 'pending.json'
function Get-BootMarker { 'boot-100' }
try {
    $Action = 'MagicUtilities'
    $script:calls.Clear()
    try { Invoke-SwitchWithRecovery @(); throw 'missing activation error' }
    catch { Assert-Equal $_.Exception.Message 'control exchange failed for MagicUtilities' }
    $rollbackCalls = 'backup FreeMagic,off FreeMagic,remove test trust,on MagicUtilities,backup MagicUtilities,off MagicUtilities'
    Assert-Equal ($script:calls -join ',') $rollbackCalls

    $script:calls.Clear()
    $script:requireRollbackRestart = $true
    Invoke-SwitchWithRecovery @()
    Assert-Equal ($script:calls -join ',') $rollbackCalls
    Assert-Equal $script:restartNeeded $true
    Assert-Equal (Get-PendingSwitch).Action 'DisableMagicUtilities'
    $script:requireRollbackRestart = $false
    $script:restartNeeded = $false

    $script:calls.Clear()
    $script:failBackup = $true
    try { Invoke-SwitchWithRecovery @(); throw 'missing backup error' }
    catch { Assert-Equal $_.Exception.Message 'backup failed' }
    Assert-Equal ($script:calls -join ',') 'backup FreeMagic'
    $script:failBackup = $false
    $script:failEnable = $false

    $Action = 'FreeMagic'
    $BundleDirectory = 'C:\QA\payload'
    $Lab = $true
    Save-PendingSwitch
    Assert-Equal (Get-PendingSwitch).Action 'FreeMagic'
    Assert-Equal (Get-PendingSwitch).Boot 'boot-100'
    Assert-Equal (Get-PendingSwitch).Bundle $BundleDirectory
    Assert-Equal (Get-PendingSwitch).Lab $true
    $Action = 'MagicUtilities'
    Save-PendingSwitch
    Assert-Equal (Get-PendingSwitch).Action 'MagicUtilities'

    $apps.FreeMagic.Inf = 'FreeMagicFilter.inf'
    $store = Join-Path $stateDirectory 'FreeMagic'
    $first = Join-Path $stateDirectory 'first'
    $second = Join-Path $stateDirectory 'second'
    New-Item -ItemType Directory -Path $store,$first,$second | Out-Null
    foreach ($root in $first,$second) {
        Set-Content (Join-Path $root $apps.FreeMagic.Inf) 'same INF'
        Set-Content (Join-Path $root 'FreeMagicFilter.cat') "catalog in $root"
        Set-Content (Join-Path $root 'FreeMagicFilter.sys') "driver in $root"
    }
    $testBackup = $scriptAst.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Backup-Packages'
    }, $false)
    . ([scriptblock]::Create($testBackup.Extent.Text))
    function Invoke-Pnp([string[]]$Arguments) {
        Assert-Equal $Arguments[0] '/export-driver'
        Copy-Item -LiteralPath $Arguments[1] -Destination $Arguments[2] -Recurse
    }
    $packages = foreach ($root in $first,$second) {
        [pscustomobject]@{ OriginalFileName = Join-Path $root $apps.FreeMagic.Inf; Driver = $root }
    }
    Backup-Packages FreeMagic $packages
    Assert-Equal (@(Get-ChildItem -LiteralPath $store -Directory).Count) 2
    $backup = Find-CachedInf FreeMagic
    Remove-Item -LiteralPath (Join-Path (Split-Path -Parent $backup) 'FreeMagicFilter.sys')
    try { Find-CachedInf FreeMagic; throw 'accepted a rollback without SYS' }
    catch { if ($_.Exception.Message -notmatch '^Incomplete driver package:') { throw } }
    try { Backup-Packages FreeMagic $packages; throw 'accepted an incomplete export' }
    catch { if ($_.Exception.Message -notmatch '^Incomplete driver package:') { throw } }

    $BundleDirectory = $stateDirectory
    foreach ($name in 'Setup.ps1','FreeMagic.exe') {
        $path = Join-Path $BundleDirectory $name
        Set-Content -LiteralPath $path 'substituted'
        try { Get-BundleSetup; throw "accepted loose $name" }
        catch { if ($_.Exception.Message -notmatch 'Loose setup and application files are rejected') { throw } }
        Remove-Item -LiteralPath $path
    }

    function Assert-TestSigning {}
    $powershell = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
    $publisher = (Get-AuthenticodeSignature -LiteralPath $powershell).SignerCertificate
    $certificate = Join-Path $BundleDirectory 'FreeMagic-Test.cer'
    [IO.File]::WriteAllBytes($certificate, $publisher.RawData)
    $labPublisher = (Get-FileHash -LiteralPath $certificate).Hash
    $readOnlyInstaller = Join-Path $BundleDirectory 'FreeMagicSetup.exe'
    Set-Content -LiteralPath $readOnlyInstaller 'invalid installer on read-only media'
    [IO.File]::SetAttributes($readOnlyInstaller, [IO.FileAttributes]::ReadOnly)
    try {
        try { Get-BundleSetup; throw 'accepted an unsigned installer' }
        catch { Assert-Equal $_.Exception.Message 'Unexpected installer publisher.' }
        Assert-Equal @(Get-ChildItem -LiteralPath $stateDirectory -Filter 'setup-*.exe').Count 0
    } finally {
        [IO.File]::SetAttributes($readOnlyInstaller, [IO.FileAttributes]::Normal)
        Get-ChildItem -LiteralPath $stateDirectory -File -Filter 'setup-*.exe' | ForEach-Object { $_.IsReadOnly = $false }
    }
} finally {
    Get-ChildItem -LiteralPath $stateDirectory -File -Recurse | Remove-Item
    Get-ChildItem -LiteralPath $stateDirectory -Directory -Recurse |
        Sort-Object { $_.FullName.Length } -Descending | Remove-Item
    Remove-Item -LiteralPath $stateDirectory
}

$script:scans = 0
function Get-PnpDevice {
    param([switch]$PresentOnly)
    $script:scans++
    [pscustomobject]@{ InstanceId = 'USB\VID_05AC&PID_026C&MI_01\Fixture' }
}
Clear-PnpSnapshot
Assert-Equal @(Get-KeyboardNodes).Count 1
Assert-Equal @(Get-KeyboardNodes).Count 1
Assert-Equal $script:scans 1
Clear-PnpSnapshot
Assert-Equal @(Get-KeyboardNodes).Count 1
Assert-Equal $script:scans 2

$getPackages = $scriptAst.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-Packages'
}, $false)
. ([scriptblock]::Create($getPackages.Extent.Text))
$apps.FreeMagic.Provider = 'Free Magic'
$apps.MagicUtilities.Provider = 'Magic Utilities Pty Ltd'
$apps.MagicUtilities.Inf = 'MagicKeyboard.inf'
function Get-WindowsDriver {
    param([switch]$Online)
    $script:scans++
    [pscustomobject]@{ Driver = 'oem1.inf'; ProviderName = 'Free Magic'; OriginalFileName = 'C:\Fixture\FreeMagicFilter.inf' }
    [pscustomobject]@{ Driver = 'oem2.inf'; ProviderName = 'Magic Utilities Pty Ltd'; OriginalFileName = 'C:\Fixture\MagicKeyboard.inf' }
}
Clear-PnpSnapshot
Assert-Equal (Get-Packages FreeMagic).Driver 'oem1.inf'
Assert-Equal (Get-Packages MagicUtilities).Driver 'oem2.inf'
Assert-Equal $script:scans 3
'Keyboard switch plan, reboot and failure tests passed.'
