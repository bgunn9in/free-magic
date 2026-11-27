#pragma once

#include <windows.h>
#include <commctrl.h>

namespace free_magic {

enum class SettingsLabel : int { card = 400, canvas, muted, device, connection, notice, muted_card, space_bar };
enum class SettingsButton { secondary, card_action, primary, toggle, battery };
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
    HBRUSH label_brush(HDC dc, SettingsLabel role) const;
    void paint(HWND window) const;
    LRESULT draw_button(const NMCUSTOMDRAW& draw, SettingsButton kind, unsigned percent) const;
    LRESULT draw_modifier(const NMCUSTOMDRAW& draw, const wchar_t* key, const wchar_t* role, bool custom) const;

private:
    bool highContrast = false;
    bool darkTheme = false;
    HBRUSH canvas = nullptr;
    HBRUSH card = nullptr;
    HBRUSH device = nullptr;
    HBRUSH keyFace = nullptr;
    HFONT keyLegend = nullptr;
    HFONT keyRole = nullptr;
};

} // namespace free_magic
