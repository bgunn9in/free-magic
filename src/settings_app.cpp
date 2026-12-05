#include "profile.h"

#include <windows.h>
#include <winioctl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <wrl/client.h>
#include <commdlg.h>
#include <bluetoothapis.h>
#include <powrprof.h>
#include <wtsapi32.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Foundation.Collections.h>
#include "filter_client.h"
#include "battery_alerts.h"
#include "command_line.h"
#include "driver_signing.h"
#include "keyboard_models.h"
#include "profile_keyboard_layout.h"
#include "resource.h"
#include "session_mapping.h"
#include "settings_appearance.h"
#include "settings_hints.h"
#include "settings_store.h"
#include "settings_text.h"
#include "startup_registration.h"
#include "update_check.h"
#include "update_install.h"
#include "usb_battery.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace free_magic {
void runWindowsAction(DeviceAction action);
bool enableNumLock();
bool openBluetoothPairing();
DWORD recoverA1843(bool reinstall);
bool showShortcutTable(HWND parent, const Settings& settings, const std::array<std::wstring, 4>& apps);
}

namespace {

using namespace free_magic;

constexpr wchar_t profile_value[] = L"Profile";
constexpr wchar_t battery_value[] = L"BatteryAlerts";
constexpr wchar_t battery_reminder_value[] = L"BatteryReminders";
constexpr wchar_t suspend_value[] = L"BatterySaver";
constexpr wchar_t name_value[] = L"DisplayName";
constexpr wchar_t num_lock_value[] = L"NumLockOnStart";
constexpr wchar_t close_driver_value[] = L"CloseDriverOnSleep";
constexpr wchar_t wake_recovery_value[] = L"WakeRecovery";
constexpr wchar_t desktop_animations_value[] = L"DesktopAnimationSuppression";
constexpr wchar_t theme_value[] = L"Theme";
constexpr std::array theme_labels{L"Как в Windows", L"Светлая", L"Тёмная"};
constexpr wchar_t language_value[] = L"Language";
constexpr wchar_t start_minimized_value[] = L"StartMinimized";
constexpr wchar_t splash_value[] = L"ShowSplash";
constexpr wchar_t session_mapping_value[] = L"SessionMapping";
constexpr wchar_t advanced_config_value[] = L"AdvancedConfig";
constexpr wchar_t update_value[] = L"UpdateChannel";
constexpr wchar_t last_update_value[] = L"LastUpdateCheck";
constexpr std::array skip_update_values{L"SkippedStableUpdate", L"SkippedBetaUpdate",
    L"SkippedDevelopmentUpdate", L"SkippedUpdate"};
constexpr std::array update_channel_labels{L"Стабильный", L"Бета", L"Разработка", L"Свой манифест"};
static_assert(update_channel_labels.size() == static_cast<unsigned>(UpdateChannel::count));
constexpr std::array update_intervals{0U, 1U, 7U, 30U, 2U};
constexpr std::array update_labels{L"Только вручную", L"Ежедневно", L"Еженедельно", L"Ежемесячно", L"Каждые два дня"};
static_assert(update_intervals.size() == maxUpdateSchedule + 1 && update_labels.size() == update_intervals.size());
constexpr ULONGLONG filetime_day = 86400ULL * 10000000ULL;
constexpr wchar_t default_device_name[] = L"Apple Magic Keyboard 2";
constexpr unsigned device_name_limit = 63;
constexpr wchar_t magic_layouts_website[] = L"https://magicutilities.net/magic-keyboard/help/keyboard-layouts";
constexpr wchar_t window_class[] = L"FreeMagicA1843Settings";
constexpr DWORD settings_window_style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
constexpr UINT tray_message = WM_APP + 1;
constexpr UINT battery_message = WM_APP + 2;
constexpr UINT_PTR poll_timer = 1;
constexpr UINT_PTR desktop_animation_timer = 2;
constexpr DWORD skip_keyboard_animation = 1;
constexpr DWORD skip_injected_animation = 2;
constexpr DWORD suspend_enabled = 1U << 0;
constexpr DWORD suspend_display = 1U << 1;
constexpr DWORD suspend_battery = 1U << 2;
constexpr DWORD suspend_logoff = 1U << 3;
constexpr DWORD suspend_system = 1U << 4;
constexpr DWORD suspend_shutdown = 1U << 5;
constexpr DWORD suspend_triggers = suspend_display | suspend_battery | suspend_logoff | suspend_system | suspend_shutdown;
constexpr std::array suspend_labels = {L"Автоматически усыплять A1843", L"При выключении дисплея",
    L"При переходе на питание от батареи", L"При выходе из учётной записи", L"При сне или гибернации Windows",
    L"При выключении или перезагрузке Windows"};
enum class WakeRecovery : DWORD { none, app, restart, reinstall };
constexpr std::array wake_labels{L"Без действия при пробуждении", L"Перезапускать Free Magic при пробуждении",
    L"Перезапускать драйвер при пробуждении", L"Переустанавливать узел A1843 при пробуждении"};
constexpr std::array eject_labels = {L"Блокировка Windows", L"Fn", L"Отключена", L"Print Screen",
    L"Переключить Fn Lock", L"Delete"};
constexpr std::array clear_labels = {L"Num Lock", L"Delete", L"Backspace", L"Отключена"};
constexpr std::array preset_labels = {L"Magic Keyboard (Apple)", L"Windows", L"macOS"};
constexpr std::array preset_buttons{L"Apple", L"Windows", L"macOS"};
constexpr std::array extended_labels = {L"F13 · Print Screen", L"F14 · Scroll Lock", L"F15 · Pause",
    L"F16 · Проводник", L"F17 · Калькулятор", L"F18 · Блокнот", L"F19 · Диспетчер задач"};
constexpr std::array modifier_labels = {L"По профилю", L"Как на клавише", L"Ctrl", L"Shift", L"Alt", L"Windows",
    L"Caps Lock", L"Fn", L"Меню", L"Copilot", L"Отключена", L"Insert"};
constexpr std::array modifier_keys{L"Левый Control", L"Левый Shift", L"Левый Option", L"Левый Command",
    L"Правый Control", L"Правый Shift", L"Правый Option", L"Правый Command", L"Caps Lock", L"Fn"};
static_assert(modifier_keys.size() == modifiableKeyCount);
constexpr std::array modifier_roles{L"—", L"Ctrl", L"Shift", L"Alt", L"Win", L"Caps", L"Fn", L"Меню", L"Copilot", L"Выкл.", L"Insert"};
static_assert(modifier_roles.size() + 1 == modifier_labels.size());

constexpr auto modifier_legends = [] {
    std::array<const wchar_t*, modifiableKeyCount> legends{};
    visit_profile_keys([&](const ProfileKey& key, ProfileKeyPosition) {
        if (key.kind == ProfileKeyKind::modifier) legends[key.index] = key.legend;
    });
    return legends;
}();
constexpr int profileFunctionCount = 19;
constexpr std::array battery_labels = {L"Критический заряд A1843", L"Низкий заряд A1843", L"A1843 заряжена"};
constexpr ULONGLONG batteryReminderDelay = 15ULL * 60 * 10'000'000;
constexpr std::array launch_values = {L"AppF16", L"AppF17", L"AppF18", L"AppF19"};
constexpr std::size_t launch_path_limit = 1024;
constexpr std::wstring_view installed_app_prefix = L"app:";
constexpr ULONG_PTR batteryReadingMask = 0xffff;

constexpr ULONG_PTR next_battery_sample(ULONG_PTR snapshot, unsigned reading) {
    return ((snapshot | batteryReadingMask) + 1) | reading;
}

struct BatteryReader {
    std::atomic<ULONG_PTR> status{unknownBattery};
    std::atomic_flag running;
    ULONGLONG lastPoll = 0;

    void invalidate() {
        status.store(next_battery_sample(status.load(), unknownBattery));
        lastPoll = 0;
    }

    void request(DWORD (WINAPI *read)(void*), ULONGLONG interval) {
        const auto now = GetTickCount64();
        if ((!lastPoll || now - lastPoll >= interval) && !running.test_and_set()) {
            if (QueueUserWorkItem(read, reinterpret_cast<void*>(status.load()), WT_EXECUTELONGFUNCTION)) lastPoll = now;
            else running.clear();
        }
    }
};
BatteryReader wiredBattery;
BatteryReader wirelessBattery;

struct BluetoothBatteryReading {
    unsigned lastDriver = unknownBattery;
    ULONG_PTR lastDirect = unknownBattery;
    unsigned reading = unknownBattery;

    constexpr unsigned update(unsigned driverSample, std::optional<ULONG_PTR> directSample) {
        if (std::exchange(lastDriver, driverSample) != driverSample && (driverSample & 0xff) <= 100) {
            reading = driverSample;
        }
        // The driver returns its last report on every poll. Only a changed report supersedes a direct read.
        if (directSample && std::exchange(lastDirect, *directSample) != *directSample && (*directSample & 0xff) <= 100) {
            reading = static_cast<unsigned>(*directSample & batteryReadingMask);
        }
        return reading;
    }
};

ULONGLONG battery_clock()
{
    FILETIME time{};
    GetSystemTimeAsFileTime(&time);
    return (static_cast<ULONGLONG>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

template<bool Wireless>
DWORD WINAPI read_battery(void* snapshot)
{
    auto& reader = Wireless ? wirelessBattery : wiredBattery;
    auto expected = reinterpret_cast<ULONG_PTR>(snapshot);
    if (reader.status.load() == expected) {
        const auto battery = Wireless ? readBluetoothBattery() : readUsbBattery();
        const unsigned reading = battery ? battery->percent | (battery->charging ? 0x200U : 0U) |
            (battery->fullyCharged ? 0x400U : 0U) : unknownBattery;
        reader.status.compare_exchange_strong(expected, next_battery_sample(expected, reading));
    }
    reader.running.clear();
    return 0;
}

std::optional<Profile> decode(std::span<const BYTE> bytes) {
    Profile profile;
    if (!profile.decode(bytes.data(), bytes.size())) {
        return std::nullopt;
    }
    return profile;
}

enum ControlId : int { save_id = IDOK, defaults_id = 100, fn_lock_id, eject_id, clear_id,
                       keypad_equal_id, fn_space_id, modifier_menu_id, first_extended_id, open_id = 200, quit_id,
                       battery_id, autostart_id, launch_id, bluetooth_id, layouts_id, keymap_id, unpair_id, device_name_id,
                       animations_id, keyboard_animation_id, injected_animation_id, num_lock_on_start_id,
                       bluetooth_pair_id, suspend_keyboard_id, factory_reset_id,
                       restart_app_id, restart_driver_id, reinstall_device_id, close_driver_id, first_wake_id,
                       first_suspend_id = first_wake_id + static_cast<int>(wake_labels.size()),
                       refresh_battery_id = first_suspend_id + static_cast<int>(suspend_labels.size()), repair_pairing_id,
                       settings_menu_id, registry_storage_id, ini_storage_id, reset_preferences_id, update_settings_id,
                       check_update_id, start_minimized_id, splash_id, advanced_config_id, first_theme_id,
                       first_language_id = first_theme_id + static_cast<int>(theme_labels.size()), web_update_id = 298,
                       nav_overview_id = 500, nav_keys_id, nav_functions_id, nav_power_id, nav_preferences_id, overview_edit_id,
                       modifier_assignment_id, language_picker_id, theme_picker_id, battery_power_id, power_menu_id,
                       discard_profile_id, profile_keymap_id, function_keymap_id, driver_mode_id, session_mapping_id,
                       header_mode_id, light_theme_id, dark_theme_id, apple_preset_id, windows_preset_id, macos_preset_id,
                       base_layer_id, fn_layer_id, continue_mode_id,
                       first_profile_function_id = 600,
                       profile_eject_id = first_profile_function_id + profileFunctionCount, profile_clear_id };
constexpr std::array page_labels{L"Обзор", L"Клавиши", L"F-клавиши", L"Питание", L"Настройки"};
constexpr std::array page_glyphs{L"⌂", L"⌨", L"ƒ", L"ϟ", L"⚙"};
constexpr std::array preset_glyphs{L"⌘", L"⊞", L"⌥"};
static_assert(first_language_id + settingsLocales.size() <= web_update_id);

#include "settings_hint_text.inc"

SettingsHint disabled_setting_hint(UINT_PTR id) {
    switch (id) {
    case eject_id:
    case profile_eject_id:
    case fn_space_id:
    case keypad_equal_id:
    case IDC_SWAP_ISO:
    case IDC_MOD_FIRST + modifiableKeyCount - 1:
        return {L"Это назначение доступно в режиме «С драйвером».",
            L"This assignment is available in With driver mode."};
    case power_menu_id:
    case suspend_keyboard_id:
        return {L"Для команды нужен драйвер Free Magic и активное подключение по Bluetooth.",
            L"This command requires the Free Magic driver and an active Bluetooth connection."};
    default:
        return setting_hint(id);
    }
}

HWND attach_settings_hints(HWND window)
{
    const auto tips = createSettingsTips(window);
    for (auto child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        addSettingsTip(tips, child, setting_hint(GetDlgCtrlID(child)));
    }
    addSettingsChoiceTips(GetDlgItem(window, eject_id), ejectHints);
    addSettingsChoiceTips(GetDlgItem(window, clear_id), clearHints);
    addSettingsChoiceTips(GetDlgItem(window, modifier_assignment_id), assignmentHints);
    addSettingsChoiceTips(GetDlgItem(window, theme_picker_id), themeHints);
    addSettingsChoiceTips(GetDlgItem(window, language_picker_id), languageHints);
    addSettingsChoiceTips(GetDlgItem(window, IDC_UPDATE_CHANNEL), updateChannelHints);
    addSettingsChoiceTips(GetDlgItem(window, IDC_UPDATE_SCHEDULE), updateScheduleHints);
    addDisabledSettingsTips(window, disabled_setting_hint);
    return tips;
}

BOOL append_setting(HMENU menu, UINT flags, UINT_PTR id, const wchar_t* label)
{
    if (flags & MF_SEPARATOR) return AppendMenuW(menu, flags, id, label);
    auto hint = setting_hint(id);
    if (flags & MF_POPUP) {
        const std::wstring_view name(label);
        if (name == tr(L"Энергосбережение A1843")) hint = setting_hint(power_menu_id);
        else if (name == tr(L"Оформление")) hint = setting_hint(theme_picker_id);
        else if (name == tr(L"Язык интерфейса")) hint = setting_hint(language_picker_id);
        else if (name == tr(L"Восстановление A1843")) hint = {L"Открывает команды восстановления соединения и драйвера.", L"Opens connection and driver recovery commands."};
        else if (name == tr(L"Анимация рабочих столов")) hint = {L"Управляет переходом между виртуальными рабочими столами.", L"Controls the transition between virtual desktops."};
        else if (name == tr(L"Хранение настроек")) hint = {L"Выбирает, где хранить профиль и параметры Free Magic.", L"Chooses where Free Magic stores the profile and preferences."};
    }
    return appendSettingsMenuItem(menu, flags, id, label, hint);
}

constexpr const wchar_t* keypad_hint(Transport transport, ClearMode clear, bool numLock, bool mouseKeys)
{
    if (transport != Transport::unknown) {
        if (mouseKeys) {
            return L"Цифроблок управляет мышью. Проверьте специальные возможности Windows.";
        }
        if (clear == ClearMode::num_lock && !numLock) {
            return L"Num Lock выключен. Нажмите Clear под F16.";
        }
    }
    return L"";
}

constexpr int settings_layout_dpi(int native, long width, long height)
{
    const auto fit = std::min((width - 20) * 96 / SettingsAppearance::width,
                              (height - 55) * 96 / SettingsAppearance::height);
    return std::min(native, static_cast<int>(std::max(48L, fit)));
}

constexpr bool changed_to(DWORD& previous, DWORD value, DWORD wanted)
{
    const bool changed = previous != MAXDWORD && previous != value && value == wanted;
    previous = value;
    return changed;
}

constexpr bool auto_suspend_enabled(DWORD options, DWORD trigger)
{
    return (options & suspend_enabled) && (options & trigger);
}

bool autostart_enabled()
{
    DWORD size = 0;
    return RegGetValueW(HKEY_CURRENT_USER, startupRunKey, startupRunValue, RRF_RT_REG_SZ, nullptr, nullptr, &size) == ERROR_SUCCESS;
}

std::wstring executable_path()
{
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    return length && length < ARRAYSIZE(path) ? std::wstring(path, length) : std::wstring{};
}

bool set_autostart(bool enabled)
{
    if (!enabled) {
        const auto status = RegDeleteKeyValueW(HKEY_CURRENT_USER, startupRunKey, startupRunValue);
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    const auto path = executable_path();
    if (path.empty()) {
        return false;
    }
    const auto command = L"\"" + path + L"\" --startup";
    return RegSetKeyValueW(HKEY_CURRENT_USER, startupRunKey, startupRunValue, REG_SZ, command.c_str(),
                           static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool num_lock_on_start()
{
    DWORD enabled = 0;
    DWORD size = sizeof(enabled);
    return preferences().read(num_lock_value, RRF_RT_REG_DWORD, &enabled, &size) == ERROR_SUCCESS && enabled == 1;
}

bool boolean_preference(const wchar_t* name, bool fallback)
{
    DWORD enabled = 0;
    DWORD size = sizeof(enabled);
    return preferences().read(name, RRF_RT_REG_DWORD, &enabled, &size) == ERROR_SUCCESS ? enabled == 1 : fallback;
}

enum class RussianLayout { active, installed, missing, unavailable };

bool is_russian_magic_layout(std::wstring_view id, std::wstring_view file)
{
    constexpr std::wstring_view expected = L"KbdMklRuWindows.dll";
    return id.size() == KL_NAMELENGTH - 1 && id.ends_with(L"0419") && file.size() == expected.size() &&
           CompareStringOrdinal(file.data(), static_cast<int>(file.size()), expected.data(),
                                static_cast<int>(expected.size()), TRUE) == CSTR_EQUAL;
}

RussianLayout russian_layout()
{
    wchar_t system[MAX_PATH]{};
    const auto length = GetSystemDirectoryW(system, ARRAYSIZE(system));
    if (!length || length >= ARRAYSIZE(system)) {
        return RussianLayout::unavailable;
    }
    HKEY layouts = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts", 0,
                      KEY_READ, &layouts) != ERROR_SUCCESS) {
        return RussianLayout::unavailable;
    }
    const auto directory = std::wstring(system, length) + L"\\";
    wchar_t active[KL_NAMELENGTH]{};
    const bool knowActive = GetKeyboardLayoutNameW(active) != FALSE;
    auto status = RussianLayout::missing;
    for (DWORD index = 0; ; ++index) {
        wchar_t id[32]{};
        DWORD idLength = ARRAYSIZE(id);
        const auto result = RegEnumKeyExW(layouts, index, id, &idLength, nullptr, nullptr, nullptr, nullptr);
        if (result == ERROR_MORE_DATA) {
            continue;
        }
        if (result != ERROR_SUCCESS) {
            if (result != ERROR_NO_MORE_ITEMS && status == RussianLayout::missing) {
                status = RussianLayout::unavailable;
            }
            break;
        }
        wchar_t file[MAX_PATH]{};
        DWORD bytes = sizeof(file);
        if (RegGetValueW(layouts, id, L"Layout File", RRF_RT_REG_SZ, nullptr, file, &bytes) != ERROR_SUCCESS ||
            !is_russian_magic_layout(id, file)) {
            continue;
        }
        const auto attributes = GetFileAttributesW((directory + file).c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            status = RussianLayout::installed;
            if (knowActive && CompareStringOrdinal(active, -1, id, -1, TRUE) == CSTR_EQUAL) {
                status = RussianLayout::active;
                break;
            }
        }
    }
    RegCloseKey(layouts);
    return knowActive || status != RussianLayout::installed ? status : RussianLayout::unavailable;
}

INT_PTR CALLBACK layouts_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM)
{
    constexpr UINT_PTR layoutTimer = 1;
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        SetTimer(dialog, layoutTimer, 500, nullptr);
    }
    const bool timer = message == WM_TIMER && wp == layoutTimer;
    if (timer) {
        const auto layout = reinterpret_cast<LONG_PTR>(GetKeyboardLayout(0));
        if (layout == GetWindowLongPtrW(dialog, DWLP_USER)) return TRUE;
        SetWindowLongPtrW(dialog, DWLP_USER, layout);
    }
    if (message == WM_INITDIALOG || timer || message == WM_INPUTLANGCHANGE ||
        (message == WM_ACTIVATE && LOWORD(wp) != WA_INACTIVE)) {
        const wchar_t* description;
        switch (russian_layout()) {
        case RussianLayout::active:
            description = tr(L"Активна русская раскладка «Russian (Magic Utilities)».");
            break;
        case RussianLayout::installed:
            description = tr(L"Русская раскладка «Russian (Magic Utilities)» установлена. Выберите её через Win + пробел. Если её нет в списке, добавьте её в разделе «Язык и регион».");
            break;
        case RussianLayout::missing:
            description = tr(L"Рекомендуем установить бесплатные Magic Keyboard Layouts. Затем добавьте русскую раскладку с пометкой «(Magic Utilities)» в разделе «Язык и регион».");
            break;
        default:
            description = tr(L"Windows не сообщила текущую раскладку. Проверьте русскую раскладку в разделе «Язык и регион».");
            break;
        }
        SetDlgItemTextW(dialog, IDC_LAYOUTS_INFO, description);
        return timer || message == WM_INITDIALOG;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    const auto id = LOWORD(wp);
    if (id == IDC_LAYOUTS_DOWNLOAD || id == IDC_LAYOUTS_WINDOWS) {
        const auto target = id == IDC_LAYOUTS_DOWNLOAD ? magic_layouts_website : L"ms-settings:regionlanguage";
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(dialog, L"open", target, nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
            MessageBoxW(dialog, tr(L"Не удалось открыть выбранную страницу."), L"Free Magic", MB_OK | MB_ICONWARNING);
        }
        return TRUE;
    }
    if (id == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK battery_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        const auto& prefs = *reinterpret_cast<const BatteryPreferences*>(lp);
        CheckDlgButton(dialog, IDC_BATTERY_ENABLED, prefs.enabled);
        const unsigned values[] = {prefs.critical, prefs.low, prefs.recharged};
        for (int index = 0; index < 3; ++index) {
            SetDlgItemInt(dialog, IDC_BATTERY_THRESHOLD + index, values[index], FALSE);
            CheckDlgButton(dialog, IDC_BATTERY_DIALOG + index, (prefs.dialogs >> index) & 1);
            CheckDlgButton(dialog, IDC_BATTERY_NOTIFICATION + index, (prefs.notifications >> index) & 1);
        }
        const int row = GetKeyState(VK_MENU) < 0 ? 0 : GetKeyState(VK_CONTROL) < 0 ? 1 : GetKeyState(VK_SHIFT) < 0 ? 2 : -1;
        if (row >= 0) {
            SendMessageW(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(dialog, IDC_BATTERY_THRESHOLD + row)), TRUE);
            return FALSE;
        }
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDOK) {
        BatteryPreferences updated;
        updated.enabled = IsDlgButtonChecked(dialog, IDC_BATTERY_ENABLED) == BST_CHECKED;
        updated.notifications = updated.dialogs = 0;
        unsigned char* values[] = {&updated.critical, &updated.low, &updated.recharged};
        for (int index = 0; index < 3; ++index) {
            BOOL valid = FALSE;
            const auto level = GetDlgItemInt(dialog, IDC_BATTERY_THRESHOLD + index, &valid, FALSE);
            if (!valid || level > 100) {
                MessageBoxW(dialog, tr(L"Укажите проценты от 0 до 100."), L"Free Magic", MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            *values[index] = static_cast<unsigned char>(level);
            if (IsDlgButtonChecked(dialog, IDC_BATTERY_DIALOG + index) == BST_CHECKED) {
                updated.dialogs |= static_cast<unsigned char>(1U << index);
            }
            if (IsDlgButtonChecked(dialog, IDC_BATTERY_NOTIFICATION + index) == BST_CHECKED) {
                updated.notifications |= static_cast<unsigned char>(1U << index);
            }
        }
        if (!updated.valid()) {
            MessageBoxW(dialog, tr(L"Порог низкого заряда должен быть не ниже критического и ниже полного."),
                        L"Free Magic", MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        *reinterpret_cast<BatteryPreferences*>(GetWindowLongPtrW(dialog, DWLP_USER)) = updated;
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

struct BatteryDialogText {
    const wchar_t* title;
    const wchar_t* level;
};

INT_PTR CALLBACK battery_alert_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        const auto& alert = *reinterpret_cast<const BatteryDialogText*>(lp);
        SetWindowTextW(dialog, alert.title);
        SetDlgItemTextW(dialog, IDC_BATTERY_LEVEL, alert.level);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        const auto id = LOWORD(wp);
        if (id == IDCANCEL || id == IDC_BATTERY_LATER || id == IDC_BATTERY_HIDE) {
            EndDialog(dialog, id);
            return TRUE;
        }
    }
    return FALSE;
}

using LaunchPaths = std::array<std::wstring, launch_values.size()>;

enum class ProfileWriteResult { saved, failed, rollback_failed };

ProfileWriteResult store_profile_changes(LaunchPaths& saved, const LaunchPaths& draft,
                                         const auto& write_target, const auto& write_profile)
{
    std::array<bool, launch_values.size()> written{};
    const auto rollback = [&] {
        auto result = ProfileWriteResult::failed;
        for (std::size_t i = written.size(); i-- > 0;) {
            if (written[i] && !write_target(i, saved[i])) {
                saved[i] = draft[i];
                result = ProfileWriteResult::rollback_failed;
            }
        }
        return result;
    };
    for (std::size_t i = 0; i < draft.size(); ++i) {
        if (saved[i] == draft[i]) continue;
        if (!write_target(i, draft[i])) return rollback();
        written[i] = true;
    }
    if (!write_profile()) return rollback();
    saved = draft;
    return ProfileWriteResult::saved;
}

bool test_profile_writes()
{
    const LaunchPaths previous{L"old16", L"old17"};
    const LaunchPaths draft{L"new16", L"new17"};
    auto saved = previous;
    auto storage = previous;
    bool profileWritten = false;
    const auto write = [&](std::size_t i, const std::wstring& path) {
        storage[i] = path;
        return true;
    };
    const auto rejectSecond = [&](std::size_t i, const std::wstring& path) {
        return i != 1 && write(i, path);
    };
    const auto acceptProfile = [&] { return profileWritten = true; };
    const auto rejectProfile = [] { return false; };

    if (store_profile_changes(saved, draft, rejectSecond, acceptProfile) != ProfileWriteResult::failed ||
        saved != previous || storage != previous || profileWritten) return false;
    if (store_profile_changes(saved, draft, write, rejectProfile) != ProfileWriteResult::failed ||
        saved != previous || storage != previous) return false;

    const auto rejectRollback = [&](std::size_t i, const std::wstring& path) {
        return (i != 0 || path != previous[0]) && write(i, path);
    };
    if (store_profile_changes(saved, draft, rejectRollback, rejectProfile) != ProfileWriteResult::rollback_failed ||
        saved != storage || saved[0] != draft[0] || saved[1] != previous[1]) return false;
    return store_profile_changes(saved, draft, write, acceptProfile) == ProfileWriteResult::saved &&
        saved == draft && storage == draft && profileWritten;
}

constexpr bool valid_installed_app(std::wstring_view app)
{
    if (app.empty() || app.size() >= launch_path_limit - installed_app_prefix.size() ||
        app.find_first_of(L"\r\n\t:/<>\"|?*") != std::wstring_view::npos) {
        return false;
    }
    const auto path = app.find(L'\\');
    if (path != std::wstring_view::npos && (path != 38 || app.front() != L'{' || app[37] != L'}' ||
        app.substr(1, 36).find_first_not_of(L"0123456789abcdefABCDEF-") != std::wstring_view::npos)) {
        return false;
    }
    for (;;) {
        const auto end = app.find(L'\\');
        const auto part = app.substr(0, end);
        if (part.empty() || part == L"." || part == L"..") {
            return false;
        }
        if (end == std::wstring_view::npos) {
            return true;
        }
        app.remove_prefix(end + 1);
    }
}

constexpr bool valid_launch_target(std::wstring_view target)
{
    if (target.starts_with(installed_app_prefix)) {
        return valid_installed_app(target.substr(installed_app_prefix.size()));
    }
    return target.empty() || (target.size() >= 3 && target[1] == L':' && target[2] == L'\\');
}

HRESULT select_installed_app(HWND owner, std::wstring& target)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IFileOpenDialog> chooser;
    auto result = CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&chooser));
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IShellItem> apps;
    result = SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&apps));
    if (FAILED(result)) {
        return result;
    }
    result = chooser->SetOptions(FOS_ALLNONSTORAGEITEMS | FOS_NOCHANGEDIR);
    if (SUCCEEDED(result)) {
        result = chooser->SetFolder(apps.Get());
    }
    if (FAILED(result)) {
        return result;
    }
    chooser->SetTitle(tr(L"Выбрать установленное приложение Windows"));
    result = chooser->Show(owner);
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IShellItem> item;
    ComPtr<IShellItem> parent;
    int order = 1;
    PWSTR app = nullptr;
    if (SUCCEEDED(chooser->GetResult(&item)) && SUCCEEDED(item->GetParent(&parent)) &&
        SUCCEEDED(apps->Compare(parent.Get(), SICHINT_CANONICAL, &order)) && order == 0 &&
        SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &app)) && app && valid_installed_app(app)) {
        target = std::wstring(installed_app_prefix) + app;
    }
    CoTaskMemFree(app);
    return target.empty() ? E_INVALIDARG : S_OK;
}

