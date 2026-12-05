$modeKey = 'HKLM:\SOFTWARE\FreeMagic\DriverMode'
$publisher = 'EF241F6BB9CE26BC3E34973ED183D2078C372C30699569085293A06C45C4F5F1'
$bcd = Join-Path $env:SystemRoot 'System32\bcdedit.exe'
$modeCertutil = Join-Path $env:SystemRoot 'System32\certutil.exe'
$service = 'HKLM:\SYSTEM\CurrentControlSet\Services\FreeMagicFilter'

function Get-ModeValue([string]$Name) {
    (Get-ItemProperty -LiteralPath $modeKey -ErrorAction SilentlyContinue).$Name
}

function Test-ModeTestSigning {
    (Get-ItemPropertyValue -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Control' -Name SystemStartOptions) -match '(?i)\bTESTSIGNING\b'
}

function Test-ModeSecureBoot {
    $state = Get-ItemProperty -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Control\SecureBoot\State' -ErrorAction SilentlyContinue
    if ($state.UEFISecureBootEnabled -eq 1) { return $true }
    try { return (Confirm-SecureBootUEFI) } catch {
        # Some UEFI guests expose no SecureBoot variable. BCDEdit still enforces the boot policy.
        if ($_.FullyQualifiedErrorId -notmatch '^(GetFWVarFailed|CmdletNotSupported)(,|$)') { throw }
        return $false
    }
}

function Set-ModePending([string]$Action) {
    Set-ItemProperty -LiteralPath $modeKey -Name Pending -Value $Action
    Set-ItemProperty -LiteralPath $modeKey -Name Boot -Value $script:modeBoot
}

function Clear-ModePending {
    foreach ($name in 'Pending','Boot') {
        if ($null -ne (Get-ModeValue $name)) { Remove-ItemProperty -LiteralPath $modeKey -Name $name }
    }
}

function Test-ModeTrust([string]$Name, [string]$Thumbprint) {
    $store = [Security.Cryptography.X509Certificates.X509Store]::new($Name, 'LocalMachine')
    try {
        $store.Open('ReadOnly')
        return $store.Certificates.Find('FindByThumbprint', $Thumbprint, $false).Count -gt 0
    } finally { $store.Close() }
}

function Remove-ModeTrust {
    foreach ($store in 'Root','TrustedPublisher') {
        $owned = Get-ModeValue $store
        if ($owned -match '^[A-Fa-f0-9]{40}$') {
            if (Test-ModeTrust $store $owned) {
                & $modeCertutil -delstore $store $owned | Out-Host
                if ($LASTEXITCODE) { throw "Could not remove the Free Magic test certificate from $store ($LASTEXITCODE)." }
            }
            Remove-ItemProperty -LiteralPath $modeKey -Name $store
        }
    }
}

function Remove-ModeFilter {
    foreach ($package in Get-FreeMagicDriver) {
        Invoke-PnpUtil @('/delete-driver', $package.Driver, '/uninstall')
    }
    if (!$script:reboot -and (Test-Path -LiteralPath $service)) {
        & "$env:SystemRoot\System32\sc.exe" delete FreeMagicFilter | Out-Host
        if ($LASTEXITCODE -notin 0,1060,1072) { throw "FreeMagicFilter service removal failed ($LASTEXITCODE)." }
        if (Test-Path -LiteralPath $service) { $script:reboot = $true }
    }
}

function Invoke-DriverMode([string]$Action) {
    $script:modeBoot = (Get-CimInstance Win32_OperatingSystem).LastBootUpTime.ToUniversalTime().ToString('o')
    $pending = Get-ModeValue 'Pending'
    if ($pending -and (Get-ModeValue 'Boot') -eq $script:modeBoot) { return 3010 }
    if ($pending -and $pending -ne $Action) { return 170 }
    if ($Action -eq 'Enable') {
        if (Test-Path 'HKLM:\SYSTEM\CurrentControlSet\Services\MagicKeyboard') { return 183 }
        $testSigning = Test-ModeTestSigning
        if (!$testSigning) {
            if (Test-ModeSecureBoot) { return 1260 }
            if ($pending) { return 31 }
        }
    }
    if (!(Test-Path -LiteralPath $modeKey)) { New-Item -Path $modeKey -Force | Out-Null }

    if ($Action -eq 'RestoreBoot') {
        if ((Get-FreeMagicDriver) -or (Test-Path -LiteralPath $service)) { return 170 }
        if ($pending) {
            if (Test-ModeTestSigning) { return 31 }
            Remove-ItemProperty -LiteralPath $modeKey -Name OriginalTestSigning -ErrorAction SilentlyContinue
            Clear-ModePending
            return 0
        }
        $prior = Get-ModeValue 'OriginalTestSigning'
        if ($null -eq $prior) { return 0 }
        if ($prior -eq 'absent') { & $bcd /deletevalue '{current}' testsigning | Out-Host }
        else { & $bcd /set '{current}' testsigning off | Out-Host }
        if ($LASTEXITCODE) { return 31 }
        Set-ModePending 'RestoreBoot'
        return 3010
    }
    if ($Action -eq 'Disable') {
        Remove-ModeFilter
        if ($script:reboot) {
            Set-ModePending 'Disable'
            return 3010
        }
        Remove-ModeTrust
        if ($null -ne (Get-ModeValue 'Enabled')) { Remove-ItemProperty -LiteralPath $modeKey -Name Enabled }
        Clear-ModePending
        return 0
    }

    $inf = Join-Path $PSScriptRoot 'Driver\FreeMagicFilter.inf'
    $certificatePath = Join-Path $PSScriptRoot 'Driver\FreeMagic-Test.cer'
    $catalog = Join-Path $PSScriptRoot 'Driver\FreeMagicFilter.cat'
    $certificate = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certificatePath)
    $hash = [Security.Cryptography.SHA256]::Create()
    try { $pin = [BitConverter]::ToString($hash.ComputeHash($certificate.RawData)).Replace('-', '') }
    finally { $hash.Dispose() }
    if ($pin -ne $publisher) { return 13 }
    if (!$testSigning) {
        $current = & $bcd /enum '{current}'
        if ($LASTEXITCODE) { return 31 }
        $prior = if ($current -match '(?i)^\s*testsigning\s+') { 'off' } else { 'absent' }
        if ($null -eq (Get-ModeValue 'OriginalTestSigning')) {
            Set-ItemProperty -LiteralPath $modeKey -Name OriginalTestSigning -Value $prior
        }
        & $bcd /set '{current}' testsigning on | Out-Host
        if ($LASTEXITCODE) {
            Remove-ItemProperty -LiteralPath $modeKey -Name OriginalTestSigning -ErrorAction SilentlyContinue
            return 31
        }
        Set-ModePending 'Enable'
        return 3010
    }

    $previous = @(Get-FreeMagicDriver | ForEach-Object Driver)
    try {
        foreach ($store in 'Root','TrustedPublisher') {
            if (Test-ModeTrust $store $certificate.Thumbprint) { continue }
            Set-ItemProperty -LiteralPath $modeKey -Name $store -Value $certificate.Thumbprint
            & $modeCertutil -f -addstore $store $certificatePath | Out-Host
            if ($LASTEXITCODE) {
                throw "Could not import the Free Magic test certificate into $store ($LASTEXITCODE)."
            }
        }
        $signature = Get-AuthenticodeSignature -LiteralPath $catalog
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Thumbprint -ne $certificate.Thumbprint) {
            throw 'The test driver catalog signature is invalid.'
        }
        $application = Join-Path $PSScriptRoot 'FreeMagic.exe'
        if (!$pending -or !(Get-FreeMagicDriver)) {
            Invoke-PnpUtil @('/add-driver', $inf, '/install') -verifyUnchangedInf $inf
        }
        if ($script:reboot) {
            Set-ModePending 'Enable'
            return 3010
        }
        Confirm-DriverControl $application
        Set-ItemProperty -LiteralPath $modeKey -Name Enabled -Type DWord -Value 1
        Clear-ModePending
        return 0
    } catch {
        $failure = $_
        if (!$previous.Count -or $pending -eq 'Enable') {
            Remove-ModeFilter
            if ($script:reboot) {
                Set-ModePending 'Disable'
                Write-Warning "Driver activation failed. Restart Windows to complete rollback. $failure"
                return 3010
            }
            Remove-ModeTrust
            if ($null -ne (Get-ModeValue 'Enabled')) { Remove-ItemProperty -LiteralPath $modeKey -Name Enabled }
        }
        Clear-ModePending
        throw $failure
    }
}
