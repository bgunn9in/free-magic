# QEMU tests for Free Magic

[Русская версия](README.ru.md)

The runner needs an isolated Windows 11 VM with a test-signed Free Magic filter and an unlocked desktop. Use an English input layout to run commands in the guest. The lab directory passed to `run.py` must contain a `qmp.py` helper and the `qemu-desktop-serial.log` file that receives COM1 output. The lab VM images and Bumble radio under `build/vm/` live in the local workspace.

## Bluetooth

1. Configure CMake with `-DFREE_MAGIC_QEMU_TESTS=ON`. Build `free_magic_guest_test.exe` and mount it in the guest as `D:\GuestQA.exe`.
2. Pair the virtual A1843 at `02:FA:00:00:00:06` in the guest. Close the Free Magic app so the probe can send its own profile to the filter.
3. Start the radio on `127.0.0.1:33243`. Its `keys` command sends `key_reports(RELEASE, BATTERY)` from `reports.py` at 80 ms intervals over the HID channel. The runner also uses `status`, `accept`, `reject`, `silent`, and `peer-reconnect`.
4. Start QEMU with the QMP helper and serial logging, then run the test. The local lab at `build/vm/accept-0117/clean` uses QMP port `4493`.

```powershell
python tests/qemu/run.py build/vm/accept-0117/clean
```

The probe checks Windows key presses and releases for F1–F19, Fn, Eject, and modifiers. It reads the battery and exercises Bluetooth control, including a missing reset acknowledgment. For a slow TCG guest, the input probe supports `input --slow-input` or `usb-input --slow-input`. This gives Windows up to 45 seconds and returns once it sees all expected key releases.

If the virtual Bluetooth radio stops forwarding HID, leave the Windows `DevicePairingWizard.exe` open in the guest to keep discovery running.

## USB and transport changes

Start `python tests/qemu/usb_keyboard.py` and add the usbredir channel to the VM.

```text
-chardev socket,id=labkbd,host=127.0.0.1,port=33244
-device usb-redir,chardev=labkbd,bus=usb.0,id=virtualkeyboard,msos-desc=off
```

Run `python tests/qemu/run.py <lab-directory> --usb` for 25 key presses and releases and a reading from the separate HID battery collection. Use `--dual` to check changes between Bluetooth and USB. The Bluetooth `hold` command holds the physical left Option key. `disconnect` drops the link and blocks incoming connections from Windows until `peer-reconnect`. The USB command channel is at `127.0.0.1:33245`.

Both emulators use loopback. The USB fixture implements the keyboard and battery collections. Real hardware tests cover the other HID collections, power draw, and physical transport changes.

## Russian layout and AltGr

Install Magic Keyboard Layouts in the guest. Run `python tests/qemu/run.py <lab-directory> --altgr` to test layout `a0000419` and the Windows preset over both transports. Windows should receive `у` from E and `₽` from right Command + 8. The Bluetooth radio's `altgr` command sends `altgr_reports(RELEASE)` at 80 ms intervals and returns `Sent altgr`. The USB fixture has its own `altgr` command. [Russian Magic Keyboard layout](https://magicutilities.net/magic-keyboard/help/keyboard-layouts/layout-mu?layout=Russian)

## Battery alerts and reminders

Start from a separate VM layer with the test filter installed, and connect the USB fixture. Include [battery-alerts.ps1](battery-alerts.ps1) on the ISO as `D:\BatteryQA.ps1` and the app under test as `D:\Settings.exe`. Sign in to the guest and run `python tests/qemu/run.py <lab-directory> --battery`.

The fixture sends 61%, 10%, 5%, and 100% through the USB HID battery collection. The test checks dialog text, the saved 15-minute reminder, the restart while that reminder is pending, the dialog after the reminder is due, and the option to hide the low-battery dialog. It changes the stored timestamp to make the reminder due, then restores the original guest settings.

## Install, update, and resume

The Windows guest installation fixture uses `D:\Old` and `D:\New` for the 0.1.0.7 and 0.1.0.8 packages, their drivers, and the installer script. In the guest, import the matching public test certificates and run `installer.ps1 clean`, `installer.ps1 update`, and `installer.ps1 uninstall` as administrator.

For the rollback audit, put an older and a newer test-signed release in those folders and run `installer.ps1 audit` as administrator in a disposable guest. The test starts with a clean install, forces a file restore to fail, checks that driver rollback can still run, and then updates and uninstalls with a second user's profile loaded. It checks that the original settings survive.

For S4, run `hibernate.cmd` in a regular guest session. Save the COM1 and radio logs before starting the VM again. Verify the restored session and process ID, then rerun the input test.
