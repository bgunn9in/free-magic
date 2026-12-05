#include <windows.h>
#include <winioctl.h>
#include <shellapi.h>
#include <cfgmgr32.h>
#include <powrprof.h>
#include <highlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <oleauto.h>
#include <wbemidl.h>
#include <wrl/client.h>

#include "device_control.h"
#include "key_mapping.h"
#include "keyboard_models.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace free_magic {
namespace {

bool sendKey(WORD key, WORD modifier = 0)
{
    INPUT inputs[4]{};
    UINT count = 0;
    const auto append = [&](WORD vk, DWORD flags) {
        auto& input = inputs[count++];
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = vk;
        input.ki.dwFlags = flags;
    };
    const bool pressModifier = modifier && !(GetAsyncKeyState(modifier) & 0x8000);
    if (pressModifier) {
        append(modifier, 0);
    }
    const DWORD keyFlags = key == VK_NUMLOCK ? KEYEVENTF_EXTENDEDKEY : 0;
    append(key, keyFlags);
    append(key, keyFlags | KEYEVENTF_KEYUP);
    if (pressModifier) {
        append(modifier, KEYEVENTF_KEYUP);
    }
    return SendInput(count, inputs, sizeof(INPUT)) == count;
}

bool launchSystemApp(const wchar_t* name, bool windowsDirectory = false)
{
    wchar_t directory[MAX_PATH];
    const UINT length = windowsDirectory ? GetWindowsDirectoryW(directory, MAX_PATH)
                                         : GetSystemDirectoryW(directory, MAX_PATH);
    if (length && length < MAX_PATH) {
        std::wstring path(directory, length);
        path.append(L"\\").append(name);
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    }
    return false;
}

bool startsWithDeviceId(std::wstring_view id, std::wstring_view prefix)
{
    return id.size() >= prefix.size() &&
        CompareStringOrdinal(id.data(), static_cast<int>(prefix.size()), prefix.data(),
                             static_cast<int>(prefix.size()), TRUE) == CSTR_EQUAL;
}

Transport a1843Transport(std::wstring_view id)
{
    constexpr std::wstring_view usb = L"USB\\VID_05AC&PID_026C&MI_01\\";
    constexpr std::wstring_view bluetooth = L"BTHENUM\\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\\";
    if (id.size() > usb.size() && startsWithDeviceId(id, usb)) return Transport::usb;
    return id.size() > bluetooth.size() && startsWithDeviceId(id, bluetooth) ? Transport::bluetooth : Transport::unknown;
}

KeyboardPresence magicKeyboardFromId(std::wstring_view id)
{
    constexpr std::wstring_view usb = L"USB\\VID_05AC&PID_";
    constexpr std::wstring_view bluetooth = L"BTHENUM\\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&";
    const auto wired = startsWithDeviceId(id, usb);
    if (!wired && !startsWithDeviceId(id, bluetooth)) return {};
    id.remove_prefix(wired ? usb.size() : bluetooth.size());

    for (const auto* model : keyboardModels) {
        if (!startsWithDeviceId(id, model->productId)) continue;
        const auto instance = id.substr(model->productId.size());
        constexpr std::wstring_view usbInterface = L"&MI_01\\";
        if ((instance.size() > 1 && instance.front() == L'\\') ||
            (wired && instance.size() > usbInterface.size() && startsWithDeviceId(instance, usbInterface))) {
            return {model, wired ? Transport::usb : Transport::bluetooth};
        }
    }
    return {};
}

CONFIGRET presentDeviceIds(std::vector<wchar_t>& ids)
{
    CONFIGRET result = CR_BUFFER_SMALL;
    for (int attempt = 0; attempt < 3 && result == CR_BUFFER_SMALL; ++attempt) {
        ULONG length = 0;
        result = CM_Get_Device_ID_List_SizeW(&length, nullptr, CM_GETIDLIST_FILTER_PRESENT);
        if (result != CR_SUCCESS) return result;
        if (!length) return CR_FAILURE;
        ids.resize(length);
        result = CM_Get_Device_ID_ListW(nullptr, ids.data(), length, CM_GETIDLIST_FILTER_PRESENT);
    }
    return result;
}

DWORD pnpCommand(std::wstring_view command, const wchar_t* id)
{
    if (wcschr(id, L'\"')) {
        return ERROR_INVALID_NAME;
    }
    wchar_t directory[MAX_PATH];
    const auto length = GetSystemDirectoryW(directory, ARRAYSIZE(directory));
    if (!length || length >= ARRAYSIZE(directory)) {
        return ERROR_PATH_NOT_FOUND;
    }
    const auto application = std::wstring(directory, length) + L"\\pnputil.exe";
    auto arguments = L"\"" + application + L"\" " + std::wstring(command) + L" \"" + id + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(application.c_str(), arguments.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) {
        return GetLastError();
    }
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD result;
    if (!GetExitCodeProcess(process.hProcess, &result)) {
        result = GetLastError();
    }
    CloseHandle(process.hProcess);
    return result;
}

BOOL CALLBACK adjustMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM direction)
{
    DWORD count = 0;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(monitor, &count) || !count) {
        return TRUE;
    }
    std::vector<PHYSICAL_MONITOR> hardware(count);
    if (GetPhysicalMonitorsFromHMONITOR(monitor, count, hardware.data())) {
        for (const auto& display : hardware) {
            DWORD minimum = 0;
            DWORD current = 0;
            DWORD maximum = 0;
            if (GetMonitorBrightness(display.hPhysicalMonitor, &minimum, &current, &maximum) && minimum < maximum) {
                const auto step = std::max((maximum - minimum) / 10, 1UL);
                const auto next = std::clamp(static_cast<long long>(current) + direction * static_cast<long long>(step),
                                             static_cast<long long>(minimum), static_cast<long long>(maximum));
                SetMonitorBrightness(display.hPhysicalMonitor, static_cast<DWORD>(next));
            }
        }
        DestroyPhysicalMonitors(count, hardware.data());
    }
    return TRUE;
}

