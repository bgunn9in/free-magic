#pragma once

namespace free_magic {

enum class BatteryAlert : unsigned char { none, critical, low, recharged };

struct BatteryPreferences {
    unsigned char enabled = 1;
    unsigned char critical = 5;
    unsigned char low = 10;
    unsigned char recharged = 100;
    unsigned char dialogs = 0;
    unsigned char notifications = 7;

    constexpr bool valid() const {
        return enabled <= 1 && critical <= low && low < recharged && recharged <= 100 &&
            dialogs <= 7 && notifications <= 7;
    }

    constexpr BatteryAlert classify(unsigned percent, bool charging, bool wasCharging) const {
        if (!enabled || percent > 100) {
            return BatteryAlert::none;
        }
        if ((charging || wasCharging) && percent >= recharged) {
            return BatteryAlert::recharged;
        }
        if (!charging && percent <= low) {
            return percent <= critical ? BatteryAlert::critical : BatteryAlert::low;
        }
        return BatteryAlert::none;
    }
};

static_assert(sizeof(BatteryPreferences) == 6);

constexpr bool battery_dialog_due(bool entered, unsigned long long now, unsigned long long reminder)
{
    return reminder ? now >= reminder : entered;
}

} // namespace free_magic
