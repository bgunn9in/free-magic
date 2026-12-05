constexpr std::array<SettingsHint, eject_labels.size()> ejectHints{{
    {L"Блокирует сеанс Windows.", L"Locks your Windows session."},
    {L"Использует Eject как ещё одну клавишу Fn.", L"Uses Eject as a second Fn key."},
    {L"Игнорирует нажатие Eject.", L"Ignores the Eject key."},
    {L"Отправляет Print Screen для снимка экрана.", L"Sends Print Screen to take a screenshot."},
    {L"Меняет местами обычные и мультимедийные функции F1–F12.", L"Swaps the default and Fn actions of F1–F12."},
    {L"Отправляет Delete для удаления вперёд.", L"Sends Delete for forward deletion."},
}};
constexpr std::array<SettingsHint, clear_labels.size()> clearHints{{
    {L"Переключает режим ввода цифр в цифровом блоке.", L"Toggles numeric input on the keypad."},
    {L"Удаляет символ справа от курсора.", L"Deletes the character to the right of the cursor."},
    {L"Удаляет символ слева от курсора.", L"Deletes the character to the left of the cursor."},
    {L"Игнорирует нажатие Clear.", L"Ignores the Clear key."},
}};
constexpr std::array<SettingsHint, modifier_labels.size()> assignmentHints{{
    {L"Берёт назначение из выбранного пресета.", L"Uses the assignment from the selected preset."},
    {L"Возвращает стандартное действие этой физической клавиши в Windows.", L"Uses the default Windows action for this physical key."},
    {L"Работает как Ctrl, например в Ctrl+C.", L"Acts as Ctrl, for example in Ctrl+C."},
    {L"Работает как Shift для регистра и сочетаний.", L"Acts as Shift for capitalization and shortcuts."},
    {L"Работает как Alt. Справа это правый Alt, который некоторые раскладки используют как AltGr.",
     L"Acts as Alt. On the right it acts as right Alt, which some layouts use as AltGr."},
    {L"Работает как клавиша Windows для меню «Пуск» и сочетаний Win.", L"Acts as the Windows key for Start and Win shortcuts."},
    {L"Включает или выключает Caps Lock.", L"Toggles Caps Lock."},
    {L"Работает как Fn и переключает действия сочетаний с Fn.", L"Acts as Fn and selects the Fn shortcuts."},
    {L"Открывает контекстное меню выбранного элемента.", L"Opens the context menu of the selected item."},
    {L"Отправляет системное сочетание Copilot.", L"Sends the Windows Copilot shortcut."},
    {L"Игнорирует нажатие этой клавиши.", L"Ignores this key when pressed."},
    {L"Отправляет Insert.", L"Sends Insert."},
}};
constexpr std::array<SettingsHint, theme_labels.size()> themeHints{{
    {L"Следует светлому или тёмному режиму приложений Windows.", L"Follows the Windows app color mode."},
    {L"Использует светлый фон и тёмный текст.", L"Uses a light background with dark text."},
    {L"Использует тёмную палитру WINTERMUTE.", L"Uses the dark WINTERMUTE palette."},
}};
constexpr std::array<SettingsHint, settingsLocales.size()> languageHints{{
    {L"Перезапускает Free Magic с русским интерфейсом.", L"Restarts Free Magic with the Russian interface."},
    {L"Перезапускает Free Magic с английским интерфейсом.", L"Restarts Free Magic with the English interface."},
}};
constexpr std::array<SettingsHint, update_channel_labels.size()> updateChannelHints{{
    {L"Проверяет стабильный канал проекта.", L"Checks the project's stable channel."},
    {L"Проверяет канал предварительных выпусков.", L"Checks the prerelease channel."},
    {L"Проверяет канал сборок для разработки.", L"Checks the development channel."},
    {L"Читает манифест обновлений по указанному HTTPS-адресу.", L"Reads the update manifest at the supplied HTTPS address."},
}};
constexpr std::array<SettingsHint, update_labels.size()> updateScheduleHints{{
    {L"Проверяет обновления по команде из меню.", L"Checks when you choose Check for updates."},
    {L"Проверяет обновления один раз в день.", L"Checks for updates once a day."},
    {L"Проверяет обновления раз в неделю.", L"Checks for updates once a week."},
    {L"Проверяет обновления раз в 30 дней.", L"Checks for updates every 30 days."},
    {L"Проверяет обновления раз в два дня.", L"Checks for updates every two days."},
}};
constexpr std::array<SettingsHint, suspend_labels.size()> suspendHints{{
    {L"Разрешает автоматический сон клавиатуры на выбранных событиях Windows.", L"Lets selected Windows events put the keyboard to sleep."},
    {L"Усыпляет A1843, когда Windows выключает экран.", L"Puts the A1843 to sleep when Windows turns off the display."},
    {L"Усыпляет A1843, когда компьютер переходит на батарею.", L"Puts the A1843 to sleep when the computer switches to battery power."},
    {L"Усыпляет A1843 при выходе из учётной записи Windows.", L"Puts the A1843 to sleep when you sign out of Windows."},
    {L"Усыпляет A1843 перед сном или гибернацией Windows.", L"Puts the A1843 to sleep before Windows sleeps or hibernates."},
    {L"Усыпляет A1843 перед выключением или перезагрузкой Windows.", L"Puts the A1843 to sleep before Windows shuts down or restarts."},
}};
constexpr std::array<SettingsHint, wake_labels.size()> wakeHints{{
    {L"Оставляет обычное восстановление связи Windows после пробуждения.", L"Lets Windows restore the connection normally after wake."},
    {L"Перезапускает приложение после пробуждения Windows.", L"Restarts Free Magic when Windows wakes."},
    {L"Перезапускает стек клавиатуры после пробуждения. Может потребоваться UAC.", L"Restarts the keyboard stack after wake. Windows may request UAC approval."},
    {L"Повторно обнаруживает узел клавиатуры после пробуждения. Может потребоваться UAC.",
     L"Redetects the keyboard node after wake. Windows may request UAC approval."},
}};
constexpr std::array<SettingsHint, extended_labels.size()> extendedHints{{
    {L"Отправляет Print Screen при нажатии F13.", L"Sends Print Screen when you press F13."},
    {L"Переключает Scroll Lock при нажатии F14.", L"Toggles Scroll Lock when you press F14."},
    {L"Отправляет Pause при нажатии F15.", L"Sends Pause when you press F15."},
    {L"Открывает Проводник или выбранное приложение по F16.", L"Opens File Explorer or your chosen app with F16."},
    {L"Открывает Калькулятор или выбранное приложение по F17.", L"Opens Calculator or your chosen app with F17."},
    {L"Открывает Блокнот или выбранное приложение по F18.", L"Opens Notepad or your chosen app with F18."},
    {L"Открывает Диспетчер задач или выбранное приложение по F19.", L"Opens Task Manager or your chosen app with F19."},
}};