bool adjustInternalPanels(int direction)
{
    using Microsoft::WRL::ComPtr;
    using Bstr = std::unique_ptr<wchar_t, decltype(&SysFreeString)>;
    const auto string = [](const wchar_t* text) { return Bstr(SysAllocString(text), SysFreeString); };
    ComPtr<IWbemLocator> locator;
    ComPtr<IWbemServices> service;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&locator))) ||
        FAILED(locator->ConnectServer(string(L"ROOT\\WMI").get(), nullptr, nullptr, nullptr,
                                      WBEM_FLAG_CONNECT_USE_MAX_WAIT, nullptr, nullptr, &service)) ||
        FAILED(CoSetProxyBlanket(service.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                 RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE))) {
        return false;
    }
    ComPtr<IEnumWbemClassObject> panels;
    if (FAILED(service->ExecQuery(string(L"WQL").get(), string(L"SELECT * FROM WmiMonitorBrightness WHERE Active=TRUE").get(),
                                  WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &panels))) {
        return false;
    }
    const auto methodClass = string(L"WmiMonitorBrightnessMethods");
    const auto methodName = string(L"WmiSetBrightness");
    ComPtr<IWbemClassObject> methods, parameters;
    if (FAILED(service->GetObject(methodClass.get(), 0, nullptr, &methods, nullptr)) ||
        FAILED(methods->GetMethod(methodName.get(), 0, &parameters, nullptr))) {
        return false;
    }
    bool adjusted = false;
    for (;;) {
        ComPtr<IWbemClassObject> panel;
        ULONG count = 0;
        if (FAILED(panels->Next(200, 1, &panel, &count)) || !count) {
            break;
        }
        VARIANT current{}, path{};
        if (SUCCEEDED(panel->Get(L"CurrentBrightness", 0, &current, nullptr, nullptr)) && current.vt == VT_UI1 &&
            SUCCEEDED(panel->Get(L"__RELPATH", 0, &path, nullptr, nullptr)) && path.vt == VT_BSTR) {
            if (const auto suffix = wcschr(path.bstrVal, L'.')) {
                const auto target = string((std::wstring(methodClass.get()) + suffix).c_str());
                ComPtr<IWbemClassObject> input;
                if (SUCCEEDED(parameters->SpawnInstance(0, &input))) {
                    VARIANT brightness{}, timeout{};
                    brightness.vt = VT_UI1;
                    brightness.bVal = static_cast<BYTE>(std::clamp(current.bVal + direction * 10, 0, 100));
                    timeout.vt = VT_I4;
                    timeout.lVal = 0;
                    if (SUCCEEDED(input->Put(L"Brightness", 0, &brightness, CIM_UINT8)) &&
                        SUCCEEDED(input->Put(L"Timeout", 0, &timeout, CIM_UINT32))) {
                        adjusted |= SUCCEEDED(service->ExecMethod(target.get(), methodName.get(), 0, nullptr,
                                                                  input.Get(), nullptr, nullptr));
                    }
                }
            }
        }
        VariantClear(&current);
        VariantClear(&path);
    }
    return adjusted;
}

