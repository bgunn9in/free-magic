#pragma once

#include "device_control.h"
#include "profile.h"

#include <memory>
#include <string>
#include <vector>

namespace free_magic {

class FilterClient {
public:
    FilterClient() = default;
    FilterClient(const FilterClient&) = delete;
    FilterClient& operator=(const FilterClient&) = delete;
    ~FilterClient();

    void refresh();
    std::vector<DeviceStatus> poll(const Profile& profile);
    bool canControlBluetooth() const;
    std::unique_ptr<FilterClient> duplicateBluetooth() const;
    bool suspendBluetooth() const;
    DWORD renameBluetooth(BluetoothRename name) const;
    DWORD resetBluetooth(unsigned long long address) const;
    void close();

private:
    struct Connection {
        std::wstring path;
        HANDLE handle;
        Transport transport = Transport::unknown;
    };

    HANDLE bluetoothTarget() const;
    DWORD bluetoothCommand(DWORD command, void* input, DWORD size) const;
    std::vector<Connection> connections_;
};

} // namespace free_magic
