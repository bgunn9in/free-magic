#pragma once

#include "BluetoothWrites.h"
#include "../src/device_control.h"
#include "../src/keyboard_output.h"
#include "../src/profile.h"

namespace free_magic::driver {

struct BluetoothControl {
    BTH_ADDR address;
    L2CAP_CHANNEL_HANDLE handle;

    bool operator==(const BluetoothControl&) const = default;
};

struct RuntimeState {
    WDFSPINLOCK lock;
    KeyboardOutput keyboard;
    Settings settings;
    DeviceStatus status;
    BluetoothControl bluetoothControl;
    BluetoothControl handshakeChannel;
    KEVENT handshakeReady;
    UCHAR handshake;
    BluetoothWrites stackWrites;
    bool handshakeAmbiguous;
    bool enabled;
    bool remapping;
    bool released;
    bool wired;
    PVOID inputStream;
    bool inputHeld;

    void resetInput() {
        keyboard = {};
        released = true;
        remapping = false;
        status.actionCount = 0;
    }
};

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(RuntimeState, GetRuntime);

struct ControlContext {
    WDFDEVICE device;
};

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(ControlContext, GetControlContext);

static constexpr GUID rawClass{0x3a8d5106, 0x05f0, 0x4864, {0xb8, 0xe7, 0xcf, 0x59, 0x75, 0x75, 0xd8, 0x6c}};
static constexpr GUID bluetoothProfileInterface{0x94a59aa8, 0x4383, 0x4286, {0xaa, 0x4f, 0x34, 0xa1, 0x60, 0xf4, 0x00, 0x04}};

static EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL ExchangeProfile;
static EVT_WDF_FILE_CLEANUP CloseControl;
static EVT_WDF_DEVICE_D0_EXIT ClearRuntime;
static EVT_WDF_DEVICE_D0_ENTRY StartRuntime;

static void SetBluetoothControl(WDFDEVICE device, BluetoothControl channel)
{
    auto* state = GetRuntime(device);
    if (state->lock && channel.address && channel.handle) {
        WdfSpinLockAcquire(state->lock);
        if (state->handshakeChannel.handle && state->handshakeChannel != channel) {
            state->handshakeChannel = {};
            KeSetEvent(&state->handshakeReady, IO_NO_INCREMENT, FALSE);
        }
        if (state->bluetoothControl != channel) {
            if (state->bluetoothControl.handle) {
                state->status.battery = unknownBattery;
                state->status.batteryFlags = 0;
            }
            state->resetInput();
            state->stackWrites.reconnect();
            state->handshakeAmbiguous = false;
        }
        state->bluetoothControl = channel;
        state->status.transport = Transport::bluetooth;
        state->status.bluetoothAddress = channel.address;
        WdfSpinLockRelease(state->lock);
    }
}

static void ForgetBluetoothControl(WDFDEVICE device, BluetoothControl channel)
{
    auto* state = GetRuntime(device);
    if (state->lock) {
        WdfSpinLockAcquire(state->lock);
        if (state->bluetoothControl == channel) {
            state->resetInput();
            state->bluetoothControl = {};
            state->status.transport = Transport::unknown;
            state->status.bluetoothAddress = 0;
            state->status.battery = unknownBattery;
            state->status.batteryFlags = 0;
        }
        if (state->handshakeChannel == channel) {
            state->handshakeChannel = {};
            KeSetEvent(&state->handshakeReady, IO_NO_INCREMENT, FALSE);
        }
        WdfSpinLockRelease(state->lock);
    }
}

static unsigned long long NoteStackControlWrite(WDFDEVICE device, const _BRB_L2CA_ACL_TRANSFER& transfer,
                                               const UCHAR* packet)
{
    if (!packet || packet[0] < 0x40 || packet[0] >= 0xa0) {
        return 0;
    }
    auto* state = GetRuntime(device);
    if (!state->lock) {
        return 0;
    }
    WdfSpinLockAcquire(state->lock);
    const auto ticket = state->bluetoothControl == BluetoothControl{transfer.BtAddress, transfer.ChannelHandle}
        ? state->stackWrites.begin() : 0;
    WdfSpinLockRelease(state->lock);
    return ticket;
}

static void RejectStackControlWrite(WDFDEVICE device, unsigned long long ticket)
{
    auto* state = GetRuntime(device);
    WdfSpinLockAcquire(state->lock);
    state->stackWrites.reject(ticket);
    WdfSpinLockRelease(state->lock);
}

static bool BluetoothWriteRejected(NTSTATUS status)
{
    return status == STATUS_INVALID_PARAMETER || status == STATUS_INVALID_DEVICE_REQUEST ||
           status == STATUS_NOT_SUPPORTED || status == STATUS_INSUFFICIENT_RESOURCES ||
           status == STATUS_DEVICE_NOT_CONNECTED;
}

static void ObserveControlReply(WDFDEVICE device, const _BRB_L2CA_ACL_TRANSFER& transfer, const UCHAR* packet)
{
    if (!packet) {
        return;
    }
    const bool handshake = transfer.BufferSize == 1 && packet[0] < 0x10;
    if (!handshake && (packet[0] & 0xf0) != 0xa0) {
        return;
    }
    const BluetoothControl channel{transfer.BtAddress, transfer.ChannelHandle};
    auto* state = GetRuntime(device);
    if (!state->lock) {
        return;
    }
    WdfSpinLockAcquire(state->lock);
    if (state->bluetoothControl == channel) {
        state->handshakeAmbiguous |= handshake && state->handshakeChannel == channel && state->stackWrites.busy();
        state->stackWrites.reply();
    }
    if (handshake && state->handshakeChannel == channel) {
        state->handshake = packet[0];
        state->handshakeChannel = {};
        KeSetEvent(&state->handshakeReady, IO_NO_INCREMENT, FALSE);
    }
    WdfSpinLockRelease(state->lock);
}

static NTSTATUS WriteBluetoothControl(WDFDEVICE device, BTH_PROFILE_DRIVER_INTERFACE& profile,
    BluetoothControl channel, UCHAR* buffer, ULONG size)
{
    _BRB_L2CA_ACL_TRANSFER transfer{};
    profile.BthInitializeBrb(reinterpret_cast<PBRB>(&transfer), BRB_L2CA_ACL_TRANSFER);
    transfer.BtAddress = channel.address;
    transfer.ChannelHandle = channel.handle;
    transfer.TransferFlags = ACL_TRANSFER_DIRECTION_OUT;
    transfer.Buffer = buffer;
    transfer.BufferSize = size;

    WDF_MEMORY_DESCRIPTOR descriptor;
    WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&descriptor, &transfer, sizeof(transfer));
    WDF_REQUEST_SEND_OPTIONS options;
    WDF_REQUEST_SEND_OPTIONS_INIT(&options, WDF_REQUEST_SEND_OPTION_TIMEOUT);
    WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&options, WDF_REL_TIMEOUT_IN_MS(1000));
    const auto status = WdfIoTargetSendInternalIoctlOthersSynchronously(WdfDeviceGetIoTarget(device), WDF_NO_HANDLE,
        IOCTL_INTERNAL_BTH_SUBMIT_BRB, &descriptor, nullptr, nullptr, &options, nullptr);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    if (!NT_SUCCESS(transfer.Hdr.Status)) {
        return transfer.Hdr.Status;
    }
    return transfer.Hdr.BtStatus == BTH_ERROR_SUCCESS && transfer.RemainingBufferSize == 0 ?
        STATUS_SUCCESS : STATUS_IO_DEVICE_ERROR;
}

