#include <windows.h>
#include <winioctl.h>
#include "filter_client.h"
#include "usb_battery.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>

using namespace free_magic;
constexpr unsigned long long fixtureAddress = 0x02fa00000006;

constexpr DWORD inputKeys[] = {VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10,
    VK_F11, VK_F12, VK_F13, VK_F14, VK_F15, VK_F16, VK_F17, VK_F18, VK_F19, VK_INSERT, VK_DELETE,
    VK_LCONTROL, VK_LSHIFT, VK_RCONTROL, VK_APPS};
static std::array<bool, ARRAYSIZE(inputKeys)> pressed{};
static std::array<bool, ARRAYSIZE(inputKeys)> released{};

static LRESULT CALLBACK observe_key(int code, WPARAM message, LPARAM details)
{
    if (code == HC_ACTION) {
        const auto& key = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(details);
        for (size_t index = 0; index < ARRAYSIZE(inputKeys); ++index) {
            if (inputKeys[index] != key.vkCode) continue;
            if (!(key.flags & LLKHF_UP)) pressed[index] = true;
            else if (pressed[index]) released[index] = true;
            break;
        }
    }
    return CallNextHookEx(nullptr, code, message, details);
}

bool check_altgr()
{
    const auto previous = GetKeyboardLayout(0);
    const auto window = CreateWindowExW(0, L"EDIT", L"", WS_VISIBLE | WS_OVERLAPPEDWINDOW | ES_MULTILINE,
        CW_USEDEFAULT, CW_USEDEFAULT, 390, 110, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) {
        std::puts("FM_ALTGR_NO_LAYOUT_OR_FOCUS");
        return false;
    }
    SetForegroundWindow(window);
    SetFocus(window);
    LoadKeyboardLayoutW(L"a0000419", KLF_ACTIVATE | KLF_NOTELLSHELL);
    wchar_t layout[KL_NAMELENGTH]{};
    GetKeyboardLayoutNameW(layout);
    bool passed = false;
    if (GetFocus() == window && GetForegroundWindow() == window && _wcsicmp(layout, L"a0000419") == 0) {
        std::puts("FM_ALTGR_READY");
        std::fflush(stdout);
        wchar_t entered[12]{};
        const auto stop = GetTickCount64() + 8000;
        while (GetTickCount64() < stop) {
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            if (GetWindowTextW(window, entered, ARRAYSIZE(entered)) >= 2) break;
            Sleep(10);
        }
        GetKeyboardLayoutNameW(layout);
        passed = _wcsicmp(layout, L"a0000419") == 0 && std::wcscmp(entered, L"\u0443\u20BD") == 0;
        std::printf("FM_ALTGR RESULT=%d CHARACTERS=%04X,%04X LAYOUT=%ls\n", passed,
            unsigned(entered[0]), unsigned(entered[1]), layout);
    } else {
        std::puts("FM_ALTGR_NO_LAYOUT_OR_FOCUS");
    }
    ActivateKeyboardLayout(previous, 0);
    DestroyWindow(window);
    return passed;
}

void watch_transports(FilterClient& filter, const Profile& profile)
{
    const auto stop = GetTickCount64() + 65000;
    int previous = -1;
    bool seenUsb = false, seenDisconnect = false;
    bool wokeBluetooth = false;
    while (GetTickCount64() < stop) {
        filter.refresh();
        const auto devices = filter.poll(profile);
        bool usb = false, bluetooth = false;
        for (const auto& status : devices) {
            usb |= status.transport == Transport::usb;
            bluetooth |= status.transport == Transport::bluetooth && status.bluetoothAddress == fixtureAddress;
        }
        const bool control = filter.canControlBluetooth();
        if (bluetooth && control && !wokeBluetooth) {
            readBluetoothBattery();
            wokeBluetooth = true;
        }
        const bool held = GetAsyncKeyState(VK_LCONTROL) < 0;
        const int current = (usb ? 1 : 0) | (bluetooth ? 2 : 0) | (control ? 4 : 0) | (held ? 8 : 0);
        if (current != previous) {
            std::printf("FM_SWITCH USB=%d BT=%d CONTROL=%d HELD=%d\n", usb, bluetooth, control, held);
            std::fflush(stdout);
            previous = current;
        }
        seenUsb |= usb;
        seenDisconnect |= seenUsb && !usb && !bluetooth;
        if (seenDisconnect && bluetooth && control && !held) return;
        Sleep(100);
    }
}

