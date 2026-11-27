$ErrorActionPreference = 'Stop'

Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;

public static class BatteryWindow {
    public delegate bool Child(IntPtr window, IntPtr data);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string type, string caption);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr window, Child callback, IntPtr data);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr window, uint command);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    static extern IntPtr SendMessageTimeout(IntPtr window, uint message, IntPtr count, StringBuilder text, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr window, uint message, IntPtr command, IntPtr data);

    public static string Text(IntPtr window) {
        var result = new StringBuilder(256);
        IntPtr ignored;
        return SendMessageTimeout(window, 13, (IntPtr)result.Capacity, result, 2, 1000, out ignored) == IntPtr.Zero ? "" : result.ToString();
    }
    public static bool Contains(IntPtr window, string text) {
        bool found = false;
        EnumChildWindows(window, (child, data) => {
            found = Text(child).Contains(text);
            return !found;
        }, IntPtr.Zero);
        return found;
    }
    public static void Command(IntPtr window, int command) {
        if (window == IntPtr.Zero || !PostMessage(window, 273, (IntPtr)command, IntPtr.Zero))
            throw new InvalidOperationException("Could not send test window command");
    }
}
'@

function Wait-For([string]$Name, [scriptblock]$Check) {
    $deadline = [DateTime]::UtcNow.AddSeconds(38)
    do {
        if (& $Check) { return }
        Start-Sleep -Milliseconds 250
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Name"
}

function Get-Main { [BatteryWindow]::FindWindow('FreeMagicA1843Settings', 'Free Magic') }

function Open-App {
    Start-Process -FilePath "$PSScriptRoot\Settings.exe" -ArgumentList '--open'
    Wait-For 'Free Magic window' { (Get-Main) -ne [IntPtr]::Zero }
}

function Close-App {
    $main = Get-Main
    if ($main -ne [IntPtr]::Zero) {
        [BatteryWindow]::Command($main, 201)
        Wait-For 'application exit' { (Get-Main) -eq [IntPtr]::Zero }
    }
}

function Find-Alert([string]$Title) {
    $dialog = [BatteryWindow]::FindWindow('#32770', $Title)
    if ($dialog -ne [IntPtr]::Zero -and [BatteryWindow]::GetWindow($dialog, 4) -eq (Get-Main)) { return $dialog }
    return [IntPtr]::Zero
}

function Wait-Alert([string]$Title, [int]$Percent) {
    Wait-For "$Title at $Percent%" {
        $dialog = Find-Alert $Title
        $dialog -ne [IntPtr]::Zero -and [BatteryWindow]::Text([BatteryWindow]::GetDlgItem($dialog, 391)).Contains("$Percent%")
    }
    Find-Alert $Title
}

$settings = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Software\FreeMagic\KeyboardA1843')
$names = 'UseIni', 'Language', 'BatteryAlerts', 'BatteryReminders'
$previous = @{}
foreach ($name in $names) { $previous[$name] = $settings.GetValue($name) }
$low = 'A1843 battery low'
try {
    Close-App
    $settings.SetValue('UseIni', 0, 'DWord')
    $settings.SetValue('Language', 1, 'DWord')
    $settings.SetValue('BatteryAlerts', [byte[]](1, 5, 10, 100, 7, 0), 'Binary')
    $settings.DeleteValue('BatteryReminders', $false)
    Open-App
    Wait-For 'ready USB and baseline 61%' {
        [BatteryWindow]::Contains((Get-Main), '61%') -and [BatteryWindow]::Contains((Get-Main), 'Free Magic filter active')
    }
    'FM_BATTERY_READY 10'
    $alert = Wait-Alert $low 10
    [BatteryWindow]::Command($alert, 392)
    Wait-For 'persisted low-charge reminder' { $null -ne $settings.GetValue('BatteryReminders') }
    $reminders = $settings.GetValue('BatteryReminders')
    $due = [DateTime]::FromFileTimeUtc([BitConverter]::ToInt64($reminders, 8))
    $minutes = ($due - [DateTime]::UtcNow).TotalMinutes
    if ($minutes -lt 14 -or $minutes -gt 15) { throw 'Snooze is not 15 minutes' }
    'FM_BATTERY LOW=10 SNOOZE=15'
    Close-App
    Open-App
    Wait-For 'low level after restarting' { [BatteryWindow]::Contains((Get-Main), '10%') }
    Start-Sleep -Seconds 2
    if ((Find-Alert $low) -ne [IntPtr]::Zero -or [BitConverter]::ToInt64($settings.GetValue('BatteryReminders'), 8) -ne $due.ToFileTimeUtc()) {
        throw 'The snoozed dialog was displayed early or lost the reminder after restart'
    }
    'FM_BATTERY RESTART_SNOOZE=1'
    Close-App
    [BitConverter]::GetBytes([long]([DateTime]::UtcNow.AddSeconds(-1).ToFileTimeUtc())).CopyTo($reminders, 8)
    $settings.SetValue('BatteryReminders', $reminders, 'Binary')
    Open-App
    [BatteryWindow]::Command((Wait-Alert $low 10), 393)
    Wait-For 'low-charge dialog disabled' { $settings.GetValue('BatteryAlerts')[4] -eq 5 }
    if ([BitConverter]::ToInt64($settings.GetValue('BatteryReminders'), 8) -ne 0) { throw 'Expired reminder was not cleared' }
    'FM_BATTERY DUE=1 HIDE=1'
    'FM_BATTERY_READY 5'
    [BatteryWindow]::Command((Wait-Alert 'A1843 battery critical' 5), 2)
    'FM_BATTERY CRITICAL=5'
    'FM_BATTERY_READY 100'
    [BatteryWindow]::Command((Wait-Alert 'A1843 fully charged' 100), 2)
    'FM_BATTERY RECHARGED=100'
} catch {
    "FM_BATTERY_FAIL $($_.Exception.Message)"
    exit 1
} finally {
    try { Close-App } finally {
        foreach ($name in $names) {
            if ($null -eq $previous[$name]) { $settings.DeleteValue($name, $false) }
            else { $settings.SetValue($name, $previous[$name]) }
        }
        $settings.Dispose()
    }
}
'FM_BATTERY PASS'
