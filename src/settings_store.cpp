#include "settings_store.h"

#include <shlobj.h>

#include <array>
#include <cstring>
#include <filesystem>
#include <string_view>
#include <vector>

namespace free_magic {
namespace {

constexpr wchar_t iniSection[] = L"FreeMagic";
constexpr wchar_t useIniName[] = L"UseIni";
constexpr DWORD maxValueBytes = 8192;
constexpr wchar_t hex[] = L"0123456789abcdef";

struct Value {
    std::wstring name;
    DWORD type = 0;
    std::vector<BYTE> bytes;
};

std::wstring ini_path()
{
    PWSTR appData = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appData))) return {};
    const std::wstring path = std::wstring(appData) + L"\\FreeMagic\\A1843.ini";
    CoTaskMemFree(appData);
    return path;
}

DWORD registry_flag(DWORD type)
{
    switch (type) {
    case REG_BINARY: return RRF_RT_REG_BINARY;
    case REG_DWORD: return RRF_RT_REG_DWORD;
    case REG_SZ: return RRF_RT_REG_SZ;
    default: return 0;
    }
}

int hex_digit(wchar_t c)
{
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return c - L'a' + 10;
    if (c >= L'A' && c <= L'F') return c - L'A' + 10;
    return -1;
}

std::wstring encode(DWORD type, const void* data, DWORD size)
{
    if (type == REG_SZ) {
        const auto length = size / sizeof(wchar_t);
        if (!length || size % sizeof(wchar_t) || !data) return {};
        const auto* text = static_cast<const wchar_t*>(data);
        const std::wstring_view value(text, length - 1);
        if (text[length - 1] || value.find(L'\0') != value.npos ||
            value.find_first_of(L"\r\n") != value.npos) return {};
        return L"s:\"" + std::wstring(value) + L'"';
    }
    std::wstring result = type == REG_DWORD ? L"d:" : L"b:";
    const auto* bytes = static_cast<const BYTE*>(data);
    for (DWORD i = 0; i < size; ++i) {
        result += hex[bytes[i] >> 4];
        result += hex[bytes[i] & 15];
    }
    return result;
}

bool decode(std::wstring_view text, Value& value)
{
    if (text.starts_with(L"s:\"") && text.size() >= 4 && text.ends_with(L'"')) {
        text.remove_prefix(3);
        text.remove_suffix(1);
        if (text.size() >= maxValueBytes / sizeof(wchar_t)) return false;
        value.type = REG_SZ;
        value.bytes.resize((text.size() + 1) * sizeof(wchar_t));
        memcpy(value.bytes.data(), text.data(), text.size() * sizeof(wchar_t));
        return true;
    }
    if (!text.starts_with(L"d:") && !text.starts_with(L"b:")) return false;
    value.type = text.front() == L'd' ? REG_DWORD : REG_BINARY;
    text.remove_prefix(2);
    if (text.size() % 2 || text.size() / 2 > maxValueBytes ||
        (value.type == REG_DWORD && text.size() != sizeof(DWORD) * 2)) return false;
    value.bytes.resize(text.size() / 2);
    for (size_t i = 0; i < value.bytes.size(); ++i) {
        const int high = hex_digit(text[i * 2]);
        const int low = hex_digit(text[i * 2 + 1]);
        if (high < 0 || low < 0) return false;
        value.bytes[i] = static_cast<BYTE>((high << 4) | low);
    }
    return true;
}

LSTATUS prepare_ini(const std::wstring& path)
{
    if (path.empty()) return ERROR_PATH_NOT_FOUND;
    const auto parent = std::filesystem::path(path).parent_path();
    if (!CreateDirectoryW(parent.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return GetLastError();
    const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        return error == ERROR_FILE_EXISTS ? ERROR_SUCCESS : error;
    }
    const wchar_t bom = 0xfeff;
    DWORD written = 0;
    const auto result = WriteFile(file, &bom, sizeof(bom), &written, nullptr) && written == sizeof(bom)
        ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
    CloseHandle(file);
    if (result != ERROR_SUCCESS) DeleteFileW(path.c_str());
    return result;
}

LSTATUS delete_ini(const std::wstring& path)
{
    if (path.empty()) return ERROR_PATH_NOT_FOUND;
    if (DeleteFileW(path.c_str())) return ERROR_SUCCESS;
    const auto error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ERROR_SUCCESS : error;
}

LSTATUS clear_registry(const std::wstring& path)
{
    const auto result = RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
    return result == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : result;
}

LSTATUS read_registry(const std::wstring& path, std::vector<Value>& values)
{
    HKEY key;
    auto result = RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) return ERROR_SUCCESS;
    if (result != ERROR_SUCCESS) return result;
    std::vector<BYTE> bytes(maxValueBytes);
    for (DWORD index = 0;; ++index) {
        wchar_t name[512];
        DWORD nameLength = ARRAYSIZE(name);
        DWORD size = maxValueBytes, type = 0;
        result = RegEnumValueW(key, index, name, &nameLength, nullptr, &type, bytes.data(), &size);
        if (result != ERROR_SUCCESS) break;
        if (!registry_flag(type)) {
            result = ERROR_BAD_FORMAT;
            break;
        }
        values.push_back({std::wstring(name, nameLength), type, {bytes.begin(), bytes.begin() + size}});
    }
    RegCloseKey(key);
    return result == ERROR_NO_MORE_ITEMS ? ERROR_SUCCESS : result;
}