int main(int argc, char** argv)
{
    const bool slowInput = argc == 3 && _stricmp(argv[2], "--slow-input") == 0;
    if (argc != 2 && !slowInput) return 2;
    const bool altgr = _stricmp(argv[1], "altgr") == 0 || _stricmp(argv[1], "usb-altgr") == 0;
    FilterClient filter;
    Profile profile;
    profile.fnInsert = true;
    profile.extendedActions = 0;
    profile.settings.eject = EjectMode::forward_delete;
    profile.overrides[2] = static_cast<unsigned char>(Modifier::control); // Left Option
    profile.overrides[3] = static_cast<unsigned char>(Modifier::shift); // Left Command
    profile.overrides[6] = static_cast<unsigned char>(Modifier::control); // Right Option
    profile.overrides[8] = static_cast<unsigned char>(Modifier::menu); // Caps Lock
    if (altgr) profile.select_preset(ModifierPreset::windows);
    profile.apply_modifiers();
    if (_stricmp(argv[1], "switch") == 0) {
        watch_transports(filter, profile);
        return 0;
    }
    const bool wired = _stricmp(argv[1], "usb-input") == 0 || _stricmp(argv[1], "usb-altgr") == 0;
    unsigned long long address = 0;
    bool connected = false;
    for (int attempt = 0; attempt < 50 && !connected; ++attempt) {
        filter.refresh();
        for (auto status : filter.poll(profile)) {
            if (status.transport == Transport::bluetooth) address = status.bluetoothAddress;
            if (wired && status.transport == Transport::usb) connected = true;
        }
        if (!wired) connected = address == fixtureAddress && filter.canControlBluetooth();
        if (!connected) Sleep(150);
    }
    // This probe runs only against the synthetic address allocated to the QEMU fixture.
    if (!connected) {
        std::puts("FM_NO_FIXTURE");
        return 1;
    }
    if (altgr) {
        // A battery query resumes the USB-backed Bluetooth radio before input is sent.
        if (!wired) readBluetoothBattery();
        return check_altgr() ? 0 : 1;
    }
    if (_stricmp(argv[1], "controls") == 0) {
        const bool sleep = filter.suspendBluetooth();
        BluetoothRename rename{address, "LabAcceptance"};
        const auto name = filter.renameBluetooth(rename);
        const auto reset = filter.resetBluetooth(address);
        std::printf("FM_CONTROLS SLEEP=%d NAME=%lu RESET=%lu\n", sleep, name, reset);
        return 0;
    }
    if (_stricmp(argv[1], "battery-query") == 0) {
        const auto battery = readBluetoothBattery();
        std::printf("FM_BT_QUERY=%u\n", battery ? battery->percent : unknownBattery);
        return battery && battery->percent == 82 ? 0 : 1;
    }
    if (!wired && _stricmp(argv[1], "input") != 0) return 2;
    // Resume the USB-backed test radio before the fixture sends interrupt reports.
    if (!wired) readBluetoothBattery();
    const auto hook = SetWindowsHookExW(WH_KEYBOARD_LL, observe_key, GetModuleHandleW(nullptr), 0);
    if (!hook) {
        std::printf("FM_KEY_FAILED HOOK=%lu\n", GetLastError());
        return 1;
    }
    std::puts("FM_READY");
    std::fflush(stdout);
    const auto start = GetTickCount64();
    const auto duration = slowInput ? 45000ULL : 10000ULL;
    while (GetTickCount64() - start < duration) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        if (slowInput && std::all_of(released.begin(), released.end(), [](bool observed) { return observed; })) break;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
    }
    UnhookWindowsHookEx(hook);
    bool all = true;
    for (size_t index = 0; index < ARRAYSIZE(inputKeys); ++index) {
        if (!pressed[index] || !released[index] || GetAsyncKeyState(inputKeys[index]) < 0) {
            std::printf("FM_KEY_FAILED VK=%02X DOWN=%d UP=%d\n", inputKeys[index], pressed[index], released[index]);
            all = false;
        }
    }
    unsigned battery = 0xff;
    if (wired) {
        if (const auto reading = readUsbBattery(); reading && reading->charging) battery = reading->percent;
    } else {
        const auto deadline = GetTickCount64() + 6000;
        do {
            for (const auto& status : filter.poll(profile)) {
                if (status.bluetoothAddress == address) battery = status.battery;
            }
            if (battery != unknownBattery) break;
            Sleep(50);
        } while (GetTickCount64() < deadline);
    }
    std::printf("FM_INPUT KEYS=%d BATTERY=%u\n", all, battery);
    return all && battery == (wired ? 61 : 82) ? 0 : 1;
}
