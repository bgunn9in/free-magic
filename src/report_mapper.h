#pragma once

#include "key_mapping.h"

namespace free_magic {

struct ReportChanges {
    struct Change {
        Action action;
        bool pressed;
    };
    // Each report contains at most eight modifiers, two special keys and six regular keys.
    Change events[32]{};
    size_t count = 0;
};

class ReportMapper {
public:
    bool update(const unsigned char* report, size_t size, const Settings& settings, ReportChanges& output);
    template <typename Report>
    bool update(const Report& report, const Settings& settings, ReportChanges& output) {
        return update(report.data(), report.size(), settings, output);
    }
    void reset(ReportChanges& output);

private:
    Mapper mapper_;
    bool held_[keyCount]{};
};

} // namespace free_magic