void changeBrightness(int direction)
{
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool adjusted = (SUCCEEDED(com) || com == RPC_E_CHANGED_MODE) && adjustInternalPanels(direction);
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    if (!adjusted) {
        EnumDisplayMonitors(nullptr, nullptr, adjustMonitor, direction);
    }
}

struct BrightnessQueue {
    SRWLOCK lock = SRWLOCK_INIT;
    std::array<int, maxDeviceActions> pending{};
    unsigned first = 0;
    unsigned count = 0;
    bool running = false;

    void push(int direction) {
        AcquireSRWLockExclusive(&lock);
        if (count < pending.size()) {
            pending[(first + count) % pending.size()] = direction;
            ++count;
        }
        if (!running) {
            running = QueueUserWorkItem(run, this, WT_EXECUTELONGFUNCTION) != FALSE;
            if (!running) count = 0;
        }
        ReleaseSRWLockExclusive(&lock);
    }

    static DWORD WINAPI run(void* context) {
        auto& queue = *static_cast<BrightnessQueue*>(context);
        for (;;) {
            AcquireSRWLockExclusive(&queue.lock);
            if (!queue.count) {
                queue.running = false;
                ReleaseSRWLockExclusive(&queue.lock);
                return 0;
            }
            const auto direction = queue.pending[queue.first];
            queue.first = (queue.first + 1) % maxDeviceActions;
            --queue.count;
            ReleaseSRWLockExclusive(&queue.lock);
            try { changeBrightness(direction); } catch (...) {}
        }
    }
};

void sendMedia(WORD key, WORD command = 0)
{
    if (key) {
        sendKey(key);
    } else if (const HWND foreground = GetForegroundWindow()) {
        SendMessageTimeoutW(foreground, WM_APPCOMMAND, reinterpret_cast<WPARAM>(foreground),
                            MAKELPARAM(0, command), SMTO_ABORTIFHUNG, 100, nullptr);
    }
}

void sleepComputer()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return;
    }
    TOKEN_PRIVILEGES privileges{};
    if (LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &privileges.Privileges[0].Luid)) {
        privileges.PrivilegeCount = 1;
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        TOKEN_PRIVILEGES previous{};
        DWORD size = 0;
        if (AdjustTokenPrivileges(token, FALSE, &privileges, sizeof(previous), &previous, &size) &&
            GetLastError() == ERROR_SUCCESS) {
            SetSuspendState(FALSE, FALSE, FALSE);
            AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
        }
    }
    CloseHandle(token);
}

} // namespace

