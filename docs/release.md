# Installing, signing, and validating Free Magic

[Русская версия](release.ru.md)

## Choose an operating mode

Starting with 0.1.0.28, open the signed `FreeMagicSetup.exe` for a per-user installation. New installations use **Without driver**. This mode uses Windows HID, so it works without Test Mode or importing the test certificate. Updates keep the existing profile and driver choice. To update a legacy installation under Program Files, Windows can ask for elevation.

On a test PC or VM, select **Settings → Operating mode → With driver**. Free Magic checks the current Test Mode and Secure Boot state and looks for the Magic Utilities driver before requesting administrator approval. If Secure Boot blocks Test Mode, **Without driver** stays available. If Windows allows the change, Free Magic explains what Test Mode does and enables it after you approve UAC. If Test Mode is already on, setup proceeds directly to the driver. Windows checks driver compatibility under its current policies. [Windows Test Mode](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option) · [BitLocker recovery](https://learn.microsoft.com/en-us/windows/security/operating-system-security/data-protection/bitlocker/preboot-recovery-screen)

Free Magic verifies the installer against the project certificate before requesting elevation. UAC can show **Unknown publisher** until Windows trusts that certificate. When setup asks for a restart, save your work before approving it. Driver installation resumes after you sign in and Windows asks for administrator approval. Use **Continue switching** to retry if you cancel that prompt. To remove the filter, select **Without driver**. If Free Magic changed Test Mode, select **Restore Windows boot settings** after removing the filter. Mode switches keep the Windows Bluetooth pairing.

## Legacy lab installation through 0.1.0.27

Use an isolated Windows 11 x64 system or VM with test signing enabled. Take a snapshot before installing in a VM. If Magic Keyboard Utilities is installed on the test system, follow the migration steps below.

Download the ZIP and its SHA-256 file from the same release. In the downloads directory, run PowerShell and compare the result with the matching line in the checksum file. [Free Magic releases](https://github.com/bgunn9in/free-magic/releases) · [Windows test signing](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option)

```powershell
Get-FileHash .\FreeMagic-A1843-Windows11-0.1.0.19-local-test.zip -Algorithm SHA256
```

Extract the ZIP. Open PowerShell as administrator in the extracted directory and add the public certificate to the test system.

```powershell
certutil -f -addstore Root .\Driver\FreeMagic-Test.cer
certutil -f -addstore TrustedPublisher .\Driver\FreeMagic-Test.cer
```

Run `Install.cmd` and accept the UAC prompt. The installer stages the driver, adds a Start menu shortcut, and creates a Windows Installed apps entry. If setup reports `3010`, restart the test system. Open Free Magic A1843 from Start.

For the standalone lab release, run the certificate commands with `.\FreeMagic-Test.cer` from the download directory and then open `FreeMagicSetup.exe`.

Use Installed apps to remove Free Magic. Uninstall retains the user profile.

## Local test signing

Create a personal code-signing certificate once on the build machine. Pass its thumbprint to reuse it in later builds. The private key stays in your user profile. The package contains the public `FreeMagic-Test.cer`. [New-SelfSignedCertificate](https://learn.microsoft.com/en-us/powershell/module/pki/new-selfsignedcertificate)

```powershell
$certificate = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=Free Magic Local Test' `
    -CertStoreLocation Cert:\CurrentUser\My -KeyAlgorithm RSA -KeyLength 3072 `
    -KeyExportPolicy NonExportable -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(3)
& .\driver\build.ps1 -Runtime -TestCertificateThumbprint $certificate.Thumbprint
```

The script signs `FreeMagicFilter.sys`, generates the catalog from the package, then signs `FreeMagicFilter.cat` with the same certificate. Windows 11 loads this package in `TESTSIGNING` mode. Standard Windows installation requires a Microsoft-signed driver. [Windows kernel-mode signing policy](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-)

## Migrate from Magic Keyboard Utilities

1. Record the mappings you want to keep. Take a snapshot if you use a VM.
2. Remove Magic Utilities in Installed apps and restart Windows. Version 3.1.6.1 appears as Magic Utilities - Version 3.1.6.1. The separate Magic Keyboard Layouts package can stay installed.
3. Install Free Magic. Check normal typing, Fn, Eject, F1–F19, modifiers on both sides, Russian AltGr, and the battery reading.
4. To roll back, uninstall Free Magic, restart Windows, and reinstall Magic Keyboard Utilities.

Setup checks for the `MagicKeyboard` driver service before changing the system. An update keeps the profile in the registry or INI file selected by the user. If setup fails, it attempts each rollback step and removes driver packages it added in that attempt. If a restore fails, setup reports which step failed and leaves the backup directory in place. [PnPUtil command syntax](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax)

## Switch keyboard utilities

Download the switcher ZIP, extract it in full, and double-click `Switch-Keyboards.cmd` on Windows 11. The archive includes the PowerShell script, the signed installer, and its public certificate. The menu can enable Free Magic, enable Magic Utilities, disable either utility, or disable both. From 64-bit Windows PowerShell, add `-Action Status` to read the app and driver state without requesting elevation. [Free Magic releases](https://github.com/bgunn9in/free-magic/releases)

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Switch-Keyboards.ps1
```

Enabling a utility first disables the other one. Windows Plug and Play loads the selected driver when the A1843 connects. Disabling a utility stops it, disables its sign-in entries, backs up its driver package and removes the package from the Driver Store. The application files, settings, keyboard layouts and Bluetooth pairing stay in place.

The menu asks before trusting the lab certificate on test-signing Windows. The 0.1.0.28 switcher also offers **Enable Free Magic without driver**. To switch back, Magic Keyboard Utilities must already be installed. When running the switcher from source, pass the folder containing the signed installer and its certificate with `-BundleDirectory`. The switcher verifies the driver installer before it removes an active driver.

The switcher requests UAC for changes. When Windows requires a restart, it offers to restart after you save your work. Open the same script after signing in and press Enter to continue the saved action. Driver backups and `switch.log` are kept in `%SystemRoot%\System32\FreeMagicA1843Switch`. [PnPUtil return values](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-return-values)

## Update channels

Use Settings → Update settings to select Stable, Beta, Development, or a custom HTTPS feed. The same dialog controls the check interval. Check for updates queries the feed immediately. Check in browser opens the release page. When the app finds a newer version, you can open its release page or skip that version for the selected channel. [Public channel manifests](https://github.com/bgunn9in/free-magic/tree/main/updates)

A feed is a two-line UTF-8 file served over HTTPS with status 200. The first line is the version `A.B.C.D`. The second is the HTTPS URL of the release page. `0.0.0.0` means the channel has no published release. Update the channel manifest after the corresponding release is public.

For a built-in installation, build the app with `-DFREE_MAGIC_UPDATE_PUBLISHER=<publisher-certificate-SHA-256>`. Publish a standalone Authenticode-signed `FreeMagicSetup.exe` under tag `vA.B.C.D`. Its numeric `VERSIONINFO` must match the feed. Include a checked Microsoft-signed driver package inside the installer. The pinned certificate belongs to the installer publisher. Microsoft signs the driver in the package.

Download and install is available for the default feed URLs when the app has a publisher pin. The app downloads the EXE over HTTPS and verifies the Authenticode signature, signer certificate hash, and version before Windows starts it. With a custom URL or an empty pin, the app opens the release page.

### Public lab feed

Build the app with `FREE_MAGIC_RELEASE_BASE=https://raw.githubusercontent.com/bgunn9in/free-magic/main/updates/lab` and the SHA-256 of the lab signing certificate in `FREE_MAGIC_UPDATE_PUBLISHER`. Select Stable in that build to use the lab manifest. Use a separate Windows test system for the test-signed driver. A driverless installation can verify the signed update against the built-in publisher pin without adding the project certificate to the Windows trust store. [Lab manifest](https://github.com/bgunn9in/free-magic/blob/main/updates/lab/stable.txt)

To build the lab EXE, prepare the same `FreeMagic.exe`, `Version.txt`, and signed `Driver` directory used for the lab ZIP. Point CMake at that directory. Sign the generated `FreeMagicSetup.exe` with the pinned certificate before uploading it to a prerelease.

```powershell
cmake -S installer/lab -B build/lab-setup -A x64 "-DFREE_MAGIC_LAB_PAYLOAD=<bundle-directory>"
cmake --build build/lab-setup --config Release
```

### Updater verification

Build the update verifier with the commands below. Run `update_test.exe verify <file> <version> <thumbprint>` for a local EXE or `update_test.exe download <HTTPS-URL> <version> <thumbprint>` for a download. It returns `0` on success or `1` if verification fails.

```powershell
cmake -S tests/update -B build/update-acceptance
cmake --build build/update-acceptance --config Release
ctest --test-dir build/update-acceptance -C Release --output-on-failure
```

## Validate a release with Secure Boot and HVCI

1. Run `.\driver\build.ps1 -Runtime` without `-TestSign`. Keep the INF, SYS, and CAT together. The script runs InfVerif and Inf2Cat.
2. Use a separate machine with the target Windows 11 version to run HLK. Connect the A1843 over USB and Bluetooth. Run the applicable device tests, including HyperVisor Code Integrity Readiness, and save the `.hlkx`. [Windows HLK](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/) · [HVCI readiness test](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/testref/driver-compatibility-with-device-guard)
3. Submit the `.hlkx` through Hardware Dev Center with an EV certificate linked to the account. Verify the returned driver and catalog with `signtool verify /kp /v /c FreeMagicFilter.cat FreeMagicFilter.sys`. Build the installer with the returned driver files. The test certificate is only for lab packages. [Microsoft Partner Center](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/) · [Driver signing options](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)
4. On a clean Windows 11 system, confirm that `Confirm-SecureBootUEFI` returns `True` and `SecurityServicesRunning` in `root\Microsoft\Windows\DeviceGuard` includes `2`. Install the package. Check that the filter loads, input works on both transports, the keyboard recovers when switching transports and after hibernation, and uninstall works. [Windows memory integrity and HVCI](https://learn.microsoft.com/en-us/windows/security/hardware-security/enable-virtualization-based-protection-of-code-integrity)

After installation, run `.\driver\verify-release.ps1 -DriverDirectory <package-path>` as administrator. It checks the catalog signer, whether the INF and SYS match the catalog under kernel-mode signing policy, Secure Boot and HVCI, boot options, and the installed SYS hash.
