#include "settings_text.h"

#include <string_view>

namespace free_magic {
namespace {

SettingsLanguage currentLanguage = SettingsLanguage::russian;

struct Message {
    std::wstring_view russian;
    const wchar_t* english;
};

constexpr Message messages[] = {
#include "settings_text_en.inc"
};

BOOL CALLBACK translate_control(HWND window, LPARAM)
{
    wchar_t label[512]{};
    if (GetWindowTextW(window, label, ARRAYSIZE(label))) {
        const auto translated = tr(label);
        if (translated != label) SetWindowTextW(window, translated);
    }
    return TRUE;
}

} // namespace

SettingsLanguage settingsLanguage()
{
    return currentLanguage;
}

SettingsLanguage languageFromWindows()
{
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? SettingsLanguage::russian : SettingsLanguage::english;
}

SettingsLanguage languageFromPreference(DWORD value)
{
    return value < settingsLocales.size() ? static_cast<SettingsLanguage>(value) : SettingsLanguage::english;
}

void setSettingsLanguage(SettingsLanguage language)
{
    currentLanguage = languageFromPreference(static_cast<DWORD>(language));
}

const wchar_t* tr(const wchar_t* text)
{
    if (currentLanguage != SettingsLanguage::russian && *text) {
        const std::wstring_view source(text);
        for (const auto& message : messages) if (message.russian == source) return message.english;
    }
    return text;
}

void translateSettingsDialog(HWND dialog)
{
    if (currentLanguage != SettingsLanguage::russian) {
        translate_control(dialog, 0);
        EnumChildWindows(dialog, translate_control, 0);
    }
}

bool testSettingsText()
{
    const auto initial = currentLanguage;
    setSettingsLanguage(SettingsLanguage::english);
    const bool english = std::wstring_view(tr(L"Модификаторы")) == L"Modifiers" &&
        std::wstring_view(tr(L"Проверка обновлений")) == L"Check for updates" &&
        std::wstring_view(tr(L"Язык интерфейса")) == L"Interface language" &&
        std::wstring_view(tr(L"Free Magic")) == L"Free Magic";
    setSettingsLanguage(SettingsLanguage::russian);
    const bool russian = std::wstring_view(tr(L"Сохранить")) == L"Сохранить";
    setSettingsLanguage(initial);
    return english && russian && settingsLocales.size() == 2 &&
        languageFromPreference(0) == SettingsLanguage::russian &&
        languageFromPreference(1) == SettingsLanguage::english &&
        languageFromPreference(22) == SettingsLanguage::english;
}

} // namespace free_magic
