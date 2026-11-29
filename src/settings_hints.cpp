#include "settings_hints.h"

#include "settings_text.h"

#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <memory>

namespace free_magic {
namespace {

constexpr unsigned hoverDelay = 480;

struct HoverTip {
    HWND tooltip = nullptr;
    TOOLINFOW tool{sizeof(TOOLINFOW)};
    const wchar_t* text = nullptr;
    RECT area{};

    HoverTip(HWND owner, HWND tracker) : tooltip(createSettingsTips(owner)) {
        tool.hwnd = tracker;
        tool.uId = 1;
        tool.uFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
        tool.lpszText = const_cast<wchar_t*>(L"");
        if (tooltip) SendMessageW(tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    }

    ~HoverTip() {
        hide();
        if (tooltip) DestroyWindow(tooltip);
    }

    UINT_PTR timer() const { return reinterpret_cast<UINT_PTR>(this); }

    void hide() {
        KillTimer(tool.hwnd, timer());
        if (text && tooltip) SendMessageW(tooltip, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool));
        text = nullptr;
    }

    void arm(const wchar_t* detail, const RECT& bounds) {
        if (detail == text && EqualRect(&area, &bounds)) return;
        hide();
        if (!tooltip || !detail) return;
        text = detail;
        area = bounds;
        SetTimer(tool.hwnd, timer(), hoverDelay, nullptr);
    }

    void show() {
        KillTimer(tool.hwnd, timer());
        POINT cursor{};
        if (!text || !GetCursorPos(&cursor) || !PtInRect(&area, cursor)) {
            hide();
            return;
        }
        tool.lpszText = const_cast<wchar_t*>(text);
        SendMessageW(tooltip, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&tool));
        const int gap = MulDiv(15, GetDpiForWindow(tool.hwnd), 96);
        int x = cursor.x + gap;
        int y = cursor.y + gap;
        MONITORINFO monitor{sizeof(monitor)};
        if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor)) {
            const auto size = SendMessageW(tooltip, TTM_GETBUBBLESIZE, 0, reinterpret_cast<LPARAM>(&tool));
            if (x + LOWORD(size) > monitor.rcWork.right)
                x = std::max(monitor.rcWork.left, cursor.x - gap - LOWORD(size));
            if (y + HIWORD(size) > monitor.rcWork.bottom)
                y = std::max(monitor.rcWork.top, cursor.y - gap - HIWORD(size));
        }
        SendMessageW(tooltip, TTM_TRACKPOSITION, 0, MAKELPARAM(x, y));
        SendMessageW(tooltip, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&tool));
    }
};

struct ChoiceTips {
    HoverTip tip;
    std::span<const SettingsHint> choices;
};

struct DisabledTips {
    HoverTip tip;
    SettingsHint (*hintFor)(UINT_PTR);
};

LRESULT CALLBACK disabled_tip_proc(HWND owner, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    auto* state = reinterpret_cast<DisabledTips*>(data);
    auto& tip = state->tip;
    if (message == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, owner, 0};
        TrackMouseEvent(&track);
        const POINT point{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        const auto child = ChildWindowFromPointEx(owner, point, CWP_SKIPINVISIBLE | CWP_SKIPTRANSPARENT);
        RECT area{};
        if (child && child != owner && !IsWindowEnabled(child) && GetWindowRect(child, &area)) {
            tip.arm(state->hintFor(GetDlgCtrlID(child)).text(), area);
        } else {
            tip.hide();
        }
    } else if (message == WM_TIMER && wp == tip.timer()) {
        tip.show();
        return 0;
    } else if (message == WM_MOUSELEAVE || message == WM_CANCELMODE || message == WM_COMMAND ||
        message == WM_DPICHANGED || (message == WM_SHOWWINDOW && !wp)) {
        tip.hide();
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(owner, disabled_tip_proc, id);
        delete state;
    }
    return DefSubclassProc(owner, message, wp, lp);
}

LRESULT CALLBACK choice_tip_proc(HWND list, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    auto* state = reinterpret_cast<ChoiceTips*>(data);
    auto& tip = state->tip;
    if (message == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, list, 0};
        TrackMouseEvent(&track);
        RECT area{};
        const auto hit = SendMessageW(list, LB_ITEMFROMPOINT, 0, lp);
        const auto index = LOWORD(hit);
        if (!HIWORD(hit) && index < state->choices.size() &&
            SendMessageW(list, LB_GETITEMRECT, index, reinterpret_cast<LPARAM>(&area)) != LB_ERR) {
            MapWindowPoints(list, nullptr, reinterpret_cast<POINT*>(&area), 2);
            tip.arm(state->choices[index].text(), area);
        } else {
            tip.hide();
        }
    } else if (message == WM_TIMER && wp == tip.timer()) {
        tip.show();
        return 0;
    } else if (message == WM_MOUSELEAVE || message == WM_LBUTTONDOWN || message == WM_KEYDOWN ||
        message == WM_VSCROLL || message == WM_MOUSEWHEEL || (message == WM_SHOWWINDOW && !wp)) {
        tip.hide();
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(list, choice_tip_proc, id);
        delete state;
    }
    return DefSubclassProc(list, message, wp, lp);
}

