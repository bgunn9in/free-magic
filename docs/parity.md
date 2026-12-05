# Free Magic acceptance

[Русская матрица и полный журнал контрольных точек](parity.ru.md)

The reference configuration is Magic Keyboard Utilities 3.1.6.1 with its 3.1.5.3 driver on a Russian-layout A1843. Free Magic targets Windows 11 x64. Record the Windows build, app and driver versions, transport, expected behavior, and observed result for each hardware test. The current lab build uses a test-signed driver. [Free Magic 0.1.0.21](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.21)

## Feature matrix

| Scenario | Acceptance criteria | Evidence and open checks |
| --- | --- | --- |
| USB and Bluetooth | Typing and battery readings recover on reconnect. Switching transports releases held keys. Other keyboards keep working. | Fn, Eject, reconnect, and battery readings passed on physical hardware over both transports. The held-key transport test passed in QEMU. |
| F1–F12, Fn Lock, and media keys | Both modes and Fn + Esc produce the expected function keys or actions. Check brightness, system actions, seek, and Stop with Shift. | Mapping tests pass. Verify the effects in desktop apps and on a supported monitor. |
| F13–F19 and keypad | F13–F15 send the system keys, F16–F19 launch the selected apps, and Fn, Eject, and Clear follow their assignments. Check Num Lock, keypad equals, ISO key swap, emoji, and Fn + Space. | A limited USB profile passed on a physical A1843. The broader mapping is covered by automatic and QEMU tests. |
| Modifiers and layout | Individual assignments, all three presets, and the Ctrl and Command or Option and Command swaps work on both sides. Right Alt acts as AltGr. Copilot matches Windows + C. | QEMU verified presets and Russian AltGr. The Copilot action sends Windows + C. Verify its effect on the physical test PC. |
| Battery and alerts | Both transports report charge and charging status. Thresholds, dialog preferences, and reminders persist. | Physical battery readings passed over both transports. QEMU verified all three thresholds, snoozing, and restart. |
| Name and pairing | The local name persists. A confirmed rename updates the device and Windows. A confirmed factory reset restores the default name and removes the pairing. Errors and timeouts preserve a recovery path. | QEMU covered the commands and failure cases. Verify the name shown after a physical reconnect and the factory reset on a spare A1843. |
| Power management | Bluetooth suspend works manually and on the selected Windows events. Input and battery data return after wake. | Manual suspend and S3/S4 starting on Bluetooth passed on hardware for both A/B variants. The USB-at-sleep trials are ready to run. Modern Standby needs a host with S0 Low Power Idle. Battery drain measurements remain open. |
| App settings | Tray startup, themes, language selection, registry and INI storage, reset, and update checks work. The app detects the keyboard layout. | QEMU verified the tray, layouts, themes, and storage. All 23 languages passed the control-size audit. The running app passed a 100% to 125% scale change in a single-display guest. |
| Installation and rollback | Install, update, and removal preserve normal input. Updates retain the profile. Uninstall and rollback preserve Magic Keyboard Layouts. | The lab flows passed. Production tests need a Microsoft-signed package. |