bool launch_target(HWND owner, const std::wstring& target)
{
    if (target.starts_with(installed_app_prefix)) {
        const auto path = L"shell:AppsFolder\\" + target.substr(installed_app_prefix.size());
        PIDLIST_ABSOLUTE item = nullptr;
        if (FAILED(SHParseDisplayName(path.c_str(), nullptr, &item, 0, nullptr))) {
            return false;
        }
        SHELLEXECUTEINFOW launch{sizeof(launch)};
        launch.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
        launch.hwnd = owner;
        launch.lpIDList = item;
        launch.nShow = SW_SHOWNORMAL;
        const bool opened = ShellExecuteExW(&launch) != FALSE;
        CoTaskMemFree(item);
        return opened;
    }
    return reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

std::wstring bluetooth_name(unsigned long long address)
{
    if (!address) return {};
    BLUETOOTH_FIND_RADIO_PARAMS parameters{sizeof(parameters)};
    HANDLE radio = nullptr;
    const auto radios = BluetoothFindFirstRadio(&parameters, &radio);
    if (!radios) return {};
    std::wstring name;
    do {
        BLUETOOTH_DEVICE_INFO device{sizeof(device)};
        device.Address.ullLong = address;
        const auto result = BluetoothGetDeviceInfo(radio, &device);
        CloseHandle(radio);
        if (result == ERROR_SUCCESS && device.fConnected && device.szName[0]) {
            name = device.szName;
            break;
        }
    } while (BluetoothFindNextRadio(radios, &radio));
    BluetoothFindRadioClose(radios);
    return name;
}

struct NameEdit {
    std::wstring name;
    BluetoothRename remote;
    std::wstring bluetoothName;
};

INT_PTR CALLBACK name_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        const auto& edit = *reinterpret_cast<const NameEdit*>(lp);
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        SendDlgItemMessageW(dialog, IDC_DEVICE_NAME, EM_SETLIMITTEXT, device_name_limit, 0);
        SetDlgItemTextW(dialog, IDC_DEVICE_NAME, edit.name.c_str());
        const auto caption = edit.bluetoothName.empty() ? tr(L"Имя Bluetooth недоступно") : tr(L"Имя Bluetooth · ") + edit.bluetoothName;
        SetDlgItemTextW(dialog, IDC_BLUETOOTH_NAME, caption.c_str());
        EnableWindow(GetDlgItem(dialog, IDC_USE_BLUETOOTH_NAME), !edit.bluetoothName.empty() &&
            edit.bluetoothName.size() <= device_name_limit);
        EnableWindow(GetDlgItem(dialog, IDC_NAME_BLUETOOTH), edit.remote.address != 0);
        CheckDlgButton(dialog, IDC_NAME_BLUETOOTH, edit.remote.address ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDC_USE_BLUETOOTH_NAME) {
        const auto& edit = *reinterpret_cast<const NameEdit*>(GetWindowLongPtrW(dialog, DWLP_USER));
        if (!edit.bluetoothName.empty() && edit.bluetoothName.size() <= device_name_limit) {
            SetDlgItemTextW(dialog, IDC_DEVICE_NAME, edit.bluetoothName.c_str());
            CheckDlgButton(dialog, IDC_NAME_BLUETOOTH, BST_UNCHECKED);
        }
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDOK) {
        wchar_t name[device_name_limit + 1]{};
        GetDlgItemTextW(dialog, IDC_DEVICE_NAME, name, ARRAYSIZE(name));
        auto& edit = *reinterpret_cast<NameEdit*>(GetWindowLongPtrW(dialog, DWLP_USER));
        edit.name = name[0] ? name : default_device_name;
        if (IsDlgButtonChecked(dialog, IDC_NAME_BLUETOOTH) == BST_CHECKED && edit.remote.address) {
            ZeroMemory(edit.remote.utf8Name, sizeof(edit.remote.utf8Name));
            if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, edit.name.c_str(), -1,
                    reinterpret_cast<char*>(edit.remote.utf8Name), sizeof(edit.remote.utf8Name), nullptr, nullptr)) {
                MessageBoxW(dialog, tr(L"Для Bluetooth введите корректное имя до 63 байт в UTF-8."), L"Free Magic",
                            MB_OK | MB_ICONWARNING);
                return TRUE;
            }
        } else {
            edit.remote.address = 0;
        }
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK launch_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        SetDlgItemTextW(dialog, IDOK, tr(L"Готово"));
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        const auto& paths = *reinterpret_cast<const LaunchPaths*>(lp);
        for (int i = 0; i < static_cast<int>(paths.size()); ++i) {
            SendDlgItemMessageW(dialog, IDC_LAUNCH_PATH + i, EM_SETLIMITTEXT, launch_path_limit - 1, 0);
            SetDlgItemTextW(dialog, IDC_LAUNCH_PATH + i, paths[i].c_str());
        }
        return TRUE;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    const int id = LOWORD(wp);
    if (id >= IDC_LAUNCH_BROWSE && id < IDC_LAUNCH_BROWSE + static_cast<int>(launch_values.size())) {
        const auto menu = CreatePopupMenu();
        RECT button{};
        if (!menu || !GetWindowRect(GetDlgItem(dialog, id), &button)) {
            if (menu) DestroyMenu(menu);
            return TRUE;
        }
        appendSettingsMenuItem(menu, MF_STRING, 1, tr(L"Файл или ярлык…"),
            {L"Открывает окно выбора файла или ярлыка.", L"Opens a file or shortcut picker."});
        appendSettingsMenuItem(menu, MF_STRING, 2, tr(L"Установленное приложение Windows…"),
            {L"Открывает список установленных приложений Windows.", L"Opens the list of installed Windows apps."});
        const auto choice = trackSettingsMenu(menu, TPM_RETURNCMD, button.left, button.bottom, dialog);
        DestroyMenu(menu);
        const int field = IDC_LAUNCH_PATH + id - IDC_LAUNCH_BROWSE;
        if (choice == 2) {
            std::wstring target;
            const auto result = select_installed_app(dialog, target);
            if (SUCCEEDED(result)) {
                SetDlgItemTextW(dialog, field, target.c_str());
            } else if (result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
                MessageBoxW(dialog, tr(L"Выберите элемент в папке «Приложения» или укажите файл или ярлык."),
                            L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return TRUE;
        }
        if (choice != 1) {
            return TRUE;
        }
        wchar_t file[launch_path_limit]{};
        OPENFILENAMEW chooser{};
        chooser.lStructSize = sizeof(chooser);
        chooser.hwndOwner = dialog;
        constexpr wchar_t executablePatterns[] = L"\0*.exe;*.lnk\0";
        constexpr wchar_t allPattern[] = L"\0*.*\0";
        std::wstring filters = tr(L"Приложения и ярлыки");
        filters.append(executablePatterns, std::size(executablePatterns) - 1);
        filters += tr(L"Все файлы");
        filters.append(allPattern, std::size(allPattern) - 1);
        chooser.lpstrFilter = filters.c_str();
        chooser.lpstrFile = file;
        chooser.nMaxFile = ARRAYSIZE(file);
        chooser.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&chooser)) {
            SetDlgItemTextW(dialog, field, file);
        }
        return TRUE;
    }
    if (id == IDOK) {
        auto& paths = *reinterpret_cast<LaunchPaths*>(GetWindowLongPtrW(dialog, DWLP_USER));
        for (int i = 0; i < static_cast<int>(paths.size()); ++i) {
            wchar_t path[launch_path_limit];
            const UINT length = GetDlgItemTextW(dialog, IDC_LAUNCH_PATH + i, path, ARRAYSIZE(path));
            if (!valid_launch_target(std::wstring_view(path, length))) {
                MessageBoxW(dialog, tr(L"Выберите приложение через кнопку «Обзор»."), L"Free Magic", MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            paths[i].assign(path, length);
        }
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (id == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK updates_dialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        attach_settings_hints(dialog);
        const auto& options = *reinterpret_cast<const UpdateOptions*>(lp);
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        SendDlgItemMessageW(dialog, IDC_UPDATE_FEED, EM_SETLIMITTEXT, 2048, 0);
        SetDlgItemTextW(dialog, IDC_UPDATE_FEED, options.address.c_str());
        for (const auto* label : update_channel_labels) {
            SendDlgItemMessageW(dialog, IDC_UPDATE_CHANNEL, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tr(label)));
        }
        SendDlgItemMessageW(dialog, IDC_UPDATE_CHANNEL, CB_SETCURSEL, static_cast<unsigned>(options.channel), 0);
        SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(IDC_UPDATE_CHANNEL, CBN_SELCHANGE), 0);
        for (const auto* label : update_labels) {
            SendDlgItemMessageW(dialog, IDC_UPDATE_SCHEDULE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tr(label)));
        }
        SendDlgItemMessageW(dialog, IDC_UPDATE_SCHEDULE, CB_SETCURSEL, options.schedule, 0);
        return TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    if (LOWORD(wp) == IDC_UPDATE_CHANNEL && HIWORD(wp) == CBN_SELCHANGE) {
        const auto channel = SendDlgItemMessageW(dialog, IDC_UPDATE_CHANNEL, CB_GETCURSEL, 0, 0);
        SetDlgItemTextW(dialog, IDC_UPDATE_ADDRESS_LABEL, tr(channel == static_cast<unsigned>(UpdateChannel::custom)
            ? L"HTTPS-адрес манифеста" : L"HTTPS-адрес каталога выпусков"));
        return TRUE;
    }
    if (LOWORD(wp) == IDOK) {
        wchar_t feed[2049]{};
        GetDlgItemTextW(dialog, IDC_UPDATE_FEED, feed, ARRAYSIZE(feed));
        const auto schedule = SendDlgItemMessageW(dialog, IDC_UPDATE_SCHEDULE, CB_GETCURSEL, 0, 0);
        const auto channel = SendDlgItemMessageW(dialog, IDC_UPDATE_CHANNEL, CB_GETCURSEL, 0, 0);
        if (schedule == CB_ERR || channel == CB_ERR) return TRUE;
        UpdateOptions updated{feed, static_cast<unsigned>(schedule), static_cast<UpdateChannel>(channel)};
        if (updated.address.empty() && updated.channel != UpdateChannel::custom) {
            updated.address = FREE_MAGIC_RELEASE_BASE;
        }
        if (!valid_update_address(updated)) {
            MessageBoxW(dialog, tr(L"Проверьте HTTPS-адрес канала обновлений."), L"Free Magic",
                        MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        auto& options = *reinterpret_cast<UpdateOptions*>(GetWindowLongPtrW(dialog, DWLP_USER));
        options = std::move(updated);
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (LOWORD(wp) == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

struct UpdateRequest {
    std::wstring feed;
    std::wstring pending;
    bool showResult = false;

    void queue(const std::wstring& selected, bool manual) {
        if (!manual) return;
        if (selected == feed) {
            showResult = true;
            pending.clear();
        } else {
            pending = selected;
        }
    }

    bool takePending(std::wstring_view selected) {
        return std::exchange(pending, {}) == selected && !selected.empty();
    }
};

INT_PTR CALLBACK update_progress_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM)
{
    if (message == WM_INITDIALOG) {
        translateSettingsDialog(dialog);
        SendDlgItemMessageW(dialog, IDC_UPDATE_PROGRESS_BAR, PBM_SETMARQUEE, TRUE, 0);
        return TRUE;
    }
    if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(wparam) == IDCANCEL)) {
        ShowWindow(dialog, SW_HIDE);
        return TRUE;
    }
    return FALSE;
}

struct ApplicationUpdates {
    UpdateOptions options;
    ULONGLONG lastCheck = 0;
    UpdateRequest requested;
    std::future<UpdateRelease> request;
    std::future<std::unique_ptr<UpdateInstaller>> download;
    std::shared_ptr<std::atomic<int>> downloadProgress;
    HWND progressWindow = nullptr;
    int displayedProgress = update_size_unknown;
    bool launching = false;

    void show_progress(HWND window) {
        if (!progressWindow) {
            const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS};
            if (!InitCommonControlsEx(&controls)) return;
            progressWindow = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_UPDATE_PROGRESS),
                IsWindowVisible(window) ? window : nullptr, update_progress_dialog, 0);
            displayedProgress = update_size_unknown;
        }
        if (progressWindow) {
            refresh_progress();
            ShowWindow(progressWindow, SW_SHOWNORMAL);
            SetForegroundWindow(progressWindow);
        }
    }

    void refresh_progress() {
        if (!progressWindow || !downloadProgress) return;
        const int progress = downloadProgress->load(std::memory_order_relaxed);
        if (progress == displayedProgress) return;
        const auto bar = GetDlgItem(progressWindow, IDC_UPDATE_PROGRESS_BAR);
        if ((displayedProgress < 0) != (progress < 0)) {
            const auto style = GetWindowLongPtrW(bar, GWL_STYLE);
            SendMessageW(bar, PBM_SETMARQUEE, FALSE, 0);
            SetWindowLongPtrW(bar, GWL_STYLE, progress < 0 ? style | PBS_MARQUEE : style & ~PBS_MARQUEE);
            if (progress < 0) SendMessageW(bar, PBM_SETMARQUEE, TRUE, 0);
        }
        if (progress >= 0) SendMessageW(bar, PBM_SETPOS, progress, 0);
        std::wstring status = tr(progress == update_verifying ? L"Проверка подписи и версии…" : L"Скачивание установщика…");
        if (progress >= 0) status += L" " + std::to_wstring(progress) + L"%";
        SetDlgItemTextW(progressWindow, IDC_UPDATE_PROGRESS_STATUS, status.c_str());
        displayedProgress = progress;
    }

    void close_progress() {
        if (const auto dialog = std::exchange(progressWindow, nullptr)) DestroyWindow(dialog);
    }

    void load() {
        wchar_t saved[2053]{};
        DWORD size = sizeof(saved);
        const bool found = preferences().read(update_value, RRF_RT_REG_SZ, saved, &size) == ERROR_SUCCESS;
        options = decode_update_options(found ? saved : L"", FREE_MAGIC_RELEASE_BASE);
        size = sizeof(lastCheck);
        preferences().read(last_update_value, RRF_RT_REG_BINARY, &lastCheck, &size);
        if (size != sizeof(lastCheck)) lastCheck = 0;
    }

    bool save(const UpdateOptions& updated) {
        const auto text = encode_update_options(updated);
        if (preferences().write(update_value, REG_SZ, text.c_str(),
                static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS) return false;
        if (updated.channel != options.channel || updated.address != options.address ||
            updated.schedule != options.schedule) {
            lastCheck = 0;
            preferences().write(last_update_value, REG_BINARY, &lastCheck, sizeof(lastCheck));
        }
        options = updated;
        return true;
    }

    void open_browser(HWND window) const {
        const bool official = options.channel != UpdateChannel::custom && options.address == FREE_MAGIC_RELEASE_BASE;
        const std::wstring releasePage = FREE_MAGIC_RELEASE_PAGE;
        const auto page = official && valid_update_url(releasePage) ? releasePage : update_feed(options);
        if (!page.empty()) ShellExecuteW(window, L"open", page.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        else MessageBoxW(window, tr(L"Укажите HTTPS-адрес канала в настройках обновлений."),
                         L"Free Magic", MB_OK | MB_ICONINFORMATION);
    }

    void start(HWND window, bool manual) {
        if (launching) return;
        if (download.valid()) {
            if (manual) show_progress(window);
            return;
        }
        const auto feed = update_feed(options);
        if (feed.empty()) {
            if (manual) MessageBoxW(window, tr(L"Укажите HTTPS-адрес канала в настройках обновлений."),
                                    L"Free Magic", MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (request.valid()) {
            requested.queue(feed, manual);
            return;
        }
        requested = {feed, {}, manual};
        lastCheck = battery_clock();
        preferences().write(last_update_value, REG_BINARY, &lastCheck, sizeof(lastCheck));
        std::promise<UpdateRelease> finished;
        request = finished.get_future();
        try {
            std::thread([feed, done = std::move(finished)]() mutable {
                try {
                    done.set_value(check_update(feed));
                } catch (...) {
                    done.set_value({});
                }
            }).detach();
        } catch (...) {
            request = {};
            if (manual) MessageBoxW(window, tr(L"Не удалось запустить проверку обновлений."),
                                    L"Free Magic", MB_OK | MB_ICONWARNING);
        }
    }

    template<class ConfirmInstall>
    void poll(HWND window, bool canCheck, ConfirmInstall confirmInstall) {
        if (launching) return;
        if (download.valid()) {
            refresh_progress();
            if (download.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            auto installer = download.get();
            if (!installer) {
                const bool verifying = downloadProgress->load(std::memory_order_relaxed) == update_verifying;
                close_progress();
                downloadProgress.reset();
                MessageBoxW(window, tr(verifying ? L"Не удалось подтвердить подпись или версию установщика."
                    : L"Не удалось скачать установщик."), L"Free Magic", MB_OK | MB_ICONWARNING);
                return;
            }
            launching = true;
            if (confirmInstall()) {
                const auto progress = progressWindow && IsWindowVisible(progressWindow) ? progressWindow : nullptr;
                if (progress) {
                    SetDlgItemTextW(progress, IDC_UPDATE_PROGRESS_STATUS, tr(L"Подтвердите установку в Windows…"));
                    UpdateWindow(progress);
                }
                DWORD failure = ERROR_SUCCESS;
                if (!UpdateInstaller::launch(progress ? progress : window, std::move(installer), &failure)) {
                    close_progress();
                    MessageBoxW(window, tr(failure == ERROR_CANCELLED ? L"Установка отменена."
                        : L"Не удалось запустить установщик."), L"Free Magic",
                        MB_OK | (failure == ERROR_CANCELLED ? MB_ICONINFORMATION : MB_ICONWARNING));
                }
            }
            close_progress();
            downloadProgress.reset();
            launching = false;
            return;
        }
        if (!canCheck) return;
        if (request.valid()) {
            if (request.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            const auto release = request.get();
            const auto selected = update_feed(options);
            if (requested.takePending(selected)) {
                start(window, true);
                return;
            }
            if (requested.feed != selected) return;
            if (release.version.empty()) {
                if (requested.showResult) MessageBoxW(window, tr(L"Канал обновлений недоступен или вернул неверные данные."),
                                            L"Free Magic", MB_OK | MB_ICONWARNING);
                return;
            }
            if (release.version == L"0.0.0.0") {
                if (requested.showResult) MessageBoxW(window, tr(L"В этом канале пока нет выпусков."),
                                            L"Free Magic", MB_OK | MB_ICONINFORMATION);
                return;
            }
            if (!newer_release(release.version, FREE_MAGIC_VERSION)) {
                if (requested.showResult) MessageBoxW(window, tr(L"Установлена актуальная версия Free Magic."),
                                            L"Free Magic", MB_OK | MB_ICONINFORMATION);
                return;
            }
            const auto skipValue = skip_update_values[static_cast<unsigned>(options.channel)];
            wchar_t skipped[32]{};
            DWORD size = sizeof(skipped);
            if (!requested.showResult && preferences().read(skipValue, RRF_RT_REG_SZ, skipped, &size) == ERROR_SUCCESS &&
                release.version == skipped) return;
            const auto message = tr(L"Доступна Free Magic ") + release.version + L".";
            const bool official = options.channel != UpdateChannel::custom && options.address == FREE_MAGIC_RELEASE_BASE;
            const bool canInstall = official && std::wstring_view(FREE_MAGIC_UPDATE_PUBLISHER).size() == 64 &&
                valid_update_url(FREE_MAGIC_RELEASE_PAGE);
            const TASKDIALOG_BUTTON buttons[]{
                {IDYES, tr(L"Открыть страницу выпуска")},
                {IDNO, tr(L"Пропустить эту версию")},
                {IDCANCEL, tr(L"Напомнить позже")},
                {IDOK, tr(L"Скачать и установить")},
            };
            TASKDIALOGCONFIG dialog{sizeof(dialog)};
            dialog.hwndParent = window;
            dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS;
            dialog.pszWindowTitle = tr(L"Обновление Free Magic");
            dialog.pszMainInstruction = message.c_str();
            dialog.cButtons = ARRAYSIZE(buttons) - (canInstall ? 0 : 1);
            dialog.pButtons = buttons;
            dialog.nDefaultButton = IDCANCEL;
            int choice = IDCANCEL;
            TaskDialogIndirect(&dialog, &choice, nullptr, nullptr);
            if (choice == IDYES) {
                ShellExecuteW(window, L"open", release.page.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            } else if (choice == IDNO) {
                preferences().write(skipValue, REG_SZ, release.version.c_str(),
                    static_cast<DWORD>((release.version.size() + 1) * sizeof(wchar_t)));
            } else if (choice == IDOK && canInstall) {
                try {
                    std::promise<std::unique_ptr<UpdateInstaller>> ready;
                    download = ready.get_future();
                    downloadProgress = std::make_shared<std::atomic<int>>(update_size_unknown);
                    std::thread([version = release.version, progress = downloadProgress, done = std::move(ready)]() mutable {
                        try {
                            const auto url = std::wstring(FREE_MAGIC_RELEASE_PAGE) + L"/download/v" + version + L"/FreeMagicSetup.exe";
                            done.set_value(UpdateInstaller::download(url, version, FREE_MAGIC_UPDATE_PUBLISHER, progress.get()));
                        } catch (...) {
                            done.set_value(nullptr);
                        }
                    }).detach();
                } catch (...) {
                    download = {};
                    downloadProgress.reset();
                    MessageBoxW(window, tr(L"Не удалось скачать установщик."), L"Free Magic", MB_OK | MB_ICONWARNING);
                    return;
                }
                show_progress(window);
            }
        } else if (options.schedule && !options.address.empty()) {
            const auto now = battery_clock();
            if (now < lastCheck || now - lastCheck >= filetime_day * update_intervals[options.schedule]) {
                start(window, false);
            }
        }
    }
};

struct DesktopAnimations {
    HWND window = nullptr;
    HHOOK hook = nullptr;
    DWORD suppressed = 0;
    bool restorePending = false;
    inline static DesktopAnimations* active = nullptr;

    static LRESULT CALLBACK observe(int code, WPARAM message, LPARAM parameter) {
        if (code == HC_ACTION && active && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)) {
            const auto& key = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(parameter);
            const DWORD option = key.flags & LLKHF_INJECTED ? skip_injected_animation : skip_keyboard_animation;
            const auto pressed = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
            if ((active->suppressed & option) && (key.vkCode == VK_LEFT || key.vkCode == VK_RIGHT) &&
                pressed(VK_CONTROL) && (pressed(VK_LWIN) || pressed(VK_RWIN)) &&
                !pressed(VK_SHIFT) && !pressed(VK_MENU)) {
                active->suppress_transition();
            }
        }
        return CallNextHookEx(nullptr, code, message, parameter);
    }

    void suppress_transition() {
        if (!restorePending) {
            BOOL enabled = FALSE;
            if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) || !enabled ||
                !SetTimer(window, desktop_animation_timer, 220, nullptr)) {
                return;
            }
            restorePending = SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, nullptr, 0) != FALSE;
        } else {
            SetTimer(window, desktop_animation_timer, 220, nullptr);
        }
    }

    bool restore() {
        if (restorePending && !SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0,
                reinterpret_cast<void*>(static_cast<UINT_PTR>(TRUE)), 0)) {
            return false;
        }
        if (window) {
            KillTimer(window, desktop_animation_timer);
        }
        restorePending = false;
        return true;
    }

    bool set(HWND owner, DWORD options) {
        window = owner;
        if (options && !hook) {
            hook = SetWindowsHookExW(WH_KEYBOARD_LL, observe, GetModuleHandleW(nullptr), 0);
            if (!hook) {
                return false;
            }
            active = this;
        } else if (!options && hook) {
            UnhookWindowsHookEx(hook);
            hook = nullptr;
            active = nullptr;
            restore();
        }
        suppressed = options;
        return true;
    }
};

namespace bt = winrt::Windows::Devices::Bluetooth;
namespace de = winrt::Windows::Devices::Enumeration;
namespace wf = winrt::Windows::Foundation;

struct FilterSample {
    std::unique_ptr<FilterClient> client;
    std::unique_ptr<FilterClient> bluetooth;
    std::vector<DeviceStatus> devices;
    KeyboardPresence detected;
    bool driver = false;
};

bool filter_installed() {
    DWORD enabled = 0, enabledSize = sizeof(enabled);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\FreeMagic\\DriverMode", L"Enabled",
        RRF_RT_REG_DWORD, nullptr, &enabled, &enabledSize) == ERROR_SUCCESS && enabled) return true;
    constexpr auto path = L"SYSTEM\\CurrentControlSet\\Services\\FreeMagicFilter";
    DWORD start = SERVICE_DISABLED, size = sizeof(start);
    return RegGetValueW(HKEY_LOCAL_MACHINE, path, L"Start", RRF_RT_REG_DWORD, nullptr, &start, &size) == ERROR_SUCCESS;
}

