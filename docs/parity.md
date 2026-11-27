# Free Magic acceptance

[Русская матрица и полный журнал контрольных точек](parity.ru.md)

The reference configuration is Magic Keyboard Utilities 3.1.6.1 with its 3.1.5.3 driver on a Russian-layout A1843. Free Magic targets Windows 11 x64. Record the Windows build, app and driver versions, transport, expected behavior, and observed result for each hardware test. The current [0.1.0.19 lab prerelease](https://github.com/bgunn9in/free-magic/releases/tag/v0.1.0.19) uses a test-signed driver.

## Feature matrix

| Scenario | Acceptance criteria | Evidence and open checks |
| --- | --- | --- |
| USB and Bluetooth | Typing and battery readings recover on reconnect. Switching transports releases held keys. Other keyboards keep working. | Fn, Eject, reconnect, and battery readings passed on physical hardware over both transports. The held-key transport test passed in QEMU. |
| F1–F12, Fn Lock, and media keys | Both modes and Fn + Esc produce the expected function keys or actions. Check brightness, system actions, seek, and Stop with Shift. | Mapping tests pass. Verify the effects in desktop apps and on a supported monitor. |
| F13–F19 and keypad | F13–F15 send the system keys, F16–F19 launch the selected apps, and Fn, Eject, and Clear follow their assignments. Check Num Lock, keypad equals, ISO key swap, emoji, and Fn + Space. | A limited USB profile passed on a physical A1843. The broader mapping is covered by automatic and QEMU tests. |
| Modifiers and layout | Individual assignments, all three presets, and the Ctrl and Command or Option and Command swaps work on both sides. Right Alt acts as AltGr. Copilot matches Windows + C. | QEMU verified presets and Russian AltGr. The Copilot action sends Windows + C. Verify its effect on the physical test PC. |
| Battery and alerts | Both transports report charge and charging status. Thresholds, dialog preferences, and reminders persist. | Physical battery readings passed over both transports. QEMU verified all three thresholds, snoozing, and restart. |
| Name and pairing | The local name persists. A confirmed rename updates the device and Windows. A confirmed factory reset restores the default name and removes the pairing. Errors and timeouts preserve a recovery path. | QEMU covered the commands and failure cases. Verify the name shown after a physical reconnect and the factory reset on a spare A1843. |
| Power management | Bluetooth suspend works manually and on the selected Windows events. Input and battery data return after wake. | Manual suspend and S3/S4 starting on Bluetooth passed on hardware for both A/B variants. USB-at-sleep tests, Modern Standby, and battery drain measurements remain open. |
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
