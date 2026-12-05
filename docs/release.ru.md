# Установка, подпись и приёмка Free Magic

[English](release.md)

## Выбор режима работы

Начиная с 0.1.0.28, подписанный `FreeMagicSetup.exe` устанавливает приложение для текущего пользователя. При новой установке включён режим **Без драйвера**. Он использует штатный HID Windows, поэтому ему не нужны тестовый режим и импорт сертификата. При обновлении сохраняются профиль и выбранный режим. При обновлении прежней установки в Program Files Windows может запросить права администратора.

На тестовом ПК или в ВМ выберите **Настройки → Режим работы → С драйвером**. До запроса прав администратора Free Magic проверит состояние Secure Boot, тестового режима и наличие драйвера Magic Utilities. Если Secure Boot блокирует тестовый режим, останется доступен **Без драйвера**. Если Windows разрешает переключение, Free Magic объяснит, что меняет тестовый режим, и включит его после подтверждения UAC. Если режим уже включён, можно сразу перейти к установке драйвера. Совместимость драйвера проверяет Windows. [Тестовый режим Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option) · [Восстановление BitLocker](https://learn.microsoft.com/en-us/windows/security/operating-system-security/data-protection/bitlocker/preboot-recovery-screen)

Free Magic проверяет установщик по сертификату проекта перед запросом прав. Пока сертификат не добавлен в доверенные, UAC может показать «Неизвестный издатель». Если программа предложит перезагрузку, сохраните работу перед подтверждением. После входа установка драйвера продолжится с запросом прав администратора. Если отменили запрос, повторите операцию через **Продолжить переключение**. Чтобы снять фильтр, выберите **Без драйвера**. Если Free Magic меняла тестовый режим, после удаления фильтра можно выбрать **Восстановить настройки загрузки Windows**. Сопряжение Bluetooth при смене режима сохраняется.

## Лабораторная установка до версии 0.1.0.27 включительно

Используйте отдельную Windows 11 x64 или ВМ с включённым тестовым режимом. Перед установкой в ВМ сделайте снимок. Если на стенде установлена Magic Keyboard Utilities, выполните шаги из раздела о переходе ниже.

Скачайте ZIP и файл SHA-256 из одного выпуска. Выполните команду PowerShell в папке загрузок и сравните результат со строкой для архива в файле контрольных сумм. [Выпуски Free Magic](https://github.com/bgunn9in/free-magic/releases) · [Тестовый режим Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/the-testsigning-boot-configuration-option)

```powershell
Get-FileHash .\FreeMagic-A1843-Windows11-0.1.0.19-local-test.zip -Algorithm SHA256
```

Распакуйте ZIP. В каталоге распаковки откройте PowerShell с правами администратора и добавьте открытый сертификат в хранилища тестовой Windows.

```powershell
certutil -f -addstore Root .\Driver\FreeMagic-Test.cer
certutil -f -addstore TrustedPublisher .\Driver\FreeMagic-Test.cer
```

Запустите `Install.cmd` и подтвердите запрос UAC. Установщик подготовит драйвер, добавит ярлык в меню «Пуск» и запись в «Установленных приложениях». При коде `3010` перезагрузите тестовую Windows. Откройте Free Magic A1843 из меню «Пуск».

Для выпуска с отдельным EXE выполните команды добавления сертификата из папки загрузок с путём `.\FreeMagic-Test.cer`. Затем запустите `FreeMagicSetup.exe`.

Удалить Free Magic можно в «Установленных приложениях». Удаление сохраняет профиль пользователя.

## Локальная подпись

Один раз создайте личный сертификат подписи кода на машине сборки. Для повторных сборок указывайте его отпечаток. Закрытый ключ остаётся в профиле пользователя. В пакет входит открытый `FreeMagic-Test.cer`. [New-SelfSignedCertificate](https://learn.microsoft.com/en-us/powershell/module/pki/new-selfsignedcertificate)

```powershell
$certificate = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=Free Magic Local Test' `
    -CertStoreLocation Cert:\CurrentUser\My -KeyAlgorithm RSA -KeyLength 3072 `
    -KeyExportPolicy NonExportable -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(3)
& .\driver\build.ps1 -Runtime -TestCertificateThumbprint $certificate.Thumbprint
```

Скрипт подписывает `FreeMagicFilter.sys`, создаёт каталог по содержимому пакета и подписывает `FreeMagicFilter.cat` тем же сертификатом. Windows 11 загружает такой пакет в режиме `TESTSIGNING`. Для обычной установки нужен драйвер с подписью Microsoft. [Политика подписи драйверов Windows](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-)

## Переход с Magic Keyboard Utilities

1. Запишите назначения, которые хотите перенести. Если используете ВМ, сделайте снимок.
2. Удалите Magic Utilities через «Установленные приложения» и перезагрузите Windows. Версия 3.1.6.1 отображается как Magic Utilities - Version 3.1.6.1. Отдельный пакет Magic Keyboard Layouts можно оставить.
3. Установите Free Magic. Проверьте обычный ввод, Fn, Eject, F1–F19, модификаторы с обеих сторон, русский AltGr и уровень заряда.
4. Для отката удалите Free Magic, перезагрузите Windows и снова установите Magic Keyboard Utilities.

Перед изменением системы установщик проверяет наличие службы `MagicKeyboard`. Обновление сохраняет профиль в выбранном реестре или INI-файле. При сбое установщик выполняет каждый шаг отката, включая удаление пакетов драйвера, добавленных этой попыткой. Если восстановление не удалось, установщик указывает, на каком шаге произошёл сбой, и сохраняет каталог с резервными копиями. [Команды PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax)

## Переключение между утилитами

Скачайте ZIP с переключателем, распакуйте его целиком и дважды щёлкните по `Switch-Keyboards.cmd` в Windows 11. В архиве есть PowerShell-скрипт, подписанный установщик и открытый сертификат. В меню можно включить Free Magic или Magic Utilities, выключить каждую по отдельности или обе сразу. Параметр `-Action Status` в 64-разрядной Windows PowerShell показывает состояние приложений и драйверов без запроса UAC. [Выпуски Free Magic](https://github.com/bgunn9in/free-magic/releases)

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Switch-Keyboards.ps1
```

При включении одной утилиты скрипт сначала отключает другую. Драйвер выбранной утилиты загружает Windows Plug and Play при подключении A1843. При отключении скрипт закрывает приложение, убирает его из автозагрузки, сохраняет пакет драйвера и снимает его из Driver Store. Файлы приложений, настройки, раскладки и Bluetooth-пара сохраняются.

Для тестового пакета меню запросит согласие на доверие к сертификату. Windows должна быть в тестовом режиме. Чтобы вернуться к Magic Keyboard Utilities, приложение должно быть установлено. При запуске скрипта из исходников передайте через `-BundleDirectory` папку с подписанным установщиком и его сертификатом. Переключатель проверит установщик до снятия рабочего драйвера.

Запрос UAC появляется перед изменениями. Если Windows потребует перезагрузку, сохраните работу и подтвердите её или отложите. После входа запустите тот же скрипт и нажмите Enter для продолжения. Резервные копии и журнал `switch.log` находятся в `%SystemRoot%\System32\FreeMagicA1843Switch`. [Коды возврата PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-return-values)

## Каналы обновлений

В меню «Настройки → Настроить обновления» можно выбрать стабильный, бета- или канал разработки, указать свой HTTPS-манифест и задать период проверки. «Проверить обновления» запрашивает манифест сразу. «Проверить через браузер» открывает страницу выпусков. Если появилась новая версия, приложение предлагает открыть её страницу или пропустить эту версию в выбранном канале. [Публичные манифесты каналов](https://github.com/bgunn9in/free-magic/tree/main/updates)

Манифест состоит из двух строк UTF-8 и отдаётся по HTTPS с кодом 200. Первая строка содержит версию `A.B.C.D`. Вторая содержит HTTPS-адрес страницы выпуска. Значение `0.0.0.0` означает, что в канале пока нет выпуска. Обновляйте манифест канала после публикации соответствующего выпуска.

Для встроенной установки соберите приложение с `-DFREE_MAGIC_UPDATE_PUBLISHER=<SHA-256-сертификата-издателя>`. Опубликуйте самодостаточный Authenticode-подписанный `FreeMagicSetup.exe` под тегом `vA.B.C.D`. Числовая версия файла в `VERSIONINFO` должна совпадать с манифестом. Включите в установщик проверенный пакет драйвера с подписью Microsoft. Закреплённый отпечаток относится к издателю установщика. Microsoft подписывает драйвер внутри пакета.

Кнопка «Скачать и установить» доступна со штатными адресами каналов, если в сборке задан отпечаток. Приложение загружает EXE по HTTPS и проверяет подпись Authenticode, хеш сертификата и версию файла перед запуском. Для своего URL или сборки без отпечатка приложение открывает страницу выпуска.

### Публичный тестовый канал

Соберите приложение с `FREE_MAGIC_RELEASE_BASE=https://raw.githubusercontent.com/bgunn9in/free-magic/main/updates/lab` и укажите SHA-256 тестового сертификата в `FREE_MAGIC_UPDATE_PUBLISHER`. Выберите «Стабильный» в этой сборке, чтобы использовать тестовый манифест. Драйвер с тестовой подписью проверяйте на отдельном стенде. Установка без драйвера проверяет подпись обновления по закреплённому сертификату без добавления сертификата проекта в хранилище доверенных сертификатов Windows. [Тестовый манифест](https://github.com/bgunn9in/free-magic/blob/main/updates/lab/stable.txt)

Для сборки EXE подготовьте `FreeMagic.exe`, `Version.txt` и каталог `Driver` с подписанным тестовым драйвером, как для лабораторного ZIP. Передайте этот каталог CMake. Подпишите полученный `FreeMagicSetup.exe` тем же сертификатом перед загрузкой в предварительный выпуск.

```powershell
cmake -S installer/lab -B build/lab-setup -A x64 "-DFREE_MAGIC_LAB_PAYLOAD=<каталог пакета>"
cmake --build build/lab-setup --config Release
```

### Проверка обновлятора

Соберите утилиту проверки обновлений командами ниже. Для локального EXE выполните `update_test.exe verify <файл> <версия> <отпечаток>`. Для загрузки выполните `update_test.exe download <HTTPS-адрес> <версия> <отпечаток>`. Успех даёт код `0`, отказ проверки даёт `1`.

```powershell
cmake -S tests/update -B build/update-acceptance
cmake --build build/update-acceptance --config Release
ctest --test-dir build/update-acceptance -C Release --output-on-failure
```

## Проверка выпуска с Secure Boot и HVCI

1. Выполните `.\driver\build.ps1 -Runtime` без `-TestSign`. Сохраните INF, SYS и CAT вместе. Скрипт запустит InfVerif и Inf2Cat.
2. Запустите HLK на отдельном ПК с целевой версией Windows 11. Подключите A1843 по USB и Bluetooth. Пройдите применимые тесты устройства, включая HyperVisor Code Integrity Readiness, и сохраните `.hlkx`. [Windows HLK](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/) · [Проверка HVCI](https://learn.microsoft.com/en-us/windows-hardware/test/hlk/testref/driver-compatibility-with-device-guard)
3. Отправьте `.hlkx` через Hardware Dev Center с привязанным к учётной записи EV-сертификатом. Проверьте пакет командой `signtool verify /kp /v /c FreeMagicFilter.cat FreeMagicFilter.sys`. Соберите установщик с полученными файлами драйвера. Тестовый сертификат нужен только лабораторному пакету. [Microsoft Partner Center](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/) · [Варианты подписи драйверов](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)
4. На чистой Windows 11 убедитесь, что `Confirm-SecureBootUEFI` возвращает `True`, а `SecurityServicesRunning` в `root\Microsoft\Windows\DeviceGuard` содержит `2`. Установите пакет и проверьте загрузку фильтра, ввод по USB и Bluetooth, переключение транспорта, выход из гибернации и удаление. [Целостность памяти и HVCI](https://learn.microsoft.com/en-us/windows/security/hardware-security/enable-virtualization-based-protection-of-code-integrity)

После установки запустите `.\driver\verify-release.ps1 -DriverDirectory <путь-к-пакету>` с правами администратора. Скрипт сверяет издателя каталога, принадлежность INF и SYS каталогу по политике подписи ядра, Secure Boot и HVCI, параметры загрузки и хеш установленного SYS.