static NTSTATUS ExchangeBluetoothFeature(WDFDEVICE device, BTH_PROFILE_DRIVER_INTERFACE& profile,
    BluetoothControl channel, UCHAR* report, ULONG size)
{
    auto* state = GetRuntime(device);
    WdfSpinLockAcquire(state->lock);
    if (!(state->bluetoothControl == channel) || state->stackWrites.busy() || state->handshakeChannel.handle ||
        state->handshakeAmbiguous) {
        WdfSpinLockRelease(state->lock);
        return STATUS_DEVICE_BUSY;
    }
    state->handshakeChannel = channel;
    state->handshake = 0xff;
    KeClearEvent(&state->handshakeReady);
    WdfSpinLockRelease(state->lock);

    const auto writeStatus = WriteBluetoothControl(device, profile, channel, report, size);
    LARGE_INTEGER timeout;
    timeout.QuadPart = WDF_REL_TIMEOUT_IN_MS(1000);
    const auto waited = NT_SUCCESS(writeStatus) ?
        KeWaitForSingleObject(&state->handshakeReady, Executive, KernelMode, FALSE, &timeout) : writeStatus;
    WdfSpinLockAcquire(state->lock);
    const auto handshake = state->handshake;
    const bool ambiguous = state->handshakeAmbiguous;
    // A cancelled or timed-out write can still have a reply with no report ID.
    if (BluetoothWriteRejected(writeStatus)) {
        state->handshakeChannel = {};
    }
    WdfSpinLockRelease(state->lock);

    auto status = writeStatus;
    if (NT_SUCCESS(status) && report[1] != a1843::bluetoothSuspendReport[1]) {
        if (waited == STATUS_TIMEOUT) {
            status = STATUS_IO_TIMEOUT;
        } else if (ambiguous || handshake != 0) {
            status = STATUS_DEVICE_PROTOCOL_ERROR;
        }
    }
    TraceLoggingWrite(transportProvider, "BluetoothKeyboardFeature", TraceLoggingLevel(informationalLevel),
        TraceLoggingUInt8(report[1], "ReportId"), TraceLoggingNTStatus(writeStatus, "WriteStatus"),
        TraceLoggingNTStatus(waited, "ReplyWait"), TraceLoggingUInt8(handshake, "Handshake"),
        TraceLoggingBoolean(ambiguous, "Ambiguous"), TraceLoggingNTStatus(status, "Result"));
    return status;
}

