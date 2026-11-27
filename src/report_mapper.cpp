#include "report_mapper.h"
#include "a1843_report.h"

namespace free_magic {

bool ReportMapper::update(const unsigned char* report, size_t size, const Settings& settings, ReportChanges& output)
{
    output.count = 0;
    if (size != a1843::keyboardReportSize || !a1843::isKeyboardReport(report, a1843::keyboardReportSize)) {
        return false;
    }

    constexpr auto firstModifier = static_cast<size_t>(Key::left_control);
    constexpr auto lastModifier = static_cast<size_t>(Key::right_windows);
    constexpr auto capsLock = static_cast<size_t>(Key::caps_lock);
    constexpr auto fn = static_cast<size_t>(Key::fn);
    constexpr auto eject = static_cast<size_t>(Key::eject);
    bool next[keyCount]{};
    for (size_t index = firstModifier; index <= lastModifier; ++index) {
        next[index] = (report[a1843::modifierByte] & (1U << (index - firstModifier))) != 0;
    }
    next[fn] = (report[a1843::specialKeyByte] & a1843::fnMask) != 0;
    next[eject] = (report[a1843::specialKeyByte] & a1843::ejectMask) != 0;
    for (unsigned index = a1843::firstKeyByte; index < a1843::specialKeyByte; ++index) {
        const auto usage = report[index];
        if (usage >= 1 && usage <= 3) {
            return false;
        }
        if (usage != 0) {
            next[usage] = true;
        }
    }

    bool allowTap = held_[fn] && !next[fn];
    if (allowTap) {
        for (size_t index = 4; index < keyCount; ++index) {
            if (next[index] && !held_[index]) {
                allowTap = false;
                break;
            }
        }
    }
    const auto transitions = [&](bool pressed, bool modifiers) {
        for (size_t index = 4; index < keyCount; ++index) {
            const bool isModifier = (index >= firstModifier && index <= lastModifier) || index == capsLock || index >= fn;
            if (modifiers == isModifier && next[index] != held_[index] && next[index] == pressed) {
                const auto key = static_cast<Key>(index);
                Action tap;
                const Action action = pressed ? mapper_.press(key, settings) : mapper_.release(key, allowTap ? &tap : nullptr);
                if (tap) {
                    output.events[output.count++] = {tap, true};
                }
                if (action) {
                    if (pressed && action.kind != ActionKind::application) {
                        const auto end = output.events + output.count;
                        auto release = output.events;
                        while (release != end && (release->pressed || release->action != action)) {
                            ++release;
                        }
                        if (release != end) {
                            for (auto* nextEvent = release + 1; nextEvent != end; ++nextEvent) {
                                *(nextEvent - 1) = *nextEvent;
                            }
                            --output.count;
                            continue;
                        }
                    }
                    output.events[output.count++] = {action, pressed};
                }
            }
        }
    };
    transitions(false, false);
    transitions(false, true);
    transitions(true, true);
    transitions(true, false);
    for (size_t index = 0; index < keyCount; ++index) {
        held_[index] = next[index];
    }
    return true;
}

void ReportMapper::reset(ReportChanges& output)
{
    output.count = 0;
    mapper_.reset([&](Action action) { output.events[output.count++] = {action, false}; });
    for (auto& key : held_) {
        key = false;
    }
}

} // namespace free_magic
