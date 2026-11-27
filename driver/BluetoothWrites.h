#pragma once

namespace free_magic::driver {

class BluetoothWrites {
public:
    constexpr unsigned long long begin() {
        const auto ticket = ++serial_;
        if (count_ == capacity) overflow_ = true;
        else pending_[count_++] = ticket;
        return ticket;
    }

    constexpr void reject(unsigned long long ticket) {
        for (unsigned i = 0; i < count_; ++i) {
            if (pending_[i] != ticket) continue;
            for (unsigned next = i + 1; next < count_; ++next) pending_[next - 1] = pending_[next];
            --count_;
            break;
        }
    }

    constexpr bool busy() const { return count_ != 0 || overflow_; }

    constexpr void reply() { if (count_) reject(pending_[0]); }
    constexpr void reconnect() { count_ = 0; overflow_ = false; }

private:
    // HID normally has one control transaction. Also allow a retry after an uncertain cancellation.
    static constexpr unsigned capacity = 2;
    unsigned long long serial_ = 0;
    unsigned long long pending_[capacity]{};
    unsigned count_ = 0;
    bool overflow_ = false;
};

} // namespace free_magic::driver
