#pragma once

#include <windows.h>
#include <winternl.h>

namespace free_magic {

inline ULONG code_integrity_options()
{
    const auto ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    const auto query = reinterpret_cast<decltype(&NtQuerySystemInformation)>(
        GetProcAddress(ntdll, "NtQuerySystemInformation"));
    SYSTEM_CODEINTEGRITY_INFORMATION integrity{sizeof(integrity), 0};
    return query && query(SystemCodeIntegrityInformation, &integrity, sizeof(integrity), nullptr) >= 0
        ? integrity.CodeIntegrityOptions : 0;
}

enum class DriverStart { conflicting_driver, secure_boot, needs_test_mode, ready };

constexpr DriverStart driver_start(bool magicUtilities, bool secureBoot, ULONG integrity)
{
    if (magicUtilities) return DriverStart::conflicting_driver;
    if (integrity & CODEINTEGRITY_OPTION_TESTSIGN) return DriverStart::ready;
    return secureBoot ? DriverStart::secure_boot : DriverStart::needs_test_mode;
}

} // namespace free_magic
