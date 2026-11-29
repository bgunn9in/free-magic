#pragma once

#include <windows.h>

#include <array>
#include <string_view>

namespace free_magic {

enum class SettingsLanguage : DWORD { russian, english };

struct SettingsLocale {
    std::wstring_view tag;
    const wchar_t* label;
};

inline constexpr auto settingsLocales = std::to_array<SettingsLocale>({
    {L"ru-RU", L"Русский"},
    {L"en-US", L"English"},
});

SettingsLanguage settingsLanguage();
SettingsLanguage languageFromWindows();
SettingsLanguage languageFromPreference(DWORD value);
void setSettingsLanguage(SettingsLanguage language);
const wchar_t* tr(const wchar_t* text);
void translateSettingsDialog(HWND dialog);
bool testSettingsText();

} // namespace free_magic
