param([Parameter(Mandatory)][string]$Verifier)

$ErrorActionPreference = 'Stop'
$root = (New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString()))).FullName
$folders = @()
$lease = $null
try {
    foreach ($name in 'abandoned', 'owned', 'running', 'unrelated') {
        $folder = New-Item -ItemType Directory -Path (Join-Path $root ('FreeMagic-' + [guid]::NewGuid().ToString('B')))
        $folders += $folder.FullName
        $exe = Join-Path $folder.FullName 'FreeMagicSetup.exe'
        $marker = Join-Path $folder.FullName 'Owner'
        New-Item -ItemType File -Path $exe | Out-Null
        if ($name -ne 'unrelated') { New-Item -ItemType File -Path $marker | Out-Null }
        if ($name -eq 'owned') { $lease = [IO.File]::Open($marker, 'Open', 'Write', 'None') }
        if ($name -eq 'running') { $running = [IO.File]::Open($exe, 'Open', 'Read', 'Read') }
    }
    $start = [Diagnostics.ProcessStartInfo]::new($Verifier, 'cleanup')
    $start.UseShellExecute = $false
    $start.EnvironmentVariables['TMP'] = $root
    $start.EnvironmentVariables['TEMP'] = $root
    $run = {
        $process = [Diagnostics.Process]::Start($start)
        try {
            $process.WaitForExit()
            if ($process.ExitCode -ne 0) { throw "Cleanup returned $($process.ExitCode)" }
        } finally { $process.Dispose() }
    }
    & $run
    if ((Test-Path -LiteralPath $folders[0]) -or !(Test-Path -LiteralPath $folders[1]) -or
        !(Test-Path -LiteralPath $folders[2]) -or !(Test-Path -LiteralPath $folders[3])) {
        throw 'Cleanup did not distinguish the abandoned package from the other folders'
    }
    $lease.Dispose()
    $running.Dispose()
    & $run
    if ((Test-Path -LiteralPath $folders[1]) -or (Test-Path -LiteralPath $folders[2]) -or
        !(Test-Path -LiteralPath $folders[3])) {
        throw 'Cleanup did not recover the remaining abandoned packages'
    }
} finally {
    if ($lease) { $lease.Dispose() }
    if ($running) { $running.Dispose() }
    foreach ($folder in $folders) {
        if (Test-Path -LiteralPath $folder) {
            foreach ($name in 'Owner', 'FreeMagicSetup.exe') {
                $file = Join-Path $folder $name
                if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
            }
            Remove-Item -LiteralPath $folder
        }
    }
    Remove-Item -LiteralPath $root
}
