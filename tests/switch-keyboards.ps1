# Exercises the switch plan with mocked Windows operations. No elevation is used.
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot '..\installer\Switch-Keyboards.ps1'
$tokens = $null
$errors = $null
$scriptAst = [Management.Automation.Language.Parser]::ParseFile((Resolve-Path $source).Path, [ref]$tokens, [ref]$errors)
if ($errors) { throw ($errors -join "`n") }

foreach ($name in 'Get-Plan','Test-StartupCommand','Get-PendingSwitch','Save-PendingSwitch','Invoke-SwitchAction') {
    $definition = $scriptAst.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $false)
    if (!$definition) { throw "Missing function: $name" }
    . ([scriptblock]::Create($definition.Extent.Text))
}

function Assert-Equal($Actual, $Expected) {
    if ($Actual -cne $Expected) { throw "Expected [$Expected], got [$Actual]." }
}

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
$script:failBackup = $false
$script:leavePending = $false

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
    if ($script:requireRestart) { $script:restartNeeded = $true }
}
function Remove-LabTrust { $script:calls.Add('remove test trust') }
function Enable-Program([string]$Kind) { $script:calls.Add("on $Kind") }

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

$apps.FreeMagic.Exe = 'C:\Program Files\Free Magic A1843\FreeMagic.exe'
Assert-Equal (Test-StartupCommand FreeMagic '"C:\Program Files\Free Magic A1843\FreeMagic.exe" --startup') $true
Assert-Equal (Test-StartupCommand FreeMagic 'C:\Tools\myFreeMagic.exe') $false

$stateDirectory = Join-Path ([IO.Path]::GetTempPath()) ('FreeMagicSwitchTest-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stateDirectory | Out-Null
$pendingPath = Join-Path $stateDirectory 'pending.json'
function Get-BootMarker { 'boot-100' }
try {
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
} finally {
    foreach ($path in $pendingPath, (Join-Path $stateDirectory 'pending.new')) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    Remove-Item -LiteralPath $stateDirectory
}
'Keyboard switch plan, reboot and failure tests passed.'
