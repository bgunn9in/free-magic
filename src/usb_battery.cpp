#include <windows.h>
#include <cfgmgr32.h>

extern "C" {
#include <hidsdi.h>
}

#include "usb_battery.h"

#include <cwctype>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace free_magic {
namespace {

bool matchesCollection(const wchar_t* path)
{
    const auto raw = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (raw == INVALID_HANDLE_VALUE) {
        return false;
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> device(raw, CloseHandle);
    PHIDP_PREPARSED_DATA data = nullptr;
    if (!HidD_GetPreparsedData(raw, &data)) {
        return false;
    }
    HIDP_CAPS caps{};
    HIDP_VALUE_CAPS usage{};
    USHORT count = 1;
    const bool battery = HidP_GetCaps(data, &caps) == HIDP_STATUS_SUCCESS &&
        caps.UsagePage == 0xff00 && caps.Usage == 0x14 &&
        caps.InputReportByteLength == a1843::bluetoothBatteryReportSize &&
        HidP_GetSpecificValueCaps(HidP_Input, 0x85, 0, 0x65, &usage, &count, data) == HIDP_STATUS_SUCCESS &&
        count == 1 && usage.ReportID == a1843::bluetoothBatteryReportId;
    HidD_FreePreparsedData(data);
    return battery;
}

std::optional<a1843::BluetoothBatteryState> readCollection(const wchar_t* path)
{
    using namespace a1843;
    const auto raw = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (raw == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> device(raw, CloseHandle);
    UCHAR bytes[bluetoothBatteryReportSize]{bluetoothBatteryReportId};
    BluetoothBatteryState battery{};
    if (HidD_GetInputReport(raw, bytes, sizeof(bytes)) && decodeBluetoothBattery(bytes, sizeof(bytes), battery)) {
        return battery;
    }
    return std::nullopt;
}

std::optional<a1843::BluetoothBatteryState> readBattery(std::wstring_view prefix)
{
    GUID hid{};
    HidD_GetHidGuid(&hid);
    ULONG size = 0;
    if (CM_Get_Device_Interface_List_SizeW(&size, &hid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS ||
        size == 0) {
        return std::nullopt;
    }
    std::vector<wchar_t> paths(size);
    if (CM_Get_Device_Interface_ListW(&hid, nullptr, paths.data(), size, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) !=
        CR_SUCCESS) {
        return std::nullopt;
    }
    for (const wchar_t* path = paths.data(); *path; path += wcslen(path) + 1) {
        std::wstring normalized(path);
        for (auto& character : normalized) {
            character = static_cast<wchar_t>(std::towlower(character));
        }
        if (normalized.starts_with(prefix) && normalized.size() > prefix.size() &&
            (normalized[prefix.size()] == L'&' || normalized[prefix.size()] == L'#') && matchesCollection(path)) {
            if (auto battery = readCollection(path)) {
                return battery;
            }
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<a1843::BluetoothBatteryState> readUsbBattery()
{
    return readBattery(L"\\\\?\\hid#vid_05ac&pid_026c&mi_00");
}

std::optional<a1843::BluetoothBatteryState> readBluetoothBattery()
{
    return readBattery(L"\\\\?\\hid#{00001124-0000-1000-8000-00805f9b34fb}_vid&0001004c_pid&026c");
}

} // namespace free_magic
