# Приёмка Free Magic для Windows 11

## Лабораторная установка

Проверяйте этот архив на отдельной Windows 11 x64 с тестовым режимом и снимком системы. Для установки требуется разрешение UAC. В гостевой Windows с правами администратора добавьте открытый лабораторный сертификат из архива в оба хранилища. [Тестовый режим Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option)

~~~powershell
certutil -f -addstore Root .\Driver\FreeMagic-Test.cer
certutil -f -addstore TrustedPublisher .\Driver\FreeMagic-Test.cer
~~~

Откройте `Install.cmd`, затем запустите **Free Magic A1843** из меню «Пуск». Установщик подготавливает драйвер, добавляет ярлык и регистрирует приложение в «Установленных приложениях». При коде `3010` перезагрузите гостевую Windows. Удаление доступно в списке приложений Windows и оставляет профиль пользователя.

## Локальная подпись

На машине сборки один раз создайте личный сертификат для тестовой подписи. Для следующих сборок укажите отпечаток уже созданного сертификата. Закрытый ключ хранится в профиле пользователя. В пакет записывается только открытый `FreeMagic-Test.cer`. [Создание сертификата в PowerShell](https://learn.microsoft.com/en-us/powershell/module/pki/new-selfsignedcertificate)

~~~powershell
$certificate = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=Free Magic Local Test' `
    -CertStoreLocation Cert:\CurrentUser\My -KeyAlgorithm RSA -KeyLength 3072 `
    -KeyExportPolicy NonExportable -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(3)
& .\driver\build.ps1 -Runtime -TestCertificateThumbprint $certificate.Thumbprint
~~~

Сборка подписывает `FreeMagicFilter.sys`, генерирует каталог по содержимому пакета и подписывает `FreeMagicFilter.cat` тем же сертификатом. Windows 11 загружает такой драйвер в режиме `TESTSIGNING`. Для загрузки при штатной политике подписи Windows требуется пакет с подписью Microsoft. [Политика подписи Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-)

## Миграция с Magic Keyboard Utilities

1. Сохраните нужные назначения в Magic Keyboard Utilities и сделайте снимок тестовой Windows.
2. Удалите **Magic Utilities** через «Установленные приложения» и перезагрузитесь. Установленная версия 3.1.6.1 отображается как **Magic Utilities - Version 3.1.6.1**. Бесплатные Magic Keyboard Layouts устанавливаются отдельным пакетом и могут использоваться дальше.
3. Установите Free Magic, проверьте обычный ввод и назначьте клавиши в окне программы. Для основных проверок нужны Fn, Eject, F1–F19, обе стороны модификаторов, русский `AltGr` и показ батареи.
4. Для возврата удалите Free Magic, перезагрузите Windows и установите прежний пакет Magic Keyboard Utilities.

Установщик проверяет присутствие службы драйвера `MagicKeyboard` до изменения системы. Обновление Free Magic сохраняет профиль в выбранном хранилище, реестре или INI. При сбое установки скрипт восстанавливает заменённые файлы и удаляет новые пакеты Free Magic, добавленные этой попыткой. [Управление драйверами PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax)

## Канал обновлений

Free Magic берёт данные по умолчанию из публичного каталога обновлений. В «Настройки → Настроить обновления…» можно выбрать стабильный, бета- или канал разработки, указать свой HTTPS-манифест и задать частоту проверки, включая интервал в два дня. «Проверить обновления» сразу обращается к каталогу, а «Проверить через браузер» открывает страницу выпусков. При обнаружении новой версии можно открыть её страницу или пропустить её в выбранном канале. [Публичные манифесты Free Magic](https://github.com/bgunn9in/free-magic/tree/main/updates)

Манифест содержит две строки UTF-8. Первая содержит версию `A.B.C.D`, вторая содержит HTTPS-адрес страницы выпуска. Сервер отдаёт файл с HTTP 200. Версия `0.0.0.0` обозначает пустой канал. Обновляйте соответствующий манифест после появления выпуска на странице.

Для встроенной установки соберите приложение с `-DFREE_MAGIC_UPDATE_PUBLISHER=<SHA-256-сертификата-издателя>`. На странице выпусков опубликуйте самодостаточный Authenticode-подписанный `FreeMagicSetup.exe` под тегом `vA.B.C.D`. Числовая версия файла в `VERSIONINFO` должна совпадать с версией манифеста. Установщик должен включать проверенный пакет драйвера с подписью Microsoft. Отпечаток относится к сертификату установщика, а подпись Microsoft относится к драйверу внутри него.

Кнопка «Скачать и установить» доступна для штатного адреса каналов в сборке с заданным отпечатком. После нажатия Free Magic загружает файл по HTTPS, проверяет подпись Authenticode, отпечаток подписанта и версию файла. После проверки установщик запускается через Windows. С пустым отпечатком и для пользовательских каналов доступно открытие страницы выпуска.

Проверочный исполняемый файл собирается командой `cmake -S tests/update -B build/update-acceptance`, затем `cmake --build build/update-acceptance --config Release`. Режим `verify <файл> <версия> <отпечаток>` проверяет подпись локального файла, а `download <HTTPS-адрес> <версия> <отпечаток>` добавляет проверку загрузки. Положительный результат даёт код `0`, отказ даёт код `1`.

## Проверка выпуска с Secure Boot и HVCI

1. Соберите `driver\build.ps1 -Runtime` без `-TestSign` и сохраните `.inf`, `.sys` и `.cat` вместе. Сборка выполняет InfVerif и Inf2Cat.
2. Запустите HLK для целевой версии Windows 11 на выделенном компьютере. Подключите A1843 по USB и по Bluetooth на этом стенде. Запустите применимые тесты устройства, включая HyperVisor Code Integrity Readiness, и соберите `.hlkx`. [Начало работы с Windows HLK](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/) · [Проверка совместимости с HVCI](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/testref/driver-compatibility-with-device-guard)
3. Отправьте `.hlkx` через Hardware Dev Center с привязанным EV-сертификатом. После получения пакета Microsoft проверьте каталог и драйвер командой `signtool verify /kp /v /c FreeMagicFilter.cat FreeMagicFilter.sys`. Используйте полученные файлы вместе при сборке установщика без `FreeMagic-Test.cer`. [Microsoft Partner Center](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/) · [Варианты подписи](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)
4. На чистой Windows 11 подтвердите `Confirm-SecureBootUEFI` и наличие значения `2` в `SecurityServicesRunning` класса `Win32_DeviceGuard` из `root\Microsoft\Windows\DeviceGuard`. Проверьте установку, загрузку фильтра и ввод на обоих транспортах с включёнными настройками безопасности. Повторите переходы кабель ↔ Bluetooth, гибернацию и удаление пакета. [Состояние VBS и HVCI в Windows](https://learn.microsoft.com/en-us/windows/security/hardware-security/enable-virtualization-based-protection-of-code-integrity)

После установки подписанного Microsoft пакета запустите из PowerShell с правами администратора `driver\verify-release.ps1 -DriverDirectory <путь-к-пакету>`. Скрипт проверяет издателя каталога, принадлежность INF и SYS каталогу по политике подписи ядра, состояние Secure Boot и HVCI, параметры загрузки и совпадение SHA-256 установленного SYS.
