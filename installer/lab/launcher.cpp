#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <exdisp.h>
#include <sddl.h>
#include <shldisp.h>
#include <shlobj.h>
#include <winternl.h>
#include <wrl/client.h>

#include <atomic>
#include <cwchar>
#include <filesystem>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "../../src/command_line.h"
#include "../../src/startup_registration.h"

namespace fs = std::filesystem;

enum class InstallStage { preparing, installing, cleaning };
enum class RelaunchState { disabled, unavailable, ready };

struct RelaunchPlan {
    RelaunchState state = RelaunchState::disabled;
    DWORD desktopProcess = 0;
};

static bool regular_file(const fs::path& file)
{
    const auto attributes = GetFileAttributesW(file.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
        !(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static RelaunchPlan desktop_relaunch_plan()
{
    constexpr RelaunchPlan unavailable{RelaunchState::unavailable};
    DWORD pid = 0;
    GetWindowThreadProcessId(GetShellWindow(), &pid);
    if (!pid) return unavailable;
    const auto process = std::unique_ptr<void, decltype(&CloseHandle)>(
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), CloseHandle);
    HANDLE desktopToken = nullptr;
    if (!process || !OpenProcessToken(process.get(), TOKEN_QUERY, &desktopToken)) return unavailable;
    const auto token = std::unique_ptr<void, decltype(&CloseHandle)>(desktopToken, CloseHandle);
    DWORD size = 0;
    GetTokenInformation(token.get(), TokenUser, nullptr, 0, &size);
    if (!size) return unavailable;
    std::vector<BYTE> user(size);
    PWSTR sid = nullptr;
    if (!GetTokenInformation(token.get(), TokenUser, user.data(), size, &size) ||
        !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, &sid)) return unavailable;
    const auto freeSid = std::unique_ptr<wchar_t, decltype(&LocalFree)>(sid, LocalFree);
    const auto key = std::wstring(sid) + L'\\' + free_magic::startupRunKey;
    const auto startup = RegGetValueW(HKEY_USERS, key.c_str(), free_magic::startupRunValue, RRF_RT_REG_SZ, nullptr, nullptr, &size);
    if (startup == ERROR_FILE_NOT_FOUND || startup == ERROR_PATH_NOT_FOUND || startup == ERROR_UNSUPPORTED_TYPE) return {};
    if (startup != ERROR_SUCCESS) return unavailable;
    TOKEN_ELEVATION elevation{};
    DWORD session = 0, desktopSession = 0;
    if (!GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &size) || elevation.TokenIsElevated ||
        !GetTokenInformation(token.get(), TokenSessionId, &desktopSession, sizeof(desktopSession), &size) ||
        !ProcessIdToSessionId(GetCurrentProcessId(), &session) || session != desktopSession) return unavailable;
    return {RelaunchState::ready, pid};
}

static bool launch_in_desktop(const fs::path& app, DWORD desktopProcess)
{
    if (!regular_file(app) || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return false;
    const bool launched = [&] {
        using Microsoft::WRL::ComPtr;
        ComPtr<IShellWindows> windows;
        if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(windows.GetAddressOf())))) return false;
        VARIANT empty{};
        long handle = 0;
        ComPtr<IDispatch> desktopDispatch;
        if (windows->FindWindowSW(&empty, &empty, SWC_DESKTOP, &handle, SWFO_NEEDDISPATCH,
                desktopDispatch.GetAddressOf()) != S_OK || !desktopDispatch) return false;
        // Ask the desktop shell to launch as the original user, including after UAC with another account.
        ComPtr<IServiceProvider> services;
        ComPtr<IShellBrowser> browser;
        ComPtr<IShellView> view;
        if (FAILED(desktopDispatch.As(&services)) ||
            FAILED(services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(browser.GetAddressOf()))) ||
            FAILED(browser->QueryActiveShellView(view.GetAddressOf()))) return false;
        HWND viewWindow = nullptr;
        DWORD viewProcess = 0, currentProcess = 0;
        if (FAILED(view->GetWindow(&viewWindow))) return false;
        GetWindowThreadProcessId(viewWindow, &viewProcess);
        GetWindowThreadProcessId(GetShellWindow(), &currentProcess);
        if (viewProcess != desktopProcess || currentProcess != desktopProcess) return false;
        ComPtr<IDispatch> background;
        ComPtr<IShellFolderViewDual> folder;
        ComPtr<IDispatch> application;
        ComPtr<IShellDispatch2> shell;
        if (FAILED(view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(background.GetAddressOf()))) ||
            FAILED(background.As(&folder)) ||
            FAILED(folder->get_Application(application.GetAddressOf())) || FAILED(application.As(&shell))) return false;
        const auto file = std::unique_ptr<wchar_t, decltype(&SysFreeString)>(SysAllocString(app.c_str()), SysFreeString);
        const auto args = std::unique_ptr<wchar_t, decltype(&SysFreeString)>(
            SysAllocString(free_magic::afterUpdateArgument), SysFreeString);
        if (!file || !args) return false;
        VARIANT parameters{}, show{};
        parameters.vt = VT_BSTR;
        parameters.bstrVal = args.get();
        show.vt = VT_I4;
        show.lVal = SW_SHOWNORMAL;
        return shell->ShellExecute(file.get(), parameters, empty, empty, show) == S_OK;
    }();
    CoUninitialize();
    return launched;
}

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

