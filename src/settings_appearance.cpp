#include "settings_appearance.h"
#include "profile_keyboard_layout.h"

#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <cwchar>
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
    COLORREF chrome;
    COLORREF sidebar;
    COLORREF well;
    COLORREF stage;
    COLORREF stageEdge;
    COLORREF action;
    COLORREF good;
};

constexpr COLORREF rgb(unsigned hex) { return RGB(hex >> 16, hex >> 8, hex); }
constexpr Palette lightPalette{rgb(0xF5F1EB), rgb(0xFFFAF3), rgb(0x2D231A), rgb(0x675649), rgb(0xCBB8A4),
    rgb(0xF8E6D0), rgb(0xF7F1E9), rgb(0xA96936), rgb(0x8A481C), rgb(0x944922), rgb(0xA48A72),
    rgb(0xFDF8F1), rgb(0xEFE8DE), rgb(0xF0E8DF), rgb(0x352C25), rgb(0x8B6A51), rgb(0xF2C389), rgb(0x316147)};
constexpr Palette darkPalette{rgb(0x211F1D), rgb(0x29231D), rgb(0xF7F0E5), rgb(0xBFB5A7), rgb(0x51443A),
    rgb(0x523C28), rgb(0x25201B), rgb(0xB97E49), rgb(0xF0BB73), rgb(0xF9CC94), rgb(0x79614D),
    rgb(0x2C2721), rgb(0x25211D), rgb(0x1C1916), rgb(0x302722), rgb(0x614A39), rgb(0xF0BB73), rgb(0x9BC5A4)};
