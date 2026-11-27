#pragma once

#include "a1843_report.h"
#include "report_mapper.h"

namespace free_magic {

class KeyboardOutput {
public:
    bool rewrite(unsigned char* report, unsigned long size, const Settings& settings, ReportChanges& changes)
    {
        if (!a1843::isKeyboardReport(report, size) || report[2] != 0 ||
            !mapper_.update(report, size, settings, changes)) {
            return false;
        }

        size_t actions = 0;
        for (size_t i = 0; i < changes.count; ++i) {
            const auto change = changes.events[i];
            if (change.action.kind == ActionKind::keyboard) {
                if (change.action.code < keyboardUsages) {
                    keys_[change.action.code] = change.pressed;
                }
            } else if (change.pressed) {
                changes.events[actions++] = change;
            }
        }
        changes.count = actions;

        report[a1843::modifierByte] = 0;
        constexpr unsigned firstModifier = static_cast<unsigned>(Key::left_control);
        constexpr unsigned lastModifier = static_cast<unsigned>(Key::right_windows);
        for (unsigned key = firstModifier; key <= lastModifier; ++key) {
            if (keys_[key]) {
                report[a1843::modifierByte] |= static_cast<unsigned char>(1U << (key - firstModifier));
            }
        }

        unsigned position = a1843::firstKeyByte;
        for (unsigned key = 4; key < keyboardUsages; ++key) {
            if (!keys_[key] || (key >= firstModifier && key <= lastModifier)) {
                continue;
            }
            if (position == a1843::specialKeyByte) {
                for (unsigned slot = a1843::firstKeyByte; slot < a1843::specialKeyByte; ++slot) {
                    report[slot] = 1;
                }
                break;
            }
            report[position++] = static_cast<unsigned char>(key);
        }
        while (position < a1843::specialKeyByte) {
            report[position++] = 0;
        }
        report[a1843::specialKeyByte] = 0;
        return true;
    }

private:
    ReportMapper mapper_;
    static constexpr unsigned keyboardUsages = 256;
    bool keys_[keyboardUsages]{};
};

} // namespace free_magic
