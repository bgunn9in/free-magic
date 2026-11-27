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

constexpr const wchar_t* localized[][std::size(messages)] = {
#include "settings_translations.inc"
};
static_assert(std::size(localized) + 2 == settingsLocales.size());

bool same_locale(std::wstring_view first, std::wstring_view second)
{
    return first.size() == second.size() && CompareStringOrdinal(first.data(), static_cast<int>(first.size()),
        second.data(), static_cast<int>(second.size()), TRUE) == CSTR_EQUAL;
}

SettingsLanguage find_language(std::wstring_view locale)
{
    if (locale.empty()) return SettingsLanguage::english;
    for (std::size_t i = 0; i < settingsLocales.size(); ++i) {
        if (same_locale(settingsLocales[i].tag, locale)) return static_cast<SettingsLanguage>(i);
    }
    const auto primary = locale.substr(0, locale.find(L'-'));
    if (same_locale(primary, L"es")) return find_language(L"es-419");
    if (same_locale(primary, L"no") || same_locale(primary, L"nn")) return find_language(L"nb-NO");
    for (std::size_t i = 0; i < settingsLocales.size(); ++i) {
        const auto candidate = settingsLocales[i].tag;
        if (same_locale(candidate.substr(0, candidate.find(L'-')), primary)) return static_cast<SettingsLanguage>(i);
    }
    return SettingsLanguage::english;
}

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
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    if (!LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), locale, ARRAYSIZE(locale), 0)) {
        return SettingsLanguage::english;
    }
    return find_language(locale);
}

void setSettingsLanguage(SettingsLanguage language)
{
    currentLanguage = static_cast<DWORD>(language) < settingsLocales.size() ? language : SettingsLanguage::english;
}

const wchar_t* tr(const wchar_t* text)
{
    if (currentLanguage != SettingsLanguage::russian && *text) {
        const std::wstring_view source(text);
        for (std::size_t i = 0; i < std::size(messages); ++i) {
            if (messages[i].russian != source) continue;
            if (currentLanguage == SettingsLanguage::english) return messages[i].english;
            const auto value = localized[static_cast<DWORD>(currentLanguage) - 2][i];
            return value && *value ? value : messages[i].english;
        }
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
    bool catalog = true;
    for (const auto& locale : localized) {
        for (const auto line : locale) catalog &= line && *line;
    }
    setSettingsLanguage(find_language(L"de-DE"));
    const bool german = std::wstring_view(tr(L"Канал обновлений")) != L"Update channel";
    setSettingsLanguage(find_language(L"ja-JP"));
    const bool japanese = std::wstring_view(tr(L"Канал обновлений")) != L"Update channel";
    setSettingsLanguage(initial);
    return english && russian && catalog && german && japanese &&
        find_language(L"es-MX") == find_language(L"es-419") &&
        find_language(L"es-ES") != find_language(L"es-419") &&
        find_language(L"pt-BR") != find_language(L"pt-PT") &&
        find_language(L"no-NO") == find_language(L"nb-NO");
}

} // namespace free_magic
