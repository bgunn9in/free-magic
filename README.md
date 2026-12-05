# Free Magic

[Читать по-русски](README.ru.md)

Free Magic gives the Apple Magic Keyboard with Numeric Keypad (A1843) configurable keys on Windows 11 x64. It works over USB and Bluetooth. The settings app and the KMDF filter share a C++20 key mapper.

## Install Free Magic

Starting with 0.1.0.28, open `FreeMagicSetup.exe` to install Free Magic for your Windows account. The default **Without driver** mode uses standard Windows input, reads the battery on USB and Bluetooth, and can remap standard keys across your session when you enable that option.

Choose **Settings → Operating mode → With driver** for Fn, Eject, A1843-only remapping, and Bluetooth sleep, rename and reset. The optional driver has a test signature and requires Windows Test Mode. If you already use Magic Keyboard Utilities, the migration guide explains how to switch safely. [Releases](https://github.com/bgunn9in/free-magic/releases) · [Installation and migration guide](docs/release.md)

## Use Free Magic

The illustrated guide covers the Overview, Keys, Power and Settings pages. [User guide](docs/guide.md)

### Key assignments

Open Keys, select a modifier and choose its role under Assignment. Each tile shows its physical label and current assignment. The Windows, macOS, and Magic Keyboard presets set the order of Control, Option, and Command on both sides. The preset menu also has swaps for Ctrl and Windows or Alt and Windows, the keypad equals fix, and the Fn + Space sleep shortcut.

Set Fn Lock to choose whether F1–F12 send function keys or media commands without Fn. Eject and Clear have their own assignments. F16–F19 can launch a local file, shortcut, or entry from the Windows apps folder. Select Save to apply changes. Open Keyboard shortcuts to see what the current settings do with and without Fn. With the emoji option enabled, releasing Fn after tapping it opens the Windows picker. Fn + E works too.

The Apple keyboard layouts button checks for Russian (Magic Utilities) and shows whether that layout is active for the window. It can open the official download or Windows Language & region settings. If Clear is assigned to Num Lock, the window tells you when Num Lock is off. It also reports when Windows Mouse Keys is enabled. The tray has an option to turn on Num Lock at startup. [Magic Keyboard Layouts](https://magicutilities.net/magic-keyboard/help/keyboard-layouts)

### Connection and battery

The main window shows the active transport and the filter status. If Windows detects the keyboard while the filter is unavailable, Free Magic shows both states. Click the battery indicator to refresh the reading. You can configure thresholds and choose which alerts show a dialog. A dialog can be snoozed for 15 minutes or hidden for that alert type. The app remembers both choices after a restart.

Open Power for battery alerts and keyboard sleep. Over Bluetooth you can put the keyboard to sleep manually or on selected Windows events. Use Keyboard name in Settings to copy the Bluetooth name to your profile or write a name to the keyboard. Factory reset clears the pairing after the keyboard confirms the command. [Device controls and test results](docs/a1843.md#bluetooth-device-controls)

A1843 recovery can restart Free Magic, restart the driver, or reinstall the device node. Driver and device operations may require UAC. Re-pairing is available when a single A1843 is active over Bluetooth. It removes the saved pairing and starts Windows pairing for the same keyboard. If Windows displays a code, type it on the A1843 and press Enter. The tray also opens the Windows pairing wizard and Bluetooth settings.

### App preferences

Settings has English and Russian, a dark WINTERMUTE theme, a light theme and an option to follow Windows. More settings includes startup behavior. Settings storage moves the profile and preferences between the Windows registry and `%APPDATA%\FreeMagic\A1843.ini`. Reset all settings clears the saved profile, preferences, and reminders. The Virtual desktop animations menu handles keyboard and app shortcuts separately and includes the Windows animation setting.

## Build the app and run tests

Run these commands from the repository root in PowerShell with Visual Studio 2022, the Windows SDK, and CMake.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\free_magic_settings.exe
```

Use `.\build\Release\free_magic_probe.exe` to list the transports, drivers, and HID collections Windows exposes. It checks read access and keeps its sample reports in memory.

| Probe flag | Result |
| --- | --- |
| `--usb-descriptors` | Reads both USB interface configurations through the USB hub. |
| `--usb-battery` | Reads battery data from the HID collection on `USB MI_00`. |
| `--bluetooth-battery` | Tries to read the Bluetooth HID battery report for up to 1.5 seconds when Windows exposes that collection. |

## Build the filter

The build script uses Windows SDK `10.0.26100.0` and `Microsoft.Windows.WDK.x64` `10.0.26100.6584`. Extract the package so its `c` directory is at `build/wdk/kit/c`, or pass the directory to `-WdkRoot`. [Microsoft WDK package](https://www.nuget.org/packages/Microsoft.Windows.WDK.x64/10.0.26100.6584)

```powershell
& .\driver\build.ps1 -Runtime
```

The script builds the SYS and INF and uses InfVerif and Inf2Cat to check and catalog the package. Choose `-ObserveTransport` for ETW diagnostics or `-PreviewUsb` to test a fixed USB mapping. `-Runtime` accepts the profile from the settings app. For lab use, add `-TestSign` to generate a temporary certificate or `-TestCertificateThumbprint` to use an existing one. [Signing and release validation](docs/release.md#local-test-signing)

## Project documentation

- [A1843 protocol and transport tests](docs/a1843.md)
- [Feature and hardware acceptance](docs/parity.md)
- [QEMU test setup](tests/qemu/README.md)