static NTSTATUS SendBluetoothFeature(WDFDEVICE device, BTH_ADDR expectedAddress, UCHAR* report, ULONG size)
{
    auto* state = GetRuntime(device);
    WdfSpinLockAcquire(state->lock);
    const auto channel = state->bluetoothControl;
    WdfSpinLockRelease(state->lock);
    if (!channel.handle || (expectedAddress && channel.address != expectedAddress)) {
        return STATUS_DEVICE_NOT_CONNECTED;
    }

    BTH_PROFILE_DRIVER_INTERFACE profile{};
    auto status = WdfFdoQueryForInterface(device, &bluetoothProfileInterface, &profile.Interface, sizeof(profile),
        BTHDDI_PROFILE_DRIVER_INTERFACE_VERSION_FOR_QI, nullptr);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = ExchangeBluetoothFeature(device, profile, channel, report, size);
    if (NT_SUCCESS(status) && report[1] != a1843::bluetoothSuspendReport[1]) {
        UCHAR suspend[sizeof(a1843::bluetoothSuspendReport)];
        RtlCopyMemory(suspend, a1843::bluetoothSuspendReport, sizeof(suspend));
        ExchangeBluetoothFeature(device, profile, channel, suspend, sizeof(suspend));
    }
    profile.Interface.InterfaceDereference(profile.Interface.Context);
    return status;
}

_Use_decl_annotations_
VOID ExchangeProfile(WDFQUEUE queue, WDFREQUEST request, size_t outputSize, size_t inputSize, ULONG code)
{
    const auto device = GetControlContext(WdfIoQueueGetDevice(queue))->device;
    if (code == suspendBluetoothKeyboard) {
        UCHAR report[sizeof(a1843::bluetoothSuspendReport)];
        RtlCopyMemory(report, a1843::bluetoothSuspendReport, sizeof(report));
        WdfRequestComplete(request, inputSize || outputSize ? STATUS_INVALID_PARAMETER :
            SendBluetoothFeature(device, 0, report, sizeof(report)));
        return;
    }
    if (code == renameBluetoothKeyboard || code == resetBluetoothKeyboard) {
        const auto expectedSize = code == renameBluetoothKeyboard ? sizeof(BluetoothRename) : sizeof(BTH_ADDR);
        PVOID input;
        if (outputSize || inputSize != expectedSize ||
            !NT_SUCCESS(WdfRequestRetrieveInputBuffer(request, expectedSize, &input, nullptr)) ||
            !*static_cast<const BTH_ADDR*>(input)) {
            WdfRequestComplete(request, STATUS_INVALID_PARAMETER);
            return;
        }
        if (code == resetBluetoothKeyboard) {
            UCHAR report[sizeof(a1843::bluetoothResetReport)];
            RtlCopyMemory(report, a1843::bluetoothResetReport, sizeof(report));
            WdfRequestComplete(request, SendBluetoothFeature(device, *static_cast<const BTH_ADDR*>(input), report,
                sizeof(report)));
            return;
        }
        const auto& rename = *static_cast<const BluetoothRename*>(input);
        UCHAR report[sizeof(a1843::bluetoothRenameHeader) + sizeof(rename.utf8Name)]{};
        if (!rename.utf8Name[0] || rename.utf8Name[sizeof(rename.utf8Name) - 1]) {
            WdfRequestComplete(request, STATUS_INVALID_PARAMETER);
            return;
        }
        RtlCopyMemory(report, a1843::bluetoothRenameHeader, sizeof(a1843::bluetoothRenameHeader));
        RtlCopyMemory(report + sizeof(a1843::bluetoothRenameHeader), rename.utf8Name, sizeof(rename.utf8Name));
        WdfRequestComplete(request, SendBluetoothFeature(device, rename.address, report, sizeof(report)));
        return;
    }
    if (code != exchangeProfile) {
        WdfRequestComplete(request, STATUS_INVALID_DEVICE_REQUEST);
        return;
    }
    PVOID input;
    Profile profile;
    if (!NT_SUCCESS(WdfRequestRetrieveInputBuffer(request, firstProfileSize, &input, nullptr)) ||
        !profile.decode(static_cast<const UCHAR*>(input), inputSize)) {
        WdfRequestComplete(request, STATUS_INVALID_PARAMETER);
        return;
    }
    PVOID output;
    const auto status = WdfRequestRetrieveOutputBuffer(request, sizeof(DeviceStatus), &output, nullptr);
    if (!NT_SUCCESS(status)) {
        WdfRequestComplete(request, status);
        return;
    }
    auto* state = GetRuntime(device);
    WdfSpinLockAcquire(state->lock);
    state->settings = profile.settings;
    state->enabled = true;
    *static_cast<DeviceStatus*>(output) = state->status;
    state->status.actionCount = 0;
    RtlZeroMemory(state->status.actions, sizeof(state->status.actions));
    WdfSpinLockRelease(state->lock);
    WdfRequestCompleteWithInformation(request, STATUS_SUCCESS, sizeof(DeviceStatus));
}

