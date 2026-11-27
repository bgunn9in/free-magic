using namespace System.Security.Cryptography
using namespace System.Security.Cryptography.X509Certificates

param(
    [string]$WdkRoot = (Join-Path $PSScriptRoot '..\build\wdk\kit\c'),
    [switch]$ObserveTransport,
    [switch]$PreviewUsb,
    [switch]$Runtime,
    [switch]$TestSign,
    [ValidatePattern('^[0-9a-fA-F]{40}$')][string]$TestCertificateThumbprint
)

$ErrorActionPreference = 'Stop'
$WdkRoot = (Resolve-Path -LiteralPath $WdkRoot).Path
$kitVersion = '10.0.26100.0'
$wdfVersion = '1.15'
$sdkRoot = Get-ItemPropertyValue -LiteralPath 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' -Name KitsRoot10
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {
    throw 'Visual Studio 2022 with the C++ x64 build tools is required.'
}
$msvcVersion = (Get-Content -LiteralPath (Join-Path $vs 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -TotalCount 1).Trim()
$msvc = Join-Path $vs "VC\Tools\MSVC\$msvcVersion"
$toolBin = Join-Path $msvc 'bin\Hostx64\x64'
$kernelHeader = Join-Path $WdkRoot "Include\$kitVersion\km\ntddk.h"
$sharedHeaders = Join-Path $sdkRoot "Include\$kitVersion\shared"
if (!(Test-Path -LiteralPath $kernelHeader) -or !(Test-Path -LiteralPath (Join-Path $sharedHeaders 'ntdef.h'))) {
    throw 'Use the x64 WDK 26100 content root and install the matching Windows SDK 26100.'
}

$inf = Join-Path $PSScriptRoot 'FreeMagicFilter.inf'
& (Join-Path $WdkRoot "tools\$kitVersion\x64\infverif.exe") /w /v $inf
if ($LASTEXITCODE -ne 0) { throw "InfVerif failed with exit code $LASTEXITCODE." }

$workspace = Split-Path $PSScriptRoot -Parent
$output = Join-Path $workspace "build\driver\x64\Release\local-$([guid]::NewGuid())"
$package = Join-Path $output 'package'
New-Item -ItemType Directory -Path $package -Force | Out-Null
$sys = Join-Path $package 'FreeMagicFilter.sys'
$includes = @(
    (Join-Path $WdkRoot "Include\$kitVersion\km\crt")
    (Join-Path $WdkRoot "Include\$kitVersion\km")
    (Join-Path $WdkRoot "Include\wdf\kmdf\$wdfVersion")
    $sharedHeaders
    (Join-Path $msvc 'include')
) | ForEach-Object { '/external:I' + $_ }
$defines = @()
if ($Runtime -and $PreviewUsb) { throw 'Choose either -Runtime or -PreviewUsb.' }
if ($ObserveTransport -or $PreviewUsb -or $Runtime) {
    $defines += '/DFREE_MAGIC_OBSERVE_TRANSPORT'
}
if ($PreviewUsb) {
    $defines += '/DFREE_MAGIC_PREVIEW_USB'
}
if ($Runtime) {
    $defines += '/DFREE_MAGIC_RUNTIME'
}

$sources = @((Join-Path $PSScriptRoot 'FreeMagicFilter.cpp'))
if ($Runtime) {
    $sources += (Join-Path $workspace 'src/key_mapping.cpp'), (Join-Path $workspace 'src/report_mapper.cpp')
}
& (Join-Path $toolBin 'cl.exe') /nologo /c /kernel /std:c++20 /O2 /GS /Zl /W4 /WX /external:W0 /guard:cf `
    /D_AMD64_ /DAMD64 /D_WIN64 /DWIN64 /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=0x0A00000B @includes @defines `
    "/Fo$output\" @sources
if ($LASTEXITCODE -ne 0) { throw "cl.exe failed with exit code $LASTEXITCODE." }
$objects = @($sources | ForEach-Object { Join-Path $output ([IO.Path]::GetFileNameWithoutExtension($_) + '.obj') })

$km = Join-Path $WdkRoot "Lib\$kitVersion\km\x64"
$wdf = Join-Path $WdkRoot "Lib\wdf\kmdf\x64\$wdfVersion"
$libs = @(
    (Join-Path $km 'BufferOverflowFastFailK.lib')
    (Join-Path $km 'ntoskrnl.lib')
    (Join-Path $km 'hal.lib')
    (Join-Path $km 'wmilib.lib')
    (Join-Path $wdf 'WdfLdr.lib')
    (Join-Path $wdf 'WdfDriverEntry.lib')
)
& (Join-Path $toolBin 'link.exe') /NOLOGO /kernel /SUBSYSTEM:NATIVE /DRIVER /ENTRY:FxDriverEntry `
    /NODEFAULTLIB /MANIFEST:NO /MACHINE:X64 /GUARD:CF /DYNAMICBASE /NXCOMPAT "/OUT:$sys" @objects @libs
if ($LASTEXITCODE -ne 0) { throw "link.exe failed with exit code $LASTEXITCODE." }

Copy-Item -LiteralPath $inf -Destination $package
$testKeyPath = $null
$testRsa = $null
$testCert = $null
$testSigning = $TestSign -or $TestCertificateThumbprint
try {
    if ($TestCertificateThumbprint) {
        $testCert = Get-Item -LiteralPath "Cert:\CurrentUser\My\$TestCertificateThumbprint"
        $now = Get-Date
        if (!$testCert.HasPrivateKey -or $now -lt $testCert.NotBefore -or $now -ge $testCert.NotAfter -or
            $testCert.EnhancedKeyUsageList.ObjectId -notcontains '1.3.6.1.5.5.7.3.3') {
            throw 'The test certificate needs a private key, a valid date range, and the Code Signing usage.'
        }
        $testSignArguments = @('/s', 'My', '/sha1', $TestCertificateThumbprint)
    } elseif ($TestSign) {
        $testRsa = [RSACng]::new(2048)
        $request = [CertificateRequest]::new('CN=Free Magic VM Test', $testRsa, [HashAlgorithmName]::SHA256, [RSASignaturePadding]::Pkcs1)
        $usages = [OidCollection]::new()
        [void]$usages.Add([Oid]::new('1.3.6.1.5.5.7.3.3'))
        $request.CertificateExtensions.Add([X509EnhancedKeyUsageExtension]::new($usages, $false))
        $request.CertificateExtensions.Add([X509KeyUsageExtension]::new([X509KeyUsageFlags]::DigitalSignature, $true))
        $now = [DateTimeOffset]::UtcNow
        $testCert = $request.CreateSelfSigned($now.AddMinutes(-5), $now.AddDays(90))
        $testKeyPath = Join-Path ([IO.Path]::GetTempPath()) "FreeMagic-$([guid]::NewGuid()).pfx"
        $testKeyPassword = [guid]::NewGuid().ToString('N')
        [IO.File]::WriteAllBytes($testKeyPath, $testCert.Export([X509ContentType]::Pfx, $testKeyPassword))
        $testSignArguments = @('/f', $testKeyPath, '/p', $testKeyPassword)
    }
    if ($testSigning) {
        $signTool = Join-Path $sdkRoot "bin\$kitVersion\x64\signtool.exe"
        & $signTool sign /fd sha256 @testSignArguments $sys
        if ($LASTEXITCODE -ne 0) { throw 'The driver test signature failed.' }
    }

    & (Join-Path $WdkRoot "bin\$kitVersion\x86\Inf2Cat.exe") "/driver:$package" '/os:10_CO_X64,10_NI_X64,10_GE_X64'
    if ($LASTEXITCODE -ne 0) { throw "Inf2Cat failed with exit code $LASTEXITCODE." }

    if ($testSigning) {
        $catalog = Join-Path $package 'FreeMagicFilter.cat'
        & $signTool sign /fd sha256 @testSignArguments $catalog
        if ($LASTEXITCODE -ne 0) { throw 'The catalog test signature failed.' }
        [IO.File]::WriteAllBytes((Join-Path $package 'FreeMagic-Test.cer'), $testCert.RawData)
    }
} finally {
    if ($testKeyPath) { [IO.File]::Delete($testKeyPath) }
    if ($testCert) { $testCert.Dispose() }
    if ($testRsa) { $testRsa.Dispose() }
}

if ($ObserveTransport -or $PreviewUsb -or $Runtime) { Write-Output 'Transport observation enabled.' }
if ($PreviewUsb) { Write-Output 'USB test remapping enabled.' }
if ($Runtime) { Write-Output 'USB and Bluetooth profile support enabled.' }
if ($testSigning) {
    Write-Output "Test-signed VM driver package at $package"
} else {
    Write-Output "Unsigned driver package at $package"
}
