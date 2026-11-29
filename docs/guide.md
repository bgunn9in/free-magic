# Free Magic user guide

[Читать по-русски](guide.ru.md)

Free Magic configures the Apple Magic Keyboard 2 with Numeric Keypad (A1843) on Windows 11 x64. The same saved profile applies over Lightning USB and Bluetooth. Free Magic also recognizes the compact A1644. It uses standard Windows keyboard input. The screenshots show the interface in the current source tree.

## Install and connect

Follow the installation guide to install the app and filter. The public lab package uses a test certificate and requires Windows test signing. If you use Magic Keyboard Utilities on the same PC, use the switcher from the release ZIP to move between the two utilities. [Installation and migration](release.md)

Plug in a Lightning cable that carries data, or add the keyboard under **Windows Settings → Bluetooth & devices**. If Windows displays a code, type it on the Apple keyboard and press Enter. Open Free Magic from the notification area after connecting.

## Overview

**Overview** shows the keyboard model, active connection and filter status. Free Magic identifies the model by its USB or Bluetooth product ID. The ID does not identify the finish, so different colors of a model share the same display name. Click the battery reading to request an update. **Current profile** shows the saved modifier preset, the F1–F12 mode and the Fn + Space assignment. If Num Lock is off or Windows Mouse Keys is active, a message explains why the keypad behaves differently.

![Overview showing the Bluetooth connection, charge and current profile](images/overview-en.png)

Pause the pointer over a control or a choice in a list or menu to read its description. Use **Edit key assignments** to open the editor or **Keyboard shortcuts** to look up an action.

## Keys

1. Open **Keys** and choose a preset if you want to start from the Apple, Windows or macOS mappings.
2. Click a modifier on the left or right side. The top line of each tile identifies the physical key. The line below shows what it sends.
3. Select a role under **Assignment**. **Use preset** follows the selected preset. **Keep original role** uses the physical key’s standard Windows action.
4. Click **Save**. **Defaults** loads the original settings into the editor so you can review them before saving.

![Keys page with the selected Caps Lock tile and its assignment](images/keys-en.png)

**Media functions without Fn (Fn Lock)** makes F1–F12 control media and other system functions directly. Hold Fn to get the F-key codes. Fn + Esc switches this mode unless you have assigned the shortcut to Pause. Eject and Clear have their own lists. If you assign Num Lock to Clear, press it to switch the keypad between numeric input and navigation.

The switches under **F13–F19** enable the listed actions. Select **Apps for F16–F19** to choose a file, shortcut or app for one of the four keys. Clear an app field to use the default app again. When **Fn opens emoji** is enabled, tap and release Fn to open the Windows emoji picker. The shortcut table reflects the current editor values, including edits you have yet to save.

## Power

**Power** is where you refresh the charge and configure alerts. **Battery alerts** lets you choose the thresholds and decide which events show a dialog or a Windows notification. From an alert dialog, you can defer it for 15 minutes or hide dialogs for that type.

![Power page with battery refresh, alerts and keyboard sleep controls](images/power-en.png)

**Put keyboard to sleep** is available over Bluetooth. Press a key to wake the A1843. **A1843 power saving** lets selected Windows events sleep the keyboard automatically. The **Fn + Space puts the computer to sleep** switch on **Keys** acts on the PC.

## Settings

Choose **English** or **Русский**. Free Magic restarts when you change the language. Under **Appearance**, choose **Light**, **Dark** or **Match Windows**. Both themes use mint to mark a selection and blue to show keyboard focus. [WINTERMUTE Desktop](https://github.com/bgunn9in/wintermute-desktop/blob/main/zebar/starter-local/wintermute-theme.css)

![Settings page with the language and appearance selectors](images/settings-en.png)

![Overview in the light theme, with a mint selection in the sidebar and a battery card](images/overview-light-en.png)

Look for the small mint keyboard in the Windows notification area. If it is hidden, open the overflow menu next to the clock.

![Application icon and 16-pixel tray icon on light and dark backgrounds](images/icons.png)

Use **Apple keyboard layouts** to check for Russian (Magic Utilities) or to open the official downloads. After installing a layout, add it under **Language & region** in Windows. **Keyboard name** changes what Free Magic shows. On Bluetooth you can also write the name to the A1843. [Magic Keyboard Layouts](https://magicutilities.net/magic-keyboard/help/keyboard-layouts)

**More settings** includes sign-in startup, the notification area, Bluetooth commands, desktop animation, and profile storage. **Settings storage** moves the profile between the current user's Windows registry and `%APPDATA%\FreeMagic\A1843.ini`. **Update settings** selects a channel and how often Free Magic checks. Select **Check for updates** to check immediately.

## When the keyboard stops responding

Open **Overview** to see whether Windows detects the keyboard and whether the filter responds. If the device is detected, try **More settings → A1843 recovery → Restart Free Magic** first. Restarting the driver or reinstalling the device node may prompt for administrator approval.

Use **Pair A1843 again** if you need to recreate the Bluetooth pairing. It removes the saved pair before opening the Windows wizard. A factory reset also clears the saved pair after the keyboard confirms the command. [Driver and Bluetooth diagnostics](a1843.md)