LSTATUS read_ini(const std::wstring& path, std::vector<Value>& values)
{
    if (path.empty()) return ERROR_PATH_NOT_FOUND;
    std::vector<wchar_t> section(65536);
    const auto source = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (source == INVALID_HANDLE_VALUE) return GetLastError();
    SetLastError(ERROR_SUCCESS);
    const auto length = GetPrivateProfileSectionW(iniSection, section.data(), static_cast<DWORD>(section.size()), path.c_str());
    const auto error = GetLastError();
    CloseHandle(source);
    // The profile API returns ERROR_FILE_NOT_FOUND for a missing section in an existing file.
    if (!length && error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND) return error;
    if (length >= section.size() - 2) return ERROR_MORE_DATA;
    for (const auto* entry = section.data(); *entry; entry += wcslen(entry) + 1) {
        const std::wstring_view line(entry);
        const auto delimiter = line.find(L'=');
        if (delimiter == 0 || delimiter == line.npos) return ERROR_BAD_FORMAT;
        Value value{std::wstring(line.substr(0, delimiter)), 0, {}};
        if (!decode(line.substr(delimiter + 1), value)) return ERROR_BAD_FORMAT;
        values.push_back(std::move(value));
    }
    return ERROR_SUCCESS;
}

} // namespace

SettingsStore::SettingsStore(std::wstring registry, std::wstring ini)
    : registry_(std::move(registry)), selector_(registry_ + L"Storage"), ini_(std::move(ini))
{
    DWORD value = 0;
    DWORD size = sizeof(value);
    useIni_ = RegGetValueW(HKEY_CURRENT_USER, selector_.c_str(), useIniName, RRF_RT_REG_DWORD,
                           nullptr, &value, &size) == ERROR_SUCCESS && value == 1;
}

LSTATUS SettingsStore::read(const wchar_t* name, DWORD type, void* data, DWORD* size) const
{
    if (!useIni_) {
        return RegGetValueW(HKEY_CURRENT_USER, registry_.c_str(), name, type, nullptr, data, size);
    }
    if (ini_.empty()) return ERROR_PATH_NOT_FOUND;
    std::vector<wchar_t> text(maxValueBytes * 2 + 8);
    const auto length = GetPrivateProfileStringW(iniSection, name, L"", text.data(),
                                                 static_cast<DWORD>(text.size()), ini_.c_str());
    if (!length) return ERROR_FILE_NOT_FOUND;
    if (length >= text.size() - 1) return ERROR_MORE_DATA;
    Value value;
    if (!decode(std::wstring_view(text.data(), length), value)) return ERROR_BAD_FORMAT;
    if (!(type & registry_flag(value.type))) return ERROR_UNSUPPORTED_TYPE;
    const auto required = static_cast<DWORD>(value.bytes.size());
    if (*size < required) {
        *size = required;
        return ERROR_MORE_DATA;
    }
    *size = required;
    if (required) memcpy(data, value.bytes.data(), required);
    return ERROR_SUCCESS;
}

