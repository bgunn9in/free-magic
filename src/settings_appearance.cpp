#include "settings_appearance.h"
#include "profile_keyboard_layout.h"

#include <dwmapi.h>
#include <array>
#include <initializer_list>

#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace free_magic {
namespace {

struct Palette {
    COLORREF background;
    COLORREF surface;
    COLORREF ink;
    COLORREF muted;
    COLORREF border;
    COLORREF selection;
    COLORREF keyBackground;
    COLORREF keyEdge;
    COLORREF link;
    COLORREF focus;
    COLORREF controlEdge;
};

constexpr Palette lightPalette{RGB(233, 241, 245), RGB(252, 254, 255), RGB(19, 40, 50),
    RGB(71, 94, 105), RGB(192, 212, 222), RGB(213, 239, 231), RGB(240, 246, 249),
    RGB(70, 120, 112), RGB(0, 94, 80), RGB(22, 93, 146), RGB(112, 132, 144)};
// WINTERMUTE's Zebar palette. Use the raised panel for keys and the mint accent for active controls.
constexpr Palette darkPalette{RGB(7, 13, 19), RGB(14, 25, 34), RGB(230, 241, 245),
    RGB(165, 186, 197), RGB(45, 70, 83), RGB(20, 49, 49), RGB(20, 38, 49),
    RGB(49, 105, 91), RGB(102, 219, 178), RGB(103, 183, 255), RGB(45, 70, 83)};
constexpr auto white = RGB(255, 255, 255);
constexpr auto accent = RGB(0, 105, 95);
constexpr auto activeDark = RGB(102, 219, 178);
constexpr auto accentPressed = RGB(0, 86, 78);

void rounded(HDC dc, const RECT& rect, COLORREF fill, COLORREF outline, int diameter)
{
    const auto oldPen = SelectObject(dc, GetStockObject(DC_PEN));
    const auto oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCPenColor(dc, outline);
    SetDCBrushColor(dc, fill);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, diameter, diameter);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
}

HFONT make_font(int pixels, int weight)
{
    return CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

} // namespace

SettingsAppearance::~SettingsAppearance()
{
    for (const auto font : {body, title, heading, keyLegend, keyRole}) {
        if (font) DeleteObject(font);
    }
    for (const auto brush : {canvas, card}) {
        if (brush) DeleteObject(brush);
    }
}

int SettingsAppearance::scale(int pixels) const
{
    return MulDiv(pixels, static_cast<int>(dpi), 96);
}

bool SettingsAppearance::set_dpi(HWND window, UINT layoutDpi)
{
    if (body && dpi == layoutDpi) return true;
    const auto px = [layoutDpi](int value) { return MulDiv(value, static_cast<int>(layoutDpi), 96); };
    const std::array fonts{make_font(px(15), FW_NORMAL), make_font(px(30), FW_SEMIBOLD),
        make_font(px(19), FW_SEMIBOLD), make_font(px(13), FW_NORMAL), make_font(px(15), FW_SEMIBOLD)};
    for (const auto font : fonts) {
        if (font) continue;
        for (const auto created : fonts) if (created) DeleteObject(created);
        return false;
    }
    const std::array slots{&body, &title, &heading, &keyLegend, &keyRole};
    if (body) {
        for (auto child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
            const auto previous = reinterpret_cast<HFONT>(SendMessageW(child, WM_GETFONT, 0, 0));
            for (std::size_t i = 0; i < slots.size(); ++i) {
                if (previous == *slots[i]) {
                    SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(fonts[i]), FALSE);
                    break;
                }
            }
        }
    }
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (*slots[i]) DeleteObject(*slots[i]);
        *slots[i] = fonts[i];
    }
    dpi = layoutDpi;
    return true;
}

void SettingsAppearance::apply_theme(HWND window, SettingsTheme theme)
{
    HIGHCONTRASTW settings{sizeof(settings)};
    highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(settings), &settings, 0) &&
        (settings.dwFlags & HCF_HIGHCONTRASTON);
    DWORD light = 1;
    DWORD size = sizeof(light);
    if (theme == SettingsTheme::system) {
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    }
    darkTheme = theme == SettingsTheme::dark || (theme == SettingsTheme::system && !light);
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    for (auto* brush : {&canvas, &card}) {
        if (*brush) DeleteObject(*brush);
        *brush = nullptr;
    }
    if (!highContrast) {
        canvas = CreateSolidBrush(colors.background);
        card = CreateSolidBrush(colors.surface);
    }
    const COLORREF caption = highContrast ? DWMWA_COLOR_DEFAULT : colors.background;
    const COLORREF ink = highContrast ? DWMWA_COLOR_DEFAULT : colors.ink;
    const COLORREF border = highContrast ? DWMWA_COLOR_DEFAULT : colors.border;
    DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &ink, sizeof(ink));
    DwmSetWindowAttribute(window, DWMWA_BORDER_COLOR, &border, sizeof(border));
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
}