static DWORD install(const fs::path& stage, const fs::path& logPath, std::atomic<InstallStage>* progress)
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
    if (progress) progress->store(InstallStage::installing, std::memory_order_relaxed);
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

static DWORD install_bundle(const fs::path& stage, const fs::path& logPath, std::atomic<InstallStage>* progress = nullptr)
{
    DWORD result = ERROR_GEN_FAILURE;
    try { result = install(stage, logPath, progress); } catch (...) {}
    if (progress) progress->store(InstallStage::cleaning, std::memory_order_relaxed);
    std::error_code error;
    fs::remove_all(stage, error);
    return result;
}

struct InstallProgress {
    bool russian;
    RelaunchPlan relaunch;
    std::atomic<InstallStage> stage{InstallStage::preparing};
    std::future<DWORD> work;
    InstallStage displayed = InstallStage::preparing;
    DWORD result = ERROR_GEN_FAILURE;

    const wchar_t* text(const wchar_t* ru, const wchar_t* en) const {
        return russian ? ru : en;
    }

    const wchar_t* instruction(InstallStage step) const {
        switch (step) {
        case InstallStage::installing:
            return text(L"Установка приложения и драйвера…", L"Installing the app and driver…");
        case InstallStage::cleaning:
            return text(L"Завершение установки…", L"Finishing installation…");
        default:
            return text(L"Подготовка к установке…", L"Preparing installation…");
        }
    }

    const wchar_t* success_details() const {
        if (relaunch.state == RelaunchState::ready) {
            return text(L"Free Magic запустится после закрытия установщика.", L"Free Magic will start when you close setup.");
        }
        if (relaunch.state == RelaunchState::unavailable) {
            return text(L"Автоматический запуск недоступен. Откройте Free Magic через меню «Пуск».",
                L"Automatic launch is unavailable. Open Free Magic from Start.");
        }
        return text(L"Закройте установщик и откройте Free Magic через меню «Пуск».",
            L"Close setup, then open Free Magic from Start.");
    }
};