_Use_decl_annotations_
VOID CloseControl(WDFFILEOBJECT file)
{
    auto* state = GetRuntime(GetControlContext(WdfFileObjectGetDevice(file))->device);
    WdfSpinLockAcquire(state->lock);
    state->enabled = false;
    state->status.actionCount = 0;
    RtlZeroMemory(state->status.actions, sizeof(state->status.actions));
    WdfSpinLockRelease(state->lock);
}

_Use_decl_annotations_
NTSTATUS ClearRuntime(WDFDEVICE device, WDF_POWER_DEVICE_STATE)
{
    auto* state = GetRuntime(device);
    if (state->lock) {
        WdfSpinLockAcquire(state->lock);
        state->resetInput();
        state->status = {deviceProtocolVersion, Transport::unknown, unknownBattery, 0, 0, {}, 0};
        state->bluetoothControl = {};
        state->handshakeChannel = {};
        KeSetEvent(&state->handshakeReady, IO_NO_INCREMENT, FALSE);
        WdfSpinLockRelease(state->lock);
    }
    return STATUS_SUCCESS;
}

_Use_decl_annotations_
NTSTATUS StartRuntime(WDFDEVICE device, WDF_POWER_DEVICE_STATE)
{
    auto* state = GetRuntime(device);
    if (state->wired && state->lock) {
        WdfSpinLockAcquire(state->lock);
        state->status.transport = Transport::usb;
        WdfSpinLockRelease(state->lock);
    }
    return STATUS_SUCCESS;
}

static NTSTATUS CreateControl(WDFDEVICE device, bool wired)
{
    auto* state = GetRuntime(device);
    *state = {};
    KeInitializeEvent(&state->handshakeReady, NotificationEvent, FALSE);
    state->released = true;
    state->wired = wired;
    state->status = {deviceProtocolVersion, wired ? Transport::usb : Transport::unknown, unknownBattery, 0, 0, {}, 0};
    WDF_OBJECT_ATTRIBUTES lockAttributes;
    WDF_OBJECT_ATTRIBUTES_INIT(&lockAttributes);
    lockAttributes.ParentObject = device;
    auto status = WdfSpinLockCreate(&lockAttributes, &state->lock);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    auto init = WdfPdoInitAllocate(device);
    if (!init) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    DECLARE_CONST_UNICODE_STRING(id, L"FreeMagic\\A1843Control");
    DECLARE_CONST_UNICODE_STRING(instance, L"Control");
    DECLARE_CONST_UNICODE_STRING(sddl, L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)");
    status = WdfPdoInitAssignRawDevice(init, &rawClass);
    if (NT_SUCCESS(status)) {
        WdfDeviceInitSetCharacteristics(init, FILE_AUTOGENERATED_DEVICE_NAME | FILE_DEVICE_SECURE_OPEN, FALSE);
        status = WdfDeviceInitAssignSDDLString(init, &sddl);
    }
    if (NT_SUCCESS(status)) {
        status = WdfPdoInitAssignDeviceID(init, &id);
    }
    if (NT_SUCCESS(status)) {
        status = WdfPdoInitAssignInstanceID(init, &instance);
    }
    if (!NT_SUCCESS(status)) {
        WdfDeviceInitFree(init);
        return status;
    }
    WdfDeviceInitSetDeviceType(init, FILE_DEVICE_UNKNOWN);
    WdfDeviceInitSetExclusive(init, TRUE);
    WDF_FILEOBJECT_CONFIG fileConfig;
    WDF_FILEOBJECT_CONFIG_INIT(&fileConfig, WDF_NO_EVENT_CALLBACK, WDF_NO_EVENT_CALLBACK, CloseControl);
    WdfDeviceInitSetFileObjectConfig(init, &fileConfig, WDF_NO_OBJECT_ATTRIBUTES);
    WDF_OBJECT_ATTRIBUTES attributes;
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attributes, ControlContext);
    WDFDEVICE control;
    status = WdfDeviceCreate(&init, &attributes, &control);
    if (!NT_SUCCESS(status)) {
        if (init) {
            WdfDeviceInitFree(init);
        }
        return status;
    }
    GetControlContext(control)->device = device;

    WDF_IO_QUEUE_CONFIG queue;
    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queue, WdfIoQueueDispatchSequential);
    queue.PowerManaged = WdfFalse;
    queue.EvtIoDeviceControl = ExchangeProfile;
    WDF_OBJECT_ATTRIBUTES queueAttributes;
    WDF_OBJECT_ATTRIBUTES_INIT(&queueAttributes);
    queueAttributes.ExecutionLevel = WdfExecutionLevelPassive;
    status = WdfIoQueueCreate(control, &queue, &queueAttributes, WDF_NO_HANDLE);
    if (NT_SUCCESS(status)) {
        status = WdfDeviceCreateDeviceInterface(control, &filterInterface, nullptr);
    }
    if (NT_SUCCESS(status)) {
        status = WdfFdoAddStaticChild(device, control);
    }
    if (!NT_SUCCESS(status)) {
        WdfObjectDelete(control);
    }
    return status;
}