HBRUSH SettingsAppearance::label_brush(HDC dc, SettingsLabel role) const
{
    if (highContrast) {
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
        return GetSysColorBrush(COLOR_BTNFACE);
    }
    const bool onCanvas = role == SettingsLabel::canvas || role == SettingsLabel::muted;
    const bool subdued = role == SettingsLabel::muted || role == SettingsLabel::muted_card || role == SettingsLabel::device;
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const auto text = role == SettingsLabel::notice ? colors.link : subdued ? colors.muted : colors.ink;
    SetTextColor(dc, text);
    SetBkColor(dc, onCanvas ? colors.background : colors.surface);
    return onCanvas ? canvas : card;
}

void SettingsAppearance::paint(HWND window, HDC target) const
{
    PAINTSTRUCT draw{};
    const HDC dc = target ? target : BeginPaint(window, &draw);
    RECT client{};
    GetClientRect(window, &client);
    FillRect(dc, &client, canvas ? canvas : GetSysColorBrush(COLOR_BTNFACE));
    if (!highContrast) {
        const auto& colors = darkTheme ? darkPalette : lightPalette;
        const RECT content{scale(176), scale(67), client.right, scale(607)};
        FillRect(dc, &content, card);
        SetDCBrushColor(dc, colors.border);
        const auto divider = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        for (const RECT line : {RECT{0, scale(66), client.right, scale(67)},
            RECT{0, scale(607), client.right, scale(608)}, RECT{scale(175), scale(67), scale(176), scale(607)}}) {
            FillRect(dc, &line, divider);
        }
    }
    DrawIconEx(dc, scale(21), scale(19), reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICON)),
               scale(28), scale(28), 0, nullptr, DI_NORMAL);
    if (!target) EndPaint(window, &draw);
}

void SettingsAppearance::paint_profile_keyboard(HDC dc) const
{
    const int previous = SaveDC(dc);
    if (!previous) return;
    const auto rect = [this](ProfileKeyPosition position) {
        return RECT{scale(position.x), scale(position.y), scale(position.x + position.width), scale(position.y + position.height)};
    };
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const auto edge = highContrast ? GetSysColor(COLOR_BTNTEXT) : colors.border;
    const auto fill = highContrast ? GetSysColor(COLOR_BTNFACE) : colors.background;
    rounded(dc, rect(profileKeyboardPlate), fill, edge, scale(12));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, highContrast ? GetSysColor(COLOR_BTNTEXT) : colors.muted);
    if (keyLegend) SelectObject(dc, keyLegend);
    visit_profile_keys([&](const ProfileKey& key, ProfileKeyPosition position) {
        if (key.kind != ProfileKeyKind::fixed) return;
        auto keyRect = rect(position);
        rounded(dc, keyRect, highContrast ? fill : colors.surface, edge, scale(6));
        DrawTextW(dc, key.legend, -1, &keyRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    });
    RestoreDC(dc, previous);
}

bool SettingsAppearance::paint_combo(HWND combo, HDC dc) const
{
    if (highContrast) return false;
    RECT area{};
    GetClientRect(combo, &area);
    const bool active = GetFocus() == combo || SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0);
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const auto previous = SaveDC(dc);
    if (!previous) return false;
    FillRect(dc, &area, card);
    rounded(dc, area, colors.keyBackground, active ? colors.focus : colors.controlEdge, scale(8));
    wchar_t text[256]{};
    GetWindowTextW(combo, text, ARRAYSIZE(text));
    SetTextColor(dc, IsWindowEnabled(combo) ? colors.ink : colors.muted);
    SelectObject(dc, body);
    SetBkMode(dc, TRANSPARENT);
    RECT label{area.left + scale(9), area.top, area.right - scale(27), area.bottom};
    DrawTextW(dc, text, -1, &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, active ? colors.focus : colors.muted);
    const int x = area.right - scale(13);
    const int y = (area.top + area.bottom) / 2;
    const POINT chevron[]{{x - scale(4), y - scale(2)}, {x, y + scale(2)}, {x + scale(4), y - scale(2)}};
    Polyline(dc, chevron, ARRAYSIZE(chevron));
    RestoreDC(dc, previous);
    return true;
}

