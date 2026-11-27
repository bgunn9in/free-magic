#include "usb_probe.h"

#include <initguid.h>
#include <winioctl.h>
#include <usbioctl.h>

#include <array>
#include <iostream>
#include <memory>
#include <span>
#include <sstream>
#include <vector>

namespace {

constexpr unsigned appleVendor = 0x05ac;
constexpr unsigned keyboardProduct = 0x026c;
constexpr unsigned hidDescriptor = 0x21;
constexpr unsigned reportDescriptor = 0x22;

unsigned littleEndian16(std::span<const UCHAR> bytes, size_t offset)
{
    return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8;
}

bool describeConfiguration(std::span<const UCHAR> bytes, std::wostream& out)
{
    if (bytes.size() < 9 || bytes[0] != 9 || bytes[1] != USB_CONFIGURATION_DESCRIPTOR_TYPE) {
        return false;
    }
    const unsigned size = littleEndian16(bytes, 2);
    if (size < 9 || size > bytes.size()) {
        return false;
    }

    bool hidInterface = false;
    for (size_t offset = 9; offset < size;) {
        const unsigned length = bytes[offset];
        if (length < 2 || length > size - offset) {
            return false;
        }
        const auto descriptor = bytes.subspan(offset, length);
        switch (descriptor[1]) {
        case USB_INTERFACE_DESCRIPTOR_TYPE:
            if (length < 9) {
                return false;
            }
            hidInterface = descriptor[5] == USB_DEVICE_CLASS_HUMAN_INTERFACE;
            out << L"    Interface " << unsigned(descriptor[2]) << L" alt " << unsigned(descriptor[3])
                << std::hex << L" class 0x" << unsigned(descriptor[5]) << L" subclass 0x" << unsigned(descriptor[6])
                << L" protocol 0x" << unsigned(descriptor[7]) << std::dec << L"\n";
            break;
        case hidDescriptor:
            if (hidInterface) {
                if (length < 6 || 6U + 3U * descriptor[5] > length) {
                    return false;
                }
                for (unsigned item = 6; item < 6U + 3U * descriptor[5]; item += 3) {
                    if (descriptor[item] == reportDescriptor) {
                        out << L"      HID report descriptor length " << littleEndian16(descriptor, item + 1) << L"\n";
                    }
                }
            }
            break;
        case USB_ENDPOINT_DESCRIPTOR_TYPE:
            if (length < 7) {
                return false;
            }
            out << std::hex << L"      Endpoint 0x" << unsigned(descriptor[2])
                << L" type 0x" << unsigned(descriptor[3] & 3) << std::dec
                << L" maximum packet " << (littleEndian16(descriptor, 4) & 0x7ff) << L" bytes\n";
            break;
        }
        offset += length;
    }
    return true;
}

} // namespace

void probeUsbConfiguration(DEVINST device, DWORD port)
{
    DEVINST hub = 0;
    wchar_t hubId[MAX_DEVICE_ID_LEN]{};
    ULONG chars = 0;
    GUID hubClass = GUID_DEVINTERFACE_USB_HUB;
    if (CM_Get_Parent(&hub, device, 0) != CR_SUCCESS ||
        CM_Get_Device_IDW(hub, hubId, MAX_DEVICE_ID_LEN, 0) != CR_SUCCESS ||
        CM_Get_Device_Interface_List_SizeW(&chars, &hubClass, hubId,
            CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || chars < 2) {
        std::wcout << L"    USB hub interface unavailable\n";
        return;
    }
    std::vector<wchar_t> paths(chars);
    if (CM_Get_Device_Interface_ListW(&hubClass, hubId, paths.data(), chars,
            CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || paths.front() == L'\0') {
        std::wcout << L"    USB hub interface unavailable\n";
        return;
    }
    const HANDLE raw = CreateFileW(paths.data(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   nullptr, OPEN_EXISTING, 0, nullptr);
    if (raw == INVALID_HANDLE_VALUE) {
        std::wcout << L"    USB hub open error " << GetLastError() << L"\n";
        return;
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> handle(raw, CloseHandle);

    alignas(USB_NODE_CONNECTION_INFORMATION_EX)
        std::array<UCHAR, sizeof(USB_NODE_CONNECTION_INFORMATION_EX)> connectionBuffer{};
    auto& connection = *reinterpret_cast<USB_NODE_CONNECTION_INFORMATION_EX*>(connectionBuffer.data());
    connection.ConnectionIndex = port;
    DWORD returned = 0;
    if (!DeviceIoControl(raw, IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX, &connection, sizeof(connection),
                         &connection, sizeof(connection), &returned, nullptr)) {
        std::wcout << L"    USB connection query error " << GetLastError() << L"\n";
        return;
    }
    if (returned < sizeof(connection) || connection.ConnectionStatus != DeviceConnected ||
        connection.DeviceDescriptor.idVendor != appleVendor || connection.DeviceDescriptor.idProduct != keyboardProduct) {
        std::wcout << L"    A1843 is no longer on the queried port\n";
        return;
    }

    constexpr DWORD descriptorLimit = 0xffff;
    std::vector<UCHAR> buffer(sizeof(USB_DESCRIPTOR_REQUEST) + descriptorLimit);
    auto& request = *reinterpret_cast<USB_DESCRIPTOR_REQUEST*>(buffer.data());
    request.ConnectionIndex = port;
    request.SetupPacket.wValue = USB_CONFIGURATION_DESCRIPTOR_TYPE << 8;
    request.SetupPacket.wLength = descriptorLimit;
    if (!DeviceIoControl(raw, IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION, buffer.data(),
                         static_cast<DWORD>(buffer.size()), buffer.data(), static_cast<DWORD>(buffer.size()),
                         &returned, nullptr)) {
        std::wcout << L"    USB configuration query error " << GetLastError() << L"\n";
        return;
    }
    if (returned < sizeof(request) || returned > buffer.size() ||
        !describeConfiguration(std::span(buffer).subspan(sizeof(request), returned - sizeof(request)), std::wcout)) {
        std::wcout << L"    Incomplete USB configuration descriptor\n";
    }
}

bool testUsbConfiguration()
{
    constexpr std::array<UCHAR, 34> config{
        9, 2, 34, 0, 1, 1, 0, 0x80, 50,
        9, 4, 0, 0, 1, 3, 0, 0, 0,
        9, 0x21, 0x11, 0x01, 0, 1, 0x22, 83, 0,
        7, 5, 0x81, 3, 8, 0, 5,
    };
    std::wostringstream out;
    return describeConfiguration(config, out) &&
        out.str().find(L"HID report descriptor length 83") != std::wstring::npos &&
        !describeConfiguration(std::span(config).first(33), out);
}
