# Free Magic user guide

[Читать по-русски](guide.ru.md)

Free Magic configures the Apple Magic Keyboard 2 with Numeric Keypad (A1843) on Windows 11 x64. The same saved profile applies over Lightning USB and Bluetooth. Free Magic also recognizes the compact A1644, which uses standard Windows keyboard input. The screenshots of Overview, Power and Settings were taken in 0.1.0.23.

## Install and connect

Install with `FreeMagicSetup.exe` on Windows 11 x64. New installations start without the filter. If you use Magic Keyboard Utilities on the same PC, use the switcher from the release ZIP to move between the two utilities. [Installation and migration](release.md)

Plug in a Lightning cable that carries data, or add the keyboard under **Windows Settings → Bluetooth & devices**. If Windows displays a code, type it on the Apple keyboard and press Enter. Open Free Magic from the notification area after connecting.

## Overview

**Overview** shows the keyboard model, active connection and filter status. Free Magic identifies the model by its USB or Bluetooth product ID. The ID does not identify the finish, so different colors of a model share the same display name. Click the battery reading to request an update. **Current profile** shows the saved modifier preset, the F1–F12 mode and the Fn + Space assignment. If Num Lock is off or Windows Mouse Keys is active, a message explains why the keypad behaves differently.

![Overview showing the Bluetooth connection, charge and current profile](images/overview-en.png)

Pause the pointer over a control or a choice in a list or menu to read its description. Use **Edit key assignments** to open the editor or **Keyboard shortcuts** to look up an action.

## Operating modes

| Feature | Without driver | With driver |
| --- | --- | --- |
| USB and Bluetooth typing, battery and alerts | Windows HID | Available |
| Remapping standard keys | Optional, affects all keyboards in the signed-in session | A1843 only |
| Fn, Eject and Fn shortcuts | Windows defaults for events it exposes | Configurable on A1843 |
| Bluetooth commands to the A1843 | Driver required | Sleep, device rename and reset |

Select the current mode in the top bar or use **Settings → Operating mode**. **Without driver** shows the connection, battery and alerts and leaves input to Windows. Turn on **Remap standard keys on all keyboards** to apply saved changes to ordinary keys that Windows reports. That option is off initially. It applies to other keyboards in the same Windows session, stops when you close Free Magic, and has the usual Windows restrictions on input to elevated apps and secure screens.

Choose **With driver** for A1843-only remapping, Fn, Eject, Fn combinations and Bluetooth controls for the keyboard. Free Magic keeps your profile when you switch modes. For the test-signed driver, Free Magic explains any boot changes before Windows asks for administrator approval. If setup needs a restart, driver installation resumes after you sign in. Use **Continue switching** to retry if you cancel the prompt. [Test Mode and rollback](release.md#choose-an-operating-mode)

![Operating mode dialog with a connected Bluetooth A1843](images/operating-mode-en.png)

## Keys

1. Open **Keys**. Choose **Apple**, **Windows** or **macOS** in the sidebar to start from its mappings.
2. Select a modifier on the keyboard map. The top line identifies the physical key. The line below shows its assigned action.
3. Select a role under **Assignment**. **Use preset** follows the selected preset. **Keep original role** uses the physical key’s standard Windows action.
4. Click **Save**. You can switch pages while editing and save or discard the whole draft from any page. **Defaults** loads the original settings into the editor for review.

Use **Without Fn** and **With Fn** above the keyboard to preview what the F1–F12 row does. **With Fn** is available when you use the driver. To change the behavior, select an F key to open its settings.

## Function keys

Select F1–F19, Eject or Clear on the map to open its setting on **Function keys**. **Media functions without Fn (Fn Lock)** makes F1–F12 control media and other system functions directly. Hold Fn to get the F-key codes. Fn + Esc switches this mode unless you have assigned the shortcut to Pause. If you assign Num Lock to Clear, press it to switch the keypad between numeric input and navigation.

The switches under **F13–F19** enable the listed actions. Select **Apps for F16–F19** to choose a file, shortcut or app for one of the four keys. Clear an app field to use the default app again. When **Fn opens emoji** is enabled, tap and release Fn to open the Windows emoji picker. The shortcut table reflects the current editor values, including edits you have yet to save.

## Power

**Power** is where you refresh the charge and configure alerts. **Battery alerts** lets you choose the thresholds and decide which events show a dialog or a Windows notification. From an alert dialog, you can defer it for 15 minutes or hide dialogs for that type.

![Power page with battery refresh, alerts and keyboard sleep controls](images/power-en.png)

**Put keyboard to sleep** is available over Bluetooth. Press a key to wake the A1843. **A1843 power saving** lets selected Windows events sleep the keyboard automatically. The **Fn + Space puts the computer to sleep** switch acts on the PC and is saved with the keyboard profile.

## Settings

Choose **English** or **Русский**. Free Magic restarts when you change the language. Use **Light** or **Dark** in the top bar to switch themes. To follow the system setting, choose **Match Windows** under **Appearance**. An amber highlight marks the active choice. A dotted outline shows keyboard focus.

![Settings page with the language and appearance selectors](images/settings-en.png)

![Overview in the light theme, with a mint selection in the sidebar and a battery card](images/overview-light-en.png)

Look for the small mint keyboard in the Windows notification area. If it is hidden, open the overflow menu next to the clock.

![Application icon and 16-pixel tray icon on light and dark backgrounds](images/icons.png)

Use **Apple keyboard layouts** to check for Russian (Magic Utilities) or to open the official downloads. After installing a layout, add it under **Language & region** in Windows. **Keyboard name** changes what Free Magic shows. On Bluetooth you can also write the name to the A1843. [Magic Keyboard Layouts](https://magicutilities.net/magic-keyboard/help/keyboard-layouts)

**More settings** includes sign-in startup, the notification area, Bluetooth commands, desktop animation, and profile storage. **Settings storage** moves the profile between the current user's Windows registry and `%APPDATA%\FreeMagic\A1843.ini`. **Update settings** selects a channel and how often Free Magic checks. Select **Check for updates** to check immediately.

When you choose **Download and install**, Free Magic shows the download and signature verification. The installer shows its own progress. Windows asks for approval if the update needs administrator rights.

With **Start at Windows sign-in** enabled, Free Magic starts when you close the installer after a successful update. **Start minimized to the tray** controls whether its main window opens. If Windows needs to restart, Free Magic starts when you sign in again.

## When the keyboard stops responding

Open **Overview** to see whether Windows detects the keyboard and whether the filter responds. If the device is detected, try **More settings → A1843 recovery → Restart Free Magic** first. Restarting the driver or reinstalling the device node may prompt for administrator approval.

Use **Pair A1843 again** if you need to recreate the Bluetooth pairing. It removes the saved pair before opening the Windows wizard. A factory reset also clears the saved pair after the keyboard confirms the command. [Driver and Bluetooth diagnostics](a1843.md)
