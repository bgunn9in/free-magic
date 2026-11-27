#pragma once

#include "a1843_report.h"

#include <optional>

namespace free_magic {
std::optional<a1843::BluetoothBatteryState> readUsbBattery();
std::optional<a1843::BluetoothBatteryState> readBluetoothBattery();
}
