#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <winternl.h>

#include <filesystem>
#include <string>
#include <string_view>

#include "../../src/command_line.h"

namespace fs = std::filesystem;

static bool test_signing_active()
{
    const auto ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return false;
    const auto query = reinterpret_cast<decltype(&NtQuerySystemInformation)>(
        GetProcAddress(ntdll, "NtQuerySystemInformation"));
    SYSTEM_CODEINTEGRITY_INFORMATION integrity{sizeof(integrity), 0};
    return query && query(SystemCodeIntegrityInformation, &integrity, sizeof(integrity), nullptr) >= 0 &&
        (integrity.CodeIntegrityOptions & CODEINTEGRITY_OPTION_TESTSIGN) &&
        !(integrity.CodeIntegrityOptions & CODEINTEGRITY_OPTION_HVCI_KMCI_ENABLED);
}

static bool extract(WORD id, const fs::path& path)
{
    const HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!resource) return false;
    const HGLOBAL data = LoadResource(nullptr, resource);
    const DWORD size = SizeofResource(nullptr, resource);
    const void* bytes = data ? LockResource(data) : nullptr;
    if (!bytes || !size) return false;
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, bytes, size, &written, nullptr) && written == size;
    CloseHandle(file);
    return ok;
}

static DWORD install(const fs::path& stage, const fs::path& logPath)
{
    const wchar_t* files[] = {
        L"FreeMagic.exe", L"Setup.ps1", L"Version.txt", L"Driver\\FreeMagicFilter.inf",
        L"Driver\\FreeMagicFilter.cat", L"Driver\\FreeMagicFilter.sys", L"Driver\\FreeMagic-Test.cer",
    };
    if (!CreateDirectoryW((stage / L"Driver").c_str(), nullptr)) return 1;
    for (WORD i = 0; i < ARRAYSIZE(files); ++i) {
        if (!extract(101 + i, stage / files[i])) return 2;
    }

    wchar_t system[MAX_PATH]{};
    const UINT length = GetSystemDirectoryW(system, ARRAYSIZE(system));
    if (!length || length >= ARRAYSIZE(system)) return 3;
    const auto powershell = fs::path(system) / L"WindowsPowerShell\\v1.0\\powershell.exe";
    auto command = L"\"" + powershell.native() +
        L"\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" +
        (stage / L"Setup.ps1").native() + L"\" -Lab";

    SECURITY_ATTRIBUTES attributes{sizeof(attributes), nullptr, TRUE};
    const HANDLE log = CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &attributes,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) return 4;
    const HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (input == INVALID_HANDLE_VALUE) {
        CloseHandle(log);
        return 5;
    }

    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input;
    startup.hStdOutput = log;
    startup.hStdError = log;
    PROCESS_INFORMATION process{};
    const BOOL created = CreateProcessW(powershell.c_str(), command.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, stage.c_str(), &startup, &process);
    CloseHandle(input);
    CloseHandle(log);
    if (!created) return 6;
    CloseHandle(process.hThread);
    DWORD result = 7;
    if (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0) {
        GetExitCodeProcess(process.hProcess, &result);
    }
    CloseHandle(process.hProcess);
    return result;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int)
{
    const bool quiet = free_magic::trim_command_line(arguments) == L"--quiet";
    if (!test_signing_active()) {
        if (!quiet) MessageBoxW(nullptr, L"Use this installer in a Windows test system with test signing enabled "
            L"and memory integrity off.", L"Free Magic lab setup", MB_OK | MB_ICONINFORMATION);
        return 10;
    }
    GUID id{};
    wchar_t suffix[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, suffix, ARRAYSIZE(suffix))) return 11;
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &folder))) return 12;
    const fs::path base(folder);
    CoTaskMemFree(folder);
    const auto stage = base / (std::wstring(L"Free Magic QA ") + suffix);
    if (!CreateDirectoryW(stage.c_str(), nullptr)) return 13;
    const DWORD result = install(stage, base / L"Free Magic Lab Update.log");
    std::error_code error;
    fs::remove_all(stage, error);
    if (!quiet && result == 3010) {
        MessageBoxW(nullptr, L"Free Magic is installed. Restart Windows to finish updating the driver.",
            L"Free Magic lab setup", MB_OK | MB_ICONINFORMATION);
    } else if (!quiet && result) {
        const auto message = L"Free Magic lab setup exited with code " + std::to_wstring(result) +
            L". See Free Magic Lab Update.log in Program Files.";
        MessageBoxW(nullptr, message.c_str(), L"Free Magic lab setup", MB_OK | MB_ICONERROR);
    }
    return static_cast<int>(result);
}
