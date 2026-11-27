#pragma once

#include "a1843_report.h"
#include "key_usage.h"

namespace free_magic::a1843 {

// shortcut: fixed USB test profile, replace it with the saved profile after validating output on hardware
constexpr bool applyUsbPreview(unsigned char* report, unsigned long size) noexcept
{
    if (!isKeyboardReport(report, size) || report[2] != 0) {
        return false;
    }

    constexpr unsigned slots = specialKeyByte - firstKeyByte;
    unsigned char keys[slots]{};
    unsigned count = 0;
    bool overflow = false;
    const auto add = [&](Key key) {
        const auto usage = static_cast<unsigned char>(key);
        for (unsigned i = 0; i < count; ++i) {
            if (keys[i] == usage) {
                return;
            }
        }
        if (count == slots) {
            overflow = true;
        } else {
            keys[count++] = usage;
        }
    };

    for (unsigned index = firstKeyByte; index < specialKeyByte; ++index) {
        const auto usage = report[index];
        if (usage == 0) {
            continue;
        }
        if (usage <= 3) {
            return false;
        }
        const auto key = static_cast<Key>(usage);
        add(isKeypadEqual(key) ? Key::equal : key == Key::clear ? Key::num_lock : standardExtendedKey(key));
    }
    const auto special = report[specialKeyByte];
    if (special & fnMask) {
        add(Key::insert);
    }
    if (special & ejectMask) {
        add(Key::print_screen);
    }

    constexpr unsigned alt = 0x44;
    constexpr unsigned command = 0x88;
    const unsigned modifiers = report[modifierByte];
    report[modifierByte] = static_cast<unsigned char>((modifiers & ~(alt | command)) |
        ((modifiers & alt) << 1) | ((modifiers & command) >> 1));
    for (unsigned index = 0; index < slots; ++index) {
        report[firstKeyByte + index] = overflow ? 1 : keys[index];
    }
    report[specialKeyByte] = 0;
    return true;
}

} // namespace free_magic::a1843
