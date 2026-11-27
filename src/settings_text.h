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
    {L"cs-CZ", L"Čeština"},
    {L"da-DK", L"Dansk"},
    {L"nl-NL", L"Nederlands"},
    {L"fi-FI", L"Suomi"},
    {L"fr-FR", L"Français"},
    {L"de-DE", L"Deutsch"},
    {L"el-GR", L"Ελληνικά"},
    {L"it-IT", L"Italiano"},
    {L"nb-NO", L"Norsk bokmål"},
    {L"pl-PL", L"Polski"},
    {L"pt-BR", L"Português (Brasil)"},
    {L"pt-PT", L"Português (Portugal)"},
    {L"es-ES", L"Español (España)"},
    {L"es-419", L"Español (Latinoamérica)"},
    {L"sv-SE", L"Svenska"},
    {L"tr-TR", L"Türkçe"},
    {L"uk-UA", L"Українська"},
    {L"ja-JP", L"日本語"},
    {L"ko-KR", L"한국어"},
    {L"hi-IN", L"हिन्दी"},
    {L"zh-CN", L"简体中文"},
});

SettingsLanguage settingsLanguage();
SettingsLanguage languageFromWindows();
void setSettingsLanguage(SettingsLanguage language);
const wchar_t* tr(const wchar_t* text);
void translateSettingsDialog(HWND dialog);
bool testSettingsText();

} // namespace free_magic
