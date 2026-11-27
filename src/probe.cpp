#include <windows.h>
#include <cfgmgr32.h>
#include <setupapi.h>

extern "C" {
#include <hidsdi.h>
}

#include <cstddef>
#include <cwctype>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "a1843_report.h"
#include "usb_battery.h"
#include "usb_probe.h"

namespace {

std::wstring_view identify(std::wstring_view path)
{
    std::wstring id(path);
    for (wchar_t& ch : id) {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }

    std::wstring_view hardwareId;
    for (std::wstring_view prefix : {L"\\\\?\\hid#", L"hid\\", L"usb\\", L"bthenum\\"}) {
        if (id.starts_with(prefix)) {
            hardwareId = std::wstring_view(id).substr(prefix.size());
            break;
        }
    }

    const auto matches = [hardwareId](std::wstring_view model) {
        return hardwareId.starts_with(model) &&
            (hardwareId.size() == model.size() ||
             std::wstring_view(L"&\\#").find(hardwareId[model.size()]) != std::wstring_view::npos);
    };
    constexpr std::wstring_view usbModel = L"vid_05ac&pid_026c";
    if (matches(usbModel)) {
        const std::wstring_view suffix = hardwareId.substr(usbModel.size());
        if (suffix.starts_with(L"&mi_00")) {
            return L"USB MI_00";
        }
        if (suffix.starts_with(L"&mi_01")) {
            return L"USB MI_01";
        }
        return L"USB";
    }
    if (matches(L"{00001124-0000-1000-8000-00805f9b34fb}_vid&0001004c_pid&026c")) {
        return L"Bluetooth Classic HID";
    }
    return {};
}

bool testIdentification()
{
    return identify(L"\\\\?\\HID#VID_05AC&PID_026C&MI_01&Col01#instance") == L"USB MI_01" &&
        identify(L"USB\\VID_05AC&PID_026C&MI_00\\instance") == L"USB MI_00" &&
        identify(L"BTHENUM\\{00001124-0000-1000-8000-00805f9b34fb}_VID&0001004C_PID&026C\\instance") ==
            L"Bluetooth Classic HID" &&
        identify(L"HID\\VID_05AC&PID_026C1").empty() &&
        identify(L"HID\\VID_0987&PID_026C").empty() &&
        identify(L"HID\\VID_05AC&PID_029F").empty();
}

template <typename Capability>
void printCapability(const wchar_t* kind, const Capability& cap)
{
    std::wcout << L"      " << kind << L" report " << static_cast<unsigned>(cap.ReportID)
               << std::hex << L" page 0x" << cap.UsagePage << L" usage 0x";
    if (cap.IsRange) {
        std::wcout << cap.Range.UsageMin << L"-0x" << cap.Range.UsageMax;
    } else {
        std::wcout << cap.NotRange.Usage;
    }
    std::wcout << std::dec << L"\n";
}

void printSyntheticKey(PHIDP_PREPARSED_DATA data, USHORT bytes, USAGE page, USAGE usage)
{
    std::vector<char> neutral(bytes);
    constexpr UCHAR keyboardReportId = 1;
    if (HidP_InitializeReportForID(HidP_Input, keyboardReportId, data, neutral.data(), bytes) != HIDP_STATUS_SUCCESS) {
        return;
    }
    auto report = neutral;
    USAGE key = usage;
    ULONG count = 1;
    const NTSTATUS status = HidP_SetUsages(HidP_Input, page, 0, &key, &count, data, report.data(), bytes);

    std::wcout << L"      Synthetic report 1, usage 0x" << std::hex << page << L":0x" << usage;
    if (status != HIDP_STATUS_SUCCESS) {
        std::wcout << L" status 0x" << status << std::dec << L"\n";
        return;
    }
    for (size_t i = 1; i < report.size(); ++i) {
        if (report[i] != neutral[i]) {
            std::wcout << std::dec << L" byte[" << i << L"] = 0x" << std::hex
                       << static_cast<unsigned>(static_cast<unsigned char>(report[i]));
        }
    }
    std::wcout << std::dec << L"\n";
}

void printCapabilities(HANDLE device)
{
    PHIDP_PREPARSED_DATA preparsed = nullptr;
    if (!HidD_GetPreparsedData(device, &preparsed)) {
        const DWORD error = GetLastError();
        std::wcout << L"    HidD_GetPreparsedData error " << error << L"\n";
        return;
    }
    const auto freePreparsed = [](PHIDP_PREPARSED_DATA data) { HidD_FreePreparsedData(data); };
    const std::unique_ptr<_HIDP_PREPARSED_DATA, decltype(freePreparsed)> data(preparsed, freePreparsed);
    HIDP_CAPS caps{};
    if (const NTSTATUS status = HidP_GetCaps(data.get(), &caps); status != HIDP_STATUS_SUCCESS) {
        std::wcout << L"    HidP_GetCaps status 0x" << std::hex << status << std::dec << L"\n";
        return;
    }
    std::wcout << std::hex << L"    Top-level usage 0x" << caps.UsagePage << L":0x" << caps.Usage << std::dec
               << L" | report bytes input=" << caps.InputReportByteLength
               << L" output=" << caps.OutputReportByteLength << L" feature=" << caps.FeatureReportByteLength << L"\n";

    const auto report = [&data](HIDP_REPORT_TYPE type, const wchar_t* name, USHORT buttonCount, USHORT valueCount) {
        if (buttonCount) {
            std::vector<HIDP_BUTTON_CAPS> buttons(buttonCount);
            if (HidP_GetButtonCaps(type, buttons.data(), &buttonCount, data.get()) == HIDP_STATUS_SUCCESS) {
                for (USHORT i = 0; i < buttonCount; ++i) {
                    printCapability(name, buttons[i]);
                }
            }
        }
        if (valueCount) {
            std::vector<HIDP_VALUE_CAPS> values(valueCount);
            if (HidP_GetValueCaps(type, values.data(), &valueCount, data.get()) == HIDP_STATUS_SUCCESS) {
                for (USHORT i = 0; i < valueCount; ++i) {
                    printCapability(name, values[i]);
                }
            }
        }
    };
    report(HidP_Input, L"input", caps.NumberInputButtonCaps, caps.NumberInputValueCaps);
    report(HidP_Output, L"output", caps.NumberOutputButtonCaps, caps.NumberOutputValueCaps);
    report(HidP_Feature, L"feature", caps.NumberFeatureButtonCaps, caps.NumberFeatureValueCaps);
    if (caps.UsagePage == 0x01 && caps.Usage == 0x06 && caps.InputReportByteLength > 0) {
        printSyntheticKey(data.get(), caps.InputReportByteLength, 0x07, 0xe1); // Left Shift
        printSyntheticKey(data.get(), caps.InputReportByteLength, 0x07, 0x3a); // F1
        printSyntheticKey(data.get(), caps.InputReportByteLength, 0x0c, 0xb8); // Eject
        printSyntheticKey(data.get(), caps.InputReportByteLength, 0xff, 0x03); // Apple Fn candidate
    }
}

bool isBluetoothBatteryCollection(HANDLE device)
{
    PHIDP_PREPARSED_DATA data = nullptr;
    if (!HidD_GetPreparsedData(device, &data)) {
        return false;
    }
    HIDP_CAPS caps{};
    HIDP_VALUE_CAPS charge{};
    USHORT count = 1;
    const bool battery = HidP_GetCaps(data, &caps) == HIDP_STATUS_SUCCESS &&
        caps.UsagePage == 0xff00 && caps.Usage == 0x14 &&
        caps.InputReportByteLength == free_magic::a1843::bluetoothBatteryReportSize &&
        HidP_GetSpecificValueCaps(HidP_Input, 0x85, 0, 0x65, &charge, &count, data) == HIDP_STATUS_SUCCESS &&
        count == 1 && charge.ReportID == free_magic::a1843::bluetoothBatteryReportId;
    HidD_FreePreparsedData(data);
    return battery;
}

void readBluetoothBattery(const wchar_t* path)
{
    using namespace free_magic::a1843;
    const HANDLE raw = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (raw == INVALID_HANDLE_VALUE) {
        std::wcout << L"  Battery collection read open error " << GetLastError() << L"\n";
        return;
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> handle(raw, CloseHandle);
    const std::unique_ptr<void, decltype(&CloseHandle)> ready(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    if (!ready) {
        std::wcout << L"  Battery read event error " << GetLastError() << L"\n";
        return;
    }

    OVERLAPPED transfer{};
    transfer.hEvent = ready.get();
    UCHAR report[bluetoothBatteryReportSize]{};
    DWORD bytes = 0;
    if (!ReadFile(raw, report, sizeof(report), &bytes, &transfer)) {
        if (DWORD error = GetLastError(); error != ERROR_IO_PENDING) {
            std::wcout << L"  Battery read error " << error << L"\n";
            return;
        }
        if (!GetOverlappedResultEx(raw, &transfer, &bytes, 1500, FALSE)) {
            const DWORD error = GetLastError();
            CancelIoEx(raw, &transfer);
            GetOverlappedResult(raw, &transfer, &bytes, TRUE);
            if (error == WAIT_TIMEOUT) {
                std::wcout << L"  No battery report received in 1500 ms\n";
            } else {
                std::wcout << L"  Battery read error " << error << L"\n";
            }
            return;
        }
    }
    BluetoothBatteryState state{};
    if (decodeBluetoothBattery(report, bytes, state)) {
        std::wcout << L"  Battery " << state.percent << L"%, charging=" << (state.charging ? L"yes" : L"no")
                   << L", fully charged=" << (state.fullyCharged ? L"yes" : L"no") << L"\n";
    } else {
        std::wcout << L"  Battery report has an unsupported format or charge value\n";
    }
}

void probeHid(bool batteryOnly = false)
{
    GUID hidGuid{};
    HidD_GetHidGuid(&hidGuid);
    const HDEVINFO interfaces = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (interfaces == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        std::wcout << L"SetupDiGetClassDevsW error " << error << L"\n";
        return;
    }
    const std::unique_ptr<void, decltype(&SetupDiDestroyDeviceInfoList)>
        ownedInterfaces(interfaces, SetupDiDestroyDeviceInfoList);

    std::wcout << (batteryOnly ? L"A1843 Bluetooth battery\n" : L"Present HID interfaces\n");
    unsigned matches = 0;
    for (DWORD i = 0;; ++i) {
        SP_DEVICE_INTERFACE_DATA entry{};
        entry.cbSize = sizeof(entry);
        if (!SetupDiEnumDeviceInterfaces(interfaces, nullptr, &hidGuid, i, &entry)) {
            if (const DWORD error = GetLastError(); error != ERROR_NO_MORE_ITEMS) {
                std::wcout << L"  SetupDiEnumDeviceInterfaces error " << error << L"\n";
            }
            break;
        }

        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(interfaces, &entry, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) {
            continue;
        }
        const auto storage = std::make_unique<std::byte[]>(size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.get());
        detail->cbSize = sizeof(*detail);
        if (!SetupDiGetDeviceInterfaceDetailW(interfaces, &entry, detail, size, nullptr, nullptr)) {
            continue;
        }
        const auto transport = identify(detail->DevicePath);
        if (transport.empty() || (batteryOnly && transport != L"Bluetooth Classic HID")) {
            continue;
        }

        constexpr DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
        const HANDLE metadata = CreateFileW(detail->DevicePath, 0, share, nullptr, OPEN_EXISTING, 0, nullptr);
        if (batteryOnly) {
            if (metadata != INVALID_HANDLE_VALUE) {
                const bool battery = isBluetoothBatteryCollection(metadata);
                CloseHandle(metadata);
                if (battery) {
                    ++matches;
                    readBluetoothBattery(detail->DevicePath);
                }
            }
            continue;
        }
        std::wcout << L"  #" << ++matches << L" " << transport << L"\n";
        if (metadata == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            std::wcout << L"    Metadata open error " << error << L"\n";
        } else {
            printCapabilities(metadata);
            CloseHandle(metadata);
        }

        const HANDLE read = CreateFileW(detail->DevicePath, GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
        if (read == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            std::wcout << L"    Read open error " << error << L"\n";
        } else {
            std::wcout << L"    Read open succeeded\n";
            CloseHandle(read);
        }
    }
    if (matches == 0) {
        std::wcout << (batteryOnly ? L"  Battery HID collection is not exposed by the active Windows stack\n"
                                 : L"  No matching A1843 collection\n");
    }
}

void probeRawInput()
{
    std::wcout << L"Raw Input device inventory\n";
    std::vector<RAWINPUTDEVICELIST> devices;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        UINT count = 0;
        if (GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST)) == UINT(-1)) {
            const DWORD error = GetLastError();
            std::wcout << L"  GetRawInputDeviceList size error " << error << L"\n";
            return;
        }
        devices.resize(count);
        if (devices.empty()) {
            break;
        }
        const UINT filled = GetRawInputDeviceList(devices.data(), &count, sizeof(RAWINPUTDEVICELIST));
        if (filled != UINT(-1)) {
            devices.resize(filled);
            break;
        }
        const DWORD error = GetLastError();
        if (error != ERROR_INSUFFICIENT_BUFFER || attempt != 0) {
            std::wcout << L"  GetRawInputDeviceList error " << error << L"\n";
            return;
        }
    }
    unsigned matches = 0;
    for (const auto& device : devices) {
        UINT chars = 0;
        if (GetRawInputDeviceInfoW(device.hDevice, RIDI_DEVICENAME, nullptr, &chars) == UINT(-1) || chars == 0) {
            continue;
        }
        std::wstring path(static_cast<size_t>(chars) + 1, L'\0');
        if (GetRawInputDeviceInfoW(device.hDevice, RIDI_DEVICENAME, path.data(), &chars) == UINT(-1)) {
            continue;
        }
        const auto transport = identify(path.c_str());
        if (!transport.empty()) {
            std::wcout << L"  #" << ++matches << L" " << transport;
            RID_DEVICE_INFO info{};
            UINT bytes = info.cbSize = sizeof(info);
            if (GetRawInputDeviceInfoW(device.hDevice, RIDI_DEVICEINFO, &info, &bytes) != UINT(-1)) {
                if (info.dwType == RIM_TYPEKEYBOARD) {
                    std::wcout << L" | keyboard";
                } else if (info.dwType == RIM_TYPEHID) {
                    std::wcout << std::hex << L" | raw HID usage 0x" << info.hid.usUsagePage
                               << L":0x" << info.hid.usUsage << std::dec;
                }
            }
            std::wcout << L"\n";
        }
    }
    if (matches == 0) {
        std::wcout << L"  No matching A1843 device in this session\n";
    }
}

void printPnpProperty(HDEVINFO devices, SP_DEVINFO_DATA& entry, DWORD property, const wchar_t* name)
{
    wchar_t values[256]{};
    DWORD type = 0;
    const DWORD bytes = sizeof(values) - sizeof(values[0]);
    if (!SetupDiGetDeviceRegistryPropertyW(devices, &entry, property, &type,
                                           reinterpret_cast<PBYTE>(values), bytes, nullptr)) {
        if (const DWORD error = GetLastError(); error != ERROR_INVALID_DATA) {
            std::wcout << L"    " << name << L" error " << error << L"\n";
        }
        return;
    }
    if (type == REG_SZ || type == REG_MULTI_SZ) {
        for (const wchar_t* value = values; value < values + 255 && *value;) {
            const std::wstring_view item(value);
            std::wcout << L"    " << name << L" " << item << L"\n";
            value += item.size() + 1;
        }
    }
}

void probePnp(bool describeUsb = false)
{
    std::wcout << L"Present PnP transport nodes\n";
    const HDEVINFO devices = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (devices == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        std::wcout << L"  SetupDiGetClassDevsW error " << error << L"\n";
        return;
    }
    const std::unique_ptr<void, decltype(&SetupDiDestroyDeviceInfoList)>
        ownedDevices(devices, SetupDiDestroyDeviceInfoList);

    unsigned matches = 0;
    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA entry{};
        entry.cbSize = sizeof(entry);
        if (!SetupDiEnumDeviceInfo(devices, i, &entry)) {
            if (const DWORD error = GetLastError(); error != ERROR_NO_MORE_ITEMS) {
                std::wcout << L"  SetupDiEnumDeviceInfo error " << error << L"\n";
            }
            break;
        }

        wchar_t instanceId[MAX_DEVICE_ID_LEN]{};
        if (!SetupDiGetDeviceInstanceIdW(devices, &entry, instanceId, MAX_DEVICE_ID_LEN, nullptr)) {
            continue;
        }
        const std::wstring_view path(instanceId);
        if (path.starts_with(L"USB\\") || path.starts_with(L"BTHENUM\\")) {
            if (const auto transport = identify(path); !transport.empty()) {
                std::wcout << L"  #" << ++matches << L" " << transport << L"\n";
                printPnpProperty(devices, entry, SPDRP_SERVICE, L"Service");
                printPnpProperty(devices, entry, SPDRP_LOWERFILTERS, L"Lower filter");
                if (describeUsb && transport == L"USB") {
                    DWORD port = 0;
                    DWORD type = 0;
                    DWORD size = 0;
                    if (SetupDiGetDeviceRegistryPropertyW(devices, &entry, SPDRP_ADDRESS, &type,
                            reinterpret_cast<PBYTE>(&port), sizeof(port), &size) &&
                        type == REG_DWORD && size == sizeof(port) && port != 0) {
                        probeUsbConfiguration(entry.DevInst, port);
                    } else {
                        std::wcout << L"    USB port unavailable\n";
                    }
                }
            }
        }
    }
    if (matches == 0) {
        std::wcout << L"  No matching A1843 transport node\n";
    }
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") {
        return testIdentification() && testUsbConfiguration() ? 0 : 1;
    }
    if (argc == 2 && std::wstring_view(argv[1]) == L"--usb-descriptors") {
        probePnp(true);
        return 0;
    }
    if (argc == 2 && std::wstring_view(argv[1]) == L"--bluetooth-battery") {
        probeHid(true);
        return 0;
    }
    if (argc == 2 && std::wstring_view(argv[1]) == L"--usb-battery") {
        if (const auto battery = free_magic::readUsbBattery()) {
            std::wcout << L"A1843 USB Battery " << battery->percent << L"%, charging="
                       << (battery->charging ? L"yes" : L"no") << L", fully charged="
                       << (battery->fullyCharged ? L"yes" : L"no") << L"\n";
            return 0;
        }
        std::wcout << L"A1843 USB battery report unavailable\n";
        return 1;
    }
    if (argc != 1) {
        std::wcerr << L"Usage: free_magic_probe [--usb-descriptors | --usb-battery | --bluetooth-battery | --self-test]\n";
        return 2;
    }
    probePnp();
    probeHid();
    probeRawInput();
    return 0;
}