static HRESULT CALLBACK show_install_progress(HWND window, UINT message, WPARAM, LPARAM, LONG_PTR context)
{
    auto& progress = *reinterpret_cast<InstallProgress*>(context);
    if (message == TDN_CREATED) {
        SendMessageW(window, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
        SendMessageW(window, TDM_ENABLE_BUTTON, IDCLOSE, FALSE);
    } else if (message == TDN_BUTTON_CLICKED && progress.work.valid()) {
        return S_FALSE;
    } else if (message == TDN_TIMER && progress.work.valid()) {
        if (progress.work.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            progress.result = progress.work.get();
            const bool installed = progress.result == ERROR_SUCCESS || progress.result == ERROR_SUCCESS_REBOOT_REQUIRED;
            const auto title = installed ? progress.text(L"Free Magic установлена", L"Free Magic is installed")
                : progress.text(L"Установка завершилась с ошибкой", L"Installation failed");
            wchar_t error[256]{};
            const wchar_t* details = progress.success_details();
            if (!installed) {
                std::swprintf(error, ARRAYSIZE(error), progress.text(
                    L"Код ошибки: %lu. Журнал Free Magic Lab Update.log находится в папке Program Files.",
                    L"Error code: %lu. See Free Magic Lab Update.log in Program Files."), progress.result);
                details = error;
            } else if (progress.result == ERROR_SUCCESS_REBOOT_REQUIRED) {
                details = progress.text(L"Перезапустите Windows, чтобы завершить обновление драйвера.",
                    L"Restart Windows to finish updating the driver.");
            }
            SendMessageW(window, TDM_SET_PROGRESS_BAR_MARQUEE, FALSE, 0);
            SendMessageW(window, TDM_SET_MARQUEE_PROGRESS_BAR, FALSE, 0);
            SendMessageW(window, TDM_SET_PROGRESS_BAR_STATE, installed ? PBST_NORMAL : PBST_ERROR, 0);
            SendMessageW(window, TDM_SET_PROGRESS_BAR_POS, 100, 0);
            SendMessageW(window, TDM_SET_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION, reinterpret_cast<LPARAM>(title));
            SendMessageW(window, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, reinterpret_cast<LPARAM>(details));
            SendMessageW(window, TDM_ENABLE_BUTTON, IDCLOSE, TRUE);
        } else {
            const auto step = progress.stage.load(std::memory_order_relaxed);
            if (step != progress.displayed) {
                SendMessageW(window, TDM_SET_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION,
                    reinterpret_cast<LPARAM>(progress.instruction(step)));
                progress.displayed = step;
            }
        }
    }
    return S_OK;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int)
{
    const bool quiet = free_magic::trim_command_line(arguments) == L"--quiet";
    InstallProgress progress{PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN};
    const auto installerTitle = progress.text(L"Установка Free Magic", L"Free Magic setup");
    if (!test_signing_active()) {
        if (!quiet) MessageBoxW(nullptr, progress.text(
            L"Для тестовой сборки нужен тестовый режим Windows с выключенной целостностью памяти.",
            L"Use this installer in a Windows test system with test signing enabled and memory integrity off."),
            installerTitle, MB_OK | MB_ICONINFORMATION);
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
    const auto logPath = base / L"Free Magic Lab Update.log";
    if (quiet) return static_cast<int>(install_bundle(stage, logPath));
    const auto installedApp = base / L"Free Magic A1843" / L"FreeMagic.exe";
    if (regular_file(installedApp)) progress.relaunch = desktop_relaunch_plan();

    bool completionDisplayed = false;
    try {
        progress.work = std::async(std::launch::async, [&] { return install_bundle(stage, logPath, &progress.stage); });
    } catch (...) {
        progress.result = install_bundle(stage, logPath);
    }
    if (progress.work.valid()) {
        TASKDIALOGCONFIG dialog{sizeof(dialog)};
        dialog.dwFlags = TDF_CALLBACK_TIMER | TDF_SHOW_MARQUEE_PROGRESS_BAR;
        dialog.dwCommonButtons = TDCBF_CLOSE_BUTTON;
        dialog.pszWindowTitle = installerTitle;
        dialog.pszMainInstruction = progress.instruction(InstallStage::preparing);
        dialog.pszContent = progress.text(L"Сохранённый профиль и настройки сохранятся.", L"Your saved profile and settings are kept.");
        dialog.pfCallback = show_install_progress;
        dialog.lpCallbackData = reinterpret_cast<LONG_PTR>(&progress);
        TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr);
        completionDisplayed = !progress.work.valid();
        if (!completionDisplayed) progress.result = progress.work.get();
    }

    const auto result = progress.result;
    if (!completionDisplayed && result == ERROR_SUCCESS_REBOOT_REQUIRED) {
        MessageBoxW(nullptr, progress.text(L"Free Magic установлена. Перезапустите Windows, чтобы обновить драйвер.",
            L"Free Magic is installed. Restart Windows to finish updating the driver."), installerTitle, MB_OK | MB_ICONINFORMATION);
    } else if (!completionDisplayed && result) {
        const auto message = L"Free Magic lab setup exited with code " + std::to_wstring(result) +
            L". See Free Magic Lab Update.log in Program Files.";
        MessageBoxW(nullptr, message.c_str(), installerTitle, MB_OK | MB_ICONERROR);
    } else if (!completionDisplayed) {
        MessageBoxW(nullptr, progress.success_details(), installerTitle, MB_OK | MB_ICONINFORMATION);
    }
    if (result == ERROR_SUCCESS && progress.relaunch.state == RelaunchState::ready &&
        !launch_in_desktop(installedApp, progress.relaunch.desktopProcess)) {
        MessageBoxW(nullptr, progress.text(L"Free Magic установлена. Откройте её через меню «Пуск».",
            L"Free Magic is installed. Open it from Start."), installerTitle, MB_OK | MB_ICONINFORMATION);
    }
    return static_cast<int>(result);
}
