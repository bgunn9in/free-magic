#pragma once

namespace free_magic::a1843 {

inline constexpr unsigned keyboardReportId = 1;
inline constexpr unsigned keyboardReportSize = 10;
inline constexpr unsigned modifierByte = 1;
inline constexpr unsigned firstKeyByte = 3;
inline constexpr unsigned specialKeyByte = 9;
inline constexpr unsigned ejectMask = 0x01;
inline constexpr unsigned fnMask = 0x02;

constexpr bool isKeyboardReport(const unsigned char* bytes, unsigned long size) noexcept
{
    return bytes != nullptr && size == keyboardReportSize && bytes[0] == keyboardReportId &&
        (bytes[specialKeyByte] & ~(ejectMask | fnMask)) == 0;
}

inline constexpr unsigned hidpInputHeader = 0xa1;
inline constexpr unsigned char bluetoothSuspendReport[]{0x53, 0x40, 0x01};
inline constexpr unsigned char bluetoothResetReport[]{0x53, 0x42, 0x01};
inline constexpr unsigned char bluetoothRenameHeader[]{0x53, 0x55};

constexpr const unsigned char* hidpInputReport(const unsigned char* bytes, unsigned long size) noexcept
{
    return bytes != nullptr && size > 1 && bytes[0] == hidpInputHeader ? bytes + 1 : nullptr;
}

enum class HidpPower : unsigned char { none, suspend, resume };

constexpr HidpPower hidpPowerCommand(const unsigned char* bytes, unsigned long size) noexcept
{
    if (!bytes || size != 1) {
        return HidpPower::none;
    }
    switch (bytes[0]) {
    case 0x13: return HidpPower::suspend;
    case 0x14: return HidpPower::resume;
    default: return HidpPower::none;
    }
}

inline constexpr unsigned bluetoothBatteryReportId = 0x90;
inline constexpr unsigned bluetoothBatteryReportSize = 3;

struct BluetoothBatteryState {
    unsigned percent;
    bool charging;
    bool fullyCharged;
};

constexpr bool decodeBluetoothBattery(const unsigned char* bytes, unsigned long size,
                                      BluetoothBatteryState& state) noexcept
{
    if (bytes == nullptr || size != bluetoothBatteryReportSize || bytes[0] != bluetoothBatteryReportId ||
        bytes[2] > 100) {
        return false;
    }
    state = {bytes[2], (bytes[1] & 0x02) != 0, (bytes[1] & 0x04) != 0};
    return true;
}

constexpr bool decodeHidpBattery(const unsigned char* packet, unsigned long size,
                                 BluetoothBatteryState& state) noexcept
{
    const auto* report = hidpInputReport(packet, size);
    if (report && size == bluetoothBatteryReportSize + 2 && report[0] == 0xf0) {
        return decodeBluetoothBattery(report + 1, size - 2, state);
    }
    return report && decodeBluetoothBattery(report, size - 1, state);
}

} // namespace free_magic::a1843