LRESULT CALLBACK menu_tip_proc(HWND window, UINT message, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
{
    auto& tip = *reinterpret_cast<HoverTip*>(data);
    if (message == WM_MENUSELECT) {
        const auto menu = reinterpret_cast<HMENU>(lp);
        MENUITEMINFOW item{sizeof(item), MIIM_DATA};
        RECT area{};
        POINT cursor{};
        if (menu && !(HIWORD(wp) & MF_SEPARATOR) && GetCursorPos(&cursor)) {
            const auto index = MenuItemFromPoint(nullptr, menu, cursor);
            if (index >= 0 && GetMenuItemRect(nullptr, menu, static_cast<UINT>(index), &area) &&
                GetMenuItemInfoW(menu, static_cast<UINT>(index), TRUE, &item)) {
                tip.arm(reinterpret_cast<const wchar_t*>(item.dwItemData), area);
            } else {
                tip.hide();
            }
        } else {
            tip.hide();
        }
    } else if (message == WM_TIMER && wp == tip.timer()) {
        tip.show();
        return 0;
    } else if (message == WM_EXITMENULOOP || message == WM_CANCELMODE) {
        tip.hide();
    }
    return DefSubclassProc(window, message, wp, lp);
}

} // namespace

const wchar_t* SettingsHint::text() const
{
    return settingsLanguage() == SettingsLanguage::russian ? russian : english;
}

HWND createSettingsTips(HWND owner)
{
    static const bool registered = [] {
        const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_WIN95_CLASSES};
        return InitCommonControlsEx(&controls) != FALSE;
    }();
    if (!registered) return nullptr;
    const auto tips = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, nullptr,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (tips) {
        SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, MulDiv(360, GetDpiForWindow(owner), 96));
        SendMessageW(tips, TTM_SETDELAYTIME, TTDT_INITIAL, hoverDelay);
        SendMessageW(tips, TTM_SETDELAYTIME, TTDT_AUTOPOP, 12000);
    }
    return tips;
}

bool addSettingsTip(HWND tips, HWND control, SettingsHint hint)
{
    if (!tips || !control || !hint.text()) return false;
    TOOLINFOW tool{sizeof(tool), TTF_IDISHWND | TTF_SUBCLASS, GetParent(control), reinterpret_cast<UINT_PTR>(control)};
    tool.lpszText = const_cast<wchar_t*>(hint.text());
    return SendMessageW(tips, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool)) != FALSE;
}

void addDisabledSettingsTips(HWND owner, SettingsHint (*hintFor)(UINT_PTR))
{
    auto state = std::unique_ptr<DisabledTips>(new (std::nothrow) DisabledTips{{owner, owner}, hintFor});
    if (state && SetWindowSubclass(owner, disabled_tip_proc, 1, reinterpret_cast<DWORD_PTR>(state.get()))) {
        state.release();
    }
}

void addSettingsChoiceTips(HWND combo, std::span<const SettingsHint> choices)
{
    COMBOBOXINFO info{sizeof(info)};
    if (!combo || !GetComboBoxInfo(combo, &info) || !info.hwndList) return;
    auto state = std::unique_ptr<ChoiceTips>(new (std::nothrow) ChoiceTips{{GetParent(combo), info.hwndList}, choices});
    if (!state) return;
    if (SetWindowSubclass(info.hwndList, choice_tip_proc, 1, reinterpret_cast<DWORD_PTR>(state.get()))) {
        state.release();
    }
}

BOOL appendSettingsMenuItem(HMENU menu, UINT flags, UINT_PTR id, const wchar_t* label, SettingsHint hint)
{
    if (!AppendMenuW(menu, flags, id, label)) return FALSE;
    if (const auto text = hint.text()) {
        MENUITEMINFOW item{sizeof(item), MIIM_DATA};
        item.dwItemData = reinterpret_cast<ULONG_PTR>(text);
        SetMenuItemInfoW(menu, GetMenuItemCount(menu) - 1, TRUE, &item);
    }
    return TRUE;
}

UINT trackSettingsMenu(HMENU menu, UINT flags, int x, int y, HWND owner)
{
    HoverTip tip(owner, owner);
    SetWindowSubclass(owner, menu_tip_proc, tip.timer(), reinterpret_cast<DWORD_PTR>(&tip));
    const auto result = TrackPopupMenu(menu, flags, x, y, 0, owner, nullptr);
    RemoveWindowSubclass(owner, menu_tip_proc, tip.timer());
    return static_cast<UINT>(result);
}

} // namespace free_magic
