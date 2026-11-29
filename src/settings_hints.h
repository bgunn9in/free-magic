#pragma once

#include <windows.h>
#include <span>

namespace free_magic {

struct SettingsHint {
    const wchar_t* russian = nullptr;
    const wchar_t* english = nullptr;
    const wchar_t* text() const;
};

HWND createSettingsTips(HWND owner);
bool addSettingsTip(HWND tips, HWND control, SettingsHint hint);
void addDisabledSettingsTips(HWND owner, SettingsHint (*hintFor)(UINT_PTR));
void addSettingsChoiceTips(HWND combo, std::span<const SettingsHint> choices);
BOOL appendSettingsMenuItem(HMENU menu, UINT flags, UINT_PTR id, const wchar_t* label, SettingsHint hint);
UINT trackSettingsMenu(HMENU menu, UINT flags, int x, int y, HWND owner);

} // namespace free_magic
