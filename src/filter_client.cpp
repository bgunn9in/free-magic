#include <windows.h>
#include <winioctl.h>
#include <cfgmgr32.h>

#include "filter_client.h"

#include <algorithm>
#include <string_view>

namespace free_magic {

FilterClient::~FilterClient()
{
    close();
}

void FilterClient::close()
{
    for (const auto& connection : connections_) {
        CloseHandle(connection.handle);
    }
    connections_.clear();
}

void FilterClient::refresh()
{
    auto interface = filterInterface;
    ULONG size = 0;
    if (CM_Get_Device_Interface_List_SizeW(&size, &interface, nullptr,
                                           CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) {
        return;
    }
    if (size == 0) {
        close();
        return;
    }
    std::vector<wchar_t> paths(size);
    if (CM_Get_Device_Interface_ListW(&interface, nullptr, paths.data(), size,
                                      CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) {
        return;
    }
    std::vector<std::wstring_view> present;
    for (const wchar_t* path = paths.data(); *path;) {
        const std::wstring_view name(path);
        present.push_back(name);
        path += name.size() + 1;
    }
    std::erase_if(connections_, [&](const auto& connection) {
        if (std::ranges::find(present, std::wstring_view(connection.path)) != present.end()) {
            return false;
        }
        CloseHandle(connection.handle);
        return true;
    });
    for (const auto path : present) {
        if (std::ranges::any_of(connections_, [path](const auto& item) { return item.path == path; })) {
            continue;
        }
        const auto handle = CreateFileW(path.data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle != INVALID_HANDLE_VALUE) {
            connections_.push_back({std::wstring(path), handle});
        }
    }
}

std::vector<DeviceStatus> FilterClient::poll(const Profile& profile)
{
    auto input = profile.encode();
    std::vector<DeviceStatus> result;
    for (auto connection = connections_.begin(); connection != connections_.end();) {
        DeviceStatus status{};
        DWORD received = 0;
        if (DeviceIoControl(connection->handle, exchangeProfile, input.bytes, sizeof(input.bytes),
                            &status, sizeof(status), &received, nullptr) &&
            received == sizeof(status) && status.version == deviceProtocolVersion &&
            status.actionCount <= maxDeviceActions) {
            result.push_back(status);
            connection->transport = status.transport;
            ++connection;
        } else {
            CloseHandle(connection->handle);
            connection = connections_.erase(connection);
        }
    }
    return result;
}

HANDLE FilterClient::bluetoothTarget() const
{
    HANDLE target = nullptr;
    for (const auto& connection : connections_) {
        if (connection.transport == Transport::usb || (connection.transport == Transport::bluetooth && target)) {
            return nullptr;
        }
        if (connection.transport == Transport::bluetooth) {
            target = connection.handle;
        }
    }
    return target;
}

bool FilterClient::canControlBluetooth() const
{
    return bluetoothTarget() != nullptr;
}

std::unique_ptr<FilterClient> FilterClient::duplicateBluetooth() const
{
    const auto target = bluetoothTarget();
    if (!target) return {};
    auto copy = std::make_unique<FilterClient>();
    auto& connection = copy->connections_.emplace_back();
    connection.transport = Transport::bluetooth;
    const auto process = GetCurrentProcess();
    if (!DuplicateHandle(process, target, process, &connection.handle, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        copy->connections_.clear();
        return {};
    }
    return copy;
}

bool FilterClient::suspendBluetooth() const
{
    return bluetoothCommand(suspendBluetoothKeyboard, nullptr, 0) == ERROR_SUCCESS;
}

DWORD FilterClient::renameBluetooth(BluetoothRename name) const
{
    return bluetoothCommand(renameBluetoothKeyboard, &name, sizeof(name));
}

DWORD FilterClient::resetBluetooth(unsigned long long address) const
{
    return bluetoothCommand(resetBluetoothKeyboard, &address, sizeof(address));
}

DWORD FilterClient::bluetoothCommand(DWORD command, void* input, DWORD size) const
{
    const auto target = bluetoothTarget();
    if (!target) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    DWORD received = 0;
    return DeviceIoControl(target, command, input, size, nullptr, 0, &received, nullptr) ? ERROR_SUCCESS : GetLastError();
}

} // namespace free_magic