constexpr SettingsHint setting_hint(UINT_PTR id)
{
    if (id >= first_theme_id && id < first_theme_id + themeHints.size()) return themeHints[id - first_theme_id];
    if (id >= first_language_id && id < first_language_id + languageHints.size()) return languageHints[id - first_language_id];
    if (id >= first_suspend_id && id < first_suspend_id + suspendHints.size()) return suspendHints[id - first_suspend_id];
    if (id >= first_wake_id && id < first_wake_id + wakeHints.size()) return wakeHints[id - first_wake_id];
    if (id >= first_extended_id && id < first_extended_id + extendedHints.size()) return extendedHints[id - first_extended_id];
    if (id >= first_profile_function_id && id < profile_eject_id)
        return {L"Открывает настройки этой F-клавиши.", L"Opens the settings for this function key."};
    if (id == profile_eject_id) return {L"Открывает назначение клавиши Eject.", L"Opens the Eject key assignment."};
    if (id == profile_clear_id) return {L"Открывает назначение клавиши Clear.", L"Opens the Clear key assignment."};
    if (id >= IDC_MOD_FIRST && id < IDC_MOD_FIRST + modifiableKeyCount) {
        return {L"Выбирает физическую клавишу. Её действие можно поменять в списке «Назначение».",
                L"Selects a physical key. Use the Assignment list to change what it does."};
    }
    if (id >= IDC_BATTERY_THRESHOLD && id < IDC_BATTERY_THRESHOLD + battery_labels.size())
        return {L"Задаёт уровень заряда для этого оповещения.", L"Sets the battery level for this alert."};
    if (id >= IDC_BATTERY_DIALOG && id < IDC_BATTERY_DIALOG + battery_labels.size())
        return {L"Показывает окно для этого уровня заряда.", L"Shows a dialog for this charge level."};
    if (id >= IDC_BATTERY_NOTIFICATION && id < IDC_BATTERY_NOTIFICATION + battery_labels.size())
        return {L"Показывает уведомление Windows для этого уровня заряда.", L"Shows a Windows notification for this charge level."};
    if (id >= IDC_LAUNCH_PATH && id < IDC_LAUNCH_PATH + launch_values.size())
        return {L"Задаёт приложение, файл или ярлык для этой F-клавиши.", L"Sets the app, file or shortcut for this F-key."};
    if (id >= IDC_LAUNCH_BROWSE && id < IDC_LAUNCH_BROWSE + launch_values.size())
        return {L"Позволяет выбрать файл или приложение из списка Windows.", L"Lets you choose a file or an app from Windows."};
    switch (id) {
    case save_id: return {L"Сохраняет настройки в текущий профиль.", L"Saves the changes to your current profile."};
    case discard_profile_id: return {L"Возвращает сохранённые назначения на всех вкладках.", L"Restores the saved assignments across all pages."};
    case IDCANCEL: return {L"Закрывает окно.", L"Closes this window."};
    case defaults_id: return {L"Показывает исходные назначения. Примените их кнопкой «Сохранить».", L"Loads the default assignments into the editor. Select Save to apply them."};
    case nav_overview_id: return {L"Показывает подключение, заряд и сохранённый профиль.", L"Shows the connection, battery and saved profile."};
    case nav_keys_id: case overview_edit_id: return {L"Открывает карту клавиш и редактор модификаторов.", L"Opens the keyboard map and modifier editor."};
    case nav_functions_id: return {L"Открывает настройки F-клавиш, Fn, Eject и Clear.", L"Opens settings for function keys, Fn, Eject and Clear."};
    case nav_power_id: return {L"Открывает настройки заряда, оповещений и сна A1843.", L"Opens battery, alert and keyboard sleep settings."};
    case nav_preferences_id: return {L"Открывает язык, оформление и настройки приложения.", L"Opens language, appearance and app settings."};
    case fn_lock_id: return {L"Даёт F1–F12 мультимедийные действия без Fn. Fn возвращает F-клавиши. Fn + Esc переключает режим, если ему не назначена Pause.",
        L"F1–F12 control media without Fn. Hold Fn for function keys. Fn + Esc switches modes unless it is assigned to Pause."};
    case IDC_FN_ESC_PAUSE: return {L"Даёт сочетанию Fn + Esc функцию Pause вместо переключения Fn Lock.", L"Makes Fn + Esc send Pause instead of toggling Fn Lock."};
    case IDC_FN_EMOJI: return {L"Открывает окно эмодзи Windows после одиночного нажатия и отпускания Fn.", L"Opens the Windows emoji picker when you tap and release Fn."};
    case IDC_SWAP_ISO: return {L"Меняет местами клавиши § и обратного апострофа на ISO-клавиатуре.", L"Swaps the section-sign and grave keys on an ISO keyboard."};
    case keypad_equal_id: return {L"Позволяет клавише = в цифроблоке вводить знак равенства в Windows.", L"Lets the keypad equals key type an equals sign in Windows."};
    case fn_space_id: return {L"Переводит компьютер в сон при нажатии Fn + пробел.", L"Puts the computer to sleep when you press Fn + Space."};
    case eject_id: return {L"Выберите действие физической клавиши Eject.", L"Choose what the physical Eject key does."};
    case clear_id: return {L"Выберите действие клавиши Clear над цифровым блоком.", L"Choose what the Clear key above the keypad does."};
    case modifier_assignment_id: return {L"Меняет действие выделенной физической клавиши. Нажмите «Сохранить» для применения.", L"Changes what the selected physical key does. Select Save to apply it."};
    case apple_preset_id: return {L"Использует стандартные назначения клавиш Apple в Windows.", L"Uses the standard Apple key assignments in Windows."};
    case windows_preset_id: return {L"Меняет роли Option и Command, чтобы Alt был рядом с пробелом.", L"Swaps Option and Command so Alt is next to Space."};
    case macos_preset_id: return {L"Назначает Ctrl на Command, чтобы сочетания Ctrl нажимались в позиции Command.", L"Maps Command to Ctrl so you can use Ctrl shortcuts from the Command position."};
    case base_layer_id: return {L"Показывает действия ряда F1–F12 без удержания Fn.", L"Previews what F1–F12 do without holding Fn."};
    case fn_layer_id: return {L"Показывает действия ряда F1–F12 с удержанием Fn. Для Fn нужен драйвер.",
        L"Previews what F1–F12 do while holding Fn. Fn requires the driver."};
    case modifier_menu_id: return {L"Открывает готовые пресеты и перестановку ролей модификаторов.", L"Opens presets and swaps for modifier roles."};
    case keymap_id: case profile_keymap_id: case function_keymap_id:
        return {L"Показывает действия клавиш с Fn и без него, включая черновик.", L"Shows actions with and without Fn, including unsaved changes."};
    case refresh_battery_id: case battery_power_id: return {L"Запрашивает свежее показание заряда у клавиатуры.", L"Requests a fresh battery reading from the keyboard."};
    case battery_id: return {L"Настраивает пороги заряда, окна и уведомления Windows.", L"Sets battery thresholds, dialogs and Windows notifications."};
    case suspend_keyboard_id: return {L"Усыпляет A1843 по Bluetooth. Нажатие клавиши возобновляет связь.", L"Puts the A1843 to sleep over Bluetooth. Press a key to wake it."};
    case power_menu_id: return {L"Выберите события Windows, при которых A1843 засыпает по Bluetooth.", L"Choose the Windows events that put the A1843 to sleep over Bluetooth."};
    case theme_picker_id: case light_theme_id: case dark_theme_id:
        return {L"Меняет цветовую схему окна Free Magic.", L"Changes the Free Magic window colors."};
    case language_picker_id: return {L"Выберите английский или русский. Смена языка требует перезапуска приложения.", L"Choose English or Russian. The app restarts to change language."};
    case layouts_id: return {L"Проверяет наличие раскладок Apple и открывает страницу установки для Windows.", L"Checks for Apple layouts and opens their Windows installation page."};
    case launch_id: return {L"Позволяет заменить приложения, которые открывают F16–F19.", L"Lets you replace the apps opened by F16–F19."};
    case device_name_id: return {L"Меняет имя в Free Magic. По Bluetooth имя можно записать в A1843.", L"Changes the name in Free Magic. You can also write it to the A1843 over Bluetooth."};
    case bluetooth_id: return {L"Открывает системную страницу Bluetooth и устройств.", L"Opens Bluetooth & devices in Windows Settings."};
    case bluetooth_pair_id: return {L"Запускает мастер добавления Bluetooth-устройства Windows.", L"Opens the Windows Bluetooth pairing wizard."};
    case settings_menu_id: return {L"Открывает параметры запуска, Bluetooth, восстановления и хранения профиля.", L"Opens startup, Bluetooth, recovery and profile storage settings."};
    case unpair_id: return {L"Удаляет A1843 из списка сопряжённых устройств Windows.", L"Removes the A1843 from the Windows paired device list."};
    case factory_reset_id: return {L"Сбрасывает настройки Bluetooth на A1843. После сброса потребуется сопряжение.", L"Resets Bluetooth settings on the A1843. Pair it again after the reset."};
    case repair_pairing_id: return {L"Удаляет действующую пару и открывает мастер для повторного сопряжения A1843.", L"Removes the current pair and opens the wizard to pair the A1843 again."};
    case restart_app_id: return {L"Перезапускает приложение Free Magic.", L"Restarts the Free Magic app."};
    case restart_driver_id: return {L"Перезапускает устройство, чтобы Windows снова загрузила стек клавиатуры.", L"Restarts the device so Windows reloads the keyboard stack."};
    case reinstall_device_id: return {L"Удаляет узел клавиатуры и запускает повторное обнаружение Windows.", L"Removes the keyboard node and asks Windows to detect it again."};
    case close_driver_id: return {L"Закрывает управляющий канал драйвера перед сном Windows.", L"Closes the driver control channel before Windows sleeps."};
    case keyboard_animation_id: return {L"Отключает переход Windows при переключении рабочего стола сочетанием Ctrl+Win+стрелка.", L"Skips the Windows animation when Ctrl+Win+arrow switches desktops."};
    case injected_animation_id: return {L"Применяет ту же настройку к сочетаниям, которые отправляют приложения.", L"Applies the same desktop animation setting to shortcuts sent by apps."};
    case animations_id: return {L"Меняет системную настройку анимации интерфейса Windows.", L"Changes the Windows interface animation setting."};
    case num_lock_on_start_id: return {L"Включает цифровой блок при открытии Free Magic.", L"Turns on Num Lock when Free Magic starts."};
    case autostart_id: return {L"Запускает Free Magic при входе в Windows и после успешного обновления.",
        L"Starts Free Magic when you sign in to Windows and after a successful update."};
    case start_minimized_id: return {L"Запускает приложение в области уведомлений и скрывает главное окно.", L"Starts Free Magic in the notification area with its main window hidden."};
    case splash_id: return {L"Показывает окно запуска до загрузки интерфейса.", L"Shows the startup window while Free Magic loads."};
    case advanced_config_id: return {L"Показывает параметры восстановления драйвера после сна.", L"Shows the advanced driver recovery settings for wake from sleep."};
    case registry_storage_id: return {L"Сохраняет профиль и параметры в реестре текущего пользователя Windows.", L"Stores the profile and preferences in the current user's Windows registry."};
    case ini_storage_id: return {L"Хранит профиль и параметры в файле A1843.ini в папке FreeMagic.", L"Stores the profile and preferences in A1843.ini in the FreeMagic folder."};
    case reset_preferences_id: return {L"Удаляет сохранённые назначения, параметры и напоминания о заряде.", L"Clears saved assignments, preferences and battery reminders."};
    case check_update_id: return {L"Ищет новую версию в выбранном канале обновлений.", L"Checks the selected update channel for a newer version."};
    case driver_mode_id: case header_mode_id: return {L"Переключает штатный режим Windows и расширенный режим с тестовым драйвером.",
        L"Switches between standard Windows input and the extended mode with a test-signed driver."};
    case session_mapping_id: return {L"Применяет назначения обычных клавиш ко всем клавиатурам, пока Free Magic работает в сеансе. Для Fn и Eject нужен драйвер.",
        L"Applies standard key assignments to every keyboard while Free Magic runs in your session. Fn and Eject require the driver."};
    case web_update_id: return {L"Открывает страницу выпусков в браузере.", L"Opens the releases page in your browser."};
    case update_settings_id: return {L"Выберите канал и частоту автоматической проверки.", L"Choose the update channel and how often to check automatically."};
    case open_id: return {L"Возвращает главное окно из области уведомлений.", L"Restores the main window from the notification area."};
    case quit_id: return {L"Закрывает Free Magic, включая её значок в области уведомлений.", L"Closes Free Magic and removes its notification area icon."};
    case IDC_UPDATE_CHANNEL: return {L"Выберите источник выпусков для встроенной проверки.", L"Chooses the source used by the built-in update checker."};
    case IDC_UPDATE_FEED: return {L"Введите HTTPS-адрес манифеста для собственного канала.", L"Enter the HTTPS manifest address for a custom channel."};
    case IDC_UPDATE_SCHEDULE: return {L"Задаёт интервал проверки, пока Free Magic запущена.", L"Sets how often Free Magic checks while it is running."};
    case IDC_BATTERY_ENABLED: return {L"Разрешает оповещения о заряде клавиатуры.", L"Enables keyboard battery alerts."};
    case IDC_BATTERY_LATER: return {L"Откладывает это окно на 15 минут.", L"Snoozes this dialog for 15 minutes."};
    case IDC_BATTERY_HIDE: return {L"Скрывает окна этого типа. Уведомления Windows настраиваются отдельно.", L"Hides dialogs of this type. Windows notifications have a separate setting."};
    case IDC_DEVICE_NAME: return {L"Введите имя, которое Free Magic покажет в окне и трее.", L"Enter the name Free Magic shows in the window and notification area."};
    case IDC_NAME_BLUETOOTH: return {L"При сохранении также записывает новое Bluetooth-имя в клавиатуру.", L"Also writes the new Bluetooth name to the keyboard when you save."};
    case IDC_USE_BLUETOOTH_NAME: return {L"Копирует текущее имя Bluetooth в поле имени Free Magic.", L"Copies the current Bluetooth name into the Free Magic name field."};
    case IDC_LAYOUTS_DOWNLOAD: return {L"Открывает сайт Magic Keyboard Layouts для загрузки раскладок.", L"Opens the Magic Keyboard Layouts download site."};
    case IDC_LAYOUTS_WINDOWS: return {L"Открывает страницу Windows, где можно добавить установленную раскладку.", L"Opens the Windows Settings page where you can add an installed layout."};
    default: return {};
    }
}
