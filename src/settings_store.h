#pragma once

#include <windows.h>

#include <string>

namespace free_magic {

class SettingsStore {
public:
    SettingsStore(std::wstring registry, std::wstring ini);

    bool uses_ini() const { return useIni_; }
    LSTATUS read(const wchar_t* name, DWORD type, void* data, DWORD* size) const;
    LSTATUS write(const wchar_t* name, DWORD type, const void* data, DWORD size) const;
    LSTATUS select(bool useIni);
    LSTATUS reset() const;

private:
    std::wstring registry_;
    std::wstring selector_;
    std::wstring ini_;
    bool useIni_ = false;
};

SettingsStore& preferences();
bool testSettingsStore();

} // namespace free_magic