void SettingsAppearance::draw_combo_choice(const DRAWITEMSTRUCT& item) const
{
    const auto dc = item.hDC;
    const auto previous = SaveDC(dc);
    if (!previous) return;
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const bool selected = (item.itemState & ODS_SELECTED) != 0;
    SetDCBrushColor(dc, highContrast ? GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW) :
        selected ? colors.selection : colors.surface);
    FillRect(dc, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetTextColor(dc, highContrast ? GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) :
        selected ? colors.link : colors.ink);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, body);
    auto area = item.rcItem;
    area.left += scale(9);
    wchar_t text[256]{};
    const auto length = item.itemID == UINT_MAX ? CB_ERR : SendMessageW(item.hwndItem, CB_GETLBTEXTLEN, item.itemID, 0);
    if (length >= 0 && static_cast<std::size_t>(length) < ARRAYSIZE(text)) {
        SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID, reinterpret_cast<LPARAM>(text));
        DrawTextW(dc, text, -1, &area, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    if (item.itemState & ODS_FOCUS) DrawFocusRect(dc, &item.rcItem);
    RestoreDC(dc, previous);
}

LRESULT SettingsAppearance::draw_modifier(const NMCUSTOMDRAW& draw, const wchar_t* key, const wchar_t* role, bool custom, bool selected) const
{
    if (draw.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const auto dc = draw.hdc;
    const int previous = SaveDC(dc);
    if (!previous) return CDRF_DODEFAULT;
    SetBkMode(dc, TRANSPARENT);
    FillRect(dc, &draw.rc, canvas ? canvas : GetSysColorBrush(COLOR_BTNFACE));
    const bool pressed = (draw.uItemState & CDIS_SELECTED) != 0;
    const bool hot = (draw.uItemState & CDIS_HOT) != 0;
    const bool systemHighlighted = selected || custom || hot || pressed;
    const bool focused = (draw.uItemState & CDIS_FOCUS) &&
        !(SendMessageW(draw.hdr.hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    auto face = draw.rc;
    face.bottom -= scale(3);
    if (!highContrast) {
        rounded(dc, draw.rc, colors.border, colors.border, scale(13));
        if (pressed) OffsetRect(&face, 0, scale(2));
    }
    const auto fill = highContrast ? GetSysColor(systemHighlighted ? COLOR_HIGHLIGHT : COLOR_BTNFACE) :
        systemHighlighted ? colors.selection : colors.keyBackground;
    const auto edge = highContrast ? GetSysColor(COLOR_BTNTEXT) : focused ? colors.focus :
        selected || pressed ? colors.link : custom || hot ? colors.keyEdge : colors.controlEdge;
    rounded(dc, face, fill, edge, scale(8));

    auto legend = face;
    if (role) {
        legend.top += scale(2);
        legend.bottom = legend.top + scale(15);
    }
    auto assigned = face;
    assigned.top = legend.bottom + scale(1);
    assigned.bottom -= scale(2);
    InflateRect(&legend, -scale(3), 0);
    InflateRect(&assigned, -scale(3), 0);
    const UINT format = DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    const auto systemText = GetSysColor(systemHighlighted ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT);
    if (keyLegend) SelectObject(dc, keyLegend);
    SetTextColor(dc, highContrast ? systemText : role ? colors.muted : colors.ink);
    DrawTextW(dc, key, -1, &legend, format);
    if (role) {
        if (keyRole) SelectObject(dc, keyRole);
        SetTextColor(dc, highContrast ? systemText : (custom || selected) ? colors.link : colors.ink);
        DrawTextW(dc, role, -1, &assigned, format);
    }
    if (focused) {
        InflateRect(&face, -scale(3), -scale(3));
        DrawFocusRect(dc, &face);
    }
    RestoreDC(dc, previous);
    return CDRF_SKIPDEFAULT;
}

LRESULT SettingsAppearance::draw_button(const NMCUSTOMDRAW& draw, SettingsButton kind, unsigned percent) const
{
    if (highContrast || draw.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const HWND button = draw.hdr.hwndFrom;
    const HDC dc = draw.hdc;
    const RECT rect = draw.rc;
    const bool pressed = (draw.uItemState & CDIS_SELECTED) != 0;
    const bool hot = (draw.uItemState & CDIS_HOT) != 0;
    const bool focused = (draw.uItemState & CDIS_FOCUS) &&
        !(SendMessageW(button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
    const bool enabled = IsWindowEnabled(button) != FALSE;
    const int previous = SaveDC(dc);
    if (!previous) return CDRF_DODEFAULT;
    SetBkMode(dc, TRANSPARENT);
    if (body) SelectObject(dc, body);
    wchar_t label[128]{};
    GetWindowTextW(button, label, ARRAYSIZE(label));

    const auto& colors = darkTheme ? darkPalette : lightPalette;
    RECT text = rect;
    if (kind == SettingsButton::toggle) {
        FillRect(dc, &rect, card);
        const long top = (rect.top + rect.bottom - scale(17)) / 2;
        const RECT check{rect.left + scale(2), top, rect.left + scale(19), top + scale(17)};
        const bool checked = SendMessageW(button, BM_GETCHECK, 0, 0) == BST_CHECKED;
        rounded(dc, check, checked ? accent : hot ? colors.selection : colors.surface,
                focused ? colors.focus : checked ? colors.link : colors.muted, scale(6));
        if (checked) {
            const auto pen = CreatePen(PS_SOLID, scale(2), white);
            if (pen) {
                const auto old = SelectObject(dc, pen);
                const POINT mark[] = {{check.left + scale(4), top + scale(8)},
                    {check.left + scale(7), top + scale(11)}, {check.left + scale(13), top + scale(5)}};
                Polyline(dc, mark, ARRAYSIZE(mark));
                SelectObject(dc, old);
                DeleteObject(pen);
            }
        }
        text.left += scale(29);
        SetTextColor(dc, colors.ink);
    } else if (kind == SettingsButton::battery) {
        FillRect(dc, &rect, card);
        rounded(dc, rect, colors.selection, focused ? colors.focus : pressed || hot ? colors.link : colors.selection, scale(16));
        text.left += scale(16);
        text.right -= scale(16);
        text.bottom -= scale(12);
        if (heading) SelectObject(dc, heading);
        SetTextColor(dc, enabled ? colors.link : colors.muted);
        RECT meter{text.left, rect.bottom - scale(20), text.right, rect.bottom - scale(14)};
        rounded(dc, meter, colors.border, colors.border, scale(6));
        if (percent > 0 && percent <= 100) {
            meter.right = meter.left + MulDiv(meter.right - meter.left, static_cast<int>(percent), 100);
            rounded(dc, meter, colors.link, colors.link, scale(6));
        }
    } else if (kind == SettingsButton::navigation || kind == SettingsButton::selected_navigation) {
        const bool selected = kind == SettingsButton::selected_navigation;
        FillRect(dc, &rect, canvas);
        if (selected || hot || pressed || focused) rounded(dc, rect, colors.selection, focused ? colors.focus : colors.selection, scale(10));
        if (selected) {
            const RECT marker{rect.left + scale(5), rect.top + scale(10), rect.left + scale(8), rect.bottom - scale(10)};
            rounded(dc, marker, colors.link, colors.link, scale(3));
        }
        text.left += scale(14);
        SetTextColor(dc, selected ? colors.link : enabled ? colors.ink : colors.muted);
    } else {
        const bool primary = kind == SettingsButton::primary && enabled;
        FillRect(dc, &rect, kind == SettingsButton::card_action ? card : canvas);
        const auto fill = primary ? darkTheme ? activeDark : (pressed || hot ? accentPressed : accent)
            : pressed || hot ? colors.selection : colors.surface;
        rounded(dc, rect, fill, focused ? colors.focus : primary ? fill : colors.controlEdge, scale(8));
        SetTextColor(dc, primary ? (darkTheme ? darkPalette.background : white) : enabled ? colors.ink : colors.muted);
    }
    const UINT alignment = kind == SettingsButton::toggle || kind == SettingsButton::battery ||
        kind == SettingsButton::navigation || kind == SettingsButton::selected_navigation ? DT_LEFT : DT_CENTER;
    DrawTextW(dc, label, -1, &text, alignment | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (focused) {
        auto focus = rect;
        InflateRect(&focus, -scale(3), -scale(3));
        DrawFocusRect(dc, &focus);
    }
    RestoreDC(dc, previous);
    return CDRF_SKIPDEFAULT;
}

} // namespace free_magic