bool enableNumLock()
{
    return (GetKeyState(VK_NUMLOCK) & 1) != 0 || sendKey(VK_NUMLOCK);
}

bool openBluetoothPairing()
{
    return launchSystemApp(L"DevicePairingWizard.exe");
}

bool testKeyboardDeviceTargets()
{
    return a1843Transport(L"usb\\VID_05AC&PID_026C&MI_01\\1") == Transport::usb &&
        a1843Transport(L"BTHENUM\\{00001124-0000-1000-8000-00805f9b34fb}_VID&0001004C_PID&026C\\2") == Transport::bluetooth &&
        a1843Transport(L"USB\\VID_05AC&PID_026C&MI_00\\1") == Transport::unknown &&
        a1843Transport(L"USB\\VID_05AC&PID_026C&MI_010\\1") == Transport::unknown &&
        a1843Transport(L"BTHENUM\\Dev_02FA00000006\\1") == Transport::unknown &&
        a1843Transport(L"USB\\VID_05AC&PID_0267&MI_01\\1") == Transport::unknown &&
        magicKeyboardFromId(L"usb\\vid_05ac&pid_026c\\1").model == &a1843Keyboard &&
        magicKeyboardFromId(L"BTHENUM\\{00001124-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\\2").model == &a1843Keyboard &&
        magicKeyboardFromId(L"USB\\VID_05AC&PID_0267&MI_01\\1").model == &a1644Keyboard &&
        magicKeyboardFromId(L"BTHENUM\\{00001124-0000-1000-8000-00805f9b34fb}_VID&0001004C_PID&0267\\2").model == &a1644Keyboard &&
        !magicKeyboardFromId(L"USB\\VID_05AC&PID_0265\\1").model &&
        !magicKeyboardFromId(L"USB\\VID_05AC&PID_026C1\\1").model &&
        !magicKeyboardFromId(L"USB\\VID_05AC&PID_026C&MI_010\\1").model &&
        !magicKeyboardFromId(L"USB\\VID_1234&PID_026C\\1").model &&
        !magicKeyboardFromId(L"BTHENUM\\{00001200-0000-1000-8000-00805F9B34FB}_VID&0001004C_PID&026C\\2").model;
}

KeyboardPresence detectedMagicKeyboard()
{
    UINT count = 0;
    if (GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST)) != 0 || !count) return {};
    std::vector<RAWINPUTDEVICELIST> devices(count);
    if (GetRawInputDeviceList(devices.data(), &count, sizeof(RAWINPUTDEVICELIST)) == UINT(-1)) return {};
    KeyboardPresence detected;
    for (UINT index = 0; index < count; ++index) {
        const auto& device = devices[index];
        if (device.dwType != RIM_TYPEKEYBOARD) continue;
        wchar_t path[512]{};
        UINT size = ARRAYSIZE(path);
        if (GetRawInputDeviceInfoW(device.hDevice, RIDI_DEVICENAME, path, &size) == UINT(-1)) continue;
        constexpr std::wstring_view prefix = L"\\\\?\\HID#";
        const std::wstring_view name(path);
        if (!startsWithDeviceId(name, prefix)) continue;
        std::wstring id(name.substr(prefix.size()));
        for (auto& ch : id) if (ch == L'#') ch = L'\\';
        const bool wireless = startsWithDeviceId(id, L"{00001124-0000-1000-8000-00805F9B34FB}");
        id.insert(0, wireless ? L"BTHENUM\\" : L"USB\\");
        auto collection = id.find(L"&col");
        if (collection == id.npos) collection = id.find(L"&Col");
        if (collection != id.npos) id.erase(collection, id.find(L'\\', collection) - collection);
        const auto candidate = magicKeyboardFromId(id);
        if (!candidate.model) continue;
        if (candidate.transport == Transport::usb && candidate.model->hasFilter) return candidate;
        if (!detected.model || (candidate.transport == Transport::usb && detected.transport != Transport::usb) ||
            (candidate.transport == detected.transport && candidate.model->hasFilter && !detected.model->hasFilter)) {
            detected = candidate;
        }
    }
    return detected;
}

