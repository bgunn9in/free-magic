#include "settings_appearance.h"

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
};

constexpr Palette lightPalette{RGB(239, 243, 250), RGB(255, 255, 255), RGB(24, 34, 54),
    RGB(82, 96, 122), RGB(213, 222, 236), RGB(232, 236, 255), RGB(246, 248, 253),
    RGB(157, 167, 228), RGB(46, 56, 170)};
constexpr Palette darkPalette{RGB(18, 23, 34), RGB(27, 34, 49), RGB(240, 243, 252),
    RGB(174, 185, 207), RGB(56, 68, 94), RGB(43, 55, 92), RGB(34, 42, 62),
    RGB(101, 118, 178), RGB(170, 185, 255)};
constexpr auto white = RGB(255, 255, 255);
constexpr auto accent = RGB(62, 74, 213);
constexpr auto accentPressed = RGB(46, 56, 170);
constexpr auto dark = RGB(20, 31, 57);
constexpr auto darkRaised = RGB(36, 50, 83);
constexpr auto darkBorder = RGB(70, 86, 124);
constexpr auto deviceText = RGB(198, 211, 239);
constexpr auto charge = RGB(102, 231, 185);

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
    for (const auto brush : {canvas, card, device, keyFace}) {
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
    for (auto* brush : {&canvas, &card, &device, &keyFace}) {
        if (*brush) DeleteObject(*brush);
        *brush = nullptr;
    }
    if (!highContrast) {
        canvas = CreateSolidBrush(colors.background);
        card = CreateSolidBrush(colors.surface);
        device = CreateSolidBrush(dark);
        keyFace = CreateSolidBrush(colors.keyBackground);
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
    const bool onDevice = role == SettingsLabel::device || role == SettingsLabel::connection;
    const bool onCanvas = role == SettingsLabel::canvas || role == SettingsLabel::muted;
    const bool space = role == SettingsLabel::space_bar;
    const bool subdued = role == SettingsLabel::muted || role == SettingsLabel::muted_card || space;
    const auto& colors = darkTheme ? darkPalette : lightPalette;
    const auto text = onDevice ? (role == SettingsLabel::connection ? white : deviceText) :
        role == SettingsLabel::notice ? colors.link : subdued ? colors.muted : colors.ink;
    SetTextColor(dc, text);
    SetBkColor(dc, onDevice ? dark : onCanvas ? colors.background : space ? colors.keyBackground : colors.surface);
    return onDevice ? device : onCanvas ? canvas : space ? keyFace : card;
}

void SettingsAppearance::paint(HWND window) const
{
    PAINTSTRUCT draw{};
    const HDC dc = BeginPaint(window, &draw);
    RECT client{};
    GetClientRect(window, &client);
    FillRect(dc, &client, canvas ? canvas : GetSysColorBrush(COLOR_BTNFACE));
    DrawIconEx(dc, scale(26), scale(22), reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICON)),
               scale(48), scale(48), 0, nullptr, DI_NORMAL);
    if (!highContrast) {
        const auto& colors = darkTheme ? darkPalette : lightPalette;
        const auto panel = [this, dc](int x, int y, int w, int h, COLORREF fill, COLORREF line) {
            rounded(dc, {scale(x), scale(y), scale(x + w), scale(y + h)}, fill, line, scale(26));
        };
        panel(26, 88, 980, 108, dark, dark);
        panel(26, 214, 508, 392, colors.surface, colors.border);
        panel(550, 214, 456, 392, colors.surface, colors.border);
        const RECT divider{scale(47), scale(444), scale(512), scale(445)};
        SetDCBrushColor(dc, colors.border);
        FillRect(dc, &divider, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        rounded(dc, {scale(740), scale(451), scale(816), scale(509)}, colors.keyBackground, colors.border, scale(13));

        panel(550, 115, 166, 53, darkRaised, darkBorder);
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 15; ++column) {
                if (column == 11 || (row == 3 && column >= 3 && column <= 7)) continue;
                const int left = 557 + 10 * column;
                const int top = 121 + 10 * row;
                rounded(dc, {scale(left), scale(top), scale(left + 7), scale(top + 7)},
                        darkBorder, darkBorder, scale(2));
            }
        }
        rounded(dc, {scale(587), scale(151), scale(634), scale(158)}, darkBorder, darkBorder, scale(2));
    }
    EndPaint(window, &draw);
}

LRESULT SettingsAppearance::draw_modifier(const NMCUSTOMDRAW& draw, const wchar_t* key, const wchar_t* role, bool custom) const
{
    if (draw.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const auto dc = draw.hdc;
    const int previous = SaveDC(dc);
    if (!previous) return CDRF_DODEFAULT;
    SetBkMode(dc, TRANSPARENT);
    FillRect(dc, &draw.rc, card ? card : GetSysColorBrush(COLOR_BTNFACE));
    const bool pressed = (draw.uItemState & CDIS_SELECTED) != 0;
    const bool hot = (draw.uItemState & CDIS_HOT) != 0;
    const bool systemHighlighted = custom || hot || pressed;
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
        custom || hot || pressed ? colors.selection : colors.keyBackground;
    const auto edge = highContrast ? GetSysColor(COLOR_BTNTEXT) :
        focused || pressed ? colors.link : custom || hot ? colors.keyEdge : colors.border;
    rounded(dc, face, fill, edge, scale(13));

    auto legend = face;
    legend.top += scale(7);
    legend.bottom = legend.top + scale(17);
    auto assigned = face;
    assigned.top = legend.bottom + scale(1);
    assigned.bottom -= scale(5);
    InflateRect(&legend, -scale(3), 0);
    InflateRect(&assigned, -scale(3), 0);
    const UINT format = DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    const auto systemText = GetSysColor(systemHighlighted ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT);
    if (keyLegend) SelectObject(dc, keyLegend);
    SetTextColor(dc, highContrast ? systemText : colors.muted);
    DrawTextW(dc, key, -1, &legend, format);
    if (keyRole) SelectObject(dc, keyRole);
    SetTextColor(dc, highContrast ? systemText : custom ? colors.link : colors.ink);
    DrawTextW(dc, role, -1, &assigned, format);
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
                checked || focused ? colors.link : colors.muted, scale(6));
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
        FillRect(dc, &rect, device);
        rounded(dc, rect, pressed || hot ? darkBorder : darkRaised, focused ? charge : darkBorder, scale(20));
        text.left += scale(16);
        text.right -= scale(16);
        text.bottom -= scale(12);
        if (heading) SelectObject(dc, heading);
        SetTextColor(dc, enabled ? white : deviceText);
        RECT meter{text.left, rect.bottom - scale(20), text.right, rect.bottom - scale(14)};
        rounded(dc, meter, darkBorder, darkBorder, scale(6));
        if (percent > 0 && percent <= 100) {
            meter.right = meter.left + MulDiv(meter.right - meter.left, static_cast<int>(percent), 100);
            rounded(dc, meter, charge, charge, scale(6));
        }
    } else {
        const bool primary = kind == SettingsButton::primary;
        FillRect(dc, &rect, kind == SettingsButton::card_action ? card : canvas);
        const auto fill = primary ? (pressed || hot ? accentPressed : accent)
            : pressed || hot ? colors.selection : colors.surface;
        rounded(dc, rect, fill, focused ? colors.link : primary ? fill : colors.border, scale(13));
        SetTextColor(dc, primary ? white : colors.ink);
    }
    const UINT alignment = kind == SettingsButton::toggle || kind == SettingsButton::battery ? DT_LEFT : DT_CENTER;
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
