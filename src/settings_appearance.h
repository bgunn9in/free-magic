#pragma once

#include <windows.h>
#include <commctrl.h>

namespace free_magic {

enum class SettingsLabel : int { card = 400, canvas, muted, device, connection, notice, muted_card, chrome,
    muted_chrome, muted_sidebar, stage, key_tile };
enum class SettingsButton { secondary, primary, footer_primary, footer_secondary, toggle, battery, toolbar,
    selected_toolbar, segment, selected_segment, navigation, selected_navigation };
enum class SettingsPage { overview, keys, functions, power, preferences, shared };
enum class SettingsTheme : DWORD { system, light, dark };

struct SettingsAppearance {
    static constexpr int width = 1032;
    static constexpr int height = 664;

    UINT dpi = 96;
    HFONT body = nullptr;
    HFONT title = nullptr;
    HFONT heading = nullptr;

    SettingsAppearance() = default;
    SettingsAppearance(const SettingsAppearance&) = delete;
    SettingsAppearance& operator=(const SettingsAppearance&) = delete;
    ~SettingsAppearance();

    bool set_dpi(HWND window, UINT layoutDpi);
    void apply_theme(HWND window, SettingsTheme theme);
    int scale(int pixels) const;
    bool system_colors() const { return highContrast; }
    HFONT key_legend_font() const { return keyLegend; }
    HBRUSH label_brush(HDC dc, SettingsLabel role) const;
    void paint(HWND window, HDC dc, SettingsPage page, bool dirty) const;
    bool paint_combo(HWND combo, HDC dc) const;
    void draw_combo_choice(const DRAWITEMSTRUCT& item) const;
    LRESULT draw_button(const NMCUSTOMDRAW& draw, SettingsButton kind, const wchar_t* icon = nullptr,
                        unsigned percent = 0xff) const;
    LRESULT draw_modifier(const NMCUSTOMDRAW& draw, const wchar_t* key, const wchar_t* role, bool custom, bool selected) const;

private:
    bool highContrast = false;
    bool darkTheme = false;
    HBRUSH canvas = nullptr;
    HBRUSH card = nullptr;
    HBRUSH chrome = nullptr;
    HBRUSH sidebar = nullptr;
    HBRUSH stage = nullptr;
    HBRUSH tile = nullptr;
    void paint_profile_keyboard(HDC dc) const;
    HFONT keyLegend = nullptr;
    HFONT keyRole = nullptr;
};

} // namespace free_magic
