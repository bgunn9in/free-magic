#pragma once

namespace free_magic {

// This interface carries settings, status, and one-shot commands. It has no raw keyboard input.
inline constexpr GUID filterInterface{0x4754b025, 0xb552, 0x4061, {0xa8, 0x12, 0x62, 0xc3, 0xae, 0x67, 0x14, 0x92}};
inline constexpr unsigned long exchangeProfile = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED,
                                                           FILE_READ_ACCESS | FILE_WRITE_ACCESS);
inline constexpr unsigned long suspendBluetoothKeyboard = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED,
                                                                      FILE_READ_ACCESS | FILE_WRITE_ACCESS);
inline constexpr unsigned long renameBluetoothKeyboard = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED,
                                                                     FILE_READ_ACCESS | FILE_WRITE_ACCESS);
inline constexpr unsigned long resetBluetoothKeyboard = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x803, METHOD_BUFFERED,
                                                                    FILE_READ_ACCESS | FILE_WRITE_ACCESS);

struct BluetoothRename {
    unsigned long long address;
    unsigned char utf8Name[64];
};
static_assert(sizeof(BluetoothRename) == 72);

enum class Transport : unsigned char { unknown, usb, bluetooth };
inline constexpr unsigned maxDeviceActions = 32;

struct DeviceAction {
    unsigned short kind;
    unsigned short code;
};

struct DeviceStatus {
    unsigned version;
    Transport transport;
    unsigned char battery;
    unsigned char batteryFlags;
    unsigned char actionCount;
    DeviceAction actions[maxDeviceActions];
    unsigned long long bluetoothAddress;
};

inline constexpr unsigned deviceProtocolVersion = 2;
inline constexpr unsigned char unknownBattery = 0xff;
static_assert(sizeof(DeviceStatus) == 144);

} // namespace free_magic