std::wstring driver_mode_value(const wchar_t* name) {
    wchar_t text[64]{};
    DWORD size = sizeof(text);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\FreeMagic\\DriverMode", name, RRF_RT_REG_SZ,
        nullptr, text, &size) != ERROR_SUCCESS) return {};
    return text;
}

bool secure_boot_active() {
    DWORD value = 0, size = sizeof(value);
    return RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State",
        L"UEFISecureBootEnabled", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS && value == 1;
}

bool magic_utilities_driver_present() {
    HKEY service = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\MagicKeyboard",
            0, KEY_QUERY_VALUE, &service) != ERROR_SUCCESS) return false;
    RegCloseKey(service);
    return true;
}

constexpr const wchar_t* secure_boot_blocks_test_mode =
    L"Secure Boot блокирует включение тестового режима Windows. Режим без драйвера доступен.";
constexpr const wchar_t* conflicting_magic_driver = L"Сначала отключите Magic Utilities через Switch-Keyboards.";

class WindowFilter {
public:
    std::optional<FilterSample> collect() {
        if (!pending.valid() || pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return std::nullopt;
        }
        auto sample = pending.get();
        if (std::exchange(discard, false)) return std::nullopt;
        client = std::move(sample.client);
        bluetooth = std::move(sample.bluetooth);
        detected = sample.detected;
        driver = sample.driver;
        return sample;
    }

    void request(Profile profile) {
        if (pending.valid()) return;
        std::promise<FilterSample> done;
        pending = done.get_future();
        const bool refresh = ticks++ % 8 == 0;
        try {
            std::thread([current = std::move(client), profile, refresh, previous = detected, installed = driver,
                         done = std::move(done)]() mutable {
                try {
                    if (refresh) installed = filter_installed();
                    if (!installed) {
                        done.set_value({{}, {}, {}, refresh ? detectedMagicKeyboard() : previous, false});
                        return;
                    }
                    if (!current) current = std::make_unique<FilterClient>();
                    if (refresh) current->refresh();
                    auto devices = current->poll(profile);
                    const auto presence = devices.empty()
                        ? (refresh ? detectedMagicKeyboard() : previous) : KeyboardPresence{};
                    auto wireless = current->duplicateBluetooth();
                    done.set_value({std::move(current), std::move(wireless), std::move(devices), presence, true});
                } catch (...) {
                    done.set_value({});
                }
            }).detach();
        } catch (...) {
            pending = {};
            refreshSoon();
        }
    }

    void refreshSoon() { ticks = 0; }
    bool usesDriver() const { return driver; }
    bool canControlBluetooth() const { return bluetooth != nullptr; }
    std::unique_ptr<FilterClient> duplicateBluetooth() const {
        return bluetooth ? bluetooth->duplicateBluetooth() : nullptr;
    }
    void close() {
        discard = pending.valid();
        client.reset();
        bluetooth.reset();
        detected = {};
        refreshSoon();
    }

private:
    std::future<FilterSample> pending;
    std::unique_ptr<FilterClient> client;
    std::unique_ptr<FilterClient> bluetooth;
    KeyboardPresence detected;
    unsigned ticks = 0;
    bool driver = filter_installed();
    bool discard = false;
};

struct BluetoothRepair {
    enum class Stage { idle, checking, removing, finding, pairing, connecting, reconciling };
    Stage stage = Stage::idle;
    unsigned long long address = 0;
    wf::IAsyncInfo operation = nullptr;
    ULONGLONG deadline = 0;
    ULONGLONG retryAt = 0;
    bool repair = false;
    bool expectedPair = false;

    bool active() const { return stage != Stage::idle; }

    wf::IAsyncInfo find(Stage next) const {
        auto selector = bt::BluetoothDevice::GetDeviceSelectorFromBluetoothAddress(address);
        if (next == Stage::checking && repair) {
            selector = selector + L" AND " +
                bt::BluetoothDevice::GetDeviceSelectorFromConnectionStatus(bt::BluetoothConnectionStatus::Connected);
        } else {
            selector = selector + L" AND " +
                bt::BluetoothDevice::GetDeviceSelectorFromPairingState(next != Stage::finding);
        }
        return de::DeviceInformation::FindAllAsync(selector, winrt::single_threaded_vector<winrt::hstring>(),
            de::DeviceInformationKind::AssociationEndpoint).as<wf::IAsyncInfo>();
    }

    void finish(HWND status, const wchar_t* text) {
        operation = nullptr;
        stage = Stage::idle;
        SetWindowTextW(status, text);
    }

    void start(HWND status, unsigned long long target, bool again = true) {
        address = target;
        repair = again;
        try {
            operation = find(Stage::checking);
            stage = Stage::checking;
            deadline = GetTickCount64() + 20000;
            SetWindowTextW(status, tr(L"Проверка активного сопряжения A1843…"));
        } catch (const winrt::hresult_error&) {
            finish(status, tr(L"Windows не смогла проверить сопряжение A1843."));
        }
    }

    void cancel() {
        try {
            if (operation && operation.Status() == wf::AsyncStatus::Started) operation.Cancel();
        } catch (const winrt::hresult_error&) {}
        operation = nullptr;
    }

    void reconcile(HWND status, ULONGLONG now) {
        expectedPair = stage == Stage::pairing;
        cancel();
        try {
            operation = find(Stage::reconciling);
            stage = Stage::reconciling;
            deadline = now + 10000;
            SetWindowTextW(status, tr(L"Проверка активного сопряжения A1843…"));
        } catch (const winrt::hresult_error&) {
            finish(status, tr(L"Windows не смогла проверить сопряжение A1843."));
        }
    }

    void removed(HWND status, WindowFilter& filter, ULONGLONG now) {
        filter.close();
        if (!repair) {
            finish(status, tr(L"A1843 не сопряжена. Добавьте её через «Сопряжение Bluetooth…»."));
            return;
        }
        operation = nullptr;
        stage = Stage::finding;
        retryAt = now;
        deadline = now + 45000;
        SetWindowTextW(status, tr(L"Сопряжение удалено. Поиск той же A1843 по Bluetooth…"));
    }

    void paired(HWND status, ULONGLONG now) {
        operation = nullptr;
        stage = Stage::connecting;
        deadline = now + 20000;
        SetWindowTextW(status, tr(L"A1843 сопряжена. Ожидание подключения. При необходимости нажмите клавишу."));
    }

    void poll(HWND status, unsigned long long activeAddress, WindowFilter& filter) {
        if (!active()) return;
        const auto now = GetTickCount64();
        try {
            if (stage == Stage::connecting) {
                if (activeAddress == address) {
                    finish(status, tr(L"A1843 повторно сопряжена и подключена по Bluetooth."));
                } else if (now >= deadline) {
                    finish(status, tr(L"A1843 сопряжена. Нажмите клавишу для подключения. Если связи нет, перезапустите драйвер."));
                }
                return;
            }
            if (now >= deadline) {
                if (stage == Stage::removing || stage == Stage::pairing) {
                    reconcile(status, now);
                } else {
                    cancel();
                    finish(status, stage == Stage::finding ?
                        tr(L"Сопряжение удалено. A1843 не найдена. Добавьте её через «Сопряжение Bluetooth…».") :
                        tr(L"Windows не смогла проверить сопряжение A1843."));
                }
                return;
            }
            if (stage == Stage::finding && !operation) {
                if (now >= retryAt) operation = find(Stage::finding);
                return;
            }
            if (operation.Status() == wf::AsyncStatus::Started) return;
            if (stage == Stage::checking || stage == Stage::finding || stage == Stage::reconciling) {
                const auto devices = operation.as<wf::IAsyncOperation<de::DeviceInformationCollection>>().GetResults();
                de::DeviceInformation pairedDevice{nullptr};
                for (const auto& device : devices) {
                    if (device.Pairing().IsPaired()) {
                        pairedDevice = device;
                        break;
                    }
                }
                const bool isPaired = static_cast<bool>(pairedDevice);
                if (stage == Stage::reconciling) {
                    if (expectedPair && isPaired) paired(status, now);
                    else if (!expectedPair && !isPaired) removed(status, filter, now);
                    else finish(status, isPaired ?
                        tr(L"Windows не удалила сопряжение. Проверьте A1843 в настройках Bluetooth Windows.") :
                        tr(L"A1843 не сопряжена. Добавьте её через «Сопряжение Bluetooth…»."));
                    return;
                }
                if (stage == Stage::checking) {
                    if (repair && (activeAddress != address || !isPaired)) {
                        finish(status, tr(L"Для повторного сопряжения нужна активная A1843 по Bluetooth."));
                        return;
                    }
                    if (!isPaired) {
                        removed(status, filter, now);
                        return;
                    }
                    stage = Stage::removing;
                    deadline = now + 20000;
                    operation = pairedDevice.Pairing().UnpairAsync().as<wf::IAsyncInfo>();
                    SetWindowTextW(status, tr(L"Windows удаляет сопряжение A1843…"));
                } else if (devices.Size() == 1 && devices.GetAt(0).Pairing().CanPair()) {
                    stage = Stage::pairing;
                    deadline = now + 60000;
                    operation = devices.GetAt(0).Pairing().PairAsync().as<wf::IAsyncInfo>();
                    SetWindowTextW(status, tr(L"Windows сопрягает A1843. Если появится код, введите его на A1843 и нажмите Enter."));
                } else {
                    operation = nullptr;
                    retryAt = now + 1000;
                }
            } else if (stage == Stage::removing) {
                const auto result = operation.as<wf::IAsyncOperation<de::DeviceUnpairingResult>>().GetResults().Status();
                if (result != de::DeviceUnpairingResultStatus::Unpaired &&
                    result != de::DeviceUnpairingResultStatus::AlreadyUnpaired) {
                    reconcile(status, now);
                    return;
                }
                removed(status, filter, now);
            } else if (stage == Stage::pairing) {
                const auto result = operation.as<wf::IAsyncOperation<de::DevicePairingResult>>().GetResults().Status();
                if (result != de::DevicePairingResultStatus::Paired && result != de::DevicePairingResultStatus::AlreadyPaired) {
                    reconcile(status, now);
                    return;
                }
                paired(status, now);
            }
        } catch (const winrt::hresult_error& error) {
            if (stage == Stage::removing || stage == Stage::pairing) {
                reconcile(status, now);
                return;
            }
            const std::wstring guidance = stage == Stage::checking || stage == Stage::removing ?
                tr(L"Проверьте A1843 в настройках Bluetooth Windows.") : tr(L"Используйте «Сопряжение Bluetooth…».");
            const auto text = tr(L"Ошибка Bluetooth Windows (") + std::to_wstring(error.code().value) + L"). " + guidance;
            finish(status, text.c_str());
        }
    }
};

enum class BluetoothOperation { quietSuspend, suspend, rename, reset };

struct BluetoothResult {
    BluetoothOperation operation;
    DWORD deviceStatus = ERROR_SUCCESS;
    DWORD windowsStatus = ERROR_SUCCESS;
    unsigned long long address = 0;
};

LRESULT CALLBACK themed_combo_proc(HWND combo, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    const auto& look = *reinterpret_cast<const SettingsAppearance*>(data);
    if (message == WM_NCDESTROY) RemoveWindowSubclass(combo, themed_combo_proc, id);
    if (look.system_colors()) return DefSubclassProc(combo, message, wp, lp);
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_PAINT) {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(combo, &paint);
        look.paint_combo(combo, dc);
        EndPaint(combo, &paint);
        return 0;
    }
    if (message == WM_PRINTCLIENT || (message == WM_PRINT && (lp & PRF_CLIENT))) {
        if (look.paint_combo(combo, reinterpret_cast<HDC>(wp))) return 0;
    }
    const auto result = DefSubclassProc(combo, message, wp, lp);
    if (message == CB_SETCURSEL || message == WM_SETFOCUS || message == WM_KILLFOCUS ||
        message == WM_ENABLE || message == CB_SHOWDROPDOWN) InvalidateRect(combo, nullptr, FALSE);
    return result;
}

struct WindowState {
    SettingsAppearance appearance;
    SettingsTheme theme = SettingsTheme::dark;
    ApplicationUpdates updates;
    HWND fn_lock = nullptr;
    HWND eject = nullptr;
    HWND clear = nullptr;
    HWND keypad_equal = nullptr;
    HWND fn_space = nullptr;
    HWND swap_iso = nullptr;
    HWND fn_esc_pause = nullptr;
    HWND fn_emoji = nullptr;
    std::array<HWND, modifiableKeyCount> modifiers{};
    std::array<HWND, extended_labels.size()> extended{};
    HWND modelLabel = nullptr;
    HWND connection = nullptr;
    HWND filterStatus = nullptr;
    HWND headerDevice = nullptr;
    HWND headerConnection = nullptr;
    HWND headerFilter = nullptr;
    HWND batteryButton = nullptr;
    HWND status = nullptr;
    HWND profileStatus = nullptr;
    HWND keypadStatus = nullptr;
    HWND layouts_button = nullptr;
    HWND modifierAssignment = nullptr;
    HWND modifierSelection = nullptr;
    HWND modifierResult = nullptr;
    HWND modifierGlyph = nullptr;
    HWND overviewPreset = nullptr;
    HWND overviewFn = nullptr;
    HWND overviewSleep = nullptr;
    HWND powerReading = nullptr;
    HWND themePicker = nullptr;
    HWND languagePicker = nullptr;
    HWND hints = nullptr;
    std::size_t selectedModifier = 2;
    bool previewFn = false;
    bool profileDirty = false;
    SettingsPage page = SettingsPage::overview;
    SettingsPage controlPage = SettingsPage::shared;
    Profile current;
    Profile advanced;
    LaunchPaths launchPaths;
    LaunchPaths draftLaunchPaths;
    const KeyboardModel* model = nullptr;
    std::wstring deviceName = default_device_name;
    bool savedDeviceName = false;
    unsigned long long checkedBluetoothName = 0;
    bool bluetoothNameNotice = false;
    BatteryPreferences batteryPrefs;
    BatteryAlert previousAlert = BatteryAlert::none;
    BatteryAlert displayedAlert = BatteryAlert::none;
    std::array<ULONGLONG, battery_labels.size()> batteryReminders{};
    bool batteryDialogPending = false;
    bool wasCharging = false;
    DWORD suspendOptions = suspend_triggers;
    DWORD closeOnSleep = 0;
    WakeRecovery wakeRecovery = WakeRecovery::none;
    bool recoveringOnWake = false;
    bool controlSleeping = false;
    bool restartRequested = false;
    bool restartHidden = false;
    bool startingDriverRecovery = false;
    HANDLE driverRecovery = nullptr;
    DesktopAnimations desktopAnimations;
    DWORD displayState = MAXDWORD;
    DWORD powerSource = MAXDWORD;
    bool systemHasBattery = false;
    bool modernStandby = false;
    HPOWERNOTIFY displayNotification = nullptr;
    HPOWERNOTIFY powerNotification = nullptr;
    WindowFilter filter;
    SessionMapping sessionMapping;
    bool sessionMappingEnabled = false;
    bool sessionLocked = false;
    bool systemSleeping = false;
    HANDLE modeProcess = nullptr;
    bool selectingMode = false;
    BluetoothRepair bluetoothRepair;
    std::future<BluetoothResult> bluetoothOperation;
    DWORD sessionId = 0;
    unsigned long long pairedAddress = 0;
    BluetoothBatteryReading bluetoothBatteryReading;
    Transport connectionTransport = Transport::unknown;
    ULONGLONG filterRecoveryUntil = 0;
    NOTIFYICONDATAW icon{};
    UINT taskbarCreated = 0;
    bool inTray = false;
    std::wstring connectionText;
    const wchar_t* filterText = L"";
    std::wstring trayText;
    std::wstring batteryText;
    unsigned batteryPercent = unknownBattery;
    const wchar_t* keypadText = L"";
    struct ControlBounds { HWND window; int x, y, width, height; SettingsPage page; };
    std::vector<ControlBounds> controlBounds;

    int scale(int pixels) const { return appearance.scale(pixels); }

