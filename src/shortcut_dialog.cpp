#include <windows.h>
#include <commctrl.h>

#include "profile.h"
#include "resource.h"
#include "settings_text.h"

#include <array>
#include <optional>
#include <string>

namespace free_magic {
namespace {

struct PhysicalKey { Key key; const wchar_t* label; };
constexpr PhysicalKey physicalKeys[] = {
    {Key::left_control, L"Левый Control"}, {Key::left_shift, L"Левый Shift"},
    {Key::left_alt, L"Левый Option"}, {Key::left_windows, L"Левый Command"},
    {Key::right_control, L"Правый Control"}, {Key::right_shift, L"Правый Shift"},
    {Key::right_alt, L"Правый Option"}, {Key::right_windows, L"Правый Command"},
    {Key::caps_lock, L"Caps Lock"}, {Key::fn, L"Fn"}, {Key::eject, L"Eject"},
    {Key::clear, L"Clear"}, {Key::keypad_equal, L"= на цифровом блоке"},
    {Key::escape, L"Esc"}, {Key::backspace, L"Delete (←)"}, {Key::enter, L"Return"},
    {Key::left, L"←"}, {Key::right, L"→"}, {Key::up, L"↑"}, {Key::down, L"↓"},
    {Key::space, L"Пробел"}, {Key::e, L"E"}, {Key::p, L"P"},
};

std::wstring action_name(Action action)
{
    if (action.kind == ActionKind::keyboard) {
        const auto key = static_cast<Key>(action.code);
        if (key >= Key::f1 && key <= Key::f12) return L"F" + std::to_wstring(action.code - static_cast<unsigned>(Key::f1) + 1);
        if (key >= Key::f13 && key <= Key::f19) return L"F" + std::to_wstring(action.code - static_cast<unsigned>(Key::f13) + 13);
        switch (key) {
        case Key::left_control: return tr(L"Левый Ctrl");
        case Key::right_control: return tr(L"Правый Ctrl");
        case Key::left_alt: return tr(L"Левый Alt");
        case Key::right_alt: return tr(L"Правый Alt (AltGr)");
        case Key::left_windows: return tr(L"Левая Windows");
        case Key::right_windows: return tr(L"Правая Windows");
        case Key::backspace: return L"Backspace";
        case Key::forward_delete: return L"Delete";
        case Key::enter: return L"Enter";
        case Key::print_screen: return L"Print Screen";
        case Key::scroll_lock: return L"Scroll Lock";
        case Key::pause: return L"Pause";
        case Key::home: return L"Home";
        case Key::end: return L"End";
        case Key::page_up: return L"Page Up";
        case Key::page_down: return L"Page Down";
        case Key::insert: return L"Insert";
        case Key::num_lock: return L"Num Lock";
        case Key::menu: return tr(L"Контекстное меню");
        case Key::equal: return L"=";
        default: break;
        }
        for (const auto& item : physicalKeys) {
            if (item.key == key) return tr(item.label);
        }
    }
    if (action.kind == ActionKind::application) {
        constexpr const wchar_t* names[]{L"Представление задач", L"Переключение приложений", L"Блокировка Windows",
            L"Copilot", L"Проводник", L"Калькулятор", L"Блокнот", L"Диспетчер задач", L"Переключить Fn Lock", L"Эмодзи"};
        if (action.code < ARRAYSIZE(names)) return tr(names[action.code]);
    }
    if (action.kind == ActionKind::consumer) {
        switch (action.code) {
        case 0x6f: return tr(L"Увеличить яркость");
        case 0x70: return tr(L"Уменьшить яркость");
        case 0xb3: return tr(L"Перемотка вперёд");
        case 0xb4: return tr(L"Перемотка назад");
        case 0xb5: return tr(L"Следующая дорожка");
        case 0xb6: return tr(L"Предыдущая дорожка");
        case 0xb7: return tr(L"Остановить воспроизведение");
        case 0xcd: return tr(L"Воспроизведение / пауза");
        case 0xe2: return tr(L"Выключить звук");
        case 0xe9: return tr(L"Увеличить громкость");
        case 0xea: return tr(L"Уменьшить громкость");
        }
    }
    return action.kind == ActionKind::system ? tr(L"Сон компьютера") : tr(L"Отключена");
}

bool is_fn_key(Key key, const Settings& settings)
{
    return settings.modifier_for(key) == Modifier::fn || (key == Key::eject && settings.eject == EjectMode::fn);
}

std::wstring key_action(Key key, const Settings& settings, const std::array<std::wstring, 4>& apps,
                        std::optional<Key> fn, std::optional<Key> firstModifier, std::optional<Key> secondModifier)
{
    if (is_fn_key(key, settings)) {
        return key == Key::fn && settings.fn_emoji && !fn ? tr(L"Fn (отпустить для эмодзи)") : L"Fn";
    }
    Mapper mapper;
    if (fn) mapper.press(*fn, settings);
    if (firstModifier) mapper.press(*firstModifier, settings);
    if (secondModifier) mapper.press(*secondModifier, settings);
    const auto action = mapper.press(key, settings);
    if (key >= Key::f16 && key <= Key::f19 && action.kind == ActionKind::application) {
        const auto& app = apps[static_cast<unsigned>(key) - static_cast<unsigned>(Key::f16)];
        if (!app.empty()) {
            const auto slash = app.find_last_of(L"\\/");
            return slash == std::wstring::npos ? app : app.substr(slash + 1);
        }
    }
    return action_name(action);
}

struct Preview { const Settings& settings; const std::array<std::wstring, 4>& apps; };
constexpr UINT resize_columns_message = WM_APP + 1;

int shortcut_column_width(HWND list)
{
    RECT bounds{};
    GetClientRect(list, &bounds);
    return (bounds.right - GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(list))) / 3;
}

INT_PTR CALLBACK dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DPICHANGED) {
        PostMessageW(dialog, resize_columns_message, 0, 0);
        return FALSE;
    }
    if (message == resize_columns_message) {
        const auto list = GetDlgItem(dialog, IDC_KEYMAP_LIST);
        for (int column = 0; column < 3; ++column) ListView_SetColumnWidth(list, column, shortcut_column_width(list));
        return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wparam) == IDCANCEL) {
        EndDialog(dialog, 0);
        return TRUE;
    }
    if (message != WM_INITDIALOG) return FALSE;
    translateSettingsDialog(dialog);
    const auto& [settings, apps] = *reinterpret_cast<const Preview*>(lparam);
    const auto list = GetDlgItem(dialog, IDC_KEYMAP_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);
    const int width = shortcut_column_width(list);
    const wchar_t* headers[]{tr(L"Клавиша A1843"), tr(L"Без Fn"), tr(L"С Fn")};
    for (int i = 0; i < 3; ++i) {
        LVCOLUMNW column{LVCF_WIDTH | LVCF_TEXT};
        column.cx = width;
        column.pszText = const_cast<wchar_t*>(headers[i]);
        ListView_InsertColumn(list, i, &column);
    }
    std::wstring fnKeys;
    std::optional<Key> fn, leftShift, rightShift, leftAlt, leftWindows;
    for (const auto& item : physicalKeys) {
        if (is_fn_key(item.key, settings)) {
            fn = item.key;
            if (!fnKeys.empty()) fnKeys += L", ";
            fnKeys += tr(item.label);
        }
        Mapper mapper;
        const auto action = mapper.press(item.key, settings);
        if (action == Action::keyboard(Key::left_shift)) leftShift = item.key;
        if (action == Action::keyboard(Key::right_shift)) rightShift = item.key;
        if (action == Action::keyboard(Key::left_alt)) leftAlt = item.key;
        if (action == Action::keyboard(Key::left_windows)) leftWindows = item.key;
    }
    const auto caption = fn ? tr(L"Роль Fn назначена на ") + fnKeys : tr(L"Роль Fn сейчас не назначена.");
    SetDlgItemTextW(dialog, IDC_KEYMAP_FN, caption.c_str());
    const auto append = [&](std::wstring label, Key key, std::optional<Key> firstModifier = {},
                            std::optional<Key> secondModifier = {}) {
        LVITEMW item{LVIF_TEXT};
        item.iItem = ListView_GetItemCount(list);
        item.pszText = label.data();
        const auto row = ListView_InsertItem(list, &item);
        auto regular = key_action(key, settings, apps, {}, firstModifier, secondModifier);
        auto withFn = fn ? key_action(key, settings, apps, fn, firstModifier, secondModifier) : L"—";
        ListView_SetItemText(list, row, 1, regular.data());
        ListView_SetItemText(list, row, 2, withFn.data());
    };
    for (unsigned index = 1; index <= 19; ++index) {
        const auto key = index <= 12 ? static_cast<unsigned>(Key::f1) + index - 1 :
                                       static_cast<unsigned>(Key::f13) + index - 13;
        append(L"F" + std::to_wstring(index), static_cast<Key>(key));
    }
    for (const auto& item : physicalKeys) append(tr(item.label), item.key);
    if (const auto shift = leftShift ? leftShift : rightShift) {
        append(L"Shift + F7", Key::f7, shift);
        append(L"Shift + F8", Key::f8, shift);
        append(L"Shift + F9", Key::f9, shift);
    }
    if (leftShift) {
        append(tr(L"Левый Shift + F11"), Key::f11, leftShift);
        append(tr(L"Левый Shift + F12"), Key::f12, leftShift);
    }
    if (leftAlt && leftWindows) {
        append(tr(L"Левые Alt + Win + F11"), Key::f11, leftAlt, leftWindows);
    }
    return TRUE;
}

} // namespace

bool showShortcutTable(HWND parent, const Settings& settings, const std::array<std::wstring, 4>& apps)
{
    const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    Preview preview{settings, apps};
    return InitCommonControlsEx(&controls) && DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_KEYMAP),
        parent, dialog_proc, reinterpret_cast<LPARAM>(&preview)) != -1;
}

} // namespace free_magic