LSTATUS SettingsStore::write(const wchar_t* name, DWORD type, const void* data, DWORD size) const
{
    if (!useIni_) {
        return RegSetKeyValueW(HKEY_CURRENT_USER, registry_.c_str(), name, type, data, size);
    }
    if (!registry_flag(type) || size > maxValueBytes || (size && !data) ||
        (type == REG_DWORD && size != sizeof(DWORD))) return ERROR_INVALID_PARAMETER;
    const auto text = encode(type, data, size);
    if (text.empty()) return ERROR_INVALID_DATA;
    if (const auto result = prepare_ini(ini_); result != ERROR_SUCCESS) return result;
    return WritePrivateProfileStringW(iniSection, name, text.c_str(), ini_.c_str()) ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

LSTATUS SettingsStore::select(bool useIni)
{
    if (useIni == useIni_) return ERROR_SUCCESS;
    std::vector<Value> values;
    auto result = useIni_ ? read_ini(ini_, values) : read_registry(registry_, values);
    if (result != ERROR_SUCCESS) return result;

    // Keep the source active until the destination and the selector have both been written.
    result = useIni ? delete_ini(ini_) : clear_registry(registry_);
    if (result != ERROR_SUCCESS) return result;
    useIni_ = useIni;
    if (useIni && values.empty()) result = prepare_ini(ini_);
    for (const auto& value : values) {
        if (result != ERROR_SUCCESS) break;
        result = write(value.name.c_str(), value.type, value.bytes.data(), static_cast<DWORD>(value.bytes.size()));
    }
    if (result == ERROR_SUCCESS) {
        const DWORD selection = useIni ? 1 : 0;
        result = RegSetKeyValueW(HKEY_CURRENT_USER, selector_.c_str(), useIniName, REG_DWORD,
                                 &selection, sizeof(selection));
    }
    if (result != ERROR_SUCCESS) useIni_ = !useIni;
    return result;
}

LSTATUS SettingsStore::reset() const
{
    if (!useIni_) return clear_registry(registry_);
    if (const auto result = prepare_ini(ini_); result != ERROR_SUCCESS) return result;
    return WritePrivateProfileStringW(iniSection, nullptr, nullptr, ini_.c_str()) ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

SettingsStore& preferences()
{
    static SettingsStore settings(L"Software\\FreeMagic\\KeyboardA1843", ini_path());
    return settings;
}

bool testSettingsStore()
{
    wchar_t folder[MAX_PATH]{}, temporary[MAX_PATH]{};
    if (!GetTempPathW(ARRAYSIZE(folder), folder) || !GetTempFileNameW(folder, L"fma", 0, temporary)) return false;
    const auto path = std::wstring(temporary) + L".ini";
    const auto key = L"Software\\FreeMagic\\StorageTest" + std::to_wstring(GetCurrentProcessId());
    const auto cleanup = [&] {
        delete_ini(path);
        delete_ini(temporary);
        clear_registry(key);
        clear_registry(key + L"Storage");
    };
    SettingsStore store(key, path);
    SettingsStore inaccessible(key, std::wstring(temporary) + L"\\A1843.ini");
    const wchar_t name[] = L"Йога \"A1843\" ";
    const DWORD value = 15;
    const BYTE binary[] = {0, 1, 0xff, 0};
    const auto verify = [&](const SettingsStore& selected) {
        wchar_t actualName[ARRAYSIZE(name)]{};
        DWORD size = sizeof(actualName);
        if (selected.read(L"Name", RRF_RT_REG_SZ, actualName, &size) != ERROR_SUCCESS ||
            size != sizeof(actualName) || wcscmp(name, actualName)) return false;
        DWORD actualValue = 0;
        size = sizeof(actualValue);
        if (selected.read(L"Power", RRF_RT_REG_DWORD, &actualValue, &size) != ERROR_SUCCESS ||
            actualValue != value) return false;
        BYTE actual[sizeof(binary)]{};
        size = sizeof(actual);
        return selected.read(L"Profile", RRF_RT_REG_BINARY, actual, &size) == ERROR_SUCCESS &&
            size == sizeof(actual) && memcmp(binary, actual, sizeof(actual)) == 0;
    };
    const bool switchedToIni =
        store.write(L"Name", REG_SZ, name, sizeof(name)) == ERROR_SUCCESS &&
        store.write(L"Power", REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS &&
        store.write(L"Profile", REG_BINARY, binary, sizeof(binary)) == ERROR_SUCCESS &&
        inaccessible.select(true) != ERROR_SUCCESS && !inaccessible.uses_ini() && verify(inaccessible) &&
        store.select(true) == ERROR_SUCCESS &&
        SettingsStore(key, path).uses_ini() && verify(store);
    const auto lock = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    const bool rejectedLocked = lock != INVALID_HANDLE_VALUE &&
        store.select(false) == ERROR_SHARING_VIOLATION && store.uses_ini() && SettingsStore(key, path).uses_ini();
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    SettingsStore missing(key, std::wstring(temporary) + L".absent");
    const bool migrated = switchedToIni && rejectedLocked && verify(store) &&
        missing.select(false) == ERROR_FILE_NOT_FOUND && missing.uses_ini() && SettingsStore(key, path).uses_ini() &&
        store.select(false) == ERROR_SUCCESS && !SettingsStore(key, path).uses_ini() && verify(store) &&
        store.select(true) == ERROR_SUCCESS && store.reset() == ERROR_SUCCESS && store.select(false) == ERROR_SUCCESS;
    DWORD size = sizeof(value);
    DWORD actual = 0;
    const bool result = migrated && store.read(L"Power", RRF_RT_REG_DWORD, &actual, &size) == ERROR_FILE_NOT_FOUND;
    cleanup();
    return result;
}

} // namespace free_magic