DWORD recoverA1843(bool reinstall)
{
    std::vector<wchar_t> ids;
    auto config = presentDeviceIds(ids);
    if (config != CR_SUCCESS) {
        return CM_MapCrToWin32Err(config, ERROR_GEN_FAILURE);
    }

    DWORD result = ERROR_NOT_FOUND;
    for (auto* id = ids.data(); *id; id += wcslen(id) + 1) {
        if (a1843Transport(id) == Transport::unknown) {
            continue;
        }
        if (reinstall) {
            DEVINST device, parent;
            wchar_t parentId[MAX_DEVICE_ID_LEN];
            if ((config = CM_Locate_DevNodeW(&device, id, CM_LOCATE_DEVNODE_NORMAL)) != CR_SUCCESS ||
                (config = CM_Get_Parent(&parent, device, 0)) != CR_SUCCESS ||
                (config = CM_Get_Device_IDW(parent, parentId, ARRAYSIZE(parentId), 0)) != CR_SUCCESS) {
                return CM_MapCrToWin32Err(config, ERROR_GEN_FAILURE);
            }
            result = pnpCommand(L"/remove-device", id);
            if (result == ERROR_SUCCESS) {
                result = pnpCommand(L"/scan-devices /instanceid", parentId);
            }
        } else {
            result = pnpCommand(L"/restart-device", id);
        }
        if (result != ERROR_SUCCESS) {
            return result;
        }
    }
    return result;
}

void runWindowsAction(DeviceAction action)
{
    static BrightnessQueue brightness;
    switch (static_cast<ActionKind>(action.kind)) {
    case ActionKind::consumer:
        switch (action.code) {
        case 0x6f: brightness.push(1); break;
        case 0x70: brightness.push(-1); break;
        case 0xb3: sendMedia(0, APPCOMMAND_MEDIA_FAST_FORWARD); break;
        case 0xb4: sendMedia(0, APPCOMMAND_MEDIA_REWIND); break;
        case 0xb5: sendMedia(VK_MEDIA_NEXT_TRACK); break;
        case 0xb6: sendMedia(VK_MEDIA_PREV_TRACK); break;
        case 0xb7: sendMedia(VK_MEDIA_STOP); break;
        case 0xcd: sendMedia(VK_MEDIA_PLAY_PAUSE); break;
        case 0xe2: sendMedia(VK_VOLUME_MUTE); break;
        case 0xe9: sendMedia(VK_VOLUME_UP); break;
        case 0xea: sendMedia(VK_VOLUME_DOWN); break;
        }
        break;
    case ActionKind::system:
        if (action.code == 0x82) {
            sleepComputer();
        }
        break;
    case ActionKind::application:
        switch (static_cast<AppCommand>(action.code)) {
        case AppCommand::task_view: sendKey(VK_TAB, VK_LWIN); break;
        case AppCommand::app_switcher: sendKey(VK_TAB, VK_LMENU); break;
        case AppCommand::lock_workstation: LockWorkStation(); break;
        case AppCommand::copilot: sendKey(L'C', VK_LWIN); break;
        case AppCommand::file_explorer: launchSystemApp(L"explorer.exe", true); break;
        case AppCommand::calculator: launchSystemApp(L"calc.exe"); break;
        case AppCommand::notepad: launchSystemApp(L"notepad.exe"); break;
        case AppCommand::task_manager: launchSystemApp(L"Taskmgr.exe"); break;
        case AppCommand::emoji_picker: sendKey(VK_OEM_PERIOD, VK_LWIN); break;
        case AppCommand::toggle_fn_lock: break;
        }
        break;
    default:
        break;
    }
}

} // namespace free_magic