static bool RewriteReport(WDFIOTARGET target, UCHAR* report, ULONG size, Transport transport,
                          PVOID stream,
                          unsigned long long bluetoothAddress = 0)
{
    using namespace a1843;
    if (!isKeyboardReport(report, size) || report[2] != 0) {
        return false;
    }
    bool released = report[modifierByte] == 0 && report[specialKeyByte] == 0;
    for (unsigned index = firstKeyByte; index < specialKeyByte; ++index) {
        if (report[index] >= 1 && report[index] <= 3) {
            return false;
        }
        released = released && report[index] == 0;
    }

    auto* state = GetRuntime(WdfIoTargetGetDevice(target));
    if (!state->lock) {
        return false;
    }
    WdfSpinLockAcquire(state->lock);
    state->status.transport = transport;
    state->status.bluetoothAddress = bluetoothAddress;
    if (state->released) {
        state->remapping = state->enabled;
    }
    state->released = released;
    ReportChanges actions;
    const bool rewritten = state->remapping && state->keyboard.rewrite(report, size, state->settings, actions);
    state->inputStream = stream;
    state->inputHeld = rewritten && (report[modifierByte] != 0 || report[firstKeyByte] != 0);
    if (rewritten && state->enabled) {
        for (size_t index = 0; index < actions.count && state->status.actionCount < maxDeviceActions; ++index) {
            const auto action = actions.events[index].action;
            state->status.actions[state->status.actionCount++] = {static_cast<USHORT>(action.kind), action.code};
        }
    }
    WdfSpinLockRelease(state->lock);
    return rewritten;
}

static bool ReleaseTransportInput(WDFIOTARGET target, PVOID stream, UCHAR* report)
{
    // Complete one read on the stream that delivered the held keys.
    if (!stream || !report) {
        return false;
    }
    auto* state = GetRuntime(WdfIoTargetGetDevice(target));
    if (!state->lock) {
        return false;
    }
    WdfSpinLockAcquire(state->lock);
    const bool release = state->inputStream == stream && state->inputHeld;
    if (release) {
        state->inputHeld = false;
        state->inputStream = nullptr;
        state->resetInput();
    }
    WdfSpinLockRelease(state->lock);
    if (release) {
        RtlZeroMemory(report, a1843::keyboardReportSize);
        report[0] = a1843::keyboardReportId;
    }
    return release;
}

static void SetBluetoothBattery(WDFIOTARGET target, unsigned long long address, const a1843::BluetoothBatteryState& battery)
{
    auto* state = GetRuntime(WdfIoTargetGetDevice(target));
    if (state->lock) {
        WdfSpinLockAcquire(state->lock);
        state->status.transport = Transport::bluetooth;
        state->status.bluetoothAddress = address;
        state->status.battery = static_cast<UCHAR>(battery.percent);
        state->status.batteryFlags = (battery.charging ? 2U : 0U) | (battery.fullyCharged ? 4U : 0U);
        WdfSpinLockRelease(state->lock);
    }
}

} // namespace free_magic::driver