constexpr auto keyFace = rgb(0xF1E5D4);
constexpr auto keyShadow = rgb(0x9F876E);
constexpr auto keyInk = rgb(0x30241A);
constexpr auto keyAccent = rgb(0x9F632F);
constexpr auto keySelected = rgb(0xF1C18A);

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
    for (const auto brush : {canvas, card, chrome, sidebar, stage, tile}) {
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
    const std::array fonts{make_font(px(15), FW_NORMAL), make_font(px(29), FW_SEMIBOLD),
        make_font(px(19), FW_SEMIBOLD), make_font(px(12), FW_NORMAL), make_font(px(14), FW_SEMIBOLD)};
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
    const std::array brushes{&canvas, &card, &chrome, &sidebar, &stage, &tile};
    const std::array fills{colors.background, colors.surface, colors.chrome, colors.sidebar, colors.stage, colors.selection};
    for (std::size_t i = 0; i < brushes.size(); ++i) {
        if (*brushes[i]) DeleteObject(*brushes[i]);
        *brushes[i] = highContrast ? nullptr : CreateSolidBrush(fills[i]);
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
    const bool subdued = role == SettingsLabel::muted || role == SettingsLabel::muted_card ||
        role == SettingsLabel::device || role == SettingsLabel::muted_chrome || role == SettingsLabel::muted_sidebar;
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const auto text = role == SettingsLabel::notice ? colors.link : subdued ? colors.muted : colors.ink;
    SetTextColor(dc, role == SettingsLabel::stage ? rgb(0xF1E5D4) : text);
    if (role == SettingsLabel::chrome || role == SettingsLabel::muted_chrome) {
        SetBkColor(dc, colors.chrome);
        return chrome;
    }
    if (role == SettingsLabel::muted_sidebar) {
        SetBkColor(dc, colors.sidebar);
        return sidebar;
    }
    if (role == SettingsLabel::stage) {
        SetBkColor(dc, colors.stage);
        return stage;
    }
    if (role == SettingsLabel::key_tile) {
        SetBkColor(dc, colors.selection);
        return tile;
    }
    SetBkColor(dc, onCanvas ? colors.background : colors.surface);
    return onCanvas ? canvas : card;
}

void SettingsAppearance::paint(HWND window, HDC dc, SettingsPage page, bool dirty) const
{
    RECT client{};
    GetClientRect(window, &client);
    FillRect(dc, &client, canvas ? canvas : GetSysColorBrush(COLOR_BTNFACE));
    if (!highContrast) {
        const auto& colors = darkTheme ? darkPalette : lightPalette;
        const auto bounds = [this](int x, int y, int right, int bottom) {
            return RECT{scale(x), scale(y), scale(right), scale(bottom)};
        };
        const auto top = bounds(0, 0, width, 71);
        const auto left = bounds(0, 71, 180, 607);
        FillRect(dc, &top, chrome);
        FillRect(dc, &left, sidebar);
        SetDCBrushColor(dc, colors.border);
        const auto divider = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        for (const auto line : {bounds(0, 70, width, 71), bounds(0, 607, width, 608),
            bounds(179, 71, 180, 607), bounds(14, 317, 166, 318)}) {
            FillRect(dc, &line, divider);
        }
        const auto panel = [&](int x, int y, int right, int bottom) {
            rounded(dc, bounds(x, y, right, bottom), colors.surface, colors.border, scale(19));
        };
        switch (page) {
        case SettingsPage::overview: panel(198, 150, 1008, 262); panel(198, 275, 1008, 537); break;
        case SettingsPage::keys:
            rounded(dc, bounds(198, 148, 1010, 435), colors.stage, colors.stageEdge, scale(18));
            panel(198, 446, 1010, 534);
            rounded(dc, bounds(214, 462, 269, 518), colors.selection, colors.border, scale(12));
            break;
        case SettingsPage::functions: panel(198, 141, 611, 369); panel(198, 378, 611, 598); panel(622, 141, 1008, 598); break;
        case SettingsPage::power: panel(198, 145, 1008, 337); panel(198, 354, 1008, 463); break;
        case SettingsPage::preferences: panel(198, 145, 1008, 370); panel(198, 386, 1008, 517); break;
        case SettingsPage::shared: break;
        }
        const auto dot = dirty ? colors.link : colors.good;
        rounded(dc, bounds(19, 627, 27, 635), dot, dot, scale(8));
        rounded(dc, bounds(17, 15, 59, 57), colors.selection, colors.border, scale(10));
    }
    DrawIconEx(dc, scale(24), scale(22), reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICON)),
               scale(28), scale(28), 0, nullptr, DI_NORMAL);
    if (page == SettingsPage::keys) paint_profile_keyboard(dc);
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
    const auto fill = highContrast ? GetSysColor(COLOR_BTNFACE) : colors.well;
    rounded(dc, rect(profileKeyboardPlate), fill, edge, scale(12));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, highContrast ? GetSysColor(COLOR_BTNTEXT) : keyInk);
    if (keyLegend) SelectObject(dc, keyLegend);
    visit_profile_keys([&](const ProfileKey& key, ProfileKeyPosition position) {
        if (key.kind != ProfileKeyKind::fixed) return;
        auto keyRect = rect(position);
        if (!highContrast) {
            rounded(dc, keyRect, keyShadow, keyShadow, scale(7));
            keyRect.bottom -= scale(3);
        }
        rounded(dc, keyRect, highContrast ? fill : keyFace, highContrast ? edge : keyShadow, scale(7));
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
    const bool enabled = IsWindowEnabled(draw.hdr.hwndFrom) != FALSE;
    const bool focused = (draw.uItemState & CDIS_FOCUS) &&
        !(SendMessageW(draw.hdr.hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
    auto face = draw.rc;
    face.bottom -= scale(3);
    if (!highContrast) {
        SetDCBrushColor(dc, darkTheme ? darkPalette.well : lightPalette.well);
        FillRect(dc, &draw.rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        rounded(dc, draw.rc, keyShadow, keyShadow, scale(8));
        if (pressed && enabled) OffsetRect(&face, 0, scale(2));
    }
    const auto fill = highContrast ? GetSysColor(systemHighlighted ? COLOR_HIGHLIGHT : COLOR_BTNFACE) :
        !enabled ? rgb(0xCCBAA7) : selected || pressed ? keySelected : custom || hot ? rgb(0xF9DAB5) : keyFace;
    const auto edge = highContrast ? GetSysColor(COLOR_BTNTEXT) :
        focused ? keyInk : enabled ? keyAccent : keyShadow;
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
    SetTextColor(dc, highContrast ? GetSysColor(enabled ? systemHighlighted ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT : COLOR_GRAYTEXT) :
        role || !enabled ? rgb(0x6A4D38) : keyInk);
    DrawTextW(dc, key, -1, &legend, format);
    if (role) {
        if (keyRole) SelectObject(dc, keyRole);
        SetTextColor(dc, highContrast ? enabled ? systemText : GetSysColor(COLOR_GRAYTEXT) : keyInk);
        DrawTextW(dc, role, -1, &assigned, format);
    }
    if (focused) {
        InflateRect(&face, -scale(3), -scale(3));
        DrawFocusRect(dc, &face);
    }
    RestoreDC(dc, previous);
    return CDRF_SKIPDEFAULT;
}

LRESULT SettingsAppearance::draw_button(const NMCUSTOMDRAW& draw, SettingsButton kind, const wchar_t* icon, unsigned percent) const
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
        rounded(dc, check, checked ? colors.action : hot ? colors.selection : colors.surface,
                focused ? colors.focus : checked ? colors.link : colors.muted, scale(6));
        if (checked) {
            const auto pen = CreatePen(PS_SOLID, scale(2), keyInk);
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
        SetTextColor(dc, enabled ? colors.ink : colors.muted);
    } else if (kind == SettingsButton::battery) {
        FillRect(dc, &rect, chrome);
        rounded(dc, rect, colors.well, focused ? colors.focus : pressed || hot ? colors.link : colors.border, scale(11));
        text.left += scale(61);
        text.bottom -= scale(1);
        if (heading) SelectObject(dc, heading);
        SetTextColor(dc, enabled ? colors.ink : colors.muted);
        if (percent <= 100) swprintf_s(label, L"%u%%", percent);
        else lstrcpyW(label, L"—");
        const long y = (rect.top + rect.bottom) / 2;
        for (unsigned i = 0; i < 5; ++i) {
            const long x = rect.left + scale(10 + 9 * i);
            const RECT cell{x, y - scale(7), x + scale(7), y + scale(7)};
            rounded(dc, cell, colors.well, colors.controlEdge, scale(3));
            if (percent > i * 20 && percent <= 100) {
                RECT part = cell;
                part.right = part.left + MulDiv(cell.right - cell.left, (std::min)(20U, percent - i * 20), 20);
                if (part.right > part.left) rounded(dc, part, colors.good, colors.good, scale(3));
            }
        }
    } else if (kind == SettingsButton::navigation || kind == SettingsButton::selected_navigation) {
        const bool selected = kind == SettingsButton::selected_navigation;
        FillRect(dc, &rect, sidebar);
        if (selected || hot || pressed || focused) rounded(dc, rect, colors.selection, focused ? colors.focus : colors.border, scale(11));
        if (icon) {
            const long y = (rect.top + rect.bottom - scale(25)) / 2;
            RECT iconArea{rect.left + scale(7), y, rect.left + scale(34), y + scale(25)};
            rounded(dc, iconArea, selected ? colors.selection : colors.well, colors.border, scale(8));
            SetTextColor(dc, enabled ? colors.link : colors.muted);
            DrawTextW(dc, icon, -1, &iconArea, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        text.left += scale(43);
        SetTextColor(dc, selected ? colors.link : enabled ? colors.ink : colors.muted);
    } else {
        const bool primary = (kind == SettingsButton::primary || kind == SettingsButton::footer_primary) && enabled;
        const bool selected = kind == SettingsButton::selected_segment || kind == SettingsButton::selected_toolbar;
        const bool inHeader = kind == SettingsButton::toolbar || kind == SettingsButton::selected_toolbar;
        const bool onCanvas = kind == SettingsButton::segment || kind == SettingsButton::selected_segment ||
            kind == SettingsButton::footer_primary || kind == SettingsButton::footer_secondary;
        FillRect(dc, &rect, inHeader ? chrome : onCanvas ? canvas : card);
        const auto fill = primary ? colors.action : selected || pressed || hot ? colors.selection :
            inHeader ? colors.well : colors.keyBackground;
        rounded(dc, rect, fill, focused ? colors.focus : selected ? colors.keyEdge : colors.controlEdge, scale(10));
        SetTextColor(dc, primary ? keyInk : selected ? colors.link : enabled ? colors.ink : colors.muted);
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