Use a spare A1843 and a dedicated radio for pairing changes or factory reset. The main Windows PC can run reversible A/B filter tests when its working pairing is preserved. Use the same idle intervals and the same test conditions if comparing battery drain. [Reference key mappings](https://magicutilities.net/magic-keyboard/help/key-mappings) · [Reference device controls](https://magicutilities.net/magic-keyboard/help/device-config) · [Release acceptance](release.md)

## Acceptance milestones

| Checkpoints | Results |
| --- | --- |
| 1–4 | Defined the reference matrix. Added Bluetooth name refresh, Windows + C for Copilot, registry and INI storage with reset, themes, languages, and update checking. |
| 5–9 | Prepared the 0.1.0.15 lab package and HLK inputs. Checked HTTPS, virtual Bluetooth, themes, and installation, update, rollback, and removal in a Windows 11 guest. |
| 10–14 | Recorded the physical USB baseline, connected the public update feeds, completed the 23-language list, and prepared the hardware test and rollback. |
| 15–18 | Tested the physical A/B drivers and Bluetooth suspend, restored the original driver and pairing, and packaged 0.1.0.16. |
| 19–23 | Measured localized control sizes, tested Authenticode verification and rejection cases, and exercised virtual Bluetooth and localization in 0.1.0.17. |
| 24–27 | Verified the 0.1.0.18 installer's PnPUtil code 259 fix and rollback. Tested USB and Bluetooth transitions and compared both variants after S4 in QEMU. |
| 28–29 | Removed obsolete local artifacts and checked the hardware, driver-signing, and update prerequisites. |
| 30–33 | Completed four physical trials. Each variant passed after S3 and S4 with the keyboard connected over Bluetooth before sleep. |

### 34. Physical S3/S4 comparison and rollback

A and B used the same SYS. A left `SelectiveSuspendOn` absent and B set it to `0`. Each trial started over Bluetooth. After waking, we tested Bluetooth, then plugged in Lightning and tested USB. Fn and Eject registered presses and releases. All eight readings were 100%. After S4, the B filter became visible on the third probe. The manual wake and input timing supported a functional check. A latency or battery drain comparison needs controlled measurements.

We restored Magic Utilities and removed the lab certificate's trust from Root and TrustedPublisher. Windows kept the same Bluetooth pairing, and the user verified normal typing with the cable unplugged. A production driver and an end-to-end signed update remain open. [Lab release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.19)

### 35. Connection diagnostics

The app reports Windows detection, transport, filter availability, and recovery after wake. On the physical PC, Windows detected the Bluetooth A1843 while the Free Magic filter was unavailable and Magic Utilities was active. The check used the existing pairing.

### 36. Battery alerts in QEMU

A virtual USB A1843 reported 61%, 10%, 5%, and 100%. The dialogs showed the expected readings. The 15-minute reminder survived app restart and stayed hidden until it was due. The test also disabled the low-battery dialog and restored the guest profile. [QEMU battery test](../tests/qemu/README.md#battery-alerts-and-reminders)

### 37. DPI changes

The app updates the existing controls and fonts on a DPI change and fits the window to the monitor's work area. In QEMU, scaling from 100% to 125% kept an unsaved Fn Lock change and displayed all 23 language choices. The automatic audit covered 100%, 150%, and 200%. Moving between physical monitors with different scales remains open.

### 38. Remaining hardware checks

- Exercise F1–F19, Fn Lock, Shift media controls, brightness, and app launches on USB and Bluetooth. Check Russian AltGr by entering `у` and `₽`. Compare the assigned Copilot key with Windows + C under the same account.
- Repeat A and B across S3 and S4 with Lightning already connected. After wake, check Fn, Eject, and charge before unplugging the cable. Then verify typing on the existing Bluetooth pairing.
- Compare battery drain across two equal Bluetooth idle intervals with the same PC power source and a similar partial starting charge. Restore the original driver and confirm normal Bluetooth input.

### 39. Release build and virtual keyboard retest

All five CTest tests passed. QEMU verified the battery alerts again and registered all 25 key presses and releases, including F1–F19. The USB fixture reported 61%. A short TCG run missed the first F1 event. The run passed with the longer probe window and a pause before the fixture sent keys.

Resume with the hardware checks at [checkpoint 38](#38-remaining-hardware-checks). The working Bluetooth pairing stays in place during the reversible tests. Microsoft signing remains deferred.

### 40. Profile migration on a file-access failure

Switching from INI to the registry now stops if the source file is locked or missing. Resetting an INI profile leaves an empty INI file so that the user can still switch storage after a reset. The settings self-test covers both failures, verifies the stored selection, and checks that values survive an unsuccessful switch. All five Release CTest tests passed.

> Resume Free Magic from checkpoint 40. Fix the Bluetooth control channel after a failed write, and test rejection, cancellation, and late replies. Then check installer rollback in a Windows VM without disturbing the host pairing.

### 41. Bluetooth control write tracking

The KMDF filter now releases a pending stack write when forwarding fails or the lower stack definitively rejects it. Write completions cannot release a newer transaction. After an uncertain cancellation, the filter waits for the original reply or a fresh channel because a HID handshake carries no report ID. The transaction test and all six Debug CTest tests passed. InfVerif and Inf2Cat passed on the runtime driver. The driver code still needs a guest transport check.

> Resume Free Magic from checkpoint 41. Verify the filter in the virtual keyboard lab and test installer rollback and autostart across Windows accounts. Keep the host Bluetooth pairing intact.

### 42. Cleanup after an interrupted update

The updater holds a marker for each staged installer. At startup Free Magic removes abandoned installers after the original owner and the installer release the files. The updater test covered an abandoned package, an active download, an installer held open, and a similarly named directory with no marker. The Release test passed.

> Resume Free Magic from checkpoint 42. Complete the Windows VM installer matrix and verify the signed update fixture. Run the Debug and Release builds and check the Bluetooth and brightness paths for UI stalls.

### 43. Windows test matrix and signature verification

GitHub Actions is configured to build and test Debug and Release on Windows. Locally both configurations passed the six application and driver-state tests and the update cleanup test. The verifier accepted an authentic signed sample and rejected a modified executable, a wrong version, and a wrong publisher fingerprint. The published installer path still needs a Microsoft-signed driver package.

> Resume Free Magic from checkpoint 43. Finish the isolated Windows installer and keyboard tests. Measure how the window responds to a delayed Bluetooth command and check whether any change to the 125 ms profile polling is justified.

### 44. Bluetooth and brightness work off the window thread

The app dispatches manual Bluetooth commands and brightness changes on workers. The main window waits for neither a device reply nor the WMI monitor call. It pauses profile exchanges while a Bluetooth command is outstanding because the current driver serializes both requests. The system sleep and logout notifications retain the bounded synchronous path. Debug and Release both built and passed their tests. Timing in the guest remains open.

> Resume Free Magic from checkpoint 44. Run the Windows guest installer matrix and compare window latency with the same virtual Bluetooth timeout on the old and new builds. Check USB, Bluetooth, and held-key release on the new driver.

### 45. Clean install, partial rollback, and retry in QEMU

The guest installed the 0.1.0.19 baseline, then forced restoration of `Version.txt` to fail. The audit verified the previous executable and registry version, removal of the newly added driver, and retention of the blocked file's backup. The retry installed 0.1.0.20 and attached its filter to the virtual A1843 nodes. Windows PowerShell rejected the fixture's attempt to start a worker under alternate credentials. The uninstall test now loads a disposable hive for the second account so it can exercise the registry cleanup directly.

> Resume Free Magic from checkpoint 45. Use the installed 0.1.0.20 build for USB and Bluetooth tests and the UI timing comparison. Then run the `audit-uninstall` scenario against the other account's hive and verify the profile after uninstall.

### 46. USB input on the new driver

The Windows guest received all 25 presses and releases from the virtual A1843 and read a 61% charge over USB. In the Bluetooth run the emulator stopped delivering reports after the driver update. Reattaching the virtual radio rebuilt the HID channels. The host A1843 still showed an OK Bluetooth HID status with Magic Utilities loaded.

> Resume Free Magic from checkpoint 46. Retest Bluetooth after reattaching the virtual adapter. Measure application responsiveness, then confirm that uninstall preserves the profile and removes the installed autostart entry from the other account's hive.

### 47. Media-key latency in QEMU

With the same USB filter and profile, the fixture sent a regular key alongside Fn+F12. A Windows keyboard hook measured the interval from the regular key to the injected volume key. Across 12 strokes per build, the median and maximum were 82.4 ms and 133.4 ms in 0.1.0.19, and 93.1 ms and 135.0 ms in 0.1.0.20. Idle CPU readings varied considerably under TCG. These samples do not support changing the 125 ms profile poll. The Bluetooth input and battery checks passed in separate trials. The combined Bluetooth trial and held-key transport switch need a repeatable test.

> Resume Free Magic from checkpoint 47. Compare the window builds with an identical delayed reply from the virtual Bluetooth keyboard. Finish the other-account uninstall test and keep the host pairing untouched.

### 48. Window responsiveness during a Bluetooth command

The emulator received the reset request from both app versions and sent an error reply after 850 ms. With 20 window-message probes per version, the 95th percentile fell from 257.2 ms to 41.6 ms and the number of 250 ms timeouts fell from three to one. The timing probe did not confirm the final dialog. These measurements describe the guest window under load, with no physical reset or change to the host pairing.

> Resume Free Magic from checkpoint 48. Verify the held-key transport switch with the refreshed virtual adapter, then run the other-account uninstall and check the original profile bytes.

### 49. Held keys during transport changes

The guest probe now wakes the USB-backed Bluetooth emulator with a battery query before sending input. The new filter released the held Bluetooth modifier after disconnect and the held USB modifier after detaching the cable fixture. Both release transitions were recorded in one run. The emulator rejected the final peer-initiated reconnect with `UNKNOWN_HCI_COMMAND_ERROR`. Reattaching the virtual USB adapter restored the HID channels in earlier runs.

> Resume Free Magic from checkpoint 49. Run `audit-uninstall` in the disposable guest and confirm that the profile survives upgrade and removal. The Bluetooth emulator still needs a repeatable peer-reconnect test.

### 50. Uninstall with another user's profile loaded

The guest uninstaller removed the installed autostart entry from the second account's loaded hive and preserved its unrelated entry. Windows no longer listed the Free Magic driver packages, executable, or uninstall entry. The test confirmed that the original profile bytes survived the upgrade and uninstall. Debug, Release, WDK checks, and the local Authenticode tests passed. Microsoft signing and a published in-app update remain pending.

> Resume Free Magic 0.1.0.20 from checkpoint 50. Repeat the combined Bluetooth input, charge, and peer-reconnect checks on a stable fixture while preserving the host pairing. Run the hosted Windows checks when the changes reach GitHub. When the Microsoft-signed package is available, check it with Secure Boot and memory integrity enabled and verify the published in-app update and profile retention.

### 51. Hosted Windows CI

Commit `91de54e` reached `main`. Both GitHub Actions jobs passed, including the application suite and updater cleanup tests in Debug and Release. [Windows tests](https://github.com/bgunn9in/free-magic/actions/runs/46030370643)

> Resume Free Magic 0.1.0.20 from checkpoint 51. Use the isolated guest for a combined Bluetooth input, battery, and reconnect run. Verify the failure dialog on a rejected command and check that the guest pairing remains saved.

### 52. Bluetooth rejection dialog

The first guest stopped at sign-in. An earlier snapshot booted in a new disk layer and accepted the test driver. USB selective suspend was disabled on AC in that guest to keep the virtual radio available. The emulator rejected the factory reset command. The screenshot shows the final warning that Windows kept the pairing, and the Windows Bluetooth API still reported the fixture as remembered. The automatic dialog lookup missed the warning window.

> Resume Free Magic 0.1.0.20 from checkpoint 52. Send all 25 strokes and read the battery before and after Bluetooth reconnect in the same guest. Verify that the fixture uses its existing key.

### 53. Combined Bluetooth run with the existing pairing

The isolated Windows guest registered all 25 presses and releases and read 82% charge before disconnect. Windows then accepted a connection initiated by the virtual keyboard, which authenticated and reopened HID channels 0x0011 and 0x0013. The guest registered all 25 strokes and 82% charge again. The virtual keyboard's saved key file had the same SHA-256 before and after reconnect. The emulator supplied the keyboard class on incoming connections and handled the controller's QoS request. The host still showed the A1843 Bluetooth HID node as OK with Magic Utilities running.

> Resume Free Magic 0.1.0.20 from checkpoint 53 when the Microsoft-signed package and published installer are available. Verify the driver with Secure Boot and memory integrity enabled. Run the built-in update and compare the saved profile before and after installation. Preserve the host Bluetooth pairing.

### 54. Signed lab installer for the HTTPS update

Built 0.1.0.19 from `21419d3` and 0.1.0.20 from `5cd5a51` with a guest-local HTTPS channel and the local signer pin. The 0.1.0.20 installer embeds the application, the project setup script, and the lab driver. SignTool signed the installer with Free Magic Local Test. The SHA-256 of the installer is `3BE9FFB6188D3E497B62F142F842FD5498A98688D371569506BB5FDF808C9823`. The work files are in `build/update-e2e-0120`.

> Resume Free Magic 0.1.0.20 from checkpoint 54. In the isolated Windows guest, install the 0.1.0.19 lab baseline, run the app's built-in update over the guest-local HTTPS channel, and compare the saved profile. Preserve the host Bluetooth pairing.

### 55. Built-in HTTPS update and profile retention

In the isolated Windows 11 guest, Secure Boot and memory integrity were off and test signing was active. Free Magic 0.1.0.19 fetched the stable manifest and the signed EXE over TLS 1.2 through **Check for updates** and **Download and install**. Both requests returned HTTP 200. The first TLS certificate failed the handshake. An RSA server certificate in the guest machine store resolved it with normal HTTPS validation. Windows accepted Authenticode and showed Free Magic Local Test as the verified publisher. The installer registered 0.1.0.20 and its executable matched the build's SHA-256. The registry profile matched byte for byte. The display name, battery saver value, and stable channel also matched. Setup requested a guest restart to finish changing the driver.

> Resume Free Magic 0.1.0.20 from checkpoint 55. After restarting the isolated guest, verify the active test filter and confirm that the updated application loads the same profile. Preserve the host Bluetooth pairing.

### 56. Profile and filter after the guest restart

After restarting the guest, the installed binary still matched 0.1.0.20 and the registry profile matched the 0.1.0.19 baseline. The running Free Magic filter matched the SHA-256 of the bundled driver. The virtual USB A1843 was healthy and the updated app read 61% charge and displayed the saved keyboard name, preset, and custom modifiers. The host A1843 Bluetooth HID node remained healthy with Magic Utilities running. The HTTPS requests, before-and-after values, and guest restart checks are recorded in `build/update-e2e-0120/verification.txt`.

> Resume Free Magic 0.1.0.20 from checkpoint 56 when a Microsoft-signed driver and a published installer are available. Verify the driver with Secure Boot and memory integrity enabled, then repeat the built-in HTTPS update through the published channel and compare the saved profile. Preserve the host Bluetooth pairing.

### 57. Public lab release and update manifest

Published 0.1.0.20 as a GitHub prerelease with `FreeMagicSetup.exe`, the public lab certificate, and SHA-256 checksums. The installer targets Windows in test-signing mode with memory integrity off. Its public download matched the signed file's SHA-256, `57A1D1C37587BE6347D8ACC47542F99CAF53B1BDD26CED98DC69CCF19C158EBA`. The two lab app builds use the certificate pin and the dedicated manifest under `updates/lab`. [GitHub prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.20)

> Resume Free Magic 0.1.0.20 from checkpoint 57. In the isolated guest, update the pinned 0.1.0.19 lab build through the public lab HTTPS manifest. Compare the registry profile and verify the filter after restart. Preserve the host Bluetooth pairing and keep Microsoft signing deferred.

### 58. Built-in update from GitHub over HTTPS

Installed the 0.1.0.19 lab build with the public lab feed and certificate pin in a Windows 11 guest. The application offered 0.1.0.20 and launched the installer from its download directory. The guest reported valid Authenticode, and the downloaded EXE matched the SHA-256 published in GitHub Releases. The installed 0.1.0.20 binary matched the build. The registry profile matched byte for byte, along with the keyboard name, battery saver setting, and lab feed selection. Setup displayed the restart prompt.

> Resume Free Magic 0.1.0.20 from checkpoint 58. Restart the guest, compare the registry profile again, and verify the running USB filter against the published package. Keep Microsoft signing deferred and preserve the host Bluetooth pairing.

### 59. Profile and filter after the public update restart

The guest retained the 0.1.0.19 registry profile, keyboard name, battery saver setting, and lab feed selection after restart. The running filter matched the bundled SYS hash. The virtual A1843 reported 61% charge over USB, and another update check reported that 0.1.0.20 was current. The 0.1.0.19 updater's temporary installer file survived the restart. The guest logged one unexpected reboot with Kernel-Power 41, EventLog 6008, and `BugcheckCode=0`. The cause remains open. The host A1843 Bluetooth node was healthy with Magic Utilities running. The evidence is in `build/update-public-0119-0120/verification.txt`. [Windows CI](https://github.com/bgunn9in/free-magic/actions/runs/46043613297)

> Resume Free Magic from checkpoint 59. Investigate the unexpected QEMU reboot. When the next lab release is available, repeat the public update from 0.1.0.20 and verify profile retention and installer download cleanup. Keep Microsoft signing deferred and preserve the host Bluetooth pairing.

### 60. Instrumented QEMU restart controls

Two overlays of the recovered 0.1.0.20 guest ran under QEMU 11.1.0 with TCG and no network. The filter was running with a virtual USB A1843 in one overlay and stopped with no virtual A1843 in the other. Each Windows restart generated one expected QMP `guest-reset`. Both guests returned to the desktop. The new Windows event logs showed the requested restart and no new events 41 or 6008. The QEMU logs showed no triple fault or watchdog event. The original Windows event log showed a clean requested restart followed by an unexpected interruption during the next boot. The saved events do not identify the cause. Raw QMP, CPU and guest logs are in `build/vm/restart-check`.

> Resume Free Magic 0.1.0.20 from checkpoint 60. Repeat the 0.1.0.19 to 0.1.0.20 driver replacement in a fresh overlay with QMP and CPU reset logging enabled. Preserve the host Bluetooth pairing and keep Microsoft signing deferred.

### 61. Restart after replacing the driver offline

In a fresh 0.1.0.19 guest, Free Magic was running with the virtual USB keyboard when the published 0.1.0.20 lab installer was started from a virtual CD. The installer requested a restart to finish replacing the filter. QMP recorded one expected guest reset. Windows returned to the desktop with 0.1.0.20 registered and the filter running. The guest event log showed no new 41 or 6008 events. This run exercised driver replacement with the released package.

> Resume Free Magic from checkpoint 61. Repeat the 0.1.0.19 to 0.1.0.20 update from GitHub with QMP and CPU reset logging enabled. Compare the restart with checkpoint 59. Preserve the host Bluetooth pairing and keep Microsoft signing deferred.

### 62. Instrumented replay of the public update

A fresh guest downloaded the published 0.1.0.20 installer through the pinned 0.1.0.19 updater. The guest verified Authenticode and matched the release SHA-256. The registry profile matched before installation and after restart. QMP recorded one expected guest reset, and the guest came back with the Free Magic filter running. The four instrumented runs did not reproduce the additional restart from checkpoint 59. Its cause remains open. The existing `abandoned_update_cleanup` test passed in Release. GitHub still lists 0.1.0.20 as the newest lab release. Logs are in `build/vm/restart-check/verification.txt`, and the replay guest with 0.1.0.20 is in `build/vm/restart-check/public`.

> Resume Free Magic from checkpoint 62 after a newer lab release is published. Use the saved 0.1.0.20 guest to verify the public HTTPS update, profile retention after restart, and cleanup of the new download directory. Keep QMP and CPU reset logging enabled, preserve the host Bluetooth pairing, and keep Microsoft signing deferred.

### 63. Lab build 0.1.0.21

Built the x64 Release application and lab installer. All six application tests and the standalone update cleanup test passed. Signed the installer with the existing Free Magic Local Test certificate, kept the publisher pin from 0.1.0.20 and reused the same signed driver payload. The installer SHA-256 is `e80599908621ddc52a041dfe306be411c7c941e020c90003f055a4c677a6b7a0`.

> Resume Free Magic from checkpoint 63. Publish the signed 0.1.0.21 lab installer, verify the public download SHA-256, then advance the lab manifest to 0.1.0.21.

### 64. Public lab release 0.1.0.21

Published the installer, public certificate and checksum list as a GitHub prerelease. Downloaded the installer over HTTPS and matched its SHA-256 against the local file and the GitHub asset digest. Verified that the public lab manifest serves 0.1.0.21 and that the three regular channels still serve `0.0.0.0`. [GitHub prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.21)

> Resume Free Magic from checkpoint 64. Start the saved 0.1.0.20 guest in a new overlay and capture the registry profile and existing temporary directories before checking for the update.

### 65. Baseline in the saved 0.1.0.20 guest

Started the saved guest in a new QEMU overlay with the virtual USB A1843 fixture, QMP event recording and CPU reset logging. Confirmed the installed 0.1.0.20 binary and saved the registry profile, lab channel and storage setting. The guest already contained one installer download directory from an earlier run.

> Resume Free Magic from checkpoint 65. Trigger the update in the running 0.1.0.20 app and record the new download directory, Authenticode status and SHA-256 before accepting the installer prompt.

### 66. Download through the built-in updater

The 0.1.0.20 app offered 0.1.0.21 from the public lab channel. The guest recorded the new installer directory and its `Owner` marker. Authenticode was valid, the publisher certificate matched the expected thumbprint, and the downloaded file matched the public release SHA-256.

> Resume Free Magic from checkpoint 66. Accept the guest UAC prompt, verify the installed 0.1.0.21 application and request a Windows restart with the QMP recorder still attached.

### 67. Installation in the guest

After guest UAC approval, Windows reused the existing driver package and installed 0.1.0.21. The installed binary SHA-256 matched the build, and Windows registered the new version. The first version probe ran while setup was still active and saw 0.1.0.20. A probe after setup finished confirmed 0.1.0.21.

> Resume Free Magic from checkpoint 67. Restart the same guest, compare the registry profile, verify the filter and track the exact new download directory through app startup. Check the QMP, CPU and Windows event logs for unexpected resets.

### 68. Profile retention and download cleanup after restart

After restarting Windows, the binary profile, display name, battery saver, update channel and storage settings matched the 0.1.0.20 baseline. The filter was running and the driver hash matched the signed payload. The 0.1.0.21 download directory was present before the app started and disappeared after launch. The one directory from the older run remained. QMP recorded one expected `guest-reset`. Windows recorded event 1074 and no new events 41 or 6008. The CPU log showed no triple fault or watchdog action. The unexpected reboot from checkpoint 59 did not recur and its cause remains unknown. The host Bluetooth A1843 remained present with Magic Utilities running. Raw logs and `verification.txt` are in `build/vm/update-0120-0121`. [Debug and Release CI](https://github.com/bgunn9in/free-magic/actions/runs/46079473164)

> Resume Free Magic 0.1.0.21 from checkpoint 68. When the host is available for power tests, compare both `SelectiveSuspendOn` variants through S3 and S4 with Lightning connected before sleep. Check for Modern Standby support before scheduling a separate run. Preserve the working host Bluetooth pairing and keep Microsoft signing deferred.

### 69. Host sleep capabilities and pairing baseline

The physical Windows 11 host reports S3 and hibernation available. `powercfg /a` reports that the firmware does not support S0 Low Power Idle, so this host cannot run the Modern Standby trial. The A1843 Bluetooth device instance matches the previous physical run and is healthy with Magic Utilities active. The capabilities output and baseline are in `build/evidence/a1843-usb-power-0121`.

> Resume Free Magic 0.1.0.21 from checkpoint 69. Prepare both power policy variants from the signed 0.1.0.21 payload. Run the four physical Lightning trials when the user can wake the PC. Preserve the Bluetooth pairing and keep Microsoft signing deferred.

### 70. Signed A/B packages and rollback preflight

Both packages use the driver binary from 0.1.0.21. Variant A removes `SelectiveSuspendOn` and variant B writes DWORD `0`. The INF diff is limited to those directives. Both packages passed InfVerif and Inf2Cat, and both catalog signatures verified against Free Magic Local Test. The vendor rollback INF and SYS match the active package, and its catalog is valid. The packages, switch script and verification records are in `build/evidence/a1843-usb-power-0121`. The four physical trials are scheduled for when the user can wake the PC.

> Resume Free Magic 0.1.0.21 from checkpoint 70. Use the staged A/B packages in `build/evidence/a1843-usb-power-0121`. With Lightning attached before and after sleep, run A/S3, A/S4, B/S3 and B/S4 using `Measure-PowerTransition.ps1` and `Measure-PowerInput.ps1` in `build/hardware-a1843` with `-Transport usb`. Record the transition events, Fn and Eject presses and releases, and battery reading after wake. Restore Magic Utilities, verify the same Bluetooth pairing after disconnecting Lightning, and keep Microsoft signing deferred.

### 71. Physical desktop preview and driver replacement diagnosis

The 0.1.0.21 desktop application opened on physical Windows. The first driver switches staged the expected package but did not attach its filter to the USB stack. PnPUtil returned 259. With the vendor package removed first, PnPUtil returned 3010, and SetupAPI identified `PNP_VetoOutstandingOpen` on an A1843 HID collection. Each attempt restored the vendor filter, removed the temporary certificate trust and kept the same Bluetooth device instance. The preserved transcripts and rollback checks are in `build/evidence/a1843-usb-power-0121`.

> Resume Free Magic 0.1.0.21 from checkpoint 71. Disable and stop the Magic Utilities service and app before changing the driver. Back up its startup shortcut, install the lab package on the physical PC, and set Free Magic to run at sign-in. Preserve the existing Bluetooth pairing.

### 72. Magic Utilities restored for normal use

The user paused the physical trial. The original Magic Utilities startup shortcut matched its backup and launched the app. Windows reported the vendor service running with automatic startup and `MagicKeyboard` running in the A1843 USB stack. The saved Bluetooth device instance matched the baseline. Free Magic was closed, its sign-in entry was absent, and its package was absent from the Driver Store. The stopped `FreeMagicFilter` registration was disabled and marked for deletion. The host was left running. Verification is in `build/evidence/a1843-host-0121/host-restored.json`.

> Resume Free Magic 0.1.0.21 from checkpoint 72. Prepare the forward and rollback commands offline. Keep Magic Utilities active while the user finishes playing.

### 73. Reboot-aware host switch prepared

`Start-FreeMagic-Test.cmd` and `Restore-Magic-Utilities.cmd` are in `build/evidence/a1843-host-0121`. The forward command backs up the vendor startup shortcut, disables its service, uses the signed 0.1.0.21 payload, and registers Free Magic to start at sign-in. The rollback command restores the vendor package, service and shortcut. PnPUtil exit 3010 checkpoints the current phase for the next boot. Windows PowerShell parsed the scripts, and a local self-check verified all three checkpoint records. The revised switch awaits a physical run. The existing disabled driver record requires a restart before installation can continue.

> Resume Free Magic 0.1.0.21 from checkpoint 73 after the user is ready. Restart Windows to finish the previous PnP removal, then run the prepared host switch and resume it after any requested restart. Verify the Free Magic filter, sign-in startup, USB and Bluetooth while preserving the saved pairing.

### 74. Single switcher for both keyboard utilities

`installer/Switch-Keyboards.ps1` offers five actions and a read-only status view. The switcher exports driver packages before removal, changes matching startup entries and verifies the selected filter. PnPUtil code 3010 saves the action for the next boot. Windows PowerShell 5.1 and PowerShell 7 passed the mocked action, backup-failure and reboot tests. Status was checked on the host with Magic Utilities active. A copy beside the 0.1.0.21 payload is in `build/evidence/a1843-host-0121`. The older launchers are archived in its `checkpoint-73` directory.

> Resume Free Magic 0.1.0.21 from checkpoint 74 after the user is ready. Use Switch-Keyboards.ps1 to verify Free Magic, Magic Utilities and Off on the physical A1843. Check each sign-in entry and filter stack. Preserve the Bluetooth pairing and defer Microsoft signing.

### 75. Double-click switcher launcher

`Switch-Keyboards.cmd` opens the adjacent PowerShell menu. The local copy is beside the 0.1.0.21 payload. Opening and exiting the menu passed from a different working directory and from a path with spaces. The launcher reported a missing script and returned exit code 2.

> Resume Free Magic 0.1.0.21 from checkpoint 75. Open Switch-Keyboards.cmd and verify the saved switch modes on the physical A1843 when the user is ready. Preserve the Bluetooth pairing.

### 76. One downloadable switcher archive

The 0.1.0.21 prerelease ZIP contains `Switch-Keyboards.cmd`, `Switch-Keyboards.ps1` and the matching lab install bundle. The downloaded ZIP matched SHA-256 `4c597bf4d37ea2131251e689515ab4a8e3bf88fc375a7082d8a84c89dd9a62dc`. The CMD menu opened from the extracted public archive and the included lab package passed its preflight check. [Switcher ZIP](https://github.com/bgunn9in/free-magic/releases/download/v0.1.0.21/FreeMagic-Switcher-0.1.0.21.zip)

> Resume Free Magic 0.1.0.21 from checkpoint 76. Use the published ZIP for the physical switcher run and verify USB, Bluetooth and sign-in startup. Preserve the working Bluetooth pairing.

### 77. Switcher audit regressions

Started from `8aec3a2`. The switcher uses the typed administrator role and verifies package backups by content before changing the device stack. Setup checks a profile exchange on a connected A1843. The switcher stages and verifies a signed installer with a pinned publisher and rejects loose setup and app files. The five action plans, two packages with the same INF, missing SYS, rollback failure and PnP snapshot reuse passed in PowerShell 5.1 and 7 with simulated Windows operations.

> Resume Free Magic 0.1.0.22 from checkpoint 77. Test the switcher in an isolated Windows 11 VM. Exercise consent and cancellation through the CMD launcher and check the driver stack and control interface.

### 78. Application audit and build

Pair and unpair have deadlines and reconcile the resulting pairing state after failure. Driver polling runs on a worker. The power notification waits at most 200 ms for the Bluetooth sleep request, and the driver alone sends it after a rename. The manual-update regression exercises a channel change with scheduled checks disabled. All six Release CTests and the updater cleanup test passed. WDK 26100 built the test-signed runtime filter. InfVerif passed and Inf2Cat reported zero errors and warnings. The signed candidate is in `build/audit-0122/release/assets`.

> Resume Free Magic 0.1.0.22 from checkpoint 78. Finish Debug and QEMU acceptance, including virtual Bluetooth repair, before publishing the prerelease and checking the public HTTPS update.

### 79. Windows CI and signed release candidate

Debug and Release passed six CTests and the updater cleanup test. Both Windows CI jobs passed for `d0db200`. Driver package version `0.1.0.12` lets PnP rank the rebuilt package ahead of the previous package. The signed installer and the ZIP with the CMD launcher, script and public certificate are under `build/audit-0122/release/assets`. The ZIP extracted into a path with spaces. The test update manifest still points to 0.1.0.21. [Windows CI](https://github.com/bgunn9in/free-magic/actions/runs/46253871611)

> Resume Free Magic 0.1.0.22 from checkpoint 79. Test the signed candidate, first in QEMU against the USB and Bluetooth fixtures and then through the public update channel. Keep the host pairing and boot settings.

### 80. Guest CMD launcher and UAC cancellation

The CMD launcher opened the menu from `%LOCALAPPDATA%\Free Magic Audit` in QEMU. Choosing Disable Free Magic requested UAC. Cancelling left the guest driver running. Windows PowerShell wrapped error 1223 and displayed a stack trace. The switcher now recognises the nested code. The regression tests wrapped cancellation and a distinct access-denied error. The Bluetooth guest showed the signed installer's pinned test publisher in UAC.

> Resume Free Magic 0.1.0.22 from checkpoint 80. Recheck the cancellation message in QEMU. Verify the switcher after consent, record the installed package and profile exchange, and complete the guest and public release checks.

### 81. Control-interface timeout and rollback in QEMU

An elevated CMD switch on virtual USB and a direct install on virtual Bluetooth both reached PnP installation. Windows staged the new driver, but the installer did not receive a completed profile probe within 10 seconds. Setup deleted the new package and rescanned for the previous one. The USB guest still reported 0.1.0.21, and the Bluetooth guest displayed an 82% charge again. The USB transcript and Bluetooth installer log are under `build/vm/audit-0122*`. A separate WHPX overlay reported an XSAVE error and a guest reset, captured in its QMP and CPU logs. The next signed candidate allows 30 seconds for the probe and uses the same rollback on failure. The lab feed remains on 0.1.0.21.

> Resume Free Magic 0.1.0.22 from checkpoint 81. Collect the result of the 30-second replay in the isolated TCG Bluetooth guest. If it still times out, trace process start, interface discovery, handle open and the profile request separately before changing the release. Complete the switcher matrix and public update after the signed package passes.

### 82. Profile probe on the restored Bluetooth stack

The 30-second retry also timed out and rolled back to the Bluetooth guest's 0.1.0.18 baseline. The instrumented probe then returned 0 on that restored stack with the application closed. The trace build records the process arguments, interface discovery, handle open, exchange and handle close. It is separate from the production candidate. The next comparison uses the trace build with a connected virtual Bluetooth keyboard and the regular installer with the USB fixture detached.

> Resume Free Magic 0.1.0.22 from checkpoint 82. Collect the installer and probe logs from both overlays. Fix the measured cause of the attached-device timeout and repeat the install. Then run the remaining virtual acceptance tests and release verification.

### 83. Installer probe timeout traced to command-line whitespace

The QEMU trace recorded `--driver-check ` with a trailing space in the process started by Windows PowerShell. The process opened the settings window and exchanged profiles in the normal poll loop. The separately launched probe completed the exchange in 78 ms. Both executables now trim surrounding command-line whitespace, including for the installer's `--quiet` switch. The probe keeps its original ten-second limit. The signed candidate installed as 0.1.0.22 with the USB device detached. The first USB input run reached the control interface but missed F14, and the runner detached the fixture before the guest finished its battery check. The runner now allows the guest to finish.

> Resume Free Magic 0.1.0.22 from checkpoint 83. Install the whitespace fix with both virtual transports attached in their respective guests. Repeat the input, battery, switcher and power tests before publishing and exercising the public update.

### 84. Signed installer passed with both virtual transports

The 0.1.0.22 installer from commit `1a8c761` returned 0 in both the USB and Bluetooth guests with the fixture connected. It ran the profile probe with the ten-second limit. The Bluetooth upgrade staged the new package and kept the synthetic pair. The first Bluetooth input audit read an 82% battery and missed the Context Menu key in the key-state sampler. The guest probe now listens to key-down and key-up events and checks for stuck keys at the end. [Windows CI](https://github.com/bgunn9in/free-magic/actions/runs/46257342095)

> Resume Free Magic 0.1.0.22 from checkpoint 84. Repeat the input audits with the event-based guest probe. Complete the switcher modes and power tests, publish the signed installer and ZIP, and verify the public 0.1.0.21 update and profile.

### 85. USB and Bluetooth key events and battery

The event-based guest probe observed all 25 expected key presses and releases, including Fn, Eject and the assigned modifiers. USB reported 61% and Bluetooth 82%. The test uses virtual QEMU devices. Evidence is in `build/vm/audit-0122/usb-input-after-fix.txt` and `build/vm/audit-0122-bt/bt-input-after-fix.txt`.

> Resume Free Magic 0.1.0.22 from checkpoint 85. Finish the switcher and power matrix and verify the lab release and public update. Keep the host pairing and defer Microsoft signing.

### 86. Lab prerelease published

Both Windows CI jobs passed on the tagged revision `bfc8eed`. The public prerelease includes the signed installer, public test certificate, one switcher ZIP and SHA-256 checksums. All four files downloaded anonymously and matched their local hashes. The ZIP extracted into a path with spaces and its copy of the installer matched the standalone asset. The lab feed still points to 0.1.0.21 pending the next update check. [Prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.22) · [Windows CI](https://github.com/bgunn9in/free-magic/actions/runs/46258348329)

> Resume Free Magic 0.1.0.22 from checkpoint 86. Open the public ZIP menu in QEMU, advance the lab feed and run the built-in .21 to .22 update. Finish the switcher and power matrix.

### 87. Virtual USB after hibernation and Bluetooth command recovery

The guest reported that graphics disabled S3 and its firmware lacks S0 Low Power Idle. Windows handled a sleep request by hibernating. QMP logged `SUSPEND_DISK`, guest shutdown and the requested host reset. The same PowerShell command returned after resume, with Kernel-Power events 42 and 107. With the USB fixture kept attached, the guest received every expected press and release and read 61%. The Bluetooth fixture separately accepted, rejected and timed out a driver command, then reconnected its HID channels and accepted the command again. The Bluetooth command test covers device acknowledgements.

> Resume Free Magic 0.1.0.22 from checkpoint 87. Complete the switcher matrix and Windows Bluetooth pairing tests in the isolated guests. Continue the public update. Use the QMP and Windows logs to distinguish S4 from unsupported S3 and S0.

### 88. Public switcher menu and lab feed

The anonymous ZIP download opened the CMD menu inside QEMU from a folder with spaces. Commit `8856b64` advanced the lab manifest. The canonical unauthenticated HTTPS endpoint returned 0.1.0.22 and the published release URL.

> Resume Free Magic 0.1.0.22 from checkpoint 88. Verify the built-in HTTPS upgrade from the saved 0.1.0.21 layer, then reboot and compare the profile, filter and download directory. Restore the earlier lab manifest if the public update fails.

### 89. Public download trust check

The installed 0.1.0.21 app offered 0.1.0.22 through the public HTTPS lab feed. Its new temporary directory contained the Owner marker. Windows validated Authenticode against Free Magic Local Test and the downloaded SHA-256 matched the release. The saved baseline contains the registry profile, battery saver, update channel and previous temporary directory. The installer offered the expected publisher in UAC. Installation, restart and cleanup still need guest verification. Evidence is in `build/vm/audit-0122-public/qemu-desktop-serial.log`.

> Resume Free Magic 0.1.0.22 from checkpoint 89. Check the guest installer result and investigate any failure. Verify the running driver, profile and cleanup after a recorded guest restart. Finish the switcher matrix and Bluetooth pairing checks in the isolated overlays.

### 90. Public update passed after restart

The public HTTPS update installed 0.1.0.22 over 0.1.0.21 in QEMU. After restarting Windows, the executable and running filter matched the release SHA-256 values. The saved registry keyboard profile, display name, battery saver, update channel and storage selection were unchanged. Free Magic removed the update directory it had created and kept the older directory. QMP recorded one requested guest reset. The CPU log contains 25 reset records after the request, without a triple fault or watchdog action. Windows recorded event 1074 and no new events 41 or 6008. The lab feed remains on 0.1.0.22. Logs and the restart request are in `build/vm/audit-0122-public`.

> Resume Free Magic 0.1.0.22 from checkpoint 90. Complete the switcher matrix and publish the cancellation handling update after testing it through the CMD launcher. Finish the virtual Bluetooth pairing and latency checks. Preserve the physical Bluetooth pairing and keep Microsoft signing deferred.

### 91. UAC cancellation through the CMD launcher

The previous launcher left the driver running on UAC refusal, but Windows PowerShell hid the native cancellation code and printed a stack trace. The switcher now uses ProcessStartInfo with the Windows elevation verb and keeps the Win32 error code. In the Bluetooth guest, declining Disable Free Magic returned 1223 through the CMD launcher and displayed “Cancelled at UAC.” The Free Magic filter remained active. The guest screenshot is `build/vm/audit-0122-bt/uac-numeric-result.png`. The PowerShell 5.1 and 7 regressions passed.

> Resume Free Magic 0.1.0.22 from checkpoint 91. After Windows CI passes, refresh the public switcher ZIP and checksums, then recheck the anonymous files. Complete the USB switch matrix and test Windows Bluetooth repair on the virtual A1843.

### 92. Installer tamper checks and a real restart requirement

The elevated USB guest rejected a loose Setup.ps1 and a loose FreeMagic.exe before changing the active filter. Disabling Free Magic then exported three packages and removed the staged copies. Windows marked the service for removal and the switcher returned 3010 with DisableFreeMagic in the pending file. The CMD launcher displayed the request to restart, and QMP recorded the guest reset after accepting it. The result was observed in Windows. The simulated restart remains a separate unit test. Logs are in `build/vm/audit-0122`.

> Resume Free Magic 0.1.0.22 from checkpoint 92. Continue DisableFreeMagic after signing in and verify native input before running the four remaining modes. Use the genuine Magic Utilities installer only in the isolated guest.

### 93. Updated ZIP and Bluetooth pairing

The lab ZIP now includes the UAC cancellation fix from d1d89fd. Both Windows CI configurations passed. Anonymous downloads matched the published hashes, and extracting to a directory with spaces yielded the same signed installer, certificate and current switcher scripts. The enrolled virtual Bluetooth A1843 completed the Pair A1843 again workflow in the 0.1.0.21 baseline left running by the first latency probe. Windows confirmed the connection and Free Magic read 82% charge after Bluetooth HID returned. The success dialog and fixture trace are in `build/vm/audit-0122-bt`. [Windows CI](https://github.com/bgunn9in/free-magic/actions/runs/46262482853)

> Resume Free Magic 0.1.0.22 from checkpoint 93. Verify the refreshed ZIP menu in QEMU and collect the Bluetooth decline and timeout results. Complete the remaining switcher modes. Keep the host A1843 pair.

### 94. Switching resumed after restart

The CMD launcher picked up DisableFreeMagic after sign-in and returned 0. Both filters were absent, the virtual keyboard stack was HIDUSB and usbccgp, the Free Magic control probe returned 1 as expected, and Windows received both edges of a virtual USB E keystroke. The refreshed anonymous ZIP also opened the switcher menu in the update guest. The 0.1.0.22 app hash was verified before the Bluetooth timeout replay. When the pairing prompt received no answer, Free Magic exited the operation and reported that Windows could not check the pairing. The late Windows confirmation failed and the app exposed the native pairing wizard again. Evidence is in the audit guests' serial, QMP and screen captures.

> Resume Free Magic 0.1.0.22 from checkpoint 94. Finish the virtual Bluetooth success and refusal cases with the verified 0.1.0.22 executable. Complete the live switch matrix and same-guest latency measurements. Preserve the host Bluetooth pairing.

### 95. Bluetooth acceptance on the released executable

The Bluetooth guest stopped the baseline process and launched the installed executable with the release SHA-256. The virtual keyboard paired again through Free Magic after Windows consent, returned its HID channels and reported 82% charge. Declining consent also returned control to the app. Both a decline and leaving the consent unanswered produced “Windows could not check the A1843 pairing” on this guest after the state lookup deadline. The native pairing wizard was available and recovered the virtual connection. The release passed the bounded-operation and recovery cases. A comparison of the Windows pairing lookups is in progress to determine whether the result can be reported more precisely. Captures are `repair-allow-outcome.png`, `released-repair-reject-outcome.png` and `bt-repair-timeout-recovery-live.png` in `build/vm/audit-0122-bt`.

> Resume Free Magic 0.1.0.22 from checkpoint 95. Compare the broad and paired-only Windows lookups, then record the input latency and remaining switcher modes. Keep the host Bluetooth pair and leave the public update feed on the verified release unless the update itself fails.

### 96. Measured PnP and window latency

The read-only QEMU replay ran the two original query functions from 8aec3a2 and the cached functions in both orders on the same USB guest. Each repeated device and driver-store lookup dropped from two calls to one. The two legacy samples took 82.7 and 68.3 seconds. The cached samples took 27.9 and 9.6 seconds. Those numbers cover the query replay in TCG. Separately, the Bluetooth guest's native latency probe confirmed the exact .21 and .22 hashes and window owners. Across 50 idle messages, p95 changed from 1.96 to 2.09 ms. Across five simulated suspend notifications, the longest callback dropped from 129.30 to 83.01 ms. Every message completed. The raw results are in the public and Bluetooth audit guests' serial logs.

A separate Bluetooth query probe returned zero matching paired endpoints in 811 ms. The unrestricted query was still running at 25 seconds. The next build uses the paired-only selector when checking existing pairing state after a failure. [Microsoft Bluetooth selector reference](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothdevice.getdeviceselectorfrompairingstate)

> Resume Free Magic 0.1.0.22 from checkpoint 96. Run the new Bluetooth check against the virtual device, finish the clean install replay and the remaining vendor switch modes, and keep the published installer tied to its verified hash.

### 97. Pairing refusal reports the actual Windows state

The revised app checks paired endpoints by the same Bluetooth address after a refusal or timeout. In the Bluetooth guest, declining the native request now returned “The A1843 is unpaired. Add it through Bluetooth pairing.” The app had reported an inconclusive lookup with the released executable in the same scenario. The candidate SHA-256 starts with ea2dd3fa. The exact hash and pairing dialog are in `build/vm/audit-0122-bt`. This correction is in source for the next application build. The 0.1.0.22 installer on the lab feed still has the SHA-256 used in checkpoint 90.

> Resume Free Magic from checkpoint 97. Verify the remaining switcher modes and the clean installation in the guests. Keep the verified 0.1.0.22 lab update available and carry the Windows pairing-state correction into the next versioned build.

### 98. Clean reinstall and pairing timeout replay

The public-update guest completed a clean reinstall from the released installer after removing the old package and restarting. The preflight found no installed app, filter service or Free Magic package in Driver Store. Setup returned 0. The app hash matched the public release, the retained profile matched the original, and the control probe succeeded. In the Bluetooth candidate, leaving the Windows confirmation unanswered also returned the actual unpaired state. The native wizard was able to recreate the virtual pair. Raw evidence is in the public guest serial transcript and `repair-timeout-outcome.png` in the Bluetooth guest.

> Resume Free Magic from checkpoint 98. Check the remaining switch modes and the actual sign-in startup. Finish S4 on virtual Bluetooth and record the final host pairing check. Keep the 0.1.0.22 lab installer and channel available.

### 99. Parallel Debug and Release localization tests

A parallel run in the same CMake build tree exposed a shared report path. Debug and Release both opened localization-audit.tsv, and one run failed. CTest now passes a configuration-specific report path. Both full suites passed 6/6 on the next parallel run. The switcher regressions also passed in Windows PowerShell and PowerShell 7. The saved QEMU disks reopened after host maintenance, and the existing host A1843 Bluetooth HID device was healthy with the Magic Utilities services running.

> Resume Free Magic from checkpoint 99. Finish the live switcher matrix, verify Free Magic actually starts after guest sign-in, and replay Bluetooth S4 through virtual key input and battery reporting. Preserve the host pairing and the public 0.1.0.22 installer.

### 100. Free Magic started at guest sign-in

The refreshed release CMD helper enabled Free Magic, registered the sign-in entry and returned 0. After a new Windows sign-in, the guest probe found a FreeMagic.exe process launched with --startup, a running filter in the virtual A1843 USB stack, and the same user profile as before the .21 to .22 update. The guest returned FM_SIGNIN_EXIT=0. Evidence is in `build/vm/audit-0122-public/continued-serial.log` and `free-mode-cmd-accepted.png`.

> Resume Free Magic from checkpoint 100. Complete the remaining switch modes from the vendor overlay, then finish Bluetooth S4 input and charge. Keep 0.1.0.22 available in the public lab channel.

### 101. Vendor disable resumed and retained USB input

After restarting the vendor guest, DisableMagicUtilities resumed and returned 0. Both filters were absent from the A1843 stack, the Free Magic sign-in entry was absent, and Windows received the press and release of the virtual E key through HidUsb. The next action staged the genuine Magic Keyboard package and returned a real 3010 with MagicUtilities saved as pending. The evidence is in `build/vm/audit-0122/continued-serial.log`.

> Resume Free Magic from checkpoint 101. Finish the pending MagicUtilities activation after the guest restart, then verify Off and FreeMagic. Complete the Bluetooth S4 run once the guest has finished applying Windows updates.

### 102. Vendor activation left the virtual USB node in error

After the real 3010 and restart, PnPUtil reported the signed Magic Keyboard package staged and current. The switcher returned 1 because the driver failed to attach. The USB MI_01 node reported CM_PROB_FAILED_START (code 10, NTSTATUS 0xC0000001), and its stack contained only usbccgp. MagicKeyboard was stopped. With no active filter at the start of activation, the switcher left the failed package in place and HidUsb did not recover. The guest transcript records the failure and the device properties.

> Resume Free Magic from checkpoint 102. Roll back a failed activation to native Windows input if neither filter was active. Reproduce the failure in the USB guest and verify shutdown of both utilities, then re-enable Free Magic. Continue the Bluetooth S4 input test on the independent overlay.

### 103. Failed activation now schedules or completes native input recovery

If activation fails after changing the stack and neither filter was active, the switcher backs up and removes the failed target. The original failure is still reported. A rollback that requires a restart records removal of the failed target as the pending action. The regression covers immediate recovery, restart recovery and failure before activation. It passed in Windows PowerShell 5.1 and PowerShell 7. The previous filter is still the rollback target when it was active.

> Resume Free Magic from checkpoint 103. Verify recovery, Off and reactivation in the virtual USB guest. Finish Bluetooth input and battery reporting after S4, then refresh the switcher ZIP if the live regression passes.

### 104. Bluetooth input and battery returned after S4

The Windows 11 Bluetooth guest ran hibernation on the published 0.1.0.22 app. QMP recorded SUSPEND_DISK, guest shutdown, one deliberate system reset and resume. Windows logged Kernel-Power events 42 and 107. After unlock, the existing virtual HID channel resumed. The full input probe returned FM_INPUT KEYS=1 BATTERY=82 and exit 0. The reset added 25 CPU reset records without a triple fault. The evidence is in build/vm/audit-0122-bt. S3 and S0 were unavailable in this guest.

> Resume Free Magic from checkpoint 104. Verify the pending USB rollback after the restart, run Off and FreeMagic, then check and publish the updated switcher ZIP. Keep the public 0.1.0.22 installer and feed byte-for-byte unchanged.

### 105. Real rollback restored native USB input

The revised switcher repeated the Magic Utilities activation failure in the same USB guest. It removed the failed package and returned 3010 with DisableMagicUtilities as the pending action. QMP recorded the requested guest reset. After sign-in, the pending action returned 0, both filters and sign-in entries were absent, and the native HidUsb stack delivered both an E key press and release. The run used the genuine vendor package and the existing synthetic USB A1843.

> Resume Free Magic from checkpoint 105. Publish the corrected switcher ZIP, fetch it anonymously and open the menu from a folder with spaces. Record the final Off and FreeMagic results and check GitHub Actions.

### 106. Off passed, the public ZIP opened and reactivation exposed an access error

Off returned 0 after the native-input rollback. Both filter services, the vendor background service and the Free Magic sign-in entry were inactive. HidUsb delivered the test key press and release. Windows logged event 1074 for the requested restart, and QEMU added 25 CPU reset records without a triple fault.

The updated ZIP and SHA-256 list are on the 0.1.0.22 prerelease. Anonymous downloads matched the published hashes for all three payloads. The ZIP SHA-256 is b467adb33a3c1a2a9a90663f9d2c6157eba0f471a3b2562a0c9b75a83eb2beed. In the Bluetooth guest the downloaded ZIP extracted into a path with spaces, and the CMD opened all five menu actions. The signed installer still matches the public update test, and the lab feed still serves 0.1.0.22.

In the USB guest, enabling FreeMagic after Off succeeded through profile exchange. The following startup operation failed with an access error. The new rollback removed the filter and saved DisableFreeMagic for the next boot. Free Magic had previously started at sign-in in the independent public-update guest at checkpoint 100. The USB transcript contains the additional failure.

> Resume Free Magic from checkpoint 106. Identify the exact failing startup operation in the USB guest. Fix and test it if it is in the switcher, then rerun FreeMagic from Off and publish the resulting ZIP. Keep the signed installer, public update feed and host Bluetooth pairing.

### 107. Read-only installer media caused staging cleanup to fail

The isolated startup operation succeeded. The USB guest then exposed two residual staged setup files with the ReadOnly attribute, including the exact size of the .22 installer from the failed run. Copy-Item inherited the attribute from the virtual CD. Cleanup threw after successful profile exchange and startup setup, which sent the operation through rollback. A new regression reproduced the access error and showed that it also masked the original rejection of an unsigned bundle. The switcher now normalizes attributes of its private staging copy. The source installer and signer verification are preserved. The regression passed in Windows PowerShell 5.1 and PowerShell 7.

> Resume Free Magic from checkpoint 107. Resume DisableFreeMagic after the guest restart, activate FreeMagic from the same read-only media and confirm that the new staging file disappears. Refresh the ZIP and verify its public download once the guest run passes.

### 108. The final switcher passed on read-only media

The Bluetooth guest enabled Free Magic from the final switcher files mounted on a read-only CD. It confirmed that the source installer was read-only, completed profile exchange, registered sign-in startup and exited 0. The profile was unchanged and no staged setup file remained. FM_BT_READONLY_STAGE_CLEANUP_OK is in the Bluetooth guest serial transcript. Both Windows CI jobs passed on b713ebe.

> Resume Free Magic from checkpoint 108. Fetch the final public ZIP anonymously and open its CMD menu. Confirm the USB reactivation and profile, record the remaining vendor limitation and check the final Actions run.

### 109. Final public ZIP passed anonymous download and launch

The public 0.1.0.22 ZIP now contains both rollback and read-only media fixes. SHA-256 is 85f5be26a5ddcd5367a47decd140097f36ad16098b2d4cc750f4e2bd8d13b855. Anonymous downloads of the ZIP, signed installer and certificate matched the published checksums. The Bluetooth guest verified the ZIP hash again, extracted it to Free Magic Final Public ZIP and opened the five-action CMD menu. The screenshot is public-final-download-menu.png in the Bluetooth guest evidence. The installer and public lab manifest remain the ones used for the .21 to .22 update.

> Resume Free Magic from checkpoint 109. Record the final USB FreeMagic activation, then check CI and leave the saved guests and host pair intact. Physical A1843 acceptance and Microsoft signing remain separate tasks.

### 110. Audit acceptance and physical handoff

The USB guest logged the requested restart, resumed DisableFreeMagic and verified native input. The final ZIP script then enabled FreeMagic from the read-only bundle and returned 0. FreeMagicFilter was present in the device stack, the control probe returned 0, and the sign-in entry was registered. Windows received both edges of the virtual E keystroke. The profile remained unchanged and no new staged installer remained. The transcript ends with FM_QEMU_MATRIX_REMAINING_EXIT=0, FM_QEMU_MATRIX_PROFILE_PRESERVED and FM_READ_ONLY_MEDIA_SETUP_CLEANUP_OK.

Four switch modes passed in QEMU: FreeMagic, DisableFreeMagic, DisableMagicUtilities and Off. Enabling MagicUtilities on the existing synthetic USB fixture left the device at Code 10. Recovery of native input after that failure passed. Physical acceptance should cover vendor activation and startup as well as the Free Magic key mapping, battery and input across Lightning, Bluetooth and sleep. The host MagicKeyboard and MagicUtilitiesService were still running, and the existing A1843 Bluetooth HID node reported OK. Microsoft signing, Secure Boot and HVCI qualification remain deferred. [Final public prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.22) · [Windows CI for the released switcher](https://github.com/bgunn9in/free-magic/actions/runs/46274526681)

> Resume Free Magic from checkpoint 110. Record the physical A1843 results for USB, Bluetooth, S3/S4, startup and switching back to Magic Utilities. Preserve the existing Bluetooth pair. Include the paired-only state lookup in the next app build. When a Microsoft-signed package is available, verify it with Secure Boot and HVCI, then rerun the public update with profile comparison.

### 111. Host rollback verified and physical 0.1.0.22 trial queued

On 29 November 2026 the working A1843 Bluetooth instance matched the saved identifiers from both previous host baselines. Windows reported OK and the live stack contained HidBth, MagicKeyboard and BthEnum. Magic Keyboard Utilities 3.1.6.1 was running, the background service was running with automatic startup, and the driver binary and sign-in shortcut matched their backups. Free Magic and its filter were absent from the host. With Lightning disconnected, the user confirmed normal typing through Magic Utilities. The read-only evidence is in build/evidence/a1843-host-0122-20261129-1906/verify-return.json.

The earlier physical trials from checkpoint 34 recovered on both transports for A/S3, A/S4, B/S3 and B/S4. All four trials began on Bluetooth. After wake, Fn and Eject delivered both edges on Bluetooth and USB, and each battery reading was 100%. The then-current driver was restored and the same pair worked afterward. The user confirmed that physical testing of the 0.1.0.22 prerelease is still pending. The host already boots with test signing enabled.

> Resume Free Magic from checkpoint 111. Record the user's physical 0.1.0.22 results for Lightning, Bluetooth, mappings, battery, S3/S4 and sign-in. After the user switches back to Magic Utilities, compare the Bluetooth instance and vendor driver and startup shortcut with this baseline and confirm typing. Preserve the pair.

### 112. Physical A1843 battery reading matched the release UI

The user installed Free Magic 0.1.0.22 and confirmed it worked on the physical A1843. The installed executable matched the public update. The active Bluetooth stack contained FreeMagicFilter. The window and an independent Windows HID read both returned 100%. The keyboard sent report 90-00-64. With Lightning connected, six readings showed 100% and charging in the window and 90-03-64 on the device. The HID parser confirmed that Charging was active and FullyCharged was clear. The same saved Bluetooth instance was still registered. Evidence is in build/evidence/a1843-host-0122-battery/battery-summary.json. [USB-IF HID Power Device usage tables](https://www.usb.org/sites/default/files/pdcv11.pdf)

This trial verified the reported percentage and charging state at the current level. Lower charge levels, the transition to FullyCharged and the remaining physical scenarios are pending.

> Resume Free Magic from checkpoint 112. Continue the physical 0.1.0.22 trial and record the remaining scenarios. When the user returns to Magic Utilities, verify the saved Bluetooth pair and startup against checkpoint 111. Apply the user's chosen interface direction after reviewing the mockups.

### 113. WINTERMUTE interface, two languages and setting hints

The settings app now has Overview, Keys, Power and Settings pages. The dark theme uses the WINTERMUTE desktop palette. The key editor shows a physical label and an assigned role for each modifier, with a separate list to change the selected key. Native hints describe controls, list choices and menu options. English and Russian retain their previous preference values. A saved value for a removed locale opens the app in English. The layout test checked the two locales, three DPI settings, page visibility and control hint registration. Debug and Release CTest each passed 6/6. [WINTERMUTE palette](https://github.com/bgunn9in/wintermute-desktop/blob/main/zebar/starter-local/wintermute-theme.css)

> Resume Free Magic from checkpoint 113. Use the redesigned app to verify modifier assignments and the app's hint text in English and Russian. Keep the physical A1843 Bluetooth pairing intact.

### 114. Illustrated English and Russian guides

Both guides cover installation, the four app pages and recovery. Each includes four screenshots of the redesigned Win32 controls in the matching language. The captures ran on a separate Windows desktop with sample values and no device operations. Local guide links and all eight PNGs were checked. [English guide](guide.md) · [Russian guide](guide.ru.md)

> Resume Free Magic from checkpoint 114. Try the WINTERMUTE build on the test stand, verify actual hover hints and saved assignments, then update the release if requested. Keep the physical A1843 Bluetooth pairing.

### 115. Light WINTERMUTE theme and application and tray icons

The light theme uses cool blue-gray surfaces, mint selection and blue keyboard focus. Measured contrast in the light palette was at least 5.64:1 for secondary text and 3.41:1 for control outlines. Free Magic now has a keyboard icon for the executable and a separate simplified resource for the notification area. The Windows loader read all nine application sizes and all seven tray sizes from both executables. The Explorer smoke test added the icon, updated its tooltip, removed it and added it again. [Notification area sizing](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)

Debug and Release builds passed all six CTests each. The guides show the light theme in both languages and the 16-pixel tray icon on both backgrounds. The installed application and Bluetooth pairing were left in place. [English guide](guide.md) · [Russian guide](guide.ru.md)

> Resume Free Magic from checkpoint 115. Try the WINTERMUTE build on the test stand. Verify theme switching, real hover hints, modifier persistence and the tray menu on light and dark Windows desktops at 100% and 150%. Preserve the working A1843 Bluetooth pair.

### 116. Apple Magic Keyboard 2 identified by product ID

Overview now shows Apple Magic Keyboard 2 and the detected variant. Windows reported Bluetooth PID `026C` for the physical A1843 with Numeric Keypad. The same model matches USB `05AC:026C`. The model table also recognizes the compact A1644 by PID `0267` on USB and Bluetooth. That model uses standard Windows input. Free Magic driver features are currently available for A1843. A finish has no separate label when it uses the same product ID. [Apple A1843 guide](https://www.apple.com/recycling/recycler-guides/pdf/products/accessories/Magic_Keyboard_with_Numeric_Keypad_Recycler_Guide_English.pdf) · [Apple A1644 guide](https://www.apple.com/recycling/recycler-guides/pdf/products/accessories/Magic_Keyboard_Recycler_Guide_English.pdf) · [HID product IDs](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-ids.h)

The read-only probe recognized A1843 on the working Bluetooth pair. Tests covered both transport formats for each model, unmatched IDs, A1843-only recovery targets and the model-dependent Keys controls at three DPIs in both languages. Debug and Release each passed all six CTests. The A1644 cases used fixtures.

> Resume Free Magic from checkpoint 116. Verify the new model name and the WINTERMUTE theme and tray on the test stand. If a physical A1644 is available, capture its USB and Bluetooth HID descriptors and check model detection before enabling any filter features. Preserve the working A1843 Bluetooth pair.

### 117. Model name, themes and tray tested in Windows 11

Free Magic ran in a separate QEMU disk layer with the virtual Bluetooth A1843. Overview displayed Apple Magic Keyboard 2, With Numeric Keypad · A1843, an active filter and 82% charge. The Settings picker switched from Dark to Light. The tray Appearance submenu showed Light checked and switched the same running process back to Dark. Match Windows followed a change to Dark in Windows Personalization. Closing the window hid it, Open Free Magic restored it, and Exit removed the icon and closed the process. The Windows notification area showed the new icon and the Bluetooth and battery tooltip.

Screenshots and the guest state log are in `build/vm/ui-116`. The theme menu exposed a separate bug. The hover tip was clipped at the right edge of the screen.

> Resume Free Magic from checkpoint 117. Fix the clipped tray menu tooltip and repeat the right-edge hover in QEMU, then verify that the selected theme survives relaunch. Preserve the working A1843 Bluetooth pair.

### 118. Tooltips fixed and the saved theme verified after relaunch

The settings window now handles custom drawing only for buttons. Windows draws the tooltip with its own font and positions tracked tooltips at the screen edge. The final build displayed the complete Appearance hint at the right edge, the Match Windows hint in the tray submenu and the Appearance hint over the Settings picker. The Match Windows choice persisted after Exit and relaunch. Captures confirmed both palettes when Windows was set to Light or Dark. [Win32 tracking tooltip placement](https://learn.microsoft.com/en-us/windows/win32/controls/ttm-trackposition)

Debug and Release passed all six CTests each. The test used a virtual A1843. Before and after the run, the physical Bluetooth instance and the installed Free Magic executable had the same hashes, and the Bluetooth node reported OK. Evidence is in `build/vm/ui-116/serial.log`, `tooltip-right-validated.png`, `tooltip-control-validated.png`, `host-before.json` and `host-after.json`.

> Resume Free Magic from checkpoint 118. On the test stand, save a modifier assignment in the WINTERMUTE interface, relaunch Free Magic, and verify the saved assignment and the resulting key input. Preserve the working physical A1843 Bluetooth pair.

### 119. Left Option remap verified after restarting Free Magic

In an isolated Windows 11 QEMU layer, the virtual Bluetooth A1843 sent Left Option. Windows Raw Input recorded press and release as Left Alt (`VK_MENU`, scan `0x38`). In the WINTERMUTE Keys page, the Left Option tile was changed to Ctrl and saved. The same HID input then gave Left Ctrl (`VK_CONTROL`, scan `0x1D`). The tray command Restart Free Magic started a new process. The registry profile matched byte for byte, the editor still showed Left Option → Ctrl, and another press and release produced Left Ctrl from the same HID device.

The guest executable matched the build verified at checkpoint 118. The host's physical Bluetooth A1843 instance remained OK and both the instance and installed executable hashes matched before and after. Evidence is in `build/vm/modifier-118/result.json`, `serial.log`, `option-after-restart.png`, `host-before.json` and `host-after.json`.

> Resume Free Magic from checkpoint 119. Repeat the modifier save, app restart and Raw Input check with the virtual USB A1843. Verify that reconnecting the virtual keyboard applies the saved assignment. Preserve the host's physical A1843 Bluetooth pair.

### 120. USB modifier remap verified after restart and reconnect

In an isolated Windows 11 QEMU layer, the virtual USB A1843 (`05AC:026C`, interface `MI_01`) generated Left Alt down and up from physical Left Option. After saving Left Option → Ctrl in the WINTERMUTE editor, Windows Raw Input recorded Left Ctrl down and up. The tray restart loaded the same registry profile in a new Free Magic process and produced the same input.

The USB fixture then detached and reattached while that process stayed up. Windows Raw Input showed the A1843 device count drop from one to zero and return to one. Free Magic showed the USB connection and active filter again. The first test press and release after the reconnect produced Left Ctrl from the same HID path. The profile remained byte-for-byte identical, and the editor still showed the saved assignment. The host Bluetooth instance and installed executable hashes matched before and after. Evidence is in `build/vm/modifier-119-usb/result.json`, `serial.log`, `usb-detached.png`, `usb-reconnected.png` and `option-after-reconnect.png`.

> Resume Free Magic from checkpoint 120. Use the virtual USB and Bluetooth fixtures to switch transports in both directions with the same saved modifier assignment. Verify the first key press and release after each switch. Preserve the physical A1843 Bluetooth pair on the host.

### 121. First mapped input verified in both transport directions

Windows 11 ran in a separate QEMU layer with the virtual USB and Bluetooth A1843 fixtures. Free Magic loaded the exact registry profile from checkpoint 120 and stayed in the same process. After Bluetooth → USB, the first Left Option press and release reached Windows Raw Input as Left Ctrl (`VK_CONTROL`, scan `0x1D`) from USB. After USB → Bluetooth, the first press and release reached Windows as Left Ctrl from the Bluetooth HID collection. The profile was byte-for-byte identical throughout.

The first virtual Bluetooth reconnect failed with an `HCI_CREATE_CONNECTION_CANCEL` error in the fixture log. Opening Windows discovery in the guest and retrying reopened both HID channels using the saved pair. The fixture key store matched the baseline byte for byte. The physical Bluetooth node on the host stayed OK, and its instance hash and installed Free Magic executable hash matched the baseline. The Raw Input result, transport snapshots and fixture actions are in `build/vm/modifier-120-dual`.

> Resume Free Magic from checkpoint 121. With the saved Left Option → Ctrl assignment, disconnect the active virtual keyboard while Left Option is held. Verify that Windows clears Left Ctrl and receives the next press and release after each transport resumes. Preserve the physical A1843 Bluetooth pair on the host.

### 122. Held Left Ctrl released on USB and Bluetooth disconnect

In the Windows 11 QEMU guest, Free Magic loaded the saved Left Option → Ctrl profile. Before each disconnect, the virtual keyboard sent Left Option down and `GetAsyncKeyState(VK_LCONTROL)` reported that Left Ctrl was held. The fixture then disconnected the active transport. Windows Raw Input recorded a Left Ctrl break (`0x1D`) for both USB and Bluetooth, and the key state cleared. The fixture sent no release command before either disconnect. After each transport returned, the first new press and release reached Windows as Left Ctrl and the key state cleared again. The process ID and profile matched throughout.

The Bluetooth fixture reconnected through the existing pair with Windows discovery open. Before the USB trial, the fixture status kept reporting a Bluetooth channel after Windows had dropped the HID device, so the virtual radio was removed from QEMU to isolate USB. The saved fixture keys matched the baseline. The host Bluetooth device and installed Free Magic executable also matched the baseline, and the physical A1843 node reported OK. Evidence is in `build/vm/modifier-121-held/result.json`, `serial.log` and `actions.jsonl`.

> Resume Free Magic from checkpoint 122. On the QEMU stand, check held Left Option → Ctrl across a supported sleep or hibernation cycle, then verify that the first press and release after resume reach Windows. Preserve the physical A1843 Bluetooth pair on the host.

### 123. Held Left Ctrl cleared across USB hibernation

Windows 11 ran in a separate QEMU disk layer with a virtual USB A1843 and the saved `Left Option → Ctrl` profile. The guest supported S4 hibernation. Its graphics stack disabled S3. The observer saw Left Ctrl held when it requested hibernation, and the fixture sent no release report before power-off. Kernel-Power events 42 and 107 confirmed entry to and resume from state 5 (S4).

QEMU powered off for S4. The test relaunched it with the same disk layer and reattached the same virtual USB fixture. The resumed observer reported Left Ctrl up before unlock. A second check on the interactive desktop also found Ctrl up before any new A1843 input. The first Left Option press and release reached Raw Input as Left Ctrl (`0x1D`) from the same USB HID device. The system key state changed from up to down and back up. The Free Magic process and saved profile matched before and after hibernation.

The physical A1843 Bluetooth node stayed OK on the host. Its instance hash and the installed Free Magic executable hash matched the baseline. The result, serial traces and QMP events are in `build/vm/modifier-122-power`.

> Resume Free Magic from checkpoint 123. Repeat the held `Left Option → Ctrl` test across S4 with the virtual Bluetooth A1843. Verify reconnection through the saved guest pair, then check Ctrl state and the first press and release. Preserve the physical A1843 Bluetooth pair on the host.

### 124. Held Left Ctrl cleared across Bluetooth hibernation

Windows 11 ran in a separate QEMU layer with the virtual Bluetooth A1843 and the saved `Left Option → Ctrl` profile. The first report reached Windows after a mouse click in the guest. Windows reported Left Ctrl held when the observer requested S4. The fixture sent no key-up report before hibernation. QMP recorded `SUSPEND_DISK` and the deliberate wake through `system_reset`. Guest Kernel-Power events 42 and 107 confirmed S4 entry and resume.

Windows restored its existing Bluetooth pair. The Bluetooth API reported the same device as remembered, authenticated and connected, and the fixture's key store hash matched the baseline. Left Ctrl was up both at the resume notification and on the unlocked desktop before new A1843 input. The first Left Option press and release reached Raw Input as Left Ctrl (`0x1D`) from the same Bluetooth HID collection, and the system key state went down and back up. Free Magic resumed with the same process and profile.

The physical A1843 Bluetooth node remained OK on the host. Its instance hash and the installed Free Magic executable hash matched the baseline. The acceptance result and serial, QMP and fixture logs are in `build/vm/modifier-123-bt-power`.

> Resume Free Magic from checkpoint 124. On the virtual Bluetooth A1843, verify that a shortcut using the saved `Left Option → Ctrl` mapping works after S4 and that the next plain key reaches Windows with Ctrl released. Preserve the physical A1843 Bluetooth pair on the host.

### 125. Ctrl+A and the following plain key verified after Bluetooth hibernation

The initial QEMU run queued HID reports while the virtual Bluetooth controller was idle. Disabling USB selective suspend in the guest power plan did not resolve the delay. The repeat used a separate Windows 11 overlay. The fixture did not advertise USB Remote Wake, and before S4 Windows confirmed that power management was disabled for the synthetic radio. Kernel-Power events 42 and 107 confirmed S4 entry and resume. The saved Bluetooth pair, fixture key store, Free Magic process and modifier profile matched the baseline. [Microsoft's device power management reference](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/wmi-and-the-power-management-tab)

After resume, `Left Option + A` selected all of `Free Magic` in a focused Windows Rich Edit field. The Bluetooth Raw Input trace recorded both edges of `A` with Left Ctrl down. Releasing Option produced a Left Ctrl break and left the text selected. The next standalone `A` came from the same Bluetooth HID collection with Left Ctrl up on both edges and replaced the selection with `a`.

The physical A1843 Bluetooth node remained OK. Its instance hash and the installed Free Magic executable hash matched before and after the test. The result, traces and selection screenshots are in `build/vm/modifier-124-bt-chord-stable`. The earlier radio delay is recorded in `build/vm/modifier-124-bt-chord`.

> Resume Free Magic from checkpoint 125. Repeat `Left Option + A` and the following standalone `A` after S4 on the virtual USB A1843. Verify selection in the text field and both edges in Raw Input. Preserve the physical A1843 Bluetooth pair on the host.

### 126. Ctrl+A and the following plain key verified after USB hibernation

Windows 11 ran in a separate QEMU layer with the virtual USB A1843 and the saved `Left Option → Ctrl` profile. The observer recorded Left Ctrl down when it requested hibernation and up at the resume notification. QMP recorded `SUSPEND_DISK` and the deliberate `system_reset` used to resume. Kernel-Power events 42 and 107 confirmed S4 entry and exit. Windows reopened the virtual USB keyboard without a manual reattachment. Free Magic retained the same process and profile.

In the focused Windows Rich Edit control, `Left Option + A` selected all of `Free Magic`. Raw Input showed both edges of `A` from the virtual A1843 USB HID collection with Left Ctrl down. Releasing Option produced the Left Ctrl break while the selection stayed active. The next standalone `A` came from the same HID collection with Left Ctrl up on both edges and replaced the selected text with `a`.

The physical A1843 Bluetooth node remained OK on the host. Its instance hash and the installed Free Magic executable hash matched the baseline. The result, traces and screenshots are in `build/vm/modifier-125-usb-chord`.

> Resume Free Magic from checkpoint 126. In an isolated QEMU guest, resume from S4 with virtual USB A1843 active, switch to the saved virtual Bluetooth pair, then verify `Left Option + A` and the following standalone `A`. Preserve the physical A1843 Bluetooth pair on the host.

### 127. USB-to-Bluetooth shortcut verified after hibernation

The Windows 11 QEMU guest used both virtual A1843 transports and the saved `Left Option → Ctrl` profile. Power management for the guest's virtual Bluetooth radio was disabled for the run. Kernel-Power events 42 and 107 confirmed S4. After resume, the same Free Magic process still selected USB, and Raw Input received both edges of Left Ctrl from the USB A1843.

Detaching virtual USB switched Free Magic to the saved Bluetooth connection. The guest still reported the same device as remembered, authenticated and connected, and the fixture key store hash matched the baseline. The profile bytes matched before hibernation and after the transition. Over Bluetooth, `Left Option + A` selected all of `Free Magic` in Windows Rich Edit. The next standalone `A` replaced the selection with `a` after Option was released. Raw Input recorded both `A` edges with Ctrl down during the shortcut and both with Ctrl up during the standalone press.

On the host, the physical A1843 Bluetooth node remained OK. Its instance hash and the installed Free Magic executable hash matched the baseline. The report, traces and screenshots are in `build/vm/modifier-126-s4-usb-to-bt`.

> Resume Free Magic from checkpoint 127. In an isolated QEMU guest, resume from S4 with the saved virtual Bluetooth A1843 active, then connect the virtual USB A1843. Verify the `Left Option + A` shortcut and following standalone `A` on USB. Preserve the physical A1843 Bluetooth pair on the host.

### 128. Bluetooth-to-USB shortcut verified after hibernation

The Windows 11 guest entered S4 with the saved virtual Bluetooth A1843 active and the virtual USB keyboard detached. Power management was disabled for the guest's virtual Bluetooth radio. Kernel-Power events 42 and 107 confirmed S4. After resume, Windows received the mapped Left Ctrl press and release from the same Bluetooth HID collection.

Connecting virtual USB switched Free Magic to USB within the same process. The guest Bluetooth link stayed connected, and the fixture key store and Free Magic profile hashes matched their baselines. Over USB, `Left Option + A` selected all of `Free Magic` in Windows Rich Edit. After Option was released, the next standalone `A` replaced the selection with `a`. Raw Input recorded both `A` edges with Ctrl down during the shortcut and both with Ctrl up during the standalone press.

The physical A1843 Bluetooth node remained OK on the host. Its instance hash and the installed Free Magic executable hash matched the baseline. The report, traces and screenshots are in `build/vm/modifier-127-s4-bt-to-usb`.

> Resume Free Magic from checkpoint 128. In one isolated QEMU session after S4, switch from the saved virtual Bluetooth A1843 to USB and back to Bluetooth. After each switch, verify `Left Option + A`, the next standalone `A`, and the saved profile. Preserve the physical A1843 Bluetooth pair on the host.

### 129. Bluetooth → USB → Bluetooth round trip verified after hibernation

Windows 11 ran in one isolated QEMU session with the saved `Left Option → Ctrl` profile. Power management was disabled on the guest's virtual Bluetooth radio. Kernel-Power events 42 and 107 confirmed S4 entry and resume. Windows first received both edges of Left Ctrl from the saved Bluetooth A1843. Attaching virtual USB switched Free Magic to USB. Detaching it returned input to the same Bluetooth HID collection through the existing pair.

After each switch, `Left Option + A` selected all of `Free Magic` in Windows Rich Edit. After Option was released, the next standalone `A` replaced the selection with `a`. Raw Input reported both edges of the standalone key with Left Ctrl up and identified the intended transport in each trial. Free Magic kept the same process and profile bytes. The fixture key store hash matched before and after the run. QMP briefly timed out while opening the test field for the second trial. The guest session and Free Magic process carried through the retry.

On the host, the physical A1843 Bluetooth node remained OK. Its instance hash and the installed Free Magic executable hash matched the baseline. The result, traces and screenshots are in `build/vm/modifier-128-s4-round-trip`.

> Resume Free Magic from checkpoint 129. Consolidate the virtual results from checkpoints 122–129 into a short acceptance checklist for the physical A1843 covering S4, modifier release and USB ↔ Bluetooth transitions. Preserve the physical A1843 Bluetooth pair on the host.

### 130. Physical A1843 acceptance checklist

Checkpoints 122–129 passed in QEMU. The virtual Bluetooth radio used per-device power management disabled for the S4 runs. Record the hardware results when running the checklist below.

Record the Windows build, Free Magic version and filter version. In **Overview**, confirm A1843 and an active filter. In **Keys**, save `Left Option → Ctrl`. Use the existing Bluetooth pair and a Lightning cable that carries data. In Notepad, use English input with Caps Lock off. Before a disconnect or hibernation, leave the caret at the end of `Free Magic` with the selection cleared. Return focus to Notepad with the mouse after recovery. The first plain `A` should append `a`. For each shortcut check, start with `Free Magic` again. `Left Option + A` should select all of it. Release both keys and press `A` alone. It should replace the selection with `a`.

- [ ] **Disconnect while holding Option.** With Bluetooth active and Lightning unplugged, hold left Option and turn the A1843 off at its switch. For the USB trial, hold left Option and unplug Lightning. Release Option after the active link drops. If you have a spare keyboard, check that a plain `A` types `a` while the A1843 is disconnected. Restore input, then check that the first `A` from the A1843 types and that the shortcut sequence passes. If unplugging Lightning immediately brings up Bluetooth, record it as a transport switch.
- [ ] **Hibernate on both transports.** Check that `powercfg /a` lists hibernation. Run once with Lightning unplugged and once with it connected. Enter `shutdown /h` in Run and click **OK** while holding left Option. Release Option once the PC has powered down. Wake the PC and test the first standalone `A`, then the shortcut sequence. Check that the same transport and profile returned. In the System log, confirm `TargetState=5` in Kernel-Power event 42 and `WakeFromState=5` in event 107.
- [ ] **Switch after S4.** After the Bluetooth run, connect Lightning and then unplug it. After the USB run, unplug Lightning. Confirm the reported transport in **Overview** and repeat the shortcut sequence after each switch. Check `Left Option → Ctrl` in **Keys** at the end.
- [ ] **Verify the saved pair.** Finish with Lightning unplugged and confirm ordinary Bluetooth typing through the existing pair. Record the starting and ending transport and the first unexpected key or UI behavior for any failed check. If Windows asks to pair again, stop the run and leave the saved device entry in place.

> Resume Free Magic from checkpoint 130 when I am ready to test the physical A1843. Run the checklist with me, record the result and evidence for each step, and preserve the working Bluetooth pair.

### 131. Free Magic 0.1.0.23 published to the lab channel

The release includes the redesigned settings window, English and Russian tooltips, light and dark themes, and model names for Apple Magic Keyboard 2 devices. The installer reuses the 0.1.0.22 A1843 driver package. The embedded INF, CAT and SYS hashes match byte for byte. The installer is signed with Free Magic Local Test and matches the certificate pin in installed 0.1.0.22 lab builds.

All six CTest checks passed in both configurations, along with the switcher regressions and updater cleanup test. GitHub Actions passed in Debug and Release. The four public release assets matched their local SHA-256 hashes after anonymous download. The native updater accepted the public installer using the pinned publisher and the expected version. The lab Stable manifest now points to this release. The production manifest stays at `0.0.0.0`. [Release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.23) · [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46372930776)

> Resume Free Magic from checkpoint 131. Verify the built-in 0.1.0.22 → 0.1.0.23 update through the public lab Stable channel in a QEMU overlay and compare the profile and downloaded installer cleanup. Preserve the physical A1843 Bluetooth pair.

### 132. Published 0.1.0.23 installer verified in QEMU

QEMU ran the public installer over 0.1.0.22 in an isolated Windows 11 overlay with a virtual USB A1843. Windows verified Free Magic Local Test as the publisher. The installer returned `0`. The registered version and executable hash matched 0.1.0.23. The saved `Left Option → Ctrl` profile, display name, battery saver and update settings all matched their baselines. The filter was running with the original SYS hash, and the control probe succeeded.

The first two guest boots stalled. The third guest booted with the network devices added after sign-in, but Windows had no IP adapter and could not resolve `raw.githubusercontent.com`. The public HTTPS download and the native updater's version and publisher checks passed outside the guest. The signed installer was brought into the guest on a read-only ISO. A single end-to-end in-app update and its download-directory cleanup remain open. The serial evidence and QMP trace are in `build/vm/update-0123-public-hotplug`. The host's physical A1843 Bluetooth instance and installed 0.1.0.22 executable matched their baselines during publication.

> Resume Free Magic from checkpoint 132. Record my results from using 0.1.0.23 in everyday work. If I report an update failure, collect the updater message and verify the Stable feed, version and publisher pin. Preserve the working A1843 Bluetooth pair.

### 133. Keyboard profile editor and update progress

The A1843 keyboard map opens the relevant editor when the user selects a modifier, F-key, Eject or Clear. Modifier settings, function-key assignments and the four app targets share a draft. The save bar stays available across pages. A failed profile write rolls back changes to the app targets. The editor reads the original profile format and the existing `AppF16` through `AppF19` values.

The updater shows download progress, version and signature verification, and the Windows elevation handoff. The signed installer shows installation progress in a separate window. An update started in 0.1.0.23 can display this window once the new installer runs. The installer keeps `--quiet` for automation.

Local Debug and Release passed all six CTest checks, including rollback and both locales at three DPI settings. The switcher and updater cleanup tests passed. Both Debug and Release passed on GitHub. [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46384216720)

> Resume Free Magic from checkpoint 133. Verify the signed 0.1.0.24 installer over 0.1.0.23 in QEMU. Check visible progress, profile preservation and the public HTTPS download before advancing the lab feed.

### 134. Free Magic 0.1.0.24 published to the lab Stable channel

The signed installer ran over 0.1.0.23 in a QEMU overlay with a virtual USB A1843. Screenshots show the Windows approval prompt, progress during installation and the completion message. The installer returned `0`. The installed executable hash matched the release, and the saved `Left Option → Ctrl` profile and other checked preferences matched their baselines. The original driver binary stayed in use and the control probe passed. Evidence is in `build/vm/update-0124`.

Anonymous downloads of all four release assets matched SHA-256. The 0.1.0.23 updater accepted the public HTTPS installer with the expected version and pinned publisher. The lab Stable manifest now offers 0.1.0.24. This guest run used the verified installer on a read-only ISO. The host Bluetooth instance remained the same and reported OK. [Release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.24) · [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46384216720)

In the installed app, clicking F16 on the map opened Function keys and focused F16. A change to F16 stayed in the draft after switching to Power. Discard restored the saved F16 state. A separate change saved from Power persisted on Function keys. The compact header can truncate the word “charging” in English. Power shows the complete reading.

> Resume Free Magic from checkpoint 134. Record my everyday results on 0.1.0.24. On the next release, verify the new in-app download and signature progress on a guest with working HTTPS. Preserve the physical A1843 Bluetooth pair.

### 135. A1843 battery reading rechecked and Bluetooth refresh corrected

Three active Bluetooth HID requests to the physical A1843 returned report `90-00-64` and decoded to 100% with charging off. The installed 0.1.0.24 also displayed 100% in each sample. The existing Bluetooth instance remained OK. The samples are in `build/evidence/a1843-host-0124-battery/bluetooth-samples.txt`. This check compared readings at the current charge level.

The app now accepts a successful direct reading when the driver is still returning an older sample. A changed driver report can update the reading again. A failed direct read preserves the last available value, and a transport or address change starts a new Bluetooth reading. The regression covers 100% from the driver, 82% from a direct read, 81% from the driver, a read failure and a new connection. All six CTest checks passed in Debug and Release. The fix is in source for the next build.

> Resume Free Magic from checkpoint 135. When the A1843 reports a lower charge over Bluetooth, compare the raw `0x90` reading and the app again. Preserve the saved Windows pairing.

### 136. Free Magic 0.1.0.25 published to lab Stable

Debug and Release passed all six CTest checks, including the regression for a stale Bluetooth battery reading. The updater cleanup and switcher tests passed. GitHub Actions passed both configurations. The four release assets matched their SHA-256 hashes after anonymous download. The updater accepted the public installer with the expected version and pinned certificate and rejected a wrong version and publisher. [Release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.25) · [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46403908734)

The signed installer upgraded 0.1.0.24 to 0.1.0.25 in a QEMU overlay with virtual USB A1843. The installer displayed progress and returned `0`. The saved profile matched, and the driver retained its original hash and passed the control probe. The guest had no usable virtual network adapter, so it installed the same verified file from a read-only ISO. The public HTTPS download passed separately. The lab manifest now offers 0.1.0.25. Evidence is in `build/vm/update-0125` and `build/release-0125`.

> Resume Free Magic from checkpoint 136. Record the result of my in-app 0.1.0.24 → 0.1.0.25 update. Compare the app and a direct Bluetooth reading when the physical A1843 reports a lower charge. Preserve the working Windows pairing.

### 137. Launch after an update

The installer uses **Start at Windows sign-in** for updates to an existing installation. After a successful update, closing setup starts Free Magic in the original Windows session with ordinary user rights. The **Start minimized to the tray** preference controls window visibility. An update that requires a reboot uses the existing sign-in launch on the next session. Quiet installs leave app launch to the caller.

Debug and Release passed all six CTest checks. The updater cleanup and switcher tests passed. The local installer passed the updater's version and pinned certificate checks.

In an isolated Windows 11 QEMU overlay, the signed candidate was installed interactively over an existing 0.1.0.25. With both preferences enabled, setup returned `0` and started a new `--after-update` process in the same user session with `TokenElevation=0` and the main window hidden. With sign-in startup disabled, installation returned `0` and the app stayed closed throughout a 12-second observation. Both runs preserved the profile and the selected startup preferences. A direct `--after-update` launch with tray startup disabled showed the main window. See `build/vm/autostart-update/serial.log`.

A separate post-update launch removed the completed download with standard file attributes and kept directories with a live owner or no owner marker. Files copied from the read-only ISO initially carried a read-only attribute that the downloader does not set.

> Resume Free Magic from checkpoint 137. Publish the next test release and verify the in-app update from 0.1.0.25 over public HTTPS in QEMU. Check launch with the sign-in option enabled and disabled, tray behavior, and profile preservation. Preserve the physical A1843 Bluetooth pairing.

### 138. Free Magic 0.1.0.26 published to lab Stable

The release uses the Free Magic Local Test certificate and the byte-identical driver package from 0.1.0.25. Local and GitHub checks passed in Debug and Release. After anonymous download, all four assets matched their local hashes. The updater accepted the public HTTPS installer with the expected version and pinned publisher. The switcher opened from the downloaded ZIP after extraction to a path with spaces. [Release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.26) · [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46429245202)

In QEMU, the signed release from a read-only ISO updated the published 0.1.0.25 to 0.1.0.26 and returned `0`. Closing setup started one new Free Magic process in the same session with ordinary user rights. The tray setting hid its main window. The profile and startup entry matched their baselines. The app removed the completed update directory and kept the unrelated one. Evidence is in `build/vm/update-0126/serial.log`. The lab Stable manifest now offers 0.1.0.26.

Opening the relaunched app from its tray icon showed the active filter, the virtual USB battery reading of 61%, and `Left Option → Ctrl`. The installed SYS kept its hash. See `build/vm/update-0126/driver-active-0126.png`.

> Resume Free Magic from checkpoint 138. On a guest with working HTTPS, verify the full in-app update from published 0.1.0.25 to 0.1.0.26. Preserve the physical A1843 Bluetooth pairing.

### 139. Built-in public HTTPS update passed

A second Windows 11 QEMU overlay started from published 0.1.0.25. The VirtIO network adapter came up after a guest restart with NetKVM installed. The guest received 0.1.0.26 from the canonical lab Stable manifest. **Check for updates → Download and install** fetched the public installer, whose SHA-256 and Authenticode signer matched the release.

After guest UAC approval and setup completion, Free Magic 0.1.0.26 started in the tray in the same user session with `TokenElevation=0`. The installed executable matched the release hash. The saved keyboard profile and sign-in setting matched their baselines. The completed download directory was removed. Screenshots, serial output, QMP events, and CPU reset output are in `build/vm/update-0126-public`.

> Resume Free Magic from checkpoint 139. Record everyday results from Free Magic 0.1.0.26 on my physical A1843, including the first launch after updating and the battery reading. Preserve the working Bluetooth pairing.

### 140. Magic Utilities and Free Magic battery paths compared

REA 6.7.0 with Ghidra 12.1.4 analyzed the installed `MagicKeyboard.sys` 3.1.5.3 with SHA-256 `7147f006bd4ea56f61f73bd8e29bcc4339bdf96592c7a3f476f1c5fd8b6263ae`. At `0x1405182F0` the USB handler copies flags and percentage from the three-byte `90 flags percent` report. The Bluetooth handler at `0x14051BC64` recognizes `A1 90 flags percent` and `A1 F0 90 flags percent`. Its product check includes `026C`. Both paths write the same context fields. The status path at `0x140518D70` copies those fields through `0x140502160`. The context initializer at `0x140504AB4` sets both fields to `0xFFFFFFFF`.

Free Magic 0.1.0.26 collects the four-byte Bluetooth form in its filter. The five-byte form falls outside its battery parser. The app can keep the last valid percentage on read failure and shows it without an age. An independent `HidD_GetInputReport` request on the physical A1843 returned `90-00-64` with the Free Magic filter active. The app showed 100%. This request used the Windows HID collection and did not ask the Free Magic profile interface for its cached value. The outer Bluetooth packet and a change below 100% remain unverified. The Bluetooth instance stayed the same.

The installed Magic Keyboard Utilities 3.1.6.1 and service 3.1.5.2 are packed. The static GUI and service checks did not recover their battery logic. The vendor documents a 15-minute refresh and a manual gauge click. It records a Bluetooth power-cycle battery refresh defect, `DRV-75`, as fixed in 3.0.5.0. The evidence files are under `build/evidence/vendor-battery-driver` and `build/evidence/vendor-battery-app`. [Battery alerts](https://www.magicutilities.net/magic-keyboard/help/battery-alerts) · [DRV-75 release notes](https://magicutilities.net/download/changelog/all?catid=92&id=239%3Aversion-3-0-5-0&view=article)

> Resume Free Magic from checkpoint 140. Test both 0x90 Bluetooth frame formats and stale battery recovery in QEMU using changing percentages and a same-address reconnect. Preserve the physical A1843 pairing.

### 141. Bluetooth battery correction built and signed for the VM

The filter now decodes both `A1 90` and `A1 F0 90` with the same percentage and flags validation. Replacing an active control channel clears the driver's previous battery sample. After a completed failed direct Bluetooth read, the app keeps the displayed value and retries after a minute. Successful direct readings keep the 15-minute interval.

All six tests passed in Debug and Release. The report test covers both envelopes, charging flags and malformed inputs. WDK built runtime driver `0.1.0.13`. InfVerif and Inf2Cat passed, the driver's catalog verified, and the updater accepted the signed local installer in `build/battery-140/artifacts`. This candidate retains app version 0.1.0.26 for the VM comparison.

> Resume Free Magic from checkpoint 141. Compare the original driver with the local candidate in the virtual Bluetooth A1843 guest. Verify changed percentages, a failed and recovered direct read, and a reconnect with the saved virtual pair.

### 142. Both Bluetooth battery formats and recovery passed in QEMU

In an isolated Windows 11 QEMU overlay, the original filter matched the published 0.1.0.26 SYS hash. Its guest app showed 71% after `A1 90 00 47`, then kept 71% after the virtual keyboard sent `A1 F0 90 00 42` while rejecting direct HID reads. After installing the signed candidate and restarting the guest, the app and loaded SYS matched the candidate hashes. The UI showed 75% after `A1 90 00 4B` and 64% after `A1 F0 90 00 40` with direct reads still rejected.

One manual refresh returned a negative HID response and the UI kept 64%. Without another click or interrupt report, Free Magic retried after 60.3 seconds and displayed the direct reading of 63%. Disconnecting the virtual keyboard cleared the reading. After reconnecting to the same virtual Bluetooth address, the UI waited for a battery sample and displayed 58% from `A1 F0 90 00 3A` while direct reads still failed. The copied virtual link-key store matched its baseline. Logs and screenshots are in `build/vm/battery-140`.

The host A1843 Bluetooth instance kept the same hash and status OK. The host app hash still matches published 0.1.0.26. The guest shut down normally.

> Resume Free Magic from checkpoint 142. Build the next test release with driver 0.1.0.13 and repeat the battery check on the physical A1843 when the HID reading changes. Preserve the working Bluetooth pairing.

### 143. Free Magic 0.1.0.27 release candidate built

The signed Windows 11 x64 installer embeds the exact `0.1.0.13` driver package verified at checkpoint 142. The app and installer are both `0.1.0.27`, and the app uses the existing lab feed and publisher pin. Debug and Release passed the app and updater tests. The switcher tests passed. The driver catalog verified. The updater accepted the signed installer and rejected the wrong version and publisher. Evidence is in `build/release-0127`.

At the start of the release, a direct Windows HID read of the physical A1843 still returned `90-00-64` (100% without charging). The running 0.1.0.26 app showed 100%, and the Bluetooth instance matched its baseline.

> Resume Free Magic from checkpoint 143. Verify the signed 0.1.0.26 → 0.1.0.27 upgrade and the active 0.1.0.13 filter in QEMU, then publish to lab Stable.

### 144. Free Magic 0.1.0.27 published to lab Stable

The signed installer upgraded 0.1.0.26 over the virtual USB A1843 in an isolated Windows 11 QEMU guest. It returned `0`, kept the profile, Run entry and tray preference, and started Free Magic in the user session. The running service used the expected 0.1.0.13 SYS, the USB device stack reported the filter and the virtual keyboard typed `a`. The display refreshed from 61% to 56% while charging, as set by the fixture. Evidence is in `build/vm/update-0127`.

All four release assets matched their SHA-256 after anonymous download. The updater accepted the public HTTPS installer with the expected version and publisher pin. The downloaded ZIP opened the switcher from a path with spaces. Debug and Release passed on GitHub Actions. The lab Stable manifest now offers 0.1.0.27. [Release](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.27) · [Windows checks](https://github.com/bgunn9in/free-magic/actions/runs/46505268429)

> Resume Free Magic from checkpoint 144. Run the built-in public HTTPS upgrade in the second QEMU guest from 0.1.0.26 and verify the installed 0.1.0.13 filter, profile and download cleanup.

### 145. Public upgrade passed and physical A1843 checked on 0.1.0.27

In the second Windows 11 QEMU overlay, the installed 0.1.0.26 app got 0.1.0.27 from the canonical lab Stable manifest. Its built-in updater downloaded the signed installer over public HTTPS. The downloaded SHA-256 and pinned certificate matched the release. After installation, the app and the running 0.1.0.13 driver service matched the release hashes. The profile, sign-in registration and tray preference were preserved. The app relaunched in the tray and removed its completed download directory. Evidence is in `build/vm/update-0127-public`.

On the main Windows system, the running app and driver service matched the 0.1.0.27 release. The physical A1843 kept the same Bluetooth instance and status OK. Windows HID returned `90-00-64` (100% without charging), and Free Magic showed 100%. The physical check at a lower reported charge is pending. The measurement is in `build/release-0127/hardware-battery.txt`.

> Resume Free Magic from checkpoint 145. When the physical A1843 reports less than 100%, compare the Windows HID `0x90` report with the Free Magic 0.1.0.27 display and record both values. Preserve the working Bluetooth pairing.

### 146. Physical A1843 battery reading matched at 99%

The user observed 99% in Magic Utilities and again after switching back to Free Magic 0.1.0.27. A direct Windows HID read returned `90-00-63` (99%, not charging), and the Free Magic window showed 99%. The original Bluetooth instance reported OK, and FreeMagicFilter 0.1.0.13 was active in its stack. This completes the below-100% comparison from checkpoint 145. Evidence is in `build/release-0127/hardware-battery.txt`.

### 147. Driverless app and mode controls build

The 0.1.0.28 candidate detects keyboards through Windows Raw Input and reads their HID battery collection independently of the filter. Standard key remapping in the current Windows session is opt-in. The app preserves the profile and offers a mode switch in Settings. Debug passed all six CTest checks, including the English and Russian layout audit. USB and Bluetooth QEMU overlays were created with virtual devices.

> Resume Free Magic from checkpoint 147. Package and sign the installer, verify mode switching and rollback on the virtual USB and Bluetooth A1843, and preserve the host Bluetooth pairing.

### 148. Signed bundle and updater checks

The 0.1.0.28 installer uses the existing 0.1.0.13 test-signed SYS. The default installation targets the current user. Driver changes and legacy Program Files updates use the elevated path. Debug and Release CTest, the updater cleanup test and the switcher regression suite passed. The verifier accepted the signed installer through the publisher pin on Windows without the project root certificate and rejected a modified resource, a wrong version and a wrong publisher.

> Resume Free Magic from checkpoint 148. Check a fresh installation and the switch in each QEMU guest. Verify ordinary input and battery readings without the filter, driver control and profile preservation with the filter, then return to native input.

### 149. PowerShell packaging and boot-state regression

The Bluetooth guest exposed a parser error in the bundled setup script under Windows PowerShell 5.1. The script now includes a UTF-8 BOM, and the same PowerShell version parses the source successfully. The boot transition now opens its existing registry key without replacing it. The regression test checks that pending state survives a retry during the same boot, the original BCD setting is restored after reboot, and the restore action waits until the filter is removed.

> Resume Free Magic from checkpoint 149. Repeat both mode transitions with the rebuilt signed package. Read the installer log if a guest rejects a switch, and keep the physical Bluetooth pairing intact.

### 150. Driverless installation with USB battery and Secure Boot

The QEMU USB guest installed 0.1.0.28 from a standard user session with Test Mode off, no driver service and no trusted project root. Setup returned 0 and kept the profile, including Left Option → Ctrl. The app detected the virtual USB A1843 and showed its 61% charging report. A separate VirtualBox clone booted with Secure Boot on and Test Mode off and ran the driverless app from a per-user installation. Memory Integrity was off in that initial Secure Boot run.

> Resume Free Magic from checkpoint 150. Verify keyboard input, toggle the filter in both QEMU guests, check Secure Boot refusal, and verify whether Memory Integrity can run in the isolated Secure Boot guest.

### 151. Session remapping and Secure Boot refusal

With the filter absent, Left Option + A from the virtual USB A1843 selected the text in the Windows Run field. The next standalone A replaced the selection with `a`. Raw Input reported Ctrl down on both edges of the chord's A and up on both edges of the standalone A. The second virtual keyboard also selected the text with Alt + A when session remapping was enabled. Screenshots and the serial trace are in `build/vm/modes-usb`.

The VirtualBox guest reported Secure Boot on and Test Mode off. The signed driver switch returned 1260 and the app remained in its driverless mode. The console result is in `build/vm/modes-secure/blocked-verdict.png`.

> Resume Free Magic from checkpoint 151. Complete the Test Mode reboot and driver activation in the QEMU guests. Verify the control interface, return to standard input, and keep both profiles and the host Bluetooth pairing.

### 152. Bluetooth activation and QEMU firmware preflight

The Bluetooth guest installed the app for the current user, displayed 82% through Windows HID and typed `a` with the filter absent. Canceling UAC left the base mode working. Accepting UAC on the next attempt loaded FreeMagicFilter and the app reported an active control interface, the same transport and 82%. The copied virtual pairing keys matched their baseline.

On the USB guest, `Confirm-SecureBootUEFI` could not read the optional Secure Boot UEFI variable. The installer now checks the Windows Secure Boot flag and handles an unavailable firmware variable before letting BCDEdit enforce boot policy. The tests cover Secure Boot on, off and an undefined variable. The Secure Boot VirtualBox guest became unresponsive after attempting to start Memory Integrity, so that configuration remains unverified.

> Resume Free Magic from checkpoint 152. Test modifier input with the active Bluetooth filter, remove the filter, and repeat the USB Test Mode transition with the updated preflight. Preserve the host pairing.

### 153. Bluetooth modifier input and signed test bundle

With the Bluetooth filter active and session remapping disabled, Left Option + A selected the text in the Windows Run field. A separate A typed `a` after the modifier was released. The Bluetooth guest requested a restart when removing the filter. The USB guest requested a restart after enabling Test Mode. QEMU recorded the Bluetooth guest reset. It is still necessary to verify the resulting mode and input after each restart.

The final signed 0.1.0.28 installer passed the updater's publisher pin and version checks. The verifier rejected a changed PE resource, the wrong version and the wrong publisher. Debug and Release CTest passed six checks each, and the updater cleanup test passed. The ZIP extracted into a directory with spaces, with an identical installer hash inside.

> Resume Free Magic from checkpoint 153. Finish the pending Bluetooth removal and USB activation after sign-in. Verify input, the profile and battery, then remove the USB filter and restore the original boot settings.

### 154. Bluetooth round trip and profile retention

The QEMU Bluetooth guest completed the removal after signing back in. The service query returned 1060, the saved Left Option → Ctrl assignment remained present, and the original virtual link keys still matched the baseline. The final signed package reinstalled for the current user with exit code 0. Free Magic then showed **Without driver** and 82% while the virtual A1843 typed `a` into the Windows Run field. The serial evidence and screenshot are in `build/vm/modes-bt/serial.log` and `build/vm/modes-bt/bt-base-return-input.png`.

The run also surfaced a duplicate mode dialog when the scheduled continuation and a manual continuation arrived at the same time. The rebuilt app guards the dialog and launch until the first request returns. The new signed installer passed verification, and the modified copy was rejected. The USB guest began applying Windows updates during the Test Mode restart.

> Resume Free Magic from checkpoint 154. After Windows finishes updating in the USB guest, complete activation, test the USB keyboard with the filter, remove the filter and restore the original Test Mode setting.

### 155. Operating mode documentation in both languages

The English and Russian guides now list what each mode supports and show the mode dialog. The Windows 11 guest restarted Free Magic in Russian and displayed both choices on the final 0.1.0.28 build. The guides describe the scope of session remapping, the elevation and reboot steps, and the commands that require the A1843 filter.

> Resume Free Magic from checkpoint 155. Finish the USB filter round trip. If the USB guest is still applying Windows updates, use the USB fixture in the isolated guest where Test Mode is already active. Keep the saved Bluetooth link keys.

### 156. USB filter activation and actual input

The alternate QEMU guest used the final signed 0.1.0.28 installer with Test Mode already enabled. The virtual Bluetooth connection was dropped for this run with its pairing keys retained. PnPUtil installed the live filter on the virtual USB A1843. Free Magic confirmed control exchange and displayed the USB charging report at 61%. Left Option + A selected the Run field text with session remapping off. A subsequent standalone A replaced the selection with `a`. Evidence is in `build/vm/modes-bt/serial.log`, `usb-driver-selected.png` and `usb-driver-plain.png`.

> Resume Free Magic from checkpoint 156. Finish USB filter removal, verify native input and the saved profile, and check the original USB guest once Windows Update releases its restart.

### 157. USB return to Windows HID and QEMU recovery

The alternate QEMU guest restarted during the USB filter removal. After **Continue switching**, the service query returned 1060. The virtual USB keyboard typed `a` with the filter absent and reported 61% while charging. The profile bytes matched the capture taken after the deliberate Left Option → Ctrl edit, before the USB round trip. The older harness comparison used the profile saved before that edit and correctly rejected that earlier baseline. See `build/vm/modes-bt/serial.log` and `usb-base-return-input.png`.

The standalone control check also returned 1 and Windows could no longer find the owned test certificate in either machine store. After unplugging the virtual USB fixture, the original virtual Bluetooth pair reconnected and typed `a` with the native stack and an 82% report. The host still reported the same two A1843 Bluetooth nodes.

The original USB guest exited while Windows was applying updates with the QEMU TCG assertion `gen_pinsr: (vec_len == 16)`. A read-only QCOW check found zero errors. The same isolated overlay was restarted with the Westmere-v2 CPU model and its own trace files. That run covers the outstanding Windows boot settings check.

> Resume Free Magic from checkpoint 157. Let the recovered USB guest finish servicing. Inspect the pending Test Mode operation and verify restoration of its original BCD value. Keep the host Bluetooth pairing.

### 158. Windows boot settings restored and two-mode acceptance

The recovered QEMU guest booted with effective Test Mode enabled and the original value recorded as `off`. The final signed 0.1.0.28 installer completed the pending activation, staged the filter with the virtual keyboard disconnected, removed it, and returned 3010 for boot restoration. After the guest reboot, the installer returned 0 for continuation. Windows reported Test Mode off, no pending action, no filter service, and an unchanged profile. The results are in `build/vm/modes-usb/serial-westmere-retry.log` and `qmp-events-westmere-retry.jsonl`.

The two-mode VM acceptance covers input and battery through USB and Bluetooth, advanced modifier press and release, rollback to Windows HID, profile retention, UAC cancellation, and Secure Boot refusal. The host retained the same A1843 Bluetooth nodes. The signed test ZIP is `build/modes/FreeMagic-Modes-0.1.0.28.zip` with SHA-256 `B576A30D3962CEE53B61EA8F90912F4FBC87F6666DB073A3B9F2017C31E29167`. Memory Integrity on a stable guest, physical A1843 acceptance for this build, and the public update channel remain separate checks.

> Resume Free Magic from checkpoint 158. Review the 0.1.0.28 test bundle and verify the driverless mode on a stable guest with Secure Boot and Memory Integrity active. For physical A1843 acceptance, keep the working host pairing and avoid resetting the keyboard.

### 159. Driverless mode with Secure Boot and Memory Integrity

The Windows 11 guest ran in a separate QEMU 11.1.0 overlay with WHPX. Fedora OVMF and QEMU's `uefi-vars-x64` device provided Secure Boot without guest SMM. The earlier VirtualBox configuration could not expose AMD-V through its Windows hypervisor backend. The WSL2 KVM guest reached the desktop with Secure Boot and stalled after enabling memory integrity and restarting.

Before and after the Free Magic test, the WHPX guest returned `Confirm-SecureBootUEFI=True`, `VirtualizationBasedSecurityStatus=2` and `SecurityServicesRunning=1,2` with memory integrity active. The signed 0.1.0.28 installer returned 0 from a non-elevated session. Test Mode was off. The FreeMagicFilter service and test root certificate were absent, and the control probe returned 1.

The virtual USB A1843 typed `a` with Windows HID. The app showed 61% while charging and then 47% after the fixture changed its report. The HID probe also read 47% with charging off. With session remapping enabled, Left Option + A selected the Run field text. The next standalone A replaced the selection with `a`. A repeat installation retained the saved modifier assignment. The host retained both original A1843 Bluetooth nodes with status OK. The physical keyboard and radio were never passed through. Evidence is in `build/vm/hvci-159/whpx-guest.log`, `whpx-chord-release.png`, `whpx-battery.png` and `whpx-profile-reopened.png`.

> Resume Free Magic from checkpoint 159. Repeat the driverless test over virtual Bluetooth in a WHPX guest with Secure Boot and Memory Integrity active. Verify typing, battery updates and reconnection without changing the host A1843 pairing.

### 160. Studio interface in Free Magic 0.1.0.28

The Win32 window now uses the Studio reference for both themes. The top bar shows the detected model, transport, charge and operating mode. The sidebar contains the five existing sections and the Apple, Windows and macOS presets. The A1843 map opens modifier assignments and F-key settings. The Fn layer previews the draft F1–F12 behavior and is available with the driver. Saving and discarding a draft returns keyboard focus to the current section.

In the isolated Windows 11 QEMU guest, both operating modes passed keyboard navigation, preset and assignment editing, save, discard and relaunch checks in the light and dark themes. F1 and F16 opened their settings. The top bar showed 61% and 47% from the virtual USB fixture. With the driver active, Left Option + A selected the Run field text. After release, a standalone A replaced the selection with `a`.

The top-bar mode dialog invoked the existing test-signed installer through UAC. The first reboot during filter removal paused WHPX with an XSAVE error. After a cold start of the same private disk layer, **Continue switching** completed the return to Windows HID. The window showed **Without driver** and the saved **Left Option → Ctrl** before the UI harness ran. The first harness run recreated the settings key and cleared that baseline. The harness now creates the key only when absent. See `build/vm/studio-ui/mode-returned.png` and `qemu-whpx.err`.

Debug and Release passed all six CTest cases each. The updater cleanup, mocked boot-mode and keyboard-switch tests also passed. The localization audit covered English and Russian at 96, 144 and 192 DPI. Guest logs are in `build/vm/studio-ui/driver-final.log` and `standard-final.log`. The screenshots are `build/design-preview/native-light.png` and `native-dark.png`. The QA run used virtual USB with no physical passthrough. Both original A1843 Bluetooth nodes on the host stayed in status OK. The build remains local.

> Resume Free Magic from checkpoint 160. Complete the separate Bluetooth acceptance carried over from checkpoint 159. In an isolated WHPX guest with Secure Boot and Memory Integrity active, use a virtual A1843 to verify driverless input, battery updates and reconnection. Keep the host Bluetooth pairing.

### 161. Driverless Bluetooth with Secure Boot and Memory Integrity

A new QEMU/WHPX overlay based on checkpoint 159 ran the Studio build of Free Magic 0.1.0.28 from a standard Windows 11 session. Before and after the Bluetooth test, Windows reported Secure Boot enabled, VBS running and Memory Integrity active. Test Mode was off. The FreeMagicFilter service and test root certificate were absent, and the control probe returned 1.

Windows paired with the virtual A1843 over Bluetooth Classic HID. A Windows text field received `a` with both key-down and key-up before and after the reconnect. The app read 82% on connection and 67% after a manual refresh. When the fixture disconnected, Windows retained the pair and the app showed Offline. The same keyboard initiated the reconnect and reopened both HID channels using the same link keys. The app automatically read 49% and the separate HID probe confirmed 49%.

The guest used its own virtual radio. The host retained both original A1843 Bluetooth nodes with status OK. Evidence is in `build/vm/hvci-bt-161`. See `qa-summary.txt`, `radio.log`, `bluetooth-refresh.png`, `bluetooth-offline.png`, `bluetooth-reconnected.png` and `input-after.png`.

> Resume Free Magic from checkpoint 161. Build a local test installer with the Studio interface and verify a clean driverless installation in a separate WHPX guest with Secure Boot and Memory Integrity active. Keep the host A1843 pairing.

### 162. Clean driverless installation of the Studio package

The local 0.1.0.28 installer is `build/studio-local-162/FreeMagicSetup.exe`. It includes the Studio executable tested at checkpoint 161 and uses the Free Magic Local Test signer. The installer passed the pinned signer and version check in the guest. Its SHA-256 is `DA877843D50A447CAF8ACE909055AE3935062EFBC925EC7529D07671CD7B6C57`. Release CTest passed all six checks, and updater cleanup passed.

The test ran in a new QEMU/WHPX overlay. The guest removed the earlier per-user copy through its own uninstaller and backed up the retained profile and inactive driver-mode metadata. Before setup, the active profile, program, Start shortcut, startup entry and uninstall entry were absent. The first verification helper needed a VC++ runtime DLL. A statically linked copy of the helper ran on the same guest without installing the runtime.

Interactive setup completed from an unelevated desktop with exit code 0. It installed into the current user's profile, registered the uninstall entry, created the Start shortcut and removed its staging directory. The installed app and companion installer matched the package hashes. Launching the shortcut opened Studio in **Without driver** mode with the default profile. A virtual USB A1843 typed `a` into the Run field. Free Magic and the independent USB probe both read 61% charge.

Windows reported active Secure Boot and Memory Integrity before and after the install. Test Mode stayed off. The FreeMagicFilter service, driver file, Driver Store package and test certificate trust were absent. Both original A1843 Bluetooth nodes on the host retained status OK. See `build/vm/studio-install-162/windows.log`, `install-complete.png`, `studio-installed.png` and `native-usb-input.png`.

> Resume Free Magic from checkpoint 162. Verify the standard per-user uninstall of this Studio installer in the protected WHPX guest. Check that the program, Start shortcut and uninstall entry are removed, the saved profile is retained and Windows still accepts input. Keep the host A1843 pairing.

### 163. Driver-mode preflight and automatic continuation

When the user selects **With driver**, Free Magic checks the conflicting Magic Utilities driver, Secure Boot and effective Windows Test Mode before requesting elevation. It explains the boot change, the restart and the BitLocker recovery key when applicable. When Memory Integrity is active, the dialog indicates that Windows will check driver compatibility. The signed setup rechecks the blocking conditions before changing driver-mode state. After a confirmed restart, a pending activation resumes at sign-in and Windows asks for administrator approval.

In the protected QEMU/WHPX guest, Secure Boot blocked the switch before UAC, with Test Mode off and no pending action. The first permitted guest also stayed in that state after the user declined the warning. During the first activation the certificate provider rejected the import. The installer now uses the same native certificate utility as the keyboard switcher, with a fresh certificate store lookup for ownership checks.

In a new permitted guest, the final signed package enabled Test Mode, requested a restart and opened the second UAC prompt automatically at sign-in. WHPX paused during reset and the test resumed from a cold start of the same private layer. The virtual USB A1843 typed `a` with the filter active and Free Magic showed 61% charge. Windows reported the FreeMagicFilter service running and no pending action. Both host A1843 Bluetooth nodes retained status OK. Debug and Release passed the six CTest checks each. The driver-mode and keyboard-switch tests also passed.

The local package is `build/driver-mode-163/FreeMagicSetup.exe`, SHA-256 `DD1D99B064A4D1AFE866A4C8DFF1466E38FA3AD0E63E00423997F2E1BB4C320C`. See `build/vm/driver-mode-163-p/preflight.png` and `build/vm/driver-mode-163-final` for the confirmation, restart, automatic continuation and installed-driver evidence.

> Resume Free Magic from checkpoint 163. In the isolated WHPX guest, verify the return to **Without driver** and restoration of the previous Windows Test Mode setting. Check that normal input and the saved profile survive. Keep the host A1843 pairing.

### 164. Return to driverless mode and restore the boot setting

The local 0.1.0.28 package from checkpoint 163 passed in a separate QEMU/WHPX overlay. After selecting **Without driver**, restarting Windows and confirming **Continue switching**, the FreeMagicFilter service and Driver Store package were gone. Setup also removed its test certificate from the machine Root and TrustedPublisher stores. Test Mode stayed on until the separate **Restore Windows boot settings** action.

After the second restart and **Continue switching**, Windows reported Test Mode off and the original BCD state with no `testsigning` entry. Free Magic stayed in **Without driver**, with no pending mode change or RunOnce entry. Windows received `a` from the virtual USB A1843 after each restart. The saved profile had the same SHA-256 at all three checkpoints, and the editor still showed **Left Option → Ctrl**.

WHPX paused on both restarts with an XSAVE error. Cold starts of the same private overlay let Windows finish each transition. After the test certificate was removed, Windows UAC showed **Unknown publisher** for the test installer during boot restoration. Free Magic checked the pinned signer before launching it. Both original A1843 Bluetooth nodes on the host retained status OK. The driver-mode script tests also passed.

See `build/vm/driver-mode-164/qa-summary.txt`, `restarts.log`, `mode-restored.png`, `native-after-remove.png` and `native-restored.png`.

> Resume Free Magic from checkpoint 164. In the protected WHPX guest from checkpoint 162, verify that the standard per-user uninstaller removes Studio, its Start shortcut and uninstall entry. Check that the saved profile survives and the virtual A1843 can still type. Keep the host A1843 pairing.

### 165. Uninstall Studio from Windows Settings

The per-user Free Magic 0.1.0.28 installation from checkpoint 162 passed in a private QEMU/WHPX overlay. Before testing, Studio saved **Left Option → Ctrl** and enabled **Start at Windows sign-in**. Uninstalling from **Settings → Apps → Installed apps** closed the running app and removed its files, Start menu shortcut, uninstall entry and startup entry. The installation folder remained empty. Removing the app required neither UAC nor a restart.

The saved profile matched its original SHA-256. After uninstall, the virtual USB A1843 typed `a` into the Windows Run field. Secure Boot and Memory Integrity were active before and after the test. Test Mode stayed off, and the Free Magic filter and test certificate remained absent. The source disk and UEFI variables from checkpoint 162 matched their original hashes. The host retained both original A1843 Bluetooth nodes with status OK.

See `build/vm/studio-uninstall-165/qa-summary.txt`, `uninstall-confirm.png`, `installed-apps-after.png` and `native-after-uninstall.png`.

> Resume Free Magic from checkpoint 165. In the protected WHPX guest, reinstall the local Studio package from checkpoint 162 without a driver. Verify that Studio loads the preserved Left Option → Ctrl profile and that the virtual A1843 applies the assignment. Keep the host A1843 pairing.

### 166. Reinstall Studio and verify the saved modifier

The local 0.1.0.28 installer from checkpoint 162 passed pinned-signature verification and reinstalled Studio for the current user in a separate QEMU/WHPX overlay of checkpoint 165. The Start menu shortcut opened Studio in **Without driver** mode with **Left Option → Ctrl** already selected. The profile's SHA-256 matched checkpoint 165 before setup, after setup and after turning on session remapping.

With **Remap standard keys on all keyboards** off, the virtual USB A1843's `Left Option + A` left the text in the Windows Run field unselected. After enabling the option, the same chord selected the whole field. Releasing Option left the selection in place, and the next standalone `A` replaced it with `a`. The setting applies to all keyboards in the signed-in session.

The guest confirmed Secure Boot and Memory Integrity were active, with Test Mode off and no Free Magic filter or test certificate trust. Both host A1843 Bluetooth nodes retained the same instance hashes and status OK. See `build/vm/studio-reinstall-166/qa-summary.txt`, `studio-reinstalled.png`, `mapping-off.png`, `mapping-selected.png` and `mapping-plain-a.png`.

> Resume Free Magic from checkpoint 166. In an isolated WHPX guest with Secure Boot and Memory Integrity active, verify the driverless Left Option → Ctrl assignment on the virtual Bluetooth A1843 before and after reconnecting. Check the first chord and the following standalone key. Keep the host A1843 pairing.

### 167. Driverless modifier recovery and regression checks

The original 0.1.0.28 build selected text with **Left Option + A** on the paired virtual Bluetooth A1843. Disconnecting while Option was down left Ctrl pressed in Windows. The first plain `A` after reconnection selected the text again. Windows can drop the HID link without delivering key-up to the low-level hook. Free Magic now releases tracked synthetic keys when the detected Magic Keyboard transport changes or disappears. The session remapping hook stays active.

In the protected QEMU/WHPX guest, the corrected build released Ctrl after the Bluetooth disconnect. The first standalone `A` after keyboard-initiated reconnection typed normally. **Left Option + A** selected all the text with Ctrl down on both edges of `A`. Releasing Option and pressing a separate `A` replaced the selection with `a`. The same profile worked on virtual USB after switching from Bluetooth. Disconnecting USB with Option down released Ctrl, and the first Bluetooth `A` typed normally. The profile and virtual pairing hashes matched the baseline. Both host A1843 Bluetooth nodes stayed OK with the same instance hashes.

Studio read 57% after Bluetooth reconnection and 64% after retrying a rejected battery request. The independent HID probe also read 64%. Secure Boot blocked **With driver** before elevation. The guest confirmed active Secure Boot and Memory Integrity, Test Mode off, no filter or test certificate trust, and no pending mode change.

The local corrected installer verified against the pinned certificate and relaunched Studio after per-user installation with sign-in startup enabled. The first setup attempt hit a read-only executable copied from the old test ISO. Clearing the attribute on that exact fixture let setup proceed. The first relaunch probe waited for the whole installer process tree. The repeat waited for the setup process alone and confirmed a new Free Magic PID. The verifier rejected an altered package, the wrong version and the wrong certificate. Both builds passed all six CTest checks in Debug and Release. The boot-mode, switcher and updater cleanup tests passed.

The local package is `build/vm/studio-bt-167/candidate/FreeMagicSetup.exe`, SHA-256 `FC3C96715A5485A5A988594ACCDEAB4EEDAFCE876B9DD34FA37A6BF46B16C7E8`. See `build/vm/studio-bt-167` for `qa-summary.txt`, `original-stuck-ctrl.txt`, `fixed-disconnect-trace.txt`, `fixed-reconnect-trace.txt`, `fixed-usb-to-bt-trace.txt` and `protected-refused.png`. Physical A1843 acceptance, the public update feed and driver qualification with Microsoft signing remain separate.

### 168. Free Magic 0.1.0.28 public lab update

The 0.1.0.28 prerelease was built from `bbc57f1` with the lab channel URL and existing publisher pin. The signed installer, switcher ZIP, public certificate and checksum file matched the anonymously downloaded assets. The update verifier accepted the public installer with the expected version and signer. The ZIP extracted into a folder with spaces and its contents matched the release staging files. Debug and Release passed locally and in GitHub Actions. [Prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.28) · [Windows tests](https://github.com/bgunn9in/free-magic/actions/runs/47570198550)

A private QEMU overlay started from the saved 0.1.0.27 public-update guest. A guest restart before the test restored automatic sign-in after the hibernated session opened on the lock screen. The installed 0.1.0.27 and active 0.1.0.13 filter passed the baseline checks. After the lab Stable manifest advanced in `06df008`, GitHub's canonical HTTPS URL served 0.1.0.28 once its cache refreshed. The guest used that URL without overrides. [Lab Stable manifest](https://raw.githubusercontent.com/bgunn9in/free-magic/main/updates/lab/stable.txt)

The built-in updater downloaded the public installer with SHA-256 `EAA943FA664EC73015657279798F6179675CCAF804BC49669171BB149EE833A2`. After guest UAC approval, setup installed the exact 0.1.0.28 executable and kept the 0.1.0.13 filter active on the virtual USB A1843. The registry profile matched byte for byte. The device name, battery saver, update channel, storage choice, startup and tray settings were preserved. Studio relaunched in the tray with `--after-update`, removed the completed download directory and reported that it was current on the next check. Windows received `a` from the virtual A1843. The upgrade itself required no guest reboot.

See `build/vm/update-0128-public/qa-summary.txt`, `public-offer-0128.png`, `public-uac-0128.png`, `public-current-0128.png` and `public-usb-input.png`. Both host A1843 Bluetooth nodes retained the same instance hashes and status OK. Microsoft driver signing remains deferred.