    HWND control(HWND parent, const wchar_t* type, const wchar_t* label, DWORD style,
                 int id, int x, int y, int width, int height) {
        HWND child = CreateWindowExW(0, type, label, WS_VISIBLE | WS_CHILD | style,
                                     scale(x), scale(y), scale(width), scale(height), parent,
                                     reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                     GetModuleHandleW(nullptr), nullptr);
        if (child) {
            controlBounds.push_back({child, x, y, width, height, controlPage});
            SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(appearance.body), FALSE);
        }
        return child;
    }

    HWND combo(HWND parent, const wchar_t* label, int id, int x, int y, int labelWidth, int width,
               const auto& choices) {
        if (!control(parent, L"STATIC", label, SS_NOPREFIX, static_cast<int>(SettingsLabel::card),
                     x, y + 4, labelWidth, 22)) {
            return nullptr;
        }
        HWND list = control(parent, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP,
                            id, x + labelWidth + 2, y, width, 165);
        if (!list) {
            return nullptr;
        }
        for (const wchar_t* choice : choices) {
            if (SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tr(choice))) < 0) {
                DestroyWindow(list);
                return nullptr;
            }
        }
        SendMessageW(list, CB_SETITEMHEIGHT, 0, scale(24));
        SendMessageW(list, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), scale(24));
        SetWindowSubclass(list, themed_combo_proc, 1, reinterpret_cast<DWORD_PTR>(&appearance));
        return list;
    }

    void show_page(HWND window, SettingsPage next) {
        if (hints) SendMessageW(hints, TTM_POP, 0, 0);
        page = next;
        for (const auto& item : controlBounds) {
            const bool visible = item.page == SettingsPage::shared || item.page == page;
            const bool hasVisibleStyle = (GetWindowLongPtrW(item.window, GWL_STYLE) & WS_VISIBLE) != 0;
            if (hasVisibleStyle != visible) ShowWindow(item.window, visible ? SW_SHOWNA : SW_HIDE);
        }
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    void open_profile_function(HWND window, int id) {
        if (model && !model->hasFilter) return;
        show_page(window, SettingsPage::functions);
        HWND target = nullptr;
        if (id == profile_eject_id) target = eject;
        else if (id == profile_clear_id) target = clear;
        else {
            const int index = id - first_profile_function_id;
            target = index < 12 ? fn_lock : extended[index - 12];
        }
        SetFocus(IsWindowEnabled(target) ? target : GetDlgItem(window, nav_functions_id));
    }

    void update_profile_actions(HWND window) {
        profileDirty = has_profile_changes();
        const auto save = GetDlgItem(window, save_id);
        const auto discard = GetDlgItem(window, discard_profile_id);
        const bool canSave = profileDirty && (!model || model->hasFilter);
        const auto focus = GetFocus();
        if ((focus == save && !canSave) || (focus == discard && !profileDirty)) {
            SetFocus(GetDlgItem(window, nav_overview_id + static_cast<int>(page)));
        }
        EnableWindow(save, canSave);
        EnableWindow(discard, profileDirty);
        SetWindowTextW(profileStatus, tr(profileDirty ? L"Есть несохранённые изменения." : L"Изменений нет."));
        const RECT dot{scale(17), scale(625), scale(29), scale(637)};
        InvalidateRect(window, &dot, FALSE);
    }

    void mark_profile_changed(HWND window) {
        const bool wasDirty = profileDirty;
        update_profile_actions(window);
        if (!wasDirty && profileDirty) {
            wchar_t message[96]{};
            GetWindowTextW(status, message, ARRAYSIZE(message));
            const std::wstring_view notice(message);
            for (const auto* previous : {L"Профиль сохранён.", L"Профиль загружен.",
                                         L"Правки профиля отменены.", L"Значения по умолчанию."}) {
                if (notice == tr(previous)) {
                    SetWindowTextW(status, L"");
                    break;
                }
            }
        }
    }

    void dispatch_key_action(HWND window, DeviceAction action) {
        const auto first = static_cast<unsigned>(AppCommand::file_explorer);
        if (action.kind == static_cast<unsigned>(ActionKind::application) && action.code >= first &&
            action.code - first < launchPaths.size() && !launchPaths[action.code - first].empty()) {
            if (!launch_target(window, launchPaths[action.code - first])) {
                SetWindowTextW(status, tr(L"Не удалось открыть приложение для F16–F19."));
            }
        } else {
            runWindowsAction(action);
        }
    }

    void choose_driver_mode(HWND window, bool afterRestart = false) {
        if (selectingMode || modeProcess || bluetooth_busy() || driverRecovery || startingDriverRecovery) return;
        selectingMode = true;
        struct Selection {
            bool& active;
            ~Selection() { active = false; }
        } selection{selectingMode};
        const auto pending = driver_mode_value(L"Pending");
        const bool installed = filter_installed();
        const bool canRestore = !installed && !driver_mode_value(L"OriginalTestSigning").empty();
        const auto integrity = code_integrity_options();
        const bool resumeEnable = afterRestart && pending == L"Enable" && (integrity & CODEINTEGRITY_OPTION_TESTSIGN);
        enum { base = 100, driver, restore, resume };
        const TASKDIALOG_BUTTON buttons[]{
            {base, tr(L"Без драйвера")},
            {driver, tr(L"С драйвером")},
            {restore, tr(L"Восстановить настройки загрузки Windows")},
            {resume, tr(L"Продолжить переключение")},
        };
        TASKDIALOGCONFIG dialog{sizeof(dialog)};
        dialog.hwndParent = window;
        dialog.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        dialog.dwFlags = TDF_USE_COMMAND_LINKS;
        dialog.pszWindowTitle = L"Free Magic";
        dialog.pszMainInstruction = tr(L"Режим работы клавиатуры");
        dialog.pszContent = tr(L"Без драйвера доступны заряд, уведомления и обычные переназначения в сеансе. "
            L"Драйвер добавляет Fn, Eject, назначения только для A1843 и команды Bluetooth.");
        dialog.pButtons = pending.empty() ? buttons : buttons + 3;
        dialog.cButtons = pending.empty() ? (canRestore ? 3 : 2) : 1;
        dialog.nDefaultButton = pending.empty() ? (installed ? driver : base) : resume;
        int choice = resumeEnable ? resume : IDCANCEL;
        if (!resumeEnable) TaskDialogIndirect(&dialog, &choice, nullptr, nullptr);
        if (choice == IDCANCEL || (choice == base && !installed) || (choice == driver && installed)) return;
        const bool enable = choice == driver || (choice == resume && pending == L"Enable");
        const bool boot = choice == restore || (choice == resume && pending == L"RestoreBoot");
        if (enable) {
            const auto readiness = driver_start(magic_utilities_driver_present(), secure_boot_active(), integrity);
            if (readiness == DriverStart::conflicting_driver || readiness == DriverStart::secure_boot) {
                MessageBoxW(window, tr(readiness == DriverStart::secure_boot ? secure_boot_blocks_test_mode :
                    conflicting_magic_driver), L"Free Magic", MB_OK | MB_ICONWARNING);
                return;
            }
            if (pending.empty()) {
                std::wstring warning = tr(L"Установить драйвер Free Magic с тестовой подписью?");
                warning += L"\n\n";
                warning += tr(readiness == DriverStart::ready ?
                    L"Тестовый режим Windows уже включён. Подтвердите запрос прав администратора для установки драйвера." :
                    L"Free Magic включит тестовый режим Windows после подтверждения прав администратора. "
                    L"Потребуется перезагрузка. После входа установка продолжится. "
                    L"Тестовый режим разрешает загрузку драйверов с тестовой подписью. "
                    L"Если используется BitLocker, подготовьте ключ восстановления.");
                if (integrity & CODEINTEGRITY_OPTION_HVCI_KMCI_ENABLED) {
                    warning += L"\n\n";
                    warning += tr(L"Включена «Целостность памяти». Windows проверит совместимость драйвера.");
                }
                if (MessageBoxW(window, warning.c_str(), L"Free Magic",
                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return;
            }
        }
        if (!confirm_profile_exit(window, L"Сохранить изменения профиля перед переключением?")) return;
        auto path = executable_path();
        if (path.empty()) return;
        path.resize(path.find_last_of(L'\\') + 1);
        path += L"FreeMagicSetup.exe";
        const HANDLE package = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (package == INVALID_HANDLE_VALUE ||
            !verify_update_installer(path.c_str(), package, FREE_MAGIC_VERSION, FREE_MAGIC_UPDATE_PUBLISHER)) {
            if (package != INVALID_HANDLE_VALUE) CloseHandle(package);
            MessageBoxW(window, tr(L"Откройте подписанный установщик Free Magic, чтобы добавить средство переключения."),
                L"Free Magic", MB_OK | MB_ICONINFORMATION);
            return;
        }
        filter.close();
        sessionMapping.stop();
        SHELLEXECUTEINFOW launch{sizeof(launch)};
        launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
        launch.hwnd = window;
        launch.lpFile = path.c_str();
        launch.lpParameters = enable ? L"--enable-filter" : boot ? L"--restore-boot" : L"--disable-filter";
        launch.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&launch)) modeProcess = launch.hProcess;
        CloseHandle(package);
        SetWindowTextW(status, modeProcess ? tr(L"Переключение режима…") : tr(L"Не удалось запустить переключение."));
    }

    bool poll_mode(HWND window) {
        if (!modeProcess) return false;
        if (WaitForSingleObject(modeProcess, 0) == WAIT_TIMEOUT) return true;
        DWORD result = ERROR_GEN_FAILURE;
        GetExitCodeProcess(modeProcess, &result);
        CloseHandle(std::exchange(modeProcess, nullptr));
        filter.refreshSoon();
        if (result == ERROR_SUCCESS_REBOOT_REQUIRED) {
            const auto path = executable_path();
            const auto command = L"\"" + path + L"\" --continue-mode";
            HKEY key = nullptr;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce",
                0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
                RegSetValueExW(key, L"Free Magic Driver Mode", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()),
                    static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
                RegCloseKey(key);
            }
            if (MessageBoxW(window, tr(L"Сохраните работу. Перезапустить Windows для завершения переключения?"),
                L"Free Magic", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                wchar_t system[MAX_PATH]{};
                if (GetSystemDirectoryW(system, ARRAYSIZE(system))) {
                    const auto shutdown = std::wstring(system) + L"\\shutdown.exe";
                    ShellExecuteW(window, L"open", shutdown.c_str(), L"/r /t 0", nullptr, SW_HIDE);
                }
            }
        } else if (result != ERROR_SUCCESS && result != ERROR_CANCELLED) {
            const auto message = result == ERROR_ACCESS_DISABLED_BY_POLICY ?
                std::wstring(tr(secure_boot_blocks_test_mode)) :
                result == ERROR_ALREADY_EXISTS ?
                std::wstring(tr(conflicting_magic_driver)) :
                std::wstring(tr(L"Переключение завершилось с ошибкой. Код Windows ")) + std::to_wstring(result) + L".";
            MessageBoxW(window, message.c_str(), L"Free Magic", MB_OK | MB_ICONWARNING);
        }
        SetWindowTextW(status, result == ERROR_SUCCESS ? tr(L"Режим работы обновлён.") :
            result == ERROR_SUCCESS_REBOOT_REQUIRED ? tr(L"Требуется перезагрузка Windows.") : L"");
        return false;
    }

    void show_keyboard_model(HWND window, const KeyboardModel* next) {
        if (model == next) return;
        model = next;
        const auto description = model ? std::wstring(tr(model->description)) + L" · " + model->number :
            std::wstring(tr(L"Модель определяется при подключении"));
        SetWindowTextW(modelLabel, description.c_str());
        const bool canEdit = !model || model->hasFilter;
        for (int id : {nav_keys_id, nav_functions_id, overview_edit_id, keymap_id, profile_keymap_id, function_keymap_id,
                       apple_preset_id, windows_preset_id, macos_preset_id}) {
            EnableWindow(GetDlgItem(window, id), canEdit);
        }
        if (!canEdit && (page == SettingsPage::keys || page == SettingsPage::functions)) show_page(window, SettingsPage::overview);
        update_profile_actions(window);
    }

    bool scale_controls(HWND window, UINT dpi) {
        if (appearance.dpi == dpi) return true;
        if (!appearance.set_dpi(window, dpi)) return false;
        if (hints) SendMessageW(hints, TTM_SETMAXTIPWIDTH, 0, scale(360));
        for (const auto& control : controlBounds) {
            if ((GetWindowLongPtrW(control.window, GWL_STYLE) & (CBS_OWNERDRAWFIXED | CBS_HASSTRINGS)) ==
                (CBS_OWNERDRAWFIXED | CBS_HASSTRINGS)) {
                SendMessageW(control.window, CB_SETITEMHEIGHT, 0, scale(24));
                SendMessageW(control.window, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), scale(24));
            }
            SetWindowPos(control.window, nullptr, scale(control.x), scale(control.y),
                         scale(control.width), scale(control.height), SWP_NOACTIVATE | SWP_NOZORDER);
        }
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
        return true;
    }

    void scale_window(HWND window, UINT dpi, const RECT& suggested) {
        MONITORINFO monitor{sizeof(monitor)};
        const bool hasWorkArea = GetMonitorInfoW(MonitorFromRect(&suggested, MONITOR_DEFAULTTONEAREST), &monitor) != FALSE;
        const auto& area = monitor.rcWork;
        const auto layoutDpi = hasWorkArea ? settings_layout_dpi(dpi, area.right - area.left, area.bottom - area.top) : dpi;
        if (!scale_controls(window, layoutDpi)) return;
        RECT bounds{0, 0, scale(SettingsAppearance::width), scale(SettingsAppearance::height)};
        if (!AdjustWindowRectExForDpi(&bounds, settings_window_style, FALSE, 0, dpi)) return;
        const auto width = bounds.right - bounds.left;
        const auto height = bounds.bottom - bounds.top;
        const auto x = hasWorkArea ? std::clamp(suggested.left, area.left, std::max(area.left, area.right - width)) : suggested.left;
        const auto y = hasWorkArea ? std::clamp(suggested.top, area.top, std::max(area.top, area.bottom - height)) : suggested.top;
        SetWindowPos(window, nullptr, x, y, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
    }

    void show_modifiers() {
        advanced.apply_modifiers();
        const auto window = GetParent(modifierAssignment);
        for (int id = apple_preset_id; id <= macos_preset_id; ++id) InvalidateRect(GetDlgItem(window, id), nullptr, FALSE);
        for (std::size_t index = 0; index < modifiers.size(); ++index) {
            const auto role = static_cast<unsigned>(advanced.settings.modifier_for(modifiableKeys[index]));
            const auto name = std::wstring(tr(modifier_keys[index])) + L" → " + tr(modifier_labels[role + 1]);
            SetWindowTextW(modifiers[index], name.c_str());
            InvalidateRect(modifiers[index], nullptr, FALSE);
        }
        const auto role = static_cast<unsigned>(advanced.settings.modifier_for(modifiableKeys[selectedModifier]));
        const auto oldRole = static_cast<unsigned>(current.settings.modifier_for(modifiableKeys[selectedModifier]));
        auto result = std::wstring(L"→ ") + tr(modifier_labels[role + 1]);
        if (role != oldRole) result += L"   ·   " + std::wstring(tr(L"Сохранено: ")) + tr(modifier_labels[oldRole + 1]);
        SetWindowTextW(modifierSelection, tr(modifier_keys[selectedModifier]));
        SetWindowTextW(modifierResult, result.c_str());
        SetWindowTextW(modifierGlyph, tr(modifier_legends[selectedModifier]));
        const auto override = advanced.overrides[selectedModifier];
        SendMessageW(modifierAssignment, CB_SETCURSEL, override == inheritPreset ? 0U : override + 1U, 0);
    }

    void select_modifier(std::size_t index) {
        selectedModifier = index;
        show_modifiers();
    }

    void set_preview_layer(HWND window, bool fn) {
        previewFn = fn;
        for (int id = first_profile_function_id; id < first_profile_function_id + 12; ++id) {
            InvalidateRect(GetDlgItem(window, id), nullptr, FALSE);
        }
        InvalidateRect(GetDlgItem(window, base_layer_id), nullptr, FALSE);
        InvalidateRect(GetDlgItem(window, fn_layer_id), nullptr, FALSE);
    }

    void select_preset(HWND window, ModifierPreset preset) {
        if (auto profile = edited_profile()) {
            profile->select_preset(preset);
            advanced = *profile;
            show_modifiers();
            mark_profile_changed(window);
        }
    }

    void update_overview() const {
        std::wstring preset = tr(preset_labels[static_cast<unsigned>(current.preset)]);
        if (std::ranges::any_of(current.overrides, [](auto role) { return role != inheritPreset; })) {
            preset += tr(L" · свои назначения");
        }
        SetWindowTextW(overviewPreset, preset.c_str());
        SetWindowTextW(overviewFn, tr(current.settings.fn_lock ? L"Мультимедиа без Fn" : L"Мультимедиа с Fn"));
        SetWindowTextW(overviewSleep, tr(current.settings.fn_space_sleeps ? L"Сон Windows" : L"Отключена"));
    }

    void show_launch_targets() const {
        for (std::size_t index = 0; index < draftLaunchPaths.size(); ++index) {
            const auto& target = draftLaunchPaths[index];
            const auto slot = extended.size() - draftLaunchPaths.size() + index;
            if (target.empty()) {
                SetWindowTextW(extended[slot], tr(extended_labels[slot]));
                continue;
            }
            const auto lastSlash = target.find_last_of(L"\\/");
            const auto name = lastSlash != std::wstring::npos && lastSlash + 1 < target.size() ?
                target.substr(lastSlash + 1) : tr(L"Своё приложение");
            const auto caption = L"F" + std::to_wstring(16 + index) + L" · " + name;
            SetWindowTextW(extended[slot], caption.c_str());
        }
    }

    void show_profile(const Profile& profile) {
        advanced = profile;
        show_modifiers();
        SendMessageW(fn_lock, BM_SETCHECK, profile.settings.fn_lock, 0);
        set_preview_layer(GetParent(fn_lock), previewFn);
        SendMessageW(eject, CB_SETCURSEL, static_cast<WPARAM>(profile.settings.eject), 0);
        SendMessageW(clear, CB_SETCURSEL, static_cast<WPARAM>(profile.settings.clear), 0);
        SendMessageW(keypad_equal, BM_SETCHECK, profile.settings.fix_keypad_equal, 0);
        SendMessageW(fn_space, BM_SETCHECK, profile.settings.fn_space_sleeps, 0);
        SendMessageW(swap_iso, BM_SETCHECK, profile.settings.swap_iso, 0);
        SendMessageW(fn_esc_pause, BM_SETCHECK, profile.settings.fn_esc_pause, 0);
        SendMessageW(fn_emoji, BM_SETCHECK, profile.settings.fn_emoji, 0);
        for (std::size_t index = 0; index < extended.size(); ++index) {
            SendMessageW(extended[index], BM_SETCHECK, (profile.extendedActions >> index) & 1U, 0);
        }
        update_overview();
    }

    void load() {
        wchar_t name[device_name_limit + 1]{};
        DWORD nameSize = sizeof(name);
        if (preferences().read(name_value, RRF_RT_REG_SZ, name, &nameSize) == ERROR_SUCCESS && name[0]) {
            deviceName = name;
            savedDeviceName = true;
        }
        for (std::size_t i = 0; i < launchPaths.size(); ++i) {
            wchar_t value[launch_path_limit]{};
            DWORD size = sizeof(value);
            if (preferences().read(launch_values[i], RRF_RT_REG_SZ, value, &size) == ERROR_SUCCESS && valid_launch_target(value)) {
                launchPaths[i] = value;
            }
        }
        draftLaunchPaths = launchPaths;
        show_launch_targets();
        BatteryPreferences saved;
        DWORD batterySize = sizeof(saved);
        if (preferences().read(battery_value, RRF_RT_REG_BINARY, &saved, &batterySize) == ERROR_SUCCESS && batterySize == sizeof(saved) && saved.valid()) {
            batteryPrefs = saved;
        }
        decltype(batteryReminders) reminders{};
        DWORD reminderSize = sizeof(reminders);
        if (preferences().read(battery_reminder_value, RRF_RT_REG_BINARY, reminders.data(), &reminderSize) == ERROR_SUCCESS && reminderSize == sizeof(reminders)) {
            const auto latest = battery_clock() + batteryReminderDelay;
            for (auto& deadline : reminders) {
                if (deadline > latest) deadline = latest;
            }
            batteryReminders = reminders;
        }
        DWORD power = 0;
        DWORD powerSize = sizeof(power);
        if (preferences().read(suspend_value, RRF_RT_REG_DWORD, &power, &powerSize) == ERROR_SUCCESS) {
            suspendOptions = power & (suspend_enabled | suspend_triggers);
        }
        DWORD optionSize = sizeof(closeOnSleep);
        preferences().read(close_driver_value, RRF_RT_REG_DWORD, &closeOnSleep, &optionSize);
        DWORD recovery = 0;
        optionSize = sizeof(recovery);
        if (preferences().read(wake_recovery_value, RRF_RT_REG_DWORD, &recovery, &optionSize) == ERROR_SUCCESS && recovery < wake_labels.size()) {
            wakeRecovery = static_cast<WakeRecovery>(recovery);
        }
        ProfileBytes bytes{};
        DWORD size = sizeof(bytes.bytes);
        const auto result = preferences().read(profile_value, RRF_RT_REG_BINARY, bytes.bytes, &size);
        if (result == ERROR_SUCCESS && size <= sizeof(bytes.bytes)) {
            if (const auto profile = decode(std::span(bytes.bytes).first(size))) {
                current = *profile;
                show_profile(current);
                SetWindowTextW(status, tr(L"Профиль загружен."));
                return;
            }
        }
        show_profile({});
        SetWindowTextW(status, result == ERROR_FILE_NOT_FOUND ? tr(L"Значения по умолчанию.")
                       : tr(L"Не удалось загрузить профиль. Показаны значения по умолчанию."));
    }

    bool write_profile(const Profile& profile) const {
        const auto bytes = profile.encode();
        return preferences().write(profile_value, REG_BINARY, bytes.bytes, sizeof(bytes.bytes)) == ERROR_SUCCESS;
    }

    bool persist(const Profile& profile) {
        if (!write_profile(profile)) {
            SetWindowTextW(status, tr(L"Не удалось сохранить профиль."));
            return false;
        }
        current = profile;
        update_overview();
        SetWindowTextW(status, tr(L"Профиль сохранён."));
        return true;
    }

    std::optional<Profile> edited_profile() const {
        const auto eject_choice = SendMessageW(eject, CB_GETCURSEL, 0, 0);
        const auto clear_choice = SendMessageW(clear, CB_GETCURSEL, 0, 0);
        if (eject_choice == CB_ERR || clear_choice == CB_ERR) {
            return std::nullopt;
        }
        Profile profile = advanced;
        profile.settings.eject = static_cast<EjectMode>(eject_choice);
        profile.settings.clear = static_cast<ClearMode>(clear_choice);
        profile.settings.fn_lock = SendMessageW(fn_lock, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.settings.fix_keypad_equal = SendMessageW(keypad_equal, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.settings.fn_space_sleeps = SendMessageW(fn_space, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.settings.swap_iso = SendMessageW(swap_iso, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.settings.fn_esc_pause = SendMessageW(fn_esc_pause, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.settings.fn_emoji = SendMessageW(fn_emoji, BM_GETCHECK, 0, 0) == BST_CHECKED;
        profile.apply_modifiers();
        profile.extendedActions = 0;
        for (std::size_t index = 0; index < extended.size(); ++index) {
            if (SendMessageW(extended[index], BM_GETCHECK, 0, 0) == BST_CHECKED) {
                profile.extendedActions = static_cast<BYTE>(profile.extendedActions | (1U << index));
            }
        }
        return profile;
    }

    bool has_profile_changes() const {
        const auto profile = edited_profile();
        return draftLaunchPaths != launchPaths || (profile && profile->encode() != current.encode());
    }

    void discard_profile() {
        draftLaunchPaths = launchPaths;
        show_profile(current);
        show_launch_targets();
        update_profile_actions(GetParent(status));
    }

    bool save() {
        const auto profile = edited_profile();
        if (!profile) {
            SetWindowTextW(status, tr(L"Проверьте выбранные значения."));
            return false;
        }
        const auto writeTarget = [](std::size_t index, const std::wstring& value) {
            const auto size = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
            return preferences().write(launch_values[index], REG_SZ, value.c_str(), size) == ERROR_SUCCESS;
        };
        const auto result = store_profile_changes(launchPaths, draftLaunchPaths, writeTarget,
                                                  [&] { return write_profile(*profile); });
        if (result == ProfileWriteResult::saved) {
            current = *profile;
            show_profile(current);
            SetWindowTextW(status, tr(L"Профиль сохранён."));
        } else {
            SetWindowTextW(status, tr(result == ProfileWriteResult::rollback_failed
                ? L"Часть назначений сохранилась. Проверьте профиль и повторите сохранение."
                : L"Не удалось сохранить профиль."));
        }
        update_profile_actions(GetParent(status));
        return result == ProfileWriteResult::saved;
    }

    bool confirm_profile_exit(HWND window, const wchar_t* prompt) {
        if (!has_profile_changes()) return true;
        const auto choice = MessageBoxW(window, tr(prompt), L"Free Magic", MB_YESNOCANCEL | MB_ICONQUESTION);
        return choice == IDNO || (choice == IDYES && save());
    }

    void modifier_menu(HWND window, HWND button) {
        const auto menu = CreatePopupMenu();
        RECT anchor{};
        if (!menu || !GetWindowRect(button, &anchor)) {
            if (menu) DestroyMenu(menu);
            return;
        }
        const auto checked = [](HWND checkbox) { return SendMessageW(checkbox, BM_GETCHECK, 0, 0) == BST_CHECKED; };
        constexpr SettingsHint presets[]{
            {L"Использует стандартные назначения клавиш Apple в Windows.", L"Uses the standard Apple key assignments in Windows."},
            {L"Меняет роли Option и Command, чтобы Alt был рядом с пробелом.", L"Swaps Option and Command so Alt is next to Space."},
            {L"Назначает Ctrl на Command, чтобы сочетания Ctrl нажимались в позиции Command.", L"Maps Command to Ctrl so you can use Ctrl shortcuts from the Command position."},
        };
        for (const unsigned i : {1U, 2U, 0U}) {
            appendSettingsMenuItem(menu, MF_STRING | (static_cast<unsigned>(advanced.preset) == i ? MF_CHECKED : 0),
                i + 1, preset_labels[i], presets[i]);
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        appendSettingsMenuItem(menu, MF_STRING, 4, tr(L"Поменять роли Ctrl и Windows"),
            {L"Меняет местами все назначения Ctrl и Windows.", L"Swaps all Ctrl and Windows assignments."});
        appendSettingsMenuItem(menu, MF_STRING, 5, tr(L"Поменять роли Alt и Windows"),
            {L"Меняет местами все назначения Alt и Windows.", L"Swaps all Alt and Windows assignments."});
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        appendSettingsMenuItem(menu, MF_STRING | (checked(fn_space) ? MF_CHECKED : 0), 6,
            tr(L"Сон по Fn + пробел"), setting_hint(fn_space_id));
        appendSettingsMenuItem(menu, MF_STRING | (checked(keypad_equal) ? MF_CHECKED : 0), 7,
            tr(L"Исправить = на цифровом блоке"), setting_hint(keypad_equal_id));
        appendSettingsMenuItem(menu, MF_STRING, 8, tr(L"Документация модификаторов…"),
            {L"Открывает справку о пресетах и назначениях модификаторов.", L"Opens the reference for modifier presets and assignments."});
        const auto selection = trackSettingsMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, anchor.left, anchor.bottom, window);
        DestroyMenu(menu);
        if (!selection) return;
        if (selection == 8) {
            ShellExecuteW(window, L"open", L"https://magicutilities.net/magic-keyboard/help/modifier-mappings",
                          nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        if (selection >= 6) {
            const auto checkbox = selection == 6 ? fn_space : keypad_equal;
            SendMessageW(checkbox, BM_SETCHECK, !checked(checkbox), 0);
        } else if (selection <= 3) {
            select_preset(window, static_cast<ModifierPreset>(selection - 1));
            return;
        } else if (auto profile = edited_profile()) {
            profile->swap_modifier_roles(selection == 4 ? Modifier::control : Modifier::alt, Modifier::windows);
            advanced = *profile;
            show_modifiers();
        }
        mark_profile_changed(window);
    }

    void request_restart(HWND window, bool automatically, std::optional<SettingsLanguage> language = {}) {
        if (startingDriverRecovery || driverRecovery || bluetooth_busy()) {
            return;
        }
        if (automatically && has_profile_changes()) {
            SetWindowTextW(status, tr(L"Автоперезапуск пропущен: есть несохранённые изменения."));
            return;
        }
        if (!automatically && !confirm_profile_exit(window, language ? L"Сохранить изменения перед сменой языка?"
                : L"Сохранить изменения перед перезапуском Free Magic?")) return;
        if (language) {
            const auto value = static_cast<DWORD>(*language);
            if (preferences().write(language_value, REG_DWORD, &value, sizeof(value)) != ERROR_SUCCESS) {
                SetWindowTextW(status, tr(L"Не удалось сохранить язык интерфейса."));
                return;
            }
        }
        restartRequested = true;
        restartHidden = IsWindowVisible(window) == FALSE;
        DestroyWindow(window);
    }

    void start_driver_recovery(HWND window, bool reinstall) {
        if (startingDriverRecovery || driverRecovery || bluetooth_busy() || sessionId != WTSGetActiveConsoleSessionId()) {
            return;
        }
        const auto path = executable_path();
        SHELLEXECUTEINFOW launch{sizeof(launch)};
        launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        launch.hwnd = window;
        launch.lpVerb = L"runas";
        launch.lpFile = path.c_str();
        launch.lpParameters = reinstall ? L"--reinstall-a1843" : L"--restart-a1843";
        launch.nShow = SW_HIDE;
        startingDriverRecovery = true;
        filter.close();
        if (!path.empty() && ShellExecuteExW(&launch) && launch.hProcess) {
            driverRecovery = launch.hProcess;
            SetWindowTextW(status, reinstall ? tr(L"Windows переустанавливает узел A1843…") : tr(L"Windows перезапускает драйвер A1843…"));
        } else {
            SetWindowTextW(status, tr(L"Запуск восстановления драйвера отменён или завершился ошибкой."));
        }
        startingDriverRecovery = false;
    }

    void recover_driver_after_wake(HWND window) {
        if (recoveringOnWake) {
            recoveringOnWake = false;
            if (wakeRecovery == WakeRecovery::restart || wakeRecovery == WakeRecovery::reinstall) {
                PostMessageW(window, WM_COMMAND,
                             wakeRecovery == WakeRecovery::restart ? restart_driver_id : reinstall_device_id, 0);
            }
        }
    }

    void add_tray(HWND window) {
        icon = {};
        icon.cbSize = sizeof(icon);
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        icon.uCallbackMessage = tray_message;
        HICON trayGlyph = nullptr;
        LoadIconMetric(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_FREE_MAGIC_TRAY), LIM_SMALL, &trayGlyph);
        icon.hIcon = trayGlyph ? trayGlyph : reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICON));
        lstrcpynW(icon.szTip, L"Free Magic", ARRAYSIZE(icon.szTip));
        inTray = Shell_NotifyIconW(NIM_ADD, &icon) != FALSE;
        if (trayGlyph) DestroyIcon(trayGlyph);
        icon.hIcon = nullptr;
        icon.uFlags = NIF_TIP;
    }

    bool tray_notice(const wchar_t* title, const wchar_t* message, DWORD flags) const {
        if (!inTray) return false;
        auto notice = icon;
        notice.uFlags = NIF_INFO;
        notice.dwInfoFlags = flags;
        lstrcpynW(notice.szInfoTitle, title, ARRAYSIZE(notice.szInfoTitle));
        lstrcpynW(notice.szInfo, message, ARRAYSIZE(notice.szInfo));
        return Shell_NotifyIconW(NIM_MODIFY, &notice) != FALSE;
    }

    void save_battery_reminders() const {
        preferences().write(battery_reminder_value, REG_BINARY,
                        batteryReminders.data(), sizeof(batteryReminders));
    }

    void update_battery(HWND window, unsigned battery, unsigned flags) {
        if (battery > 100) {
            return;
        }
        const bool charging = (flags & 2) != 0;
        const auto alert = batteryPrefs.classify(battery, charging || (flags & 4) != 0, wasCharging);
        wasCharging = charging;
        const bool entered = alert != previousAlert;
        if (entered) displayedAlert = BatteryAlert::none;
        previousAlert = alert;
        if (alert == BatteryAlert::none) {
            return;
        }
        const auto index = static_cast<unsigned>(alert) - 1;
        const auto text = tr(L"Уровень заряда ") + std::to_wstring(battery) + L"%";
        if (entered && (batteryPrefs.notifications & (1U << index)) &&
            tray_notice(tr(battery_labels[index]), text.c_str(), index < 2 ? NIIF_WARNING : NIIF_INFO)) {
            bluetoothNameNotice = false;
        }
        if (!batteryDialogPending && (batteryPrefs.dialogs & (1U << index)) &&
            battery_dialog_due(alert != displayedAlert, battery_clock(), batteryReminders[index]) &&
            PostMessageW(window, battery_message, index, battery)) {
            batteryDialogPending = true;
            if (batteryReminders[index]) {
                batteryReminders[index] = 0;
                save_battery_reminders();
            }
        }
    }

    void show_battery_alert(HWND window, unsigned index, unsigned battery) {
        if (index < battery_labels.size() && static_cast<unsigned>(previousAlert) == index + 1 && batteryPrefs.enabled &&
            (batteryPrefs.dialogs & (1U << index))) {
            displayedAlert = previousAlert;
            const auto level = tr(L"Уровень заряда ") + std::to_wstring(battery) + L"%";
            const BatteryDialogText alert{tr(battery_labels[index]), level.c_str()};
            const auto choice = DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_BATTERY_ALERT), window,
                                               battery_alert_dialog, reinterpret_cast<LPARAM>(&alert));
            if (choice == IDC_BATTERY_LATER) {
                batteryReminders[index] = battery_clock() + batteryReminderDelay;
                save_battery_reminders();
            } else if (choice == IDC_BATTERY_HIDE) {
                auto prefs = batteryPrefs;
                prefs.dialogs &= static_cast<unsigned char>(~(1U << index));
                if (preferences().write(battery_value, REG_BINARY,
                                    &prefs, sizeof(prefs)) == ERROR_SUCCESS) {
                    batteryPrefs = prefs;
                } else {
                    SetWindowTextW(status, tr(L"Не удалось сохранить настройку оповещения."));
                }
            }
        }
        batteryDialogPending = false;
    }

    bool bluetooth_busy() const { return bluetoothRepair.active() || bluetoothOperation.valid(); }

    bool start_bluetooth(BluetoothOperation operation, BluetoothRename target = {}) {
        if (bluetooth_busy()) return false;
        try {
            auto bluetooth = filter.duplicateBluetooth();
            if (!bluetooth) return false;
            auto name = operation == BluetoothOperation::rename ? deviceName : std::wstring{};
            std::promise<BluetoothResult> finished;
            bluetoothOperation = finished.get_future();
            std::thread([operation, target, name = std::move(name), bluetooth = std::move(bluetooth),
                         finished = std::move(finished)]() mutable {
                BluetoothResult result{operation};
                switch (operation) {
                case BluetoothOperation::quietSuspend:
                case BluetoothOperation::suspend:
                    if (!bluetooth->suspendBluetooth()) result.deviceStatus = ERROR_GEN_FAILURE;
                    break;
                case BluetoothOperation::rename:
                    result.deviceStatus = bluetooth->renameBluetooth(target);
                    if (result.deviceStatus == ERROR_SUCCESS) {
                        BLUETOOTH_DEVICE_INFO device{sizeof(device)};
                        device.Address.ullLong = target.address;
                        lstrcpynW(device.szName, name.c_str(), ARRAYSIZE(device.szName));
                        result.windowsStatus = BluetoothUpdateDeviceRecord(&device);
                    }
                    break;
                case BluetoothOperation::reset:
                    result.address = target.address;
                    result.deviceStatus = bluetooth->resetBluetooth(target.address);
                    break;
                }
                bluetooth.reset();
                finished.set_value(result);
            }).detach();
            return true;
        } catch (...) {
            bluetoothOperation = {};
            return false;
        }
    }

    void finish_bluetooth(HWND window, const BluetoothResult& result) {
        const bool success = result.deviceStatus == ERROR_SUCCESS;
        switch (result.operation) {
        case BluetoothOperation::quietSuspend:
        case BluetoothOperation::suspend:
            if (success) {
                SetWindowTextW(status, tr(L"Команда сна отправлена в Bluetooth."));
            } else if (result.operation == BluetoothOperation::suspend) {
                MessageBoxW(window, tr(L"Не удалось отправить команду сна. Проверьте подключение A1843 по Bluetooth и версию драйвера."),
                            L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            break;
        case BluetoothOperation::rename:
            if (success) {
                SetWindowTextW(status, result.windowsStatus == ERROR_SUCCESS ? tr(L"Имя Bluetooth обновлено в Windows.")
                    : tr(L"Имя записано в A1843. Для обновления имени переподключите клавиатуру."));
            } else {
                MessageBoxW(window, tr(L"Имя сохранено в Free Magic. Подтверждение записи по Bluetooth от клавиатуры не получено."),
                            L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            break;
        case BluetoothOperation::reset:
            if (!success) {
                MessageBoxW(window, tr(L"Подтверждение заводского сброса от клавиатуры не получено. Сопряжение в Windows сохранено."),
                            L"Free Magic", MB_OK | MB_ICONWARNING);
            } else {
                bluetoothRepair.start(status, result.address, false);
            }
            break;
        }
    }

    void auto_suspend(DWORD trigger, bool leaving = false) {
        if (bluetooth_busy() || !auto_suspend_enabled(suspendOptions, trigger) || sessionId != WTSGetActiveConsoleSessionId()) return;
        if (start_bluetooth(BluetoothOperation::quietSuspend) && leaving) {
            if (bluetoothOperation.wait_for(std::chrono::milliseconds(200)) == std::future_status::ready) {
                finish_bluetooth(nullptr, bluetoothOperation.get());
            }
        }
    }

    bool battery_saver_available() const {
        return !bluetooth_busy() && connectionTransport != Transport::usb;
    }

    void power_setting(const POWERBROADCAST_SETTING& setting) {
        if (setting.DataLength != sizeof(DWORD)) {
            return;
        }
        DWORD value;
        CopyMemory(&value, setting.Data, sizeof(value));
        if (IsEqualGUID(setting.PowerSetting, GUID_SESSION_DISPLAY_STATUS) &&
            changed_to(displayState, value, PowerMonitorOff)) {
            auto_suspend(suspend_display | (modernStandby ? suspend_system : 0U));
        } else if (IsEqualGUID(setting.PowerSetting, GUID_ACDC_POWER_SOURCE) && changed_to(powerSource, value, PoDc)) {
            auto_suspend(suspend_battery);
        }
    }

    void poll(HWND window) {
        if (bluetoothOperation.valid()) {
            // The driver serializes profile exchanges with Bluetooth commands on the same device.
            if (bluetoothOperation.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            finish_bluetooth(window, bluetoothOperation.get());
        }
        if (controlSleeping || startingDriverRecovery) {
            return;
        }
        if (driverRecovery) {
            if (WaitForSingleObject(driverRecovery, 0) == WAIT_TIMEOUT) {
                return;
            }
            DWORD result = ERROR_GEN_FAILURE;
            GetExitCodeProcess(driverRecovery, &result);
            CloseHandle(driverRecovery);
            driverRecovery = nullptr;
            if (result == ERROR_SUCCESS) {
                SetWindowTextW(status, tr(L"Восстановление драйвера завершено."));
            } else if (result == ERROR_SUCCESS_REBOOT_REQUIRED) {
                SetWindowTextW(status, tr(L"Windows запросила перезагрузку для завершения операции."));
            } else if (result == ERROR_NOT_FOUND) {
                SetWindowTextW(status, tr(L"Windows не обнаружила подключённый узел A1843."));
            } else {
                const auto error = tr(L"Восстановление драйвера завершилось с кодом ") + std::to_wstring(result) + L".";
                SetWindowTextW(status, error.c_str());
            }
        }
        const bool activeSession = sessionId == WTSGetActiveConsoleSessionId();
        if (!activeSession) filter.close();
        auto sample = filter.collect();
        sessionMapping.settings(current.settings);
        if (!activeSession || sessionLocked || systemSleeping || filter.usesDriver() || !sessionMappingEnabled) {
            sessionMapping.stop();
        }
        else if (!sessionMapping.active() && !sessionMapping.start(window)) {
            sessionMappingEnabled = false;
            SendDlgItemMessageW(window, session_mapping_id, BM_SETCHECK, BST_UNCHECKED, 0);
            SetWindowTextW(status, tr(L"Windows не включила переназначение клавиш."));
        }
        EnableWindow(GetDlgItem(window, session_mapping_id), !filter.usesDriver());
        const bool extraKeys = filter.usesDriver() && (!model || model->hasFilter);
        for (const int id : std::array<int, 7>{eject_id, profile_eject_id, fn_space_id, fn_layer_id,
            IDC_MOD_FIRST + static_cast<int>(modifiableKeyCount) - 1, IDC_SWAP_ISO, keypad_equal_id}) {
            EnableWindow(GetDlgItem(window, id), extraKeys);
        }
        if (!extraKeys && previewFn) set_preview_layer(window, false);
        EnableWindow(GetDlgItem(window, power_menu_id), filter.canControlBluetooth());
        if (activeSession && !sample) {
            bluetoothRepair.poll(status, filter.canControlBluetooth() ? pairedAddress : 0, filter);
            filter.request(current);
            return;
        }
        show_keyboard_model(window, !sample ? nullptr :
            sample->devices.empty() ? sample->detected.model : &a1843Keyboard);
        const std::wstring keyboardName = model && model->hasFilter && savedDeviceName ? deviceName :
            model ? model->number : default_device_name;
        std::wstring text = tr(L"Ожидание подключения клавиатуры.");
        unsigned battery = unknownBattery;
        unsigned batteryFlags = 0;
        Transport transport = Transport::unknown;
        const wchar_t* filterLabel = filter.usesDriver() ? L"С драйвером · ожидание клавиатуры" : L"Без драйвера";
        const auto previousAddress = std::exchange(pairedAddress, 0ULL);
        if (sample) {
            const auto& devices = sample->devices;
            const auto wired = std::ranges::find(devices, Transport::usb, &DeviceStatus::transport);
            const auto wireless = std::ranges::find(devices, Transport::bluetooth, &DeviceStatus::transport);
            const auto native = devices.empty() && sample->detected.model ? sample->detected.transport : Transport::unknown;
            const bool nativeBattery = sample->detected.model == &a1843Keyboard;
            if (wired != devices.end() || native == Transport::usb) {
                transport = Transport::usb;
                text = keyboardName + tr(L" подключена по USB.");
                if (wired != devices.end() || nativeBattery) {
                    if (connectionTransport != transport) wiredBattery.invalidate();
                    wiredBattery.request(read_battery<false>, 15000);
                    const auto snapshot = wiredBattery.status.load();
                    battery = static_cast<unsigned>(snapshot & 0xff);
                    batteryFlags = static_cast<unsigned>((snapshot & batteryReadingMask) >> 8);
                }
            } else if (wireless != devices.end() || native == Transport::bluetooth) {
                transport = Transport::bluetooth;
                text = keyboardName + tr(L" подключена по Bluetooth.");
                if (wireless != devices.end()) pairedAddress = wireless->bluetoothAddress;
                if (connectionTransport != transport || pairedAddress != previousAddress) {
                    wirelessBattery.invalidate();
                    bluetoothBatteryReading = {};
                }
                const auto driverSample = wireless == devices.end() ? unknownBattery :
                    wireless->battery | (static_cast<unsigned>(wireless->batteryFlags) << 8);
                const auto directSample = nativeBattery || filter.canControlBluetooth() ?
                    std::optional{wirelessBattery.status.load()} : std::nullopt;
                if (directSample) {
                    const auto interval = (*directSample & 0xff) == unknownBattery ? 60 * 1000 : 15 * 60 * 1000;
                    wirelessBattery.request(read_battery<true>, interval);
                }
                const auto reading = bluetoothBatteryReading.update(driverSample, directSample);
                battery = reading & 0xff;
                batteryFlags = reading >> 8;
            } else if (!devices.empty()) {
                text = keyboardName + tr(L" обнаружена. Ожидание входного отчёта.");
            }
            if (!devices.empty()) {
                filterRecoveryUntil = 0;
                filterLabel = L"Фильтр Free Magic активен";
            } else if (filter.usesDriver() && GetTickCount64() < filterRecoveryUntil) {
                filterLabel = L"Связь с драйвером восстанавливается после сна.";
            } else if (filter.usesDriver() && sample->detected.model == &a1843Keyboard) {
                filterLabel = L"Фильтр Free Magic недоступен";
            }
            for (const auto& device : devices) {
                for (unsigned index = 0; index < device.actionCount; ++index) {
                    const auto action = device.actions[index];
                    if (action.kind == static_cast<unsigned>(ActionKind::application) &&
                        action.code == static_cast<unsigned>(AppCommand::toggle_fn_lock)) {
                        auto changed = current;
                        changed.settings.fn_lock = !current.settings.fn_lock;
                        const bool edited = (SendMessageW(fn_lock, BM_GETCHECK, 0, 0) == BST_CHECKED) !=
                            current.settings.fn_lock;
                        if (persist(changed)) {
                            if (!edited) {
                                SendMessageW(fn_lock, BM_SETCHECK, current.settings.fn_lock, 0);
                                set_preview_layer(window, previewFn);
                            }
                            if (has_profile_changes()) mark_profile_changed(window);
                            else update_profile_actions(window);
                        }
                    } else dispatch_key_action(window, action);
                }
            }
        }
        if (transport != connectionTransport && transport == Transport::unknown) {
            previousAlert = BatteryAlert::none;
            displayedAlert = BatteryAlert::none;
            wasCharging = false;
        }
        if (transport != connectionTransport) {
            // Windows can drop the HID link without delivering key-up to the hook.
            if (connectionTransport != Transport::unknown && sessionMapping.active()) sessionMapping.release_held();
            if (connectionTransport == Transport::usb) wiredBattery.invalidate();
            if (connectionTransport == Transport::bluetooth) wirelessBattery.invalidate();
            connectionTransport = transport;
            EnableWindow(batteryButton, transport != Transport::unknown);
            SetWindowTextW(headerConnection, tr(transport == Transport::usb ? L"USB" :
                transport == Transport::bluetooth ? L"Bluetooth" : L"Нет связи"));
        }
        bluetoothRepair.poll(status, filter.canControlBluetooth() ? pairedAddress : 0, filter);
        if (activeSession && !bluetoothOperation.valid()) filter.request(current);
        if (IsWindowVisible(window)) {
            MOUSEKEYS mouseKeys{sizeof(mouseKeys)};
            const bool mouseKeysOn = SystemParametersInfoW(SPI_GETMOUSEKEYS, sizeof(mouseKeys), &mouseKeys, 0) &&
                (mouseKeys.dwFlags & MKF_MOUSEKEYSON);
            const auto hint = keypad_hint(transport, current.settings.clear, (GetKeyState(VK_NUMLOCK) & 1) != 0, mouseKeysOn);
            if (hint != keypadText) {
                keypadText = hint;
                SetWindowTextW(keypadStatus, tr(hint));
            }
        }
        auto charge = battery <= 100 ? tr(L"Заряд ") + std::to_wstring(battery) + L"%" : tr(L"Заряд —");
        if (battery <= 100) {
            if (batteryFlags & 4) charge += tr(L" · полный");
            else if (batteryFlags & 2) charge += tr(L" · зарядка");
            update_battery(window, battery, batteryFlags);
        }
        if (charge != batteryText) {
            batteryPercent = battery;
            batteryText = charge;
            SetWindowTextW(batteryButton, charge.c_str());
            SetWindowTextW(powerReading, charge.c_str());
            InvalidateRect(batteryButton, nullptr, FALSE);
        }
        EnableWindow(GetDlgItem(window, battery_power_id), transport != Transport::unknown);
        EnableWindow(GetDlgItem(window, suspend_keyboard_id), filter.canControlBluetooth() && !bluetooth_busy());
        if (text != connectionText) {
            connectionText = text;
            SetWindowTextW(connection, text.c_str());
            const auto title = model ? std::wstring(savedDeviceName && model->hasFilter ? deviceName : default_device_name) +
                L" · " + model->number : default_device_name;
            SetWindowTextW(headerDevice, title.c_str());
        }
        if (std::wstring_view(filterLabel) != filterText) {
            filterText = filterLabel;
            SetWindowTextW(filterStatus, tr(filterLabel));
            const auto caption = !filter.usesDriver() ? L"Без драйвера" :
                std::wstring_view(filterLabel) == L"Фильтр Free Magic активен" ? L"Драйвер активен" :
                std::wstring_view(filterLabel) == L"Фильтр Free Magic недоступен" ? L"Фильтр недоступен" : L"Ожидание фильтра";
            SetWindowTextW(headerFilter, tr(caption));
        }
        const auto tip = battery <= 100 ? text + L" " + charge :
            *filterLabel ? text + L" · " + tr(filterLabel) : text;
        if (inTray && tip != trayText) {
            trayText = tip;
            lstrcpynW(icon.szTip, tip.c_str(), ARRAYSIZE(icon.szTip));
            Shell_NotifyIconW(NIM_MODIFY, &icon);
        }
        if (inTray && savedDeviceName && pairedAddress && pairedAddress != checkedBluetoothName && filter.canControlBluetooth()) {
            checkedBluetoothName = pairedAddress;
            const auto name = bluetooth_name(pairedAddress);
            if (!name.empty() && name != deviceName) {
                bluetoothNameNotice = tray_notice(tr(L"Имя клавиатуры отличается"), tr(L"Откройте «Имя клавиатуры…» в Free Magic, "
                    L"чтобы сверить сохранённое имя с именем Bluetooth."), NIIF_INFO);
            }
        }
    }

    bool create_controls(HWND window) {
        DWORD savedTheme = 0;
        DWORD size = sizeof(savedTheme);
        if (preferences().read(theme_value, RRF_RT_REG_DWORD, &savedTheme, &size) == ERROR_SUCCESS &&
            savedTheme < theme_labels.size()) theme = static_cast<SettingsTheme>(savedTheme);
        if (!appearance.set_dpi(window, appearance.dpi)) return false;
        appearance.apply_theme(window, theme);
        bool ok = true;
        const auto label = [&](const wchar_t* text, int x, int y, int w, int h, HFONT font = nullptr,
                               SettingsLabel role = SettingsLabel::card, DWORD style = SS_NOPREFIX) {
            const auto child = control(window, L"STATIC", tr(text), style, static_cast<int>(role), x, y, w, h);
            if (child && font) SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
            ok &= child != nullptr;
            return child;
        };
        const auto button = [&](const wchar_t* text, int id, int x, int y, int w, int h = 36, DWORD style = 0) {
            const auto child = control(window, L"BUTTON", tr(text), WS_TABSTOP | style, id, x, y, w, h);
            ok &= child != nullptr;
            return child;
        };

        label(L"Free Magic", 71, 11, 253, 28, appearance.heading, SettingsLabel::chrome);
        headerDevice = label(default_device_name, 71, 39, 264, 21, nullptr, SettingsLabel::muted_chrome,
            SS_NOPREFIX | SS_ENDELLIPSIS);
        label(L"Подключение", 352, 13, 105, 19, appearance.key_legend_font(), SettingsLabel::muted_chrome);
        headerConnection = label(L"Нет связи", 352, 32, 111, 28, appearance.heading, SettingsLabel::chrome);
        batteryButton = button(L"Заряд —", refresh_battery_id, 466, 15, 126, 40, WS_DISABLED);
        headerFilter = button(L"Режим работы…", header_mode_id, 602, 15, 202, 40);
        button(L"Светлая", light_theme_id, 822, 15, 90, 40);
        button(L"Тёмная", dark_theme_id, 916, 15, 90, 40);
        for (int i = 0; i < static_cast<int>(page_labels.size()); ++i) {
            button(page_labels[i], nav_overview_id + i, 13, 90 + i * 44, 153, 38);
        }
        label(L"Пресеты", 18, 336, 145, 21, appearance.key_legend_font(), SettingsLabel::muted_sidebar);
        for (int i = 0; i < static_cast<int>(preset_buttons.size()); ++i) {
            button(preset_buttons[i], apple_preset_id + i, 13, 361 + i * 43, 153, 37);
        }

        controlPage = SettingsPage::overview;
        label(L"Обзор", 198, 86, 560, 44, appearance.title, SettingsLabel::canvas);
        modelLabel = label(L"Модель определяется при подключении", 216, 164, 770, 29, appearance.heading);
        connection = label(L"", 216, 199, 770, 23, nullptr, SettingsLabel::connection, SS_NOPREFIX | SS_ENDELLIPSIS);
        filterStatus = label(L"", 216, 224, 770, 24, nullptr, SettingsLabel::device);
        label(L"Текущий профиль", 216, 291, 410, 29, appearance.heading);
        label(L"Модификаторы", 216, 326, 350, 23);
        overviewPreset = label(L"", 610, 326, 368, 23, nullptr, SettingsLabel::muted_card);
        label(L"F1–F12", 216, 357, 350, 23);
        overviewFn = label(L"", 610, 357, 368, 23, nullptr, SettingsLabel::muted_card);
        label(L"Fn + пробел", 216, 388, 350, 23);
        overviewSleep = label(L"", 610, 388, 368, 23, nullptr, SettingsLabel::muted_card);
        keypadStatus = label(L"", 216, 481, 768, 43, nullptr, SettingsLabel::notice);
        button(L"Изменить назначения", overview_edit_id, 216, 430, 226);
        button(L"Сочетания клавиш…", keymap_id, 453, 430, 222);

        controlPage = SettingsPage::keys;
        label(L"Клавиши", 198, 81, 550, 41, appearance.title, SettingsLabel::canvas);
        label(L"Модификаторы и назначения", 199, 123, 460, 22, nullptr, SettingsLabel::muted);
        button(L"Без Fn", base_layer_id, 829, 94, 86, 35);
        button(L"С Fn", fn_layer_id, 919, 94, 89, 35, WS_DISABLED);
        label(L"Физическая раскладка", 213, 156, 325, 20, appearance.key_legend_font(), SettingsLabel::stage);
        label(L"С цифровым блоком", 753, 156, 240, 20, appearance.key_legend_font(), SettingsLabel::stage, SS_RIGHT | SS_NOPREFIX);
        visit_profile_keys([&](const ProfileKey& key, ProfileKeyPosition position) {
            const auto& [x, y, width, height] = position;
            switch (key.kind) {
            case ProfileKeyKind::fixed: break;
            case ProfileKeyKind::modifier:
                modifiers[key.index] = button(modifier_keys[key.index], IDC_MOD_FIRST + key.index, x, y, width, height);
                break;
            case ProfileKeyKind::function:
                button(key.legend, first_profile_function_id + key.index, x, y, width, height);
                break;
            case ProfileKeyKind::eject: button(L"Eject", profile_eject_id, x, y, width, height); break;
            case ProfileKeyKind::clear: button(L"Clear", profile_clear_id, x, y, width, height); break;
            }
        });
        modifierGlyph = label(L"", 218, 478, 47, 22, appearance.key_legend_font(), SettingsLabel::key_tile, SS_CENTER | SS_NOPREFIX);
        modifierSelection = label(L"", 284, 465, 310, 27, appearance.heading, SettingsLabel::card, SS_NOPREFIX | SS_ENDELLIPSIS);
        modifierResult = label(L"", 285, 494, 310, 24, nullptr, SettingsLabel::muted_card, SS_NOPREFIX | SS_ENDELLIPSIS);
        modifierAssignment = combo(window, tr(L"Назначение"), modifier_assignment_id, 610, 476, 108, 271, modifier_labels);
        button(L"Сочетания клавиш…", profile_keymap_id, 198, 550, 226);
        button(L"По умолчанию", defaults_id, 436, 550, 171);
        button(L"Дополнительно…", modifier_menu_id, 619, 550, 183);

        controlPage = SettingsPage::functions;
        label(L"F-клавиши", 198, 86, 520, 44, appearance.title, SettingsLabel::canvas);
        label(L"Ряд F1–F12", 216, 153, 380, 31, appearance.heading);
        label(L"Назначения F13–F19", 642, 153, 346, 31, appearance.heading);
        fn_lock = button(L"Мультимедиа без Fn (Fn Lock)", fn_lock_id, 216, 192, 378, 32, BS_AUTOCHECKBOX);
        fn_esc_pause = button(L"Fn + Esc вызывает Pause", IDC_FN_ESC_PAUSE, 216, 231, 378, 32, BS_AUTOCHECKBOX);
        fn_emoji = button(L"Fn открывает эмодзи", IDC_FN_EMOJI, 216, 270, 378, 32, BS_AUTOCHECKBOX);
        button(L"Без Fn и с Fn…", function_keymap_id, 216, 316, 220);
        label(L"Специальные клавиши", 216, 391, 378, 31, appearance.heading);
        eject = combo(window, L"Eject", eject_id, 216, 429, 62, 302, eject_labels);
        clear = combo(window, L"Clear", clear_id, 216, 468, 62, 302, clear_labels);
        swap_iso = button(L"Переставить клавиши ISO", IDC_SWAP_ISO, 216, 509, 378, 32, BS_AUTOCHECKBOX);
        keypad_equal = button(L"Исправить = в цифроблоке", keypad_equal_id, 216, 548, 378, 32, BS_AUTOCHECKBOX);
        for (std::size_t index = 0; index < extended.size(); ++index) {
            const int slot = static_cast<int>(index);
            extended[index] = button(extended_labels[index], first_extended_id + slot,
                642, 192 + 39 * slot, 345, 32, BS_AUTOCHECKBOX);
        }
        button(L"Приложения на F16–F19…", launch_id, 642, 475, 345);

        controlPage = SettingsPage::power;
        label(L"Питание", 198, 86, 800, 43, appearance.title, SettingsLabel::canvas);
        powerReading = label(L"Заряд —", 216, 166, 500, 37, appearance.heading);
        button(L"Обновить заряд", battery_power_id, 740, 161, 248);
        button(L"Оповещения о заряде…", battery_id, 216, 221, 370);
        button(L"Усыпить клавиатуру…", suspend_keyboard_id, 610, 221, 378);
        button(L"Энергосбережение A1843…", power_menu_id, 216, 274, 370);
        label(L"Сон компьютера", 216, 367, 600, 32, appearance.heading);
        fn_space = button(L"Fn + пробел переводит компьютер в сон", fn_space_id, 216, 409, 500, 29, BS_AUTOCHECKBOX);

        controlPage = SettingsPage::preferences;
        label(L"Настройки", 198, 86, 800, 43, appearance.title, SettingsLabel::canvas);
        constexpr std::array languageLabels{settingsLocales[0].label, settingsLocales[1].label};
        languagePicker = combo(window, tr(L"Язык интерфейса"), language_picker_id, 216, 163, 146, 219, languageLabels);
        themePicker = combo(window, tr(L"Оформление"), theme_picker_id, 610, 163, 130, 246, theme_labels);
        if (languagePicker) SendMessageW(languagePicker, CB_SETCURSEL, static_cast<WPARAM>(settingsLanguage()), 0);
        if (themePicker) SendMessageW(themePicker, CB_SETCURSEL, static_cast<WPARAM>(theme), 0);
        layouts_button = button(L"Раскладки Apple…", layouts_id, 216, 216, 368);
        button(L"Имя клавиатуры…", device_name_id, 610, 216, 378);
        button(L"Проверить обновления", check_update_id, 216, 265, 368);
        button(L"Настроить обновления…", update_settings_id, 610, 265, 378);
        button(L"Настройки Bluetooth Windows", bluetooth_id, 216, 314, 368);
        button(L"Дополнительные параметры…", settings_menu_id, 216, 405, 368);
        button(L"Режим работы…", driver_mode_id, 610, 314, 378);
        button(L"Переназначать обычные клавиши на всех клавиатурах", session_mapping_id,
            216, 455, 762, 32, BS_AUTOCHECKBOX);
        sessionMappingEnabled = boolean_preference(session_mapping_value, false);
        SendDlgItemMessageW(window, session_mapping_id, BM_SETCHECK, sessionMappingEnabled ? BST_CHECKED : BST_UNCHECKED, 0);

        controlPage = SettingsPage::shared;
        profileStatus = label(L"", 35, 622, 239, 30, nullptr, SettingsLabel::canvas, SS_NOPREFIX | SS_ENDELLIPSIS);
        status = label(L"", 280, 622, 435, 30, nullptr, SettingsLabel::muted, SS_NOPREFIX | SS_ENDELLIPSIS);
        button(L"Отменить правки", discard_profile_id, 728, 616, 142, 36, WS_DISABLED);
        button(L"Сохранить", save_id, 879, 616, 129, 36, BS_DEFPUSHBUTTON | WS_DISABLED);

        if (!ok || !eject || !clear || !modifierAssignment || !languagePicker || !themePicker) return false;
        hints = attach_settings_hints(window);
        show_profile(current);
        update_profile_actions(window);
        show_page(window, SettingsPage::keys);
        return true;
    }
};

bool audit_localization(HINSTANCE instance, const wchar_t* path) {
    FILE* raw = nullptr;
    if (_wfopen_s(&raw, path, L"w, ccs=UTF-8")) return false;
    const std::unique_ptr<FILE, decltype(&fclose)> report(raw, fclose);
    const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS};
    if (!InitCommonControlsEx(&controls)) return false;
    bool fits = true;
    std::fwprintf(raw, L"locale\tdpi\twindow\tcontrol\twidth\tneeded_width\theight\tneeded_height\ttext\n");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    for (const auto dpi : {96U, 144U, 192U}) {
        for (std::size_t i = 0; i < settingsLocales.size(); ++i) {
            setSettingsLanguage(static_cast<SettingsLanguage>(i));
            const auto inspect = [&](HWND window, int group, UINT windowDpi, const WindowState* main = nullptr) {
                for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                    wchar_t type[24]{};
                    GetClassNameW(child, type, ARRAYSIZE(type));
                    const std::wstring_view kind(type);
                    if (kind != L"Static" && kind != L"Button" && kind != L"ComboBox") continue;
                    const int id = GetDlgCtrlID(child);
                    if (main && id >= IDC_MOD_FIRST && id < IDC_MOD_FIRST + static_cast<int>(modifiableKeyCount)) continue;
                    const bool keycap = main && id >= first_profile_function_id && id <= profile_clear_id;
                    const auto style = GetWindowLongPtrW(child, GWL_STYLE);
                    if (kind == L"Static" && style & SS_ENDELLIPSIS) continue;
                    const auto px = [windowDpi](int value) { return MulDiv(value, windowDpi, 96); };
                    RECT available{};
                    GetClientRect(child, &available);
                    if (kind == L"Button") available.right -= px(keycap ? 6 : (style & BS_TYPEMASK) == BS_AUTOCHECKBOX ? (main ? 29 : 21) : 10);
                    if (kind == L"ComboBox") available.right -= px(main ? 36 : 26);
                    const HDC dc = GetDC(child);
                    const auto font = keycap ? main->appearance.key_legend_font() : reinterpret_cast<HFONT>(SendMessageW(child, WM_GETFONT, 0, 0));
                    const auto previous = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));
                    const auto measure = [&](const wchar_t* text) {
                        if (!*text) return;
                        const bool wraps = kind == L"Static" && (!main || child == main->keypadStatus);
                        RECT needed{0, 0, available.right, 0};
                        DrawTextW(dc, text, -1, &needed, DT_CALCRECT | DT_NOPREFIX | (wraps ? DT_WORDBREAK : DT_SINGLELINE));
                        if (needed.right > available.right || needed.bottom > available.bottom) {
                            fits = false;
                            std::fwprintf(raw, L"%ls\t%u\t%d\t%d\t%ld\t%ld\t%ld\t%ld\t%ls\n",
                                settingsLocales[i].tag.data(), windowDpi, group, id, available.right, needed.right,
                                available.bottom, needed.bottom, text);
                        }
                    };
                    wchar_t text[512]{};
                    if (kind == L"ComboBox") {
                        const auto count = SendMessageW(child, CB_GETCOUNT, 0, 0);
                        for (LRESULT item = 0; item < count; ++item) {
                            const auto length = SendMessageW(child, CB_GETLBTEXTLEN, item, 0);
                            if (length > 0 && static_cast<std::size_t>(length) < ARRAYSIZE(text) &&
                                SendMessageW(child, CB_GETLBTEXT, item, reinterpret_cast<LPARAM>(text)) >= 0) measure(text);
                        }
                    } else if (main && child == main->batteryButton) measure(L"100%");
                    else if (id == profile_eject_id) measure(L"⏏");
                    else if (id == profile_clear_id) measure(L"⌧");
                    else if (GetWindowTextW(child, text, ARRAYSIZE(text))) measure(text);
                    if (main && child == main->filterStatus) {
                        for (const auto label : {L"Фильтр Free Magic недоступен", L"Фильтр Free Magic активен",
                                                 L"Связь с драйвером восстанавливается после сна.",
                                                 L"Эта модель работает со штатным вводом Windows."}) measure(tr(label));
                    }
                    if (main && child == main->modelLabel) {
                        for (const auto* model : keyboardModels) {
                            measure((std::wstring(tr(model->description)) + L" · " + model->number).c_str());
                        }
                    }
                    if (main && child == main->keypadStatus) {
                        measure(tr(keypad_hint(Transport::usb, ClearMode::num_lock, false, false)));
                        measure(tr(keypad_hint(Transport::usb, ClearMode::num_lock, true, true)));
                    }
                    if (previous) SelectObject(dc, previous);
                    ReleaseDC(child, dc);
                }
            };
            const HWND main = CreateWindowExW(0, L"Static", L"", WS_POPUP, 0, 0, 1032, 664, nullptr, nullptr, instance, nullptr);
            if (!main) return false;
            WindowState state;
            const bool created = state.create_controls(main);
            if (created) {
                for (std::size_t page = 0; page < page_labels.size(); ++page) {
                    const auto section = static_cast<SettingsPage>(page);
                    state.show_page(main, section);
                    for (const auto& item : state.controlBounds) {
                        const bool visible = (GetWindowLongPtrW(item.window, GWL_STYLE) & WS_VISIBLE) != 0;
                        const auto hint = setting_hint(GetDlgCtrlID(item.window)).text();
                        TOOLINFOW tip{sizeof(tip), TTF_IDISHWND, main, reinterpret_cast<UINT_PTR>(item.window)};
                        const bool tipped = state.hints && SendMessageW(state.hints, TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tip));
                        if (visible != (item.page == SettingsPage::shared || item.page == section) || (hint && !tipped)) {
                            fits = false;
                            std::fwprintf(raw, L"%ls\t%u\tVisibility or tooltip mismatch (page %zu, control %d)\n",
                                settingsLocales[i].tag.data(), dpi, page, GetDlgCtrlID(item.window));
                        }
                    }
                }
                const auto keys = GetDlgItem(main, nav_keys_id);
                state.show_keyboard_model(main, &a1843Keyboard);
                const bool fullSizeEnabled = IsWindowEnabled(keys) != FALSE;
                state.show_page(main, SettingsPage::keys);
                state.show_keyboard_model(main, &a1644Keyboard);
                if (!fullSizeEnabled || IsWindowEnabled(keys) || state.page != SettingsPage::overview) {
                    fits = false;
                    std::fwprintf(raw, L"%ls\t%u\tKeyboard model controls did not follow filter support\n",
                        settingsLocales[i].tag.data(), dpi);
                }
                state.show_keyboard_model(main, nullptr);
                if (!IsWindowEnabled(keys)) fits = false;
                SendMessageW(state.fn_lock, BM_SETCHECK, BST_CHECKED, 0);
                SendMessageW(state.eject, CB_SETCURSEL, 2, 0);
                state.mark_profile_changed(main);
                state.open_profile_function(main, first_profile_function_id + 15);
                state.show_page(main, SettingsPage::power);
                if (!IsWindowEnabled(GetDlgItem(main, save_id)) || !IsWindowEnabled(GetDlgItem(main, discard_profile_id))) {
                    fits = false;
                    std::fwprintf(raw, L"%ls\t%u\tProfile actions became unavailable across pages\n", settingsLocales[i].tag.data(), dpi);
                }
                RECT original{};
                GetWindowRect(state.modifiers[0], &original);
                const bool scaled = state.scale_controls(main, dpi);
                if (scaled) inspect(main, 0, dpi, &state);
                RECT returned{};
                const bool restored = state.scale_controls(main, 96);
                GetWindowRect(state.modifiers[0], &returned);
                if (!scaled || !restored || !EqualRect(&original, &returned) ||
                    SendMessageW(state.eject, CB_GETCURSEL, 0, 0) != 2 ||
                    SendMessageW(state.fn_lock, BM_GETCHECK, 0, 0) != BST_CHECKED) {
                    fits = false;
                    std::fwprintf(raw, L"%ls\t%u\tMain window failed to preserve its layout or controls after DPI changes\n",
                                  settingsLocales[i].tag.data(), dpi);
                }
            }
            DestroyWindow(main);
            if (!created) return false;
            if (dpi != 96) continue;
            UpdateOptions updateOptions;
            const NameEdit name{L"A1843", {}, L"Magic Keyboard with Numeric Keypad"};
            const LaunchPaths paths{};
            const BatteryPreferences battery;
            const auto level = tr(L"Уровень заряда ") + std::wstring(L"5%");
            const BatteryDialogText alert{tr(L"Заряд A1843"), level.c_str()};
            struct DialogTest { int resource; DLGPROC proc; const void* input; };
            const DialogTest dialogs[]{
                {IDD_UPDATES, updates_dialog, &updateOptions}, {IDD_UPDATE_PROGRESS, update_progress_dialog, nullptr},
                {IDD_KEYMAP, nullptr, nullptr}, {IDD_NAME, name_dialog, &name},
                {IDD_LAYOUTS, layouts_dialog, nullptr}, {IDD_LAUNCH, launch_dialog, &paths},
                {IDD_BATTERY, battery_dialog, &battery}, {IDD_BATTERY_ALERT, battery_alert_dialog, &alert},
            };
            for (const auto& [resource, proc, input] : dialogs) {
                const HWND dialog = CreateDialogParamW(instance, MAKEINTRESOURCEW(resource), nullptr, proc, reinterpret_cast<LPARAM>(input));
                if (!dialog) return false;
                if (!proc) translateSettingsDialog(dialog);
                inspect(dialog, resource, GetDpiForWindow(dialog));
                DestroyWindow(dialog);
            }
        }
    }
    return fits && !ferror(raw);
}

HMENU create_power_menu(const WindowState& state)
{
    const auto menu = CreatePopupMenu();
    if (!menu) return nullptr;
    const bool enabled = state.battery_saver_available();
    for (std::size_t i = 0; i < suspend_labels.size(); ++i) {
        const auto flag = 1U << i;
        const bool available = enabled && (flag != suspend_battery || (state.systemHasBattery && state.powerNotification)) &&
            (flag != suspend_display || state.displayNotification);
        append_setting(menu, MF_STRING | (available ? MF_ENABLED : MF_GRAYED) |
            (state.suspendOptions & flag ? MF_CHECKED : MF_UNCHECKED), first_suspend_id + i, tr(suspend_labels[i]));
    }
    return menu;
}

void show_settings_menu(WindowState& state, HWND window, POINT anchor, bool fromTray)
{
    if (const auto menu = CreatePopupMenu()) {
        if (fromTray) append_setting(menu, MF_STRING, open_id, tr(L"Открыть Free Magic"));
        append_setting(menu, MF_STRING, battery_id, tr(L"Оповещения о заряде…"));
        append_setting(menu, MF_STRING | (state.model && !state.model->hasFilter ? MF_GRAYED : MF_ENABLED),
                       launch_id, tr(L"Приложения на F16–F19…"));
        append_setting(menu, MF_STRING, device_name_id, tr(L"Имя клавиатуры…"));
        append_setting(menu, MF_SEPARATOR, 0, nullptr);
        append_setting(menu, MF_STRING, bluetooth_pair_id, tr(L"Сопряжение Bluetooth…"));
        append_setting(menu, MF_STRING, bluetooth_id, tr(L"Настройки Bluetooth Windows"));
        const bool repairing = state.bluetooth_busy();
        const bool bluetoothControl = !repairing && state.filter.canControlBluetooth();
        append_setting(menu, MF_STRING | (bluetoothControl ? MF_ENABLED : MF_GRAYED),
                    suspend_keyboard_id, tr(L"Усыпить клавиатуру…"));
        if (const auto saver = create_power_menu(state)) {
            const auto availability = state.battery_saver_available() ? MF_ENABLED : MF_GRAYED;
            if (!append_setting(menu, MF_POPUP | availability, reinterpret_cast<UINT_PTR>(saver), tr(L"Энергосбережение A1843"))) {
                DestroyMenu(saver);
            }
        }
        append_setting(menu, MF_STRING | (!repairing && state.pairedAddress ? MF_ENABLED : MF_GRAYED), unpair_id,
                    tr(L"Удалить сопряжение A1843…"));
        append_setting(menu, MF_STRING | (bluetoothControl && state.pairedAddress ? MF_ENABLED : MF_GRAYED),
                    factory_reset_id, tr(L"Сбросить A1843 к заводским настройкам…"));
        if (const auto recovery = CreatePopupMenu()) {
            const auto ready = state.startingDriverRecovery || state.driverRecovery || repairing ? MF_GRAYED : MF_ENABLED;
            append_setting(recovery, MF_STRING | (bluetoothControl && state.pairedAddress ? ready : MF_GRAYED),
                        repair_pairing_id, tr(L"Повторить сопряжение A1843…"));
            append_setting(recovery, MF_STRING | ready, restart_app_id, tr(L"Перезапустить Free Magic"));
            append_setting(recovery, MF_STRING | ready, restart_driver_id, tr(L"Перезапустить драйвер A1843…"));
            append_setting(recovery, MF_STRING | ready, reinstall_device_id, tr(L"Переустановить узел A1843…"));
            if (boolean_preference(advanced_config_value, false)) {
                append_setting(recovery, MF_SEPARATOR, 0, nullptr);
                append_setting(recovery, MF_STRING | (state.closeOnSleep ? MF_CHECKED : 0), close_driver_id,
                            tr(L"Закрывать связь с драйвером при сне"));
                for (std::size_t i = 0; i < wake_labels.size(); ++i) {
                    append_setting(recovery, MF_STRING | (static_cast<DWORD>(state.wakeRecovery) == i ? MF_CHECKED : 0),
                                first_wake_id + i, tr(wake_labels[i]));
                }
            }
            if (!append_setting(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(recovery), tr(L"Восстановление A1843"))) {
                DestroyMenu(recovery);
            }
        }
        append_setting(menu, MF_SEPARATOR, 0, nullptr);
        if (fromTray) append_setting(menu, MF_STRING, layouts_id, L"Magic Keyboard Layouts…");
        if (const auto animationsMenu = CreatePopupMenu()) {
            const DWORD skip = state.desktopAnimations.suppressed;
            append_setting(animationsMenu, MF_STRING | (skip & skip_keyboard_animation ? MF_CHECKED : 0),
                        keyboard_animation_id, tr(L"Отключать для Ctrl+Win+←/→"));
            append_setting(animationsMenu, MF_STRING | (skip & skip_injected_animation ? MF_CHECKED : 0),
                        injected_animation_id, tr(L"Отключать для сочетаний от приложений"));
            BOOL animations = FALSE;
            const bool available = SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) != FALSE;
            append_setting(animationsMenu, MF_STRING | (available ? 0 : MF_GRAYED) |
                        (animations || state.desktopAnimations.restorePending ? MF_CHECKED : 0),
                        animations_id, tr(L"Системные анимации Windows"));
            if (!append_setting(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(animationsMenu), tr(L"Анимация рабочих столов"))) {
                DestroyMenu(animationsMenu);
            }
        }
        append_setting(menu, MF_STRING | (num_lock_on_start() ? MF_CHECKED : 0), num_lock_on_start_id,
                    tr(L"Включать Num Lock при запуске"));
        append_setting(menu, MF_STRING | (autostart_enabled() ? MF_CHECKED : MF_UNCHECKED), autostart_id,
                    tr(L"Запускать при входе в Windows"));
        append_setting(menu, MF_STRING | (boolean_preference(start_minimized_value, false) ? MF_CHECKED : 0),
                    start_minimized_id, tr(L"Запускать свёрнутым в трей"));
        append_setting(menu, MF_STRING | (boolean_preference(splash_value, false) ? MF_CHECKED : 0),
                    splash_id, tr(L"Показывать заставку"));
        append_setting(menu, MF_STRING | (boolean_preference(advanced_config_value, false) ? MF_CHECKED : 0),
                    advanced_config_id, tr(L"Дополнительные настройки драйвера"));
        if (const auto theme = CreatePopupMenu()) {
            for (std::size_t i = 0; i < theme_labels.size(); ++i) {
                append_setting(theme, MF_STRING | (static_cast<DWORD>(state.theme) == i ? MF_CHECKED : 0),
                            first_theme_id + i, tr(theme_labels[i]));
            }
            if (!append_setting(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(theme), tr(L"Оформление"))) DestroyMenu(theme);
        }
        if (const auto languages = CreatePopupMenu()) {
            for (std::size_t i = 0; i < settingsLocales.size(); ++i) {
                append_setting(languages, MF_STRING | (static_cast<DWORD>(settingsLanguage()) == i ? MF_CHECKED : 0),
                            first_language_id + i, settingsLocales[i].label);
            }
            if (!append_setting(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(languages), tr(L"Язык интерфейса"))) {
                DestroyMenu(languages);
            }
        }
        if (const auto storage = CreatePopupMenu()) {
            const bool ini = preferences().uses_ini();
            append_setting(storage, MF_STRING | (!ini ? MF_CHECKED : 0), registry_storage_id, tr(L"Реестр Windows"));
            append_setting(storage, MF_STRING | (ini ? MF_CHECKED : 0), ini_storage_id, tr(L"INI-файл"));
            if (!append_setting(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(storage), tr(L"Хранение настроек"))) {
                DestroyMenu(storage);
            }
        }
        append_setting(menu, MF_STRING, reset_preferences_id, tr(L"Сбросить все настройки…"));
        append_setting(menu, MF_STRING, check_update_id, tr(L"Проверить обновления"));
        append_setting(menu, MF_STRING, web_update_id, tr(L"Проверить через браузер"));
        append_setting(menu, MF_STRING, update_settings_id, tr(L"Настроить обновления…"));
        append_setting(menu, MF_SEPARATOR, 0, nullptr);
        append_setting(menu, MF_STRING, quit_id, tr(L"Выход"));
        SetForegroundWindow(window);
        trackSettingsMenu(menu, TPM_RIGHTBUTTON, anchor.x, anchor.y, window);
        PostMessageW(window, WM_NULL, 0, 0);
        DestroyMenu(menu);
    }
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* state = reinterpret_cast<WindowState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (state && state->taskbarCreated && message == state->taskbarCreated) {
        state->add_tray(window);
        state->trayText.clear();
        return 0;
    }
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_DPICHANGED:
        if (state && state->appearance.body && lparam) {
            state->scale_window(window, HIWORD(wparam), *reinterpret_cast<const RECT*>(lparam));
            return 0;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(window, &paint);
        state->appearance.paint(window, dc, state->page, state->profileDirty);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_PRINTCLIENT:
        state->appearance.paint(window, reinterpret_cast<HDC>(wparam), state->page, state->profileDirty);
        return 0;
    case WM_CTLCOLORSTATIC:
        return reinterpret_cast<LRESULT>(state->appearance.label_brush(reinterpret_cast<HDC>(wparam),
            static_cast<SettingsLabel>(GetDlgCtrlID(reinterpret_cast<HWND>(lparam)))));
    case WM_CTLCOLORLISTBOX:
        return reinterpret_cast<LRESULT>(state->appearance.label_brush(reinterpret_cast<HDC>(wparam),
            SettingsLabel::card));
    case WM_MEASUREITEM: {
        auto* item = reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
        if (item->CtlType != ODT_COMBOBOX) break;
        item->itemHeight = state->scale(24);
        return TRUE;
    }
    case WM_DRAWITEM: {
        const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
        if (item.CtlType != ODT_COMBOBOX) break;
        state->appearance.draw_combo_choice(item);
        return TRUE;
    }
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
        if (state && state->appearance.body) state->appearance.apply_theme(window, state->theme);
        break;
    case WM_NOTIFY: {
        const auto* notification = reinterpret_cast<const NMHDR*>(lparam);
        if (notification->code != NM_CUSTOMDRAW) break;
        wchar_t controlClass[8]{};
        if (!GetClassNameW(notification->hwndFrom, controlClass, ARRAYSIZE(controlClass)) ||
            lstrcmpiW(controlClass, L"Button") != 0) break;
        const auto& draw = *reinterpret_cast<const NMCUSTOMDRAW*>(notification);
        const auto id = notification->idFrom;
        if (id >= IDC_MOD_FIRST && id < IDC_MOD_FIRST + modifiableKeyCount) {
            const auto index = id - IDC_MOD_FIRST;
            const auto role = static_cast<unsigned>(state->advanced.settings.modifier_for(modifiableKeys[index]));
            return state->appearance.draw_modifier(draw, tr(modifier_legends[index]), tr(modifier_roles[role]),
                state->advanced.overrides[index] != inheritPreset, index == state->selectedModifier);
        }
        if (id >= first_profile_function_id && id <= profile_clear_id) {
            wchar_t legend[12]{};
            if (id == profile_eject_id) lstrcpyW(legend, L"⏏");
            else if (id == profile_clear_id) lstrcpyW(legend, L"⌧");
            else GetWindowTextW(notification->hwndFrom, legend, ARRAYSIZE(legend));
            constexpr std::array mediaLegends{L"☼−", L"☼+", L"▣", L"⇄", L"", L"",
                L"◀◀", L"▶Ⅱ", L"▶▶", L"♪×", L"♪−", L"♪+"};
            const auto row = id - first_profile_function_id;
            const bool media = (state->filter.usesDriver() || state->sessionMappingEnabled) &&
                ((SendMessageW(state->fn_lock, BM_GETCHECK, 0, 0) == BST_CHECKED) != state->previewFn);
            const auto role = media && row < mediaLegends.size() && *mediaLegends[row] ? mediaLegends[row] : nullptr;
            return state->appearance.draw_modifier(draw, legend, role, false, false);
        }
        SettingsButton kind = SettingsButton::secondary;
        const wchar_t* glyph = nullptr;
        if (id >= nav_overview_id && id <= nav_preferences_id) {
            glyph = page_glyphs[id - nav_overview_id];
            kind = static_cast<SettingsPage>(id - nav_overview_id) == state->page ?
                SettingsButton::selected_navigation : SettingsButton::navigation;
        } else if (id >= apple_preset_id && id <= macos_preset_id) {
            const auto index = id - apple_preset_id;
            glyph = preset_glyphs[index];
            kind = static_cast<ModifierPreset>(index) == state->advanced.preset ?
                SettingsButton::selected_navigation : SettingsButton::navigation;
        } else if (id == light_theme_id || id == dark_theme_id) {
            kind = state->theme == (id == light_theme_id ? SettingsTheme::light : SettingsTheme::dark) ?
                SettingsButton::selected_toolbar : SettingsButton::toolbar;
        } else if (id == base_layer_id || id == fn_layer_id) {
            kind = (id == fn_layer_id) == state->previewFn ? SettingsButton::selected_segment : SettingsButton::segment;
        } else if (id == header_mode_id) kind = SettingsButton::toolbar;
        else if (id == save_id) kind = SettingsButton::footer_primary;
        else if (id == overview_edit_id) kind = SettingsButton::primary;
        else if (id == refresh_battery_id) kind = SettingsButton::battery;
        else if (id == discard_profile_id || id == profile_keymap_id || id == defaults_id || id == modifier_menu_id) {
            kind = SettingsButton::footer_secondary;
        }
        else if ((GetWindowLongPtrW(notification->hwndFrom, GWL_STYLE) & BS_TYPEMASK) == BS_AUTOCHECKBOX) {
            kind = SettingsButton::toggle;
        }
        return state->appearance.draw_button(draw, kind, glyph, state->batteryPercent);
    }
    case WM_CREATE: {
        if (!state->create_controls(window)) {
            return -1;
        }
        state->load();
        state->updates.load();
        DWORD animationOptions = 0;
        DWORD animationSize = sizeof(animationOptions);
        if (preferences().read(desktop_animations_value, RRF_RT_REG_DWORD, &animationOptions, &animationSize) == ERROR_SUCCESS &&
            !state->desktopAnimations.set(window, animationOptions & (skip_keyboard_animation | skip_injected_animation))) {
            SetWindowTextW(state->status, tr(L"Не удалось включить настройку анимации рабочих столов."));
        }
        ProcessIdToSessionId(GetCurrentProcessId(), &state->sessionId);
        SYSTEM_POWER_CAPABILITIES capabilities{};
        if (GetPwrCapabilities(&capabilities)) {
            state->systemHasBattery = capabilities.SystemBatteriesPresent != FALSE;
            state->modernStandby = capabilities.AoAc != FALSE;
        }
        state->displayNotification = RegisterPowerSettingNotification(window, &GUID_SESSION_DISPLAY_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
        state->powerNotification = RegisterPowerSettingNotification(window, &GUID_ACDC_POWER_SOURCE, DEVICE_NOTIFY_WINDOW_HANDLE);
        state->taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        state->add_tray(window);
        SetTimer(window, poll_timer, 125, nullptr);
        WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION);
        state->poll(window);
        if (num_lock_on_start() && !enableNumLock()) {
            SetWindowTextW(state->status, tr(L"Windows не включила Num Lock при запуске."));
        }
        return 0;
    }
    case WM_TIMER:
        if (wparam == desktop_animation_timer) {
            state->desktopAnimations.restore();
            return 0;
        }
        if (wparam == poll_timer) {
            if (state->poll_mode(window)) return 0;
            state->poll(window);
            state->updates.poll(window, !state->bluetooth_busy(), [&] {
                return state->confirm_profile_exit(window, L"Сохранить изменения профиля перед установкой обновления?");
            });
            return 0;
        }
        break;
    case WM_POWERBROADCAST:
        if (wparam == PBT_APMSUSPEND) {
            state->systemSleeping = true;
            state->sessionMapping.stop();
            state->desktopAnimations.restore();
            state->auto_suspend(suspend_system, true);
            if (state->closeOnSleep) {
                state->controlSleeping = true;
                state->filter.close();
                SetWindowTextW(state->status, tr(L"Связь с драйвером закрыта на время сна."));
            }
        } else if (wparam == PBT_APMRESUMEAUTOMATIC) {
            state->systemSleeping = false;
            state->filter.refreshSoon();
            state->filterRecoveryUntil = GetTickCount64() + 15000;
            if (state->controlSleeping) {
                state->controlSleeping = false;
                SetWindowTextW(state->status, tr(L"Связь с драйвером восстанавливается после сна."));
            }
            state->recoveringOnWake = state->wakeRecovery == WakeRecovery::restart || state->wakeRecovery == WakeRecovery::reinstall;
            if (state->wakeRecovery == WakeRecovery::app) {
                PostMessageW(window, WM_COMMAND, restart_app_id, 1);
            }
        } else if (wparam == PBT_APMRESUMESUSPEND) {
            state->recover_driver_after_wake(window);
        } else if (wparam == PBT_POWERSETTINGCHANGE && lparam) {
            state->power_setting(*reinterpret_cast<const POWERBROADCAST_SETTING*>(lparam));
        }
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (wparam == WTS_SESSION_LOCK) {
            state->sessionLocked = true;
            state->sessionMapping.stop();
        }
        if (wparam == WTS_SESSION_UNLOCK) {
            state->sessionLocked = false;
            state->recover_driver_after_wake(window);
        }
        return 0;
    case WM_ENDSESSION:
        if (wparam) {
            state->desktopAnimations.restore();
            if (!(lparam & ENDSESSION_CLOSEAPP)) {
                state->auto_suspend((lparam & ENDSESSION_LOGOFF) ? suspend_logoff : suspend_shutdown, true);
            }
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wparam) != WA_INACTIVE && state->layouts_button) {
            SetWindowTextW(state->layouts_button, russian_layout() == RussianLayout::missing ?
                           tr(L"Установить раскладки Apple…") : tr(L"Раскладки Apple…"));
        }
        break;
    case tray_message:
        if (lparam == NIN_BALLOONUSERCLICK && state->bluetoothNameNotice) {
            state->bluetoothNameNotice = false;
            PostMessageW(window, WM_COMMAND, device_name_id, 0);
        } else if (lparam == WM_LBUTTONUP || lparam == WM_LBUTTONDBLCLK) {
            ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
        } else if (lparam == WM_RBUTTONUP) {
            POINT cursor{};
            if (GetCursorPos(&cursor)) show_settings_menu(*state, window, cursor, true);
        }
        return 0;
    case battery_message:
        state->show_battery_alert(window, static_cast<unsigned>(wparam), static_cast<unsigned>(lparam));
        return 0;
    case WM_CLOSE:
        if (state->inTray) {
            ShowWindow(window, SW_HIDE);
            return 0;
        }
        if (state->bluetooth_busy() ||
            !state->confirm_profile_exit(window, L"Сохранить изменения перед выходом из Free Magic?")) return 0;
        break;
    case sessionActionMessage:
        if (state->sessionMapping.active()) {
            state->dispatch_key_action(window, {static_cast<unsigned short>(wparam), static_cast<unsigned short>(lparam)});
        }
        return 0;
    case WM_COMMAND: {
        const auto id = LOWORD(wparam);
        if (id == driver_mode_id || id == header_mode_id || id == continue_mode_id) {
            state->choose_driver_mode(window, id == continue_mode_id);
            return 0;
        }
        if (id == session_mapping_id) {
            const DWORD enabled = IsDlgButtonChecked(window, id) == BST_CHECKED;
            if (preferences().write(session_mapping_value, REG_DWORD, &enabled, sizeof(enabled)) == ERROR_SUCCESS) {
                state->sessionMappingEnabled = enabled != 0;
            } else {
                CheckDlgButton(window, id, state->sessionMappingEnabled ? BST_CHECKED : BST_UNCHECKED);
            }
            return 0;
        }
        if (id >= nav_overview_id && id <= nav_preferences_id) {
            state->show_page(window, static_cast<SettingsPage>(id - nav_overview_id));
            return 0;
        }
        if (id >= apple_preset_id && id <= macos_preset_id) {
            state->select_preset(window, static_cast<ModifierPreset>(id - apple_preset_id));
            state->show_page(window, SettingsPage::keys);
            return 0;
        }
        if (id == base_layer_id || id == fn_layer_id) {
            state->set_preview_layer(window, id == fn_layer_id);
            return 0;
        }
        if (id >= first_profile_function_id && id <= profile_clear_id && HIWORD(wparam) == BN_CLICKED) {
            state->open_profile_function(window, id);
            return 0;
        }
        if (id == overview_edit_id) {
            state->show_page(window, SettingsPage::keys);
            SetFocus(state->modifiers[state->selectedModifier]);
            return 0;
        }
        if (id == power_menu_id) {
            RECT anchor{};
            if (GetWindowRect(GetDlgItem(window, power_menu_id), &anchor)) {
                if (const auto menu = create_power_menu(*state)) {
                    trackSettingsMenu(menu, TPM_RIGHTBUTTON, anchor.left, anchor.bottom, window);
                    DestroyMenu(menu);
                }
            }
            return 0;
        }
        if (id == settings_menu_id) {
            RECT button{};
            if (GetWindowRect(reinterpret_cast<HWND>(lparam), &button)) {
                show_settings_menu(*state, window, {button.left, button.bottom + state->scale(4)}, false);
            }
            return 0;
        }
        if (id == open_id) {
            ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
            return 0;
        }
        if (id == start_minimized_id || id == splash_id || id == advanced_config_id) {
            const auto name = id == start_minimized_id ? start_minimized_value
                : id == splash_id ? splash_value : advanced_config_value;
            const DWORD enabled = !boolean_preference(name, false);
            if (preferences().write(name, REG_DWORD, &enabled, sizeof(enabled)) != ERROR_SUCCESS) {
                SetWindowTextW(state->status, tr(L"Не удалось сохранить параметр приложения."));
            }
            return 0;
        }
        if (id == light_theme_id || id == dark_theme_id || (id >= first_theme_id && id < first_theme_id + theme_labels.size()) ||
            (id == theme_picker_id && HIWORD(wparam) == CBN_SELCHANGE)) {
            const auto theme = static_cast<DWORD>(id == theme_picker_id ?
                SendMessageW(state->themePicker, CB_GETCURSEL, 0, 0) : id == light_theme_id ? 1 :
                id == dark_theme_id ? 2 : id - first_theme_id);
            if (theme >= theme_labels.size()) return 0;
            if (preferences().write(theme_value, REG_DWORD, &theme, sizeof(theme)) == ERROR_SUCCESS) {
                state->theme = static_cast<SettingsTheme>(theme);
                state->appearance.apply_theme(window, state->theme);
            } else {
                SetWindowTextW(state->status, tr(L"Не удалось сохранить оформление."));
            }
            SendMessageW(state->themePicker, CB_SETCURSEL, static_cast<WPARAM>(state->theme), 0);
            return 0;
        }
        if ((id >= first_language_id && id < first_language_id + settingsLocales.size()) ||
            (id == language_picker_id && HIWORD(wparam) == CBN_SELCHANGE)) {
            const auto value = static_cast<DWORD>(id == language_picker_id ?
                SendMessageW(state->languagePicker, CB_GETCURSEL, 0, 0) : id - first_language_id);
            SendMessageW(state->languagePicker, CB_SETCURSEL, static_cast<WPARAM>(settingsLanguage()), 0);
            if (value >= settingsLocales.size()) return 0;
            const auto language = languageFromPreference(value);
            if (language != settingsLanguage()) state->request_restart(window, false, language);
            return 0;
        }
        if (id == registry_storage_id || id == ini_storage_id) {
            const auto result = preferences().select(id == ini_storage_id);
            if (result == ERROR_SUCCESS) {
                SetWindowTextW(state->status, id == ini_storage_id ? tr(L"Настройки сохранены в INI-файле.")
                    : tr(L"Настройки сохранены в реестре Windows."));
            } else {
                const auto error = tr(L"Не удалось сменить хранилище. Код Windows ") + std::to_wstring(result) + L".";
                MessageBoxW(window, error.c_str(), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (id == check_update_id || id == update_settings_id) {
            if (id == check_update_id) {
                state->updates.start(window, true);
            } else {
                auto options = state->updates.options;
                if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_UPDATES), window, updates_dialog,
                      reinterpret_cast<LPARAM>(&options)) == IDOK && !state->updates.save(options)) {
                    SetWindowTextW(state->status, tr(L"Не удалось сохранить настройки обновлений."));
                }
            }
            return 0;
        }
        if (id == web_update_id) {
            state->updates.open_browser(window);
            return 0;
        }
        if (id == reset_preferences_id) {
            if (state->bluetooth_busy() || state->startingDriverRecovery || state->driverRecovery) return 0;
            if (MessageBoxW(window, tr(L"Сбросить назначения клавиш, параметры и напоминания Free Magic? "
                            L"Приложение перезапустится."), tr(L"Сброс настроек"), MB_YESNO | MB_DEFBUTTON2 |
                                MB_ICONQUESTION) != IDYES) return 0;
            const auto result = preferences().reset();
            if (result != ERROR_SUCCESS) {
                const auto error = tr(L"Не удалось сбросить настройки. Код Windows ") + std::to_wstring(result) + L".";
                MessageBoxW(window, error.c_str(), L"Free Magic", MB_OK | MB_ICONWARNING);
                return 0;
            }
            if (autostart_enabled() && !set_autostart(false)) {
                MessageBoxW(window, tr(L"Windows не отключила запуск Free Magic при входе."),
                            L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            state->restartRequested = true;
            state->restartHidden = IsWindowVisible(window) == FALSE;
            DestroyWindow(window);
            return 0;
        }
        if (id == quit_id) {
            if (!state->bluetooth_busy() &&
                state->confirm_profile_exit(window, L"Сохранить изменения перед выходом из Free Magic?")) DestroyWindow(window);
            return 0;
        }
        if (id == restart_app_id) {
            state->request_restart(window, lparam == 1);
            return 0;
        }
        if (id == restart_driver_id || id == reinstall_device_id) {
            state->start_driver_recovery(window, id == reinstall_device_id);
            return 0;
        }
        if (id == repair_pairing_id) {
            if (state->bluetooth_busy() || state->startingDriverRecovery || state->driverRecovery) return 0;
            state->poll(window);
            const auto address = state->pairedAddress;
            if (!address || !state->filter.canControlBluetooth()) return 0;
            ShowWindow(window, SW_RESTORE);
            SetForegroundWindow(window);
            if (MessageBoxW(window, tr(L"Удалить сопряжение A1843 и создать его заново? Подготовьте мышь или вторую "
                L"клавиатуру. Windows может попросить ввести код на A1843."), tr(L"Повторное сопряжение A1843"),
                MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                state->poll(window);
                if (state->bluetooth_busy() || state->startingDriverRecovery || state->driverRecovery) return 0;
                if (address == state->pairedAddress && state->filter.canControlBluetooth()) {
                    state->bluetoothRepair.start(state->status, address);
                } else {
                    SetWindowTextW(state->status, tr(L"A1843 отключилась. Сопряжение сохранено."));
                }
            }
            return 0;
        }
        if (id == close_driver_id || (id >= first_wake_id && id < first_suspend_id)) {
            const bool close = id == close_driver_id;
            const DWORD value = close ? !state->closeOnSleep : id - first_wake_id;
            if (preferences().write(close ? close_driver_value : wake_recovery_value,
                               REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS) {
                if (close) {
                    state->closeOnSleep = value;
                } else {
                    state->wakeRecovery = static_cast<WakeRecovery>(value);
                }
            } else {
                SetWindowTextW(state->status, tr(L"Не удалось сохранить настройки восстановления."));
            }
            return 0;
        }
        if (id == autostart_id) {
            if (!set_autostart(!autostart_enabled())) {
                MessageBoxW(window, tr(L"Не удалось изменить запуск при входе."), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (id == bluetooth_id) {
            ShellExecuteW(window, L"open", L"ms-settings:bluetooth", nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        if (id == bluetooth_pair_id) {
            if (state->bluetooth_busy()) return 0;
            if (!openBluetoothPairing()) {
                MessageBoxW(window, tr(L"Не удалось открыть мастер сопряжения Windows."), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (id == suspend_keyboard_id) {
            if (state->bluetooth_busy()) return 0;
            if (MessageBoxW(window, tr(L"Перевести A1843 в режим сна? Для пробуждения нажмите клавишу на A1843."),
                            L"Free Magic", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                if (!state->start_bluetooth(BluetoothOperation::suspend)) {
                    state->finish_bluetooth(window, {BluetoothOperation::suspend, ERROR_GEN_FAILURE});
                }
            }
            return 0;
        }
        if (id >= first_suspend_id && id < first_suspend_id + suspend_labels.size()) {
            if (!state->battery_saver_available()) return 0;
            const DWORD options = state->suspendOptions ^ (1U << (id - first_suspend_id));
            if (preferences().write(suspend_value, REG_DWORD, &options, sizeof(options)) == ERROR_SUCCESS) {
                state->suspendOptions = options;
            } else {
                MessageBoxW(window, tr(L"Не удалось сохранить настройки энергосбережения."), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (id == layouts_id) {
            DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_LAYOUTS), window, layouts_dialog, 0);
            return 0;
        }
        if (id == keymap_id || id == profile_keymap_id || id == function_keymap_id) {
            if (const auto profile = state->edited_profile()) {
                const auto bytes = profile->encode();
                if (const auto preview = decode(bytes.bytes); preview &&
                    !showShortcutTable(window, preview->settings, state->draftLaunchPaths)) {
                    SetWindowTextW(state->status, tr(L"Не удалось открыть таблицу сочетаний."));
                }
            }
            return 0;
        }
        if (id == animations_id) {
            BOOL animations = FALSE;
            if (!state->desktopAnimations.restore() || !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) ||
                !SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, reinterpret_cast<void*>(static_cast<UINT_PTR>(!animations)),
                                       SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) {
                MessageBoxW(window, tr(L"Не удалось изменить настройку анимации Windows."), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (id == keyboard_animation_id || id == injected_animation_id) {
            const DWORD previous = state->desktopAnimations.suppressed;
            const DWORD options = previous ^ (id == keyboard_animation_id ? skip_keyboard_animation : skip_injected_animation);
            if (!state->desktopAnimations.set(window, options) ||
                preferences().write(desktop_animations_value, REG_DWORD, &options,
                               sizeof(options)) != ERROR_SUCCESS) {
                state->desktopAnimations.set(window, previous);
                SetWindowTextW(state->status, tr(L"Не удалось изменить настройку анимации рабочих столов."));
            }
            return 0;
        }
        if (id == num_lock_on_start_id) {
            const DWORD enabled = !num_lock_on_start();
            if (preferences().write(num_lock_value, REG_DWORD, &enabled,
                               sizeof(enabled)) != ERROR_SUCCESS) {
                MessageBoxW(window, tr(L"Не удалось сохранить настройку Num Lock."), L"Free Magic", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if ((id == unpair_id || id == factory_reset_id) && state->pairedAddress && !state->bluetooth_busy()) {
            const auto address = state->pairedAddress;
            const bool reset = id == factory_reset_id;
            const auto prompt = reset ? tr(L"Сбросить A1843 к заводским настройкам? Клавиатура забудет Bluetooth-сопряжения "
                                        L"и вернёт исходное имя. Для подключения к Windows потребуется новое сопряжение.") :
                                        tr(L"Удалить сопряжение A1843 по Bluetooth? Для повторного подключения потребуется сопряжение.");
            if (MessageBoxW(window, prompt,
                            L"Free Magic", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                if (!reset) {
                    state->bluetoothRepair.start(state->status, address, false);
                } else if (!state->start_bluetooth(BluetoothOperation::reset, {address, {}})) {
                    state->finish_bluetooth(window, {BluetoothOperation::reset, ERROR_GEN_FAILURE});
                }
            }
            return 0;
        }
        if (id == launch_id) {
            if (state->model && !state->model->hasFilter) return 0;
            auto paths = state->draftLaunchPaths;
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_LAUNCH), window, launch_dialog,
                                reinterpret_cast<LPARAM>(&paths)) == IDOK && paths != state->draftLaunchPaths) {
                state->draftLaunchPaths = std::move(paths);
                state->show_launch_targets();
                if (!IsWindowVisible(window)) {
                    ShowWindow(window, SW_RESTORE);
                    SetForegroundWindow(window);
                }
                state->show_page(window, SettingsPage::functions);
                state->mark_profile_changed(window);
            }
            return 0;
        }
        if (id == device_name_id) {
            const auto address = !state->bluetooth_busy() && state->filter.canControlBluetooth() ? state->pairedAddress : 0;
            NameEdit edit{state->deviceName, {address, {}}, bluetooth_name(address)};
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_NAME), window, name_dialog,
                                reinterpret_cast<LPARAM>(&edit)) != IDOK) {
                return 0;
            }
            const auto bytes = static_cast<DWORD>((edit.name.size() + 1) * sizeof(wchar_t));
            if (preferences().write(name_value, REG_SZ, edit.name.c_str(), bytes) !=
                ERROR_SUCCESS) {
                MessageBoxW(window, tr(L"Не удалось сохранить имя клавиатуры."), L"Free Magic", MB_OK | MB_ICONWARNING);
                return 0;
            }
            state->deviceName = std::move(edit.name);
            state->savedDeviceName = true;
            if (edit.remote.address && !state->start_bluetooth(BluetoothOperation::rename, edit.remote)) {
                state->finish_bluetooth(window, {BluetoothOperation::rename, ERROR_GEN_FAILURE});
            }
            return 0;
        }
        if (id == battery_power_id || (id == refresh_battery_id &&
            !(GetKeyState(VK_MENU) < 0 || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0))) {
            if (state->connectionTransport == Transport::usb) wiredBattery.lastPoll = 0;
            if (state->connectionTransport == Transport::bluetooth) wirelessBattery.lastPoll = 0;
            state->poll(window);
            return 0;
        }
        if (id == battery_id || id == refresh_battery_id) {
            auto prefs = state->batteryPrefs;
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_BATTERY), window, battery_dialog,
                                reinterpret_cast<LPARAM>(&prefs)) == IDOK) {
                if (preferences().write(battery_value, REG_BINARY,
                                   &prefs, sizeof(prefs)) == ERROR_SUCCESS) {
                    state->batteryPrefs = prefs;
                    state->previousAlert = BatteryAlert::none;
                    state->displayedAlert = BatteryAlert::none;
                    state->batteryReminders = {};
                    state->save_battery_reminders();
                } else {
                    MessageBoxW(window, tr(L"Не удалось сохранить оповещения."), L"Free Magic", MB_OK | MB_ICONWARNING);
                }
            }
            return 0;
        }
        if (id == save_id) {
            state->save();
            return 0;
        }
        if (id == discard_profile_id) {
            state->discard_profile();
            SetWindowTextW(state->status, tr(L"Правки профиля отменены."));
            return 0;
        }
        if (id == modifier_menu_id) {
            state->modifier_menu(window, reinterpret_cast<HWND>(lparam));
            return 0;
        }
        if (id >= IDC_MOD_FIRST && id < IDC_MOD_FIRST + modifiableKeyCount && HIWORD(wparam) == BN_CLICKED) {
            state->select_modifier(id - IDC_MOD_FIRST);
            return 0;
        }
        if (id == modifier_assignment_id && HIWORD(wparam) == CBN_SELCHANGE) {
            const auto choice = SendMessageW(state->modifierAssignment, CB_GETCURSEL, 0, 0);
            if (choice >= 0 && static_cast<std::size_t>(choice) < modifier_labels.size()) {
                state->advanced.overrides[state->selectedModifier] = choice == 0 ? inheritPreset : static_cast<BYTE>(choice - 1);
                state->show_modifiers();
                state->mark_profile_changed(window);
            }
            return 0;
        }
        if (id == defaults_id) {
            state->show_profile({});
            state->draftLaunchPaths = {};
            state->show_launch_targets();
            state->mark_profile_changed(window);
            SetWindowTextW(state->status, tr(L"Показаны значения по умолчанию. Нажмите «Сохранить»."));
            return 0;
        }
        if (id == IDCANCEL) {
            SendMessageW(window, WM_CLOSE, 0, 0);
            return 0;
        }
        const bool combo = id == eject_id || id == clear_id;
        const bool is_extended = id >= first_extended_id && id < first_extended_id + extended_labels.size();
        const bool checkbox = id == fn_lock_id || id == keypad_equal_id || id == fn_space_id || id == IDC_SWAP_ISO ||
            id == IDC_FN_ESC_PAUSE || id == IDC_FN_EMOJI || is_extended;
        if ((combo && HIWORD(wparam) == CBN_SELCHANGE) ||
            (checkbox && HIWORD(wparam) == BN_CLICKED)) {
            state->mark_profile_changed(window);
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        KillTimer(window, poll_timer);
        state->updates.close_progress();
        state->desktopAnimations.set(window, 0);
        WTSUnRegisterSessionNotification(window);
        if (state->driverRecovery) {
            CloseHandle(state->driverRecovery);
        }
        if (state->displayNotification) {
            UnregisterPowerSettingNotification(state->displayNotification);
        }
        if (state->powerNotification) {
            UnregisterPowerSettingNotification(state->powerNotification);
        }
        state->filter.close();
        if (state->modeProcess) CloseHandle(state->modeProcess);
        if (state->inTray) {
            Shell_NotifyIconW(NIM_DELETE, &state->icon);
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool self_test() {
    if (!test_profile_writes()) return false;
    static_assert([] {
        BluetoothBatteryReading selected;
        const auto fresh = next_battery_sample(unknownBattery, 0x200 | 82);
        const auto failed = next_battery_sample(fresh, unknownBattery);
        const auto repeated = next_battery_sample(failed, 0x200 | 82);
        if (selected.update(100, unknownBattery) != 100 || selected.update(100, fresh) != (0x200 | 82) ||
            selected.update(100, fresh) != (0x200 | 82) || selected.update(81, std::nullopt) != 81 ||
            selected.update(81, fresh) != 81 ||
            selected.update(81, failed) != 81 || selected.update(81, repeated) != (0x200 | 82)) return false;
        selected = {};
        return selected.update(unknownBattery, unknownBattery) == unknownBattery &&
            selected.update(63, unknownBattery) == 63;
    }());
    static_assert(trim_command_line(L"--driver-check ") == L"--driver-check");
    static_assert(trim_command_line(L" \t--quiet \t") == L"--quiet");
    static_assert(trim_command_line(L" \t").empty());
    static_assert(trim_command_line(L"--layout-audit \"a b.tsv\" ") == L"--layout-audit \"a b.tsv\"");
    static_assert(driver_start(true, false, CODEINTEGRITY_OPTION_TESTSIGN) == DriverStart::conflicting_driver);
    static_assert(driver_start(false, true, CODEINTEGRITY_OPTION_HVCI_KMCI_ENABLED) == DriverStart::secure_boot);
    static_assert(driver_start(false, false, 0) == DriverStart::needs_test_mode);
    static_assert(driver_start(false, false, CODEINTEGRITY_OPTION_TESTSIGN | CODEINTEGRITY_OPTION_HVCI_KMCI_ENABLED) ==
        DriverStart::ready);
    auto manualOnly = decode_update_options(L"", L"https://example.com/updates");
    manualOnly.schedule = 0;
    UpdateRequest outstanding{update_feed(manualOnly), {}, false};
    manualOnly.channel = UpdateChannel::beta;
    const auto selected = update_feed(manualOnly);
    outstanding.queue(selected, true);
    if (outstanding.showResult || !outstanding.takePending(selected) || outstanding.takePending(selected)) return false;
    outstanding.queue(selected, true);
    outstanding.queue(outstanding.feed, true);
    if (!outstanding.showResult || outstanding.takePending(selected)) return false;
    static_assert([] {
        std::array<int, modifiableKeyCount> modifiers{};
        std::array<int, profileFunctionCount> functions{};
        int eject = 0;
        int clear = 0;
        bool fits = true;
        visit_profile_keys([&](const ProfileKey& key, ProfileKeyPosition position) {
            const auto [x, y, w, h] = position;
            const auto plate = profileKeyboardPlate;
            fits &= x >= plate.x && y >= plate.y && x + w <= plate.x + plate.width && y + h <= plate.y + plate.height;
            if (key.kind == ProfileKeyKind::modifier) ++modifiers[key.index];
            if (key.kind == ProfileKeyKind::function) ++functions[key.index];
            if (key.kind == ProfileKeyKind::eject) ++eject;
            if (key.kind == ProfileKeyKind::clear) ++clear;
        });
        const auto once = [](int count) { return count == 1; };
        return fits && std::ranges::all_of(modifiers, once) && std::ranges::all_of(functions, once) && eject == 1 && clear == 1;
    }());
    static_assert(settings_layout_dpi(144, 1920, 1080) == 144 &&
        settings_layout_dpi(144, 1280, 720) <= 96 && settings_layout_dpi(96, 1920, 1080) == 96);
    static_assert(*keypad_hint(Transport::usb, ClearMode::num_lock, false, false) &&
        !*keypad_hint(Transport::bluetooth, ClearMode::num_lock, true, false) &&
        !*keypad_hint(Transport::usb, ClearMode::disabled, false, false) &&
        *keypad_hint(Transport::bluetooth, ClearMode::disabled, true, true) &&
        !*keypad_hint(Transport::unknown, ClearMode::num_lock, false, true));
    if (!is_russian_magic_layout(L"a0000419", L"KBDMKLRUWINDOWS.DLL") ||
        is_russian_magic_layout(L"00000419", L"KbdRu.dll") ||
        is_russian_magic_layout(L"a0000409", L"KbdMklRuWindows.dll")) {
        return false;
    }
    static_assert(!auto_suspend_enabled(suspend_triggers, suspend_display) &&
        auto_suspend_enabled(suspend_enabled | suspend_system, suspend_system) &&
        !auto_suspend_enabled(suspend_enabled | suspend_system, suspend_display));
    static_assert([] {
        DWORD previous = MAXDWORD;
        return !changed_to(previous, PowerMonitorOff, PowerMonitorOff) &&
            !changed_to(previous, PowerMonitorOn, PowerMonitorOff) &&
            changed_to(previous, PowerMonitorOff, PowerMonitorOff) &&
            !changed_to(previous, PowerMonitorOff, PowerMonitorOff);
    }());
    static_assert(valid_launch_target(L"") && valid_launch_target(L"C:\\Programs\\Example.lnk") &&
        valid_launch_target(L"app:Microsoft.WindowsCalculator_8wekyb3d8bbwe!App") &&
        valid_launch_target(L"app:Microsoft.Windows.Explorer") && !valid_launch_target(L"app:..") &&
        valid_launch_target(L"app:{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\\win32calc.exe") &&
        !valid_launch_target(L"app:{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\\..\\file.exe") &&
        !valid_launch_target(L"app:package!app/other"));
    constexpr BatteryPreferences battery;
    static_assert(battery.valid() && battery.classify(5, false, false) == BatteryAlert::critical &&
        battery.classify(10, false, false) == BatteryAlert::low &&
        battery.classify(10, true, false) == BatteryAlert::none &&
        battery.classify(100, false, true) == BatteryAlert::recharged &&
        battery.classify(255, false, false) == BatteryAlert::none);
    static_assert(battery_dialog_due(true, 1, 0) && !battery_dialog_due(false, 1, 0) &&
        !battery_dialog_due(true, 20, 30) && battery_dialog_due(false, 30, 30));
    Profile profile;
    profile.settings.fn_lock = true;
    profile.settings.eject = EjectMode::print_screen;
    profile.settings.clear = ClearMode::backspace;
    profile.settings.fix_keypad_equal = false;
    profile.settings.fn_space_sleeps = false;
    profile.preset = ModifierPreset::windows;
    profile.fnInsert = true;
    profile.overrides[0] = static_cast<unsigned char>(Modifier::shift);
    profile.settings.fn_emoji = true;
    profile.extendedActions = allExtendedActions & ~(1U << 3);
    const auto bytes = profile.encode();
    const auto decoded = decode(bytes.bytes);
    if (!decoded || decoded->encode() != bytes) {
        return false;
    }
    Mapper mapper;
    if (mapper.press(Key::left_control, decoded->settings) != Action::keyboard(Key::left_shift) ||
        mapper.press(Key::left_alt, decoded->settings) != Action::keyboard(Key::left_windows) ||
        mapper.press(Key::fn, decoded->settings) != Action::keyboard(Key::insert) ||
        mapper.press(Key::eject, decoded->settings) != Action::keyboard(Key::print_screen) ||
        mapper.press(Key::f16, decoded->settings) != Action::keyboard(Key::f16) ||
        mapper.press(Key::f17, decoded->settings) != Action::application(AppCommand::calculator)) {
        return false;
    }
    auto first = bytes;
    first.bytes[0] = 1;
    first.bytes[2] = static_cast<BYTE>(EjectMode::fn);
    const auto first_profile = decode(std::span(first.bytes).first(firstProfileSize));
    if (!first_profile || first_profile->fnInsert || first_profile->settings.eject != EjectMode::fn ||
        first_profile->extendedActions != allExtendedActions) {
        return false;
    }
    auto second = bytes;
    second.bytes[0] = 2;
    const auto second_profile = decode(std::span(second.bytes).first(firstProfileSize + 1));
    if (!second_profile || !second_profile->fnInsert || second_profile->extendedActions != allExtendedActions) {
        return false;
    }
    auto third = bytes;
    third.bytes[0] = 3;
    const auto third_profile = decode(std::span(third.bytes).first(firstProfileSize + 2));
    if (!third_profile || third_profile->overrides[0] != inheritPreset || third_profile->settings.fn_emoji ||
        third_profile->extendedActions != profile.extendedActions) {
        return false;
    }
    for (std::size_t index = 0; index < sizeof(bytes.bytes); ++index) {
        auto invalid = bytes;
        invalid.bytes[index] = 0xfe;
        if (decode(invalid.bytes)) {
            return false;
        }
    }
    Profile modifiers;
    modifiers.fnInsert = true;
    modifiers.overrides[2] = static_cast<unsigned char>(Modifier::disabled);
    modifiers.overrides[8] = static_cast<unsigned char>(Modifier::control);
    modifiers.select_preset(ModifierPreset::windows);
    if (modifiers.settings.modifier_for(Key::left_alt) != Modifier::windows ||
        modifiers.settings.modifier_for(Key::right_windows) != Modifier::alt ||
        modifiers.settings.modifier_for(Key::caps_lock) != Modifier::control) {
        return false;
    }
    modifiers.swap_modifier_roles(Modifier::control, Modifier::windows);
    modifiers.swap_modifier_roles(Modifier::alt, Modifier::windows);
    const auto modifierBytes = modifiers.encode();
    const auto swapped = decode(modifierBytes.bytes);
    Mapper swappedMapper;
    if (!swapped || swappedMapper.press(Key::right_alt, swapped->settings) != Action::keyboard(Key::right_control) ||
        swappedMapper.press(Key::right_windows, swapped->settings) != Action::keyboard(Key::right_windows) ||
        swappedMapper.press(Key::caps_lock, swapped->settings) != Action::keyboard(Key::left_alt) ||
        swappedMapper.press(Key::fn, swapped->settings) != Action::keyboard(Key::insert)) {
        return false;
    }
    return testKeyboardDeviceTargets() && testSettingsStore() && testUpdateCheck() && testSettingsText();
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command_line, int show) {
    const auto arguments = trim_command_line(command_line);
    constexpr std::wstring_view audit = L"--layout-audit ";
    if (arguments.starts_with(audit)) {
        int count = 0;
        const auto parsed = CommandLineToArgvW(GetCommandLineW(), &count);
        const bool passed = parsed && count == 3 && audit_localization(instance, parsed[2]);
        if (parsed) LocalFree(parsed);
        return passed ? 0 : 1;
    }
    if (arguments == L"--restart-a1843" || arguments == L"--reinstall-a1843") {
        return static_cast<int>(recoverA1843(arguments == L"--reinstall-a1843"));
    }
    if (arguments == L"--self-test") {
        return self_test() ? 0 : 1;
    }
    if (arguments == L"--driver-check") {
        FilterClient filter;
        filter.refresh();
        return filter.poll(Profile{}).empty() ? 1 : 0;
    }
    const bool afterUpdate = arguments == afterUpdateArgument;
    const HANDLE instanceLock = CreateMutexW(nullptr, FALSE, L"Local\\FreeMagicA1843Settings");
    if (instanceLock && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(instanceLock);
        if (!afterUpdate) {
            if (const HWND existing = FindWindowW(window_class, nullptr)) {
                PostMessageW(existing, WM_COMMAND, open_id, 0);
                if (arguments == L"--continue-mode" && !driver_mode_value(L"Pending").empty()) {
                    PostMessageW(existing, WM_COMMAND, continue_mode_id, 0);
                }
            }
        }
        return 0;
    }
    QueueUserWorkItem([](void* retry) -> DWORD {
        try {
            UpdateInstaller::cleanupAbandoned();
            if (retry) {
                // The installer can still hold its downloaded executable while it exits.
                Sleep(2000);
                UpdateInstaller::cleanupAbandoned();
            }
        } catch (...) {}
        return 0;
    }, reinterpret_cast<void*>(static_cast<UINT_PTR>(afterUpdate)), afterUpdate ? WT_EXECUTELONGFUNCTION : WT_EXECUTEDEFAULT);
    DWORD savedLanguage = 0;
    DWORD languageSize = sizeof(savedLanguage);
    setSettingsLanguage(languageFromWindows());
    if (preferences().read(language_value, RRF_RT_REG_DWORD, &savedLanguage, &languageSize) == ERROR_SUCCESS) {
        setSettingsLanguage(languageFromPreference(savedLanguage));
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WindowState state;
    const UINT systemDpi = GetDpiForSystem();
    RECT work_area{};
    const bool have_work_area = SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0) != FALSE;
    state.appearance.dpi = have_work_area ?
        static_cast<UINT>(settings_layout_dpi(static_cast<int>(systemDpi), work_area.right - work_area.left,
            work_area.bottom - work_area.top)) : systemDpi;
    WNDCLASSW window_type{};
    window_type.lpfnWndProc = window_proc;
    window_type.hInstance = instance;
    window_type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_FREE_MAGIC));
    if (!window_type.hIcon) window_type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    window_type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    window_type.lpszClassName = window_class;
    if (!RegisterClassW(&window_type)) {
        if (instanceLock) CloseHandle(instanceLock);
        return 1;
    }
    RECT bounds{0, 0, state.scale(SettingsAppearance::width), state.scale(SettingsAppearance::height)};
    if (!AdjustWindowRectExForDpi(&bounds, settings_window_style, FALSE, 0, systemDpi)) {
        if (instanceLock) CloseHandle(instanceLock);
        return 1;
    }
    const auto com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const auto width = bounds.right - bounds.left;
    const auto height = bounds.bottom - bounds.top;
    const int x = have_work_area ? work_area.left + std::max(0L, (work_area.right - work_area.left - width) / 2) : CW_USEDEFAULT;
    const int y = have_work_area ? work_area.top + std::max(0L, (work_area.bottom - work_area.top - height) / 2) : CW_USEDEFAULT;
    const bool launchHidden = arguments == L"--tray" || (arguments != L"--open" && arguments != L"--continue-mode" &&
        boolean_preference(start_minimized_value, arguments == L"--startup"));
    HWND splash = nullptr;
    if (!launchHidden && have_work_area && boolean_preference(splash_value, false)) {
        const auto splashWidth = state.scale(340);
        const auto splashHeight = state.scale(100);
        splash = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", tr(L"Запуск Free Magic…"),
            WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
            (work_area.left + work_area.right - splashWidth) / 2, (work_area.top + work_area.bottom - splashHeight) / 2,
            splashWidth, splashHeight, nullptr, nullptr, instance, nullptr);
        if (splash) {
            SendMessageW(splash, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
            ShowWindow(splash, SW_SHOWNOACTIVATE);
            UpdateWindow(splash);
        }
    }
    const auto window = CreateWindowExW(0, window_class, L"Free Magic", settings_window_style, x, y, width, height,
                                        nullptr, nullptr, instance, &state);
    if (splash) DestroyWindow(splash);
    int result = 1;
    if (window) {
        if (!launchHidden || !state.inTray) {
            ShowWindow(window, show);
        }
        if (arguments == L"--continue-mode" && !driver_mode_value(L"Pending").empty()) {
            PostMessageW(window, WM_COMMAND, continue_mode_id, 0);
        }
        MSG message{};
        BOOL read;
        while ((read = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            if (!(IsWindowVisible(state.updates.progressWindow) && IsDialogMessageW(state.updates.progressWindow, &message)) &&
                !IsDialogMessageW(window, &message)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        result = read == 0 ? static_cast<int>(message.wParam) : 1;
    }
    if (instanceLock) {
        CloseHandle(instanceLock);
    }
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    if (state.restartRequested) {
        const auto path = executable_path();
        if (path.empty() || reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(),
                state.restartHidden ? L"--tray" : L"--open", nullptr, SW_SHOWNORMAL)) <= 32) {
            MessageBoxW(nullptr, tr(L"Не удалось перезапустить Free Magic."), L"Free Magic", MB_OK | MB_ICONWARNING);
            return 1;
        }
    }
    return result;
}
