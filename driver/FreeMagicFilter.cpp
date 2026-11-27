#include <ntddk.h>
#include <wdf.h>

#ifdef FREE_MAGIC_OBSERVE_TRANSPORT
#include <bthdef.h>
#include <bthsdpdef.h>
#include <bthddi.h>
#include <bthioctl.h>
#include <usb.h>
#include <usbioctl.h>
#include <TraceLoggingProvider.h>
#include "../src/a1843_report.h"
#ifdef FREE_MAGIC_PREVIEW_USB
#include "../src/usb_preview.h"
#endif
TRACELOGGING_DEFINE_PROVIDER(transportProvider, "FreeMagic.Transport",
    (0xf91ac7ea, 0xaefc, 0x482d, 0x9b, 0x34, 0x31, 0x16, 0xc2, 0x54, 0x49, 0xe1));

static constexpr UCHAR informationalLevel = 4;
#if defined(FREE_MAGIC_PREVIEW_USB) || defined(FREE_MAGIC_RUNTIME)
static constexpr bool processUsb = true;
#else
static constexpr bool processUsb = false;
#endif
#ifdef FREE_MAGIC_RUNTIME
static constexpr bool processBluetooth = true;
#include "Runtime.h"
#else
static constexpr bool processBluetooth = false;
#endif

struct ReceiveBuffer {
    PVOID direct;
    PMDL mdl;
    ULONG length;
    unsigned long long stackWrite = 0;

    UCHAR* data(ULONG received) const
    {
        if (received > length) {
            return nullptr;
        }
        if (direct) {
            return static_cast<UCHAR*>(direct);
        }
        return mdl && MmGetMdlByteCount(mdl) >= received
            ? static_cast<UCHAR*>(MmGetSystemAddressForMdlSafe(mdl, NormalPagePriority | MdlMappingNoExecute))
            : nullptr;
    }
};

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(ReceiveBuffer, GetReceiveBuffer);

static EVT_WDF_DRIVER_UNLOAD UnregisterTransportProvider;
static EVT_WDF_IO_QUEUE_IO_INTERNAL_DEVICE_CONTROL ObserveInternalRequest;
static EVT_WDF_REQUEST_COMPLETION_ROUTINE ObserveUsbRead;
static EVT_WDF_REQUEST_COMPLETION_ROUTINE ObserveBluetoothRead;
static EVT_WDF_REQUEST_COMPLETION_ROUTINE ObserveBluetoothChannel;
static EVT_WDF_REQUEST_COMPLETION_ROUTINE ObserveBluetoothWrite;

_Use_decl_annotations_
VOID UnregisterTransportProvider(WDFDRIVER driver)
{
    UNREFERENCED_PARAMETER(driver);
    TraceLoggingUnregister(transportProvider);
}

static bool FirstObservedLength(volatile LONG64* seen, ULONG length)
{
    // shortcut: deduplicate by transport for one keyboard, use a device context for parallel captures
    const LONG64 mask = 1LL << (length < 62 ? length : 62);
    return (InterlockedOr64(seen, mask) & mask) == 0;
}

#ifdef FREE_MAGIC_RUNTIME
static bool TransportDisconnected(NTSTATUS status)
{
    return status == STATUS_CANCELLED || status == STATUS_DEVICE_NOT_CONNECTED ||
        status == STATUS_CONNECTION_DISCONNECTED || status == STATUS_DEVICE_REMOVED ||
        status == STATUS_DELETE_PENDING || status == STATUS_NO_SUCH_DEVICE;
}
#endif

_Use_decl_annotations_
VOID ObserveUsbRead(WDFREQUEST request, WDFIOTARGET target, PWDF_REQUEST_COMPLETION_PARAMS params, WDFCONTEXT context)
{
    UNREFERENCED_PARAMETER(target);
    auto& transfer = *static_cast<_URB_BULK_OR_INTERRUPT_TRANSFER*>(context);
    static volatile LONG64 seenLengths = 0;
    static volatile LONG64 seenSpecialKeys = 0;
    const bool logging = TraceLoggingProviderEnabled(transportProvider, informationalLevel, 0);
    if ((logging || processUsb) && NT_SUCCESS(params->IoStatus.Status) && USBD_SUCCESS(transfer.Hdr.Status)) {
        if (logging && FirstObservedLength(&seenLengths, transfer.TransferBufferLength)) {
            TraceLoggingWrite(transportProvider, "UsbInputTransfer", TraceLoggingLevel(informationalLevel),
                TraceLoggingUInt32(transfer.TransferBufferLength, "TransferLength"));
        }
        using namespace free_magic::a1843;
        if (transfer.TransferBufferLength == keyboardReportSize) {
            auto* report = GetReceiveBuffer(request)->data(keyboardReportSize);
            if (logging && isKeyboardReport(report, keyboardReportSize)) {
                const auto flags = report[specialKeyByte];
                if (flags && FirstObservedLength(&seenSpecialKeys, flags)) {
                    TraceLoggingWrite(transportProvider, "UsbSpecialKeys", TraceLoggingLevel(informationalLevel),
                        TraceLoggingBoolean((flags & fnMask) != 0, "Fn"),
                        TraceLoggingBoolean((flags & ejectMask) != 0, "Eject"));
                }
            }
#ifdef FREE_MAGIC_PREVIEW_USB
            static volatile LONG previewReported = 0;
            if (applyUsbPreview(report, keyboardReportSize) && logging &&
                InterlockedCompareExchange(&previewReported, 1, 0) == 0) {
                TraceLoggingWrite(transportProvider, "UsbPreviewReportAccepted", TraceLoggingLevel(informationalLevel));
            }
#endif
#ifdef FREE_MAGIC_RUNTIME
            free_magic::driver::RewriteReport(target, report, keyboardReportSize, free_magic::Transport::usb,
                                               transfer.PipeHandle);
#endif
        }
    }
#ifdef FREE_MAGIC_RUNTIME
    else if (TransportDisconnected(params->IoStatus.Status) || transfer.Hdr.Status == USBD_STATUS_DEVICE_GONE ||
             transfer.Hdr.Status == USBD_STATUS_CANCELED) {
        using namespace free_magic::a1843;
        auto* report = GetReceiveBuffer(request)->data(keyboardReportSize);
        if (free_magic::driver::ReleaseTransportInput(target, transfer.PipeHandle, report)) {
            TraceLoggingWrite(transportProvider, "UsbDisconnectRelease", TraceLoggingLevel(informationalLevel),
                TraceLoggingNTStatus(params->IoStatus.Status, "ReadStatus"));
            transfer.Hdr.Status = USBD_STATUS_SUCCESS;
            transfer.TransferBufferLength = keyboardReportSize;
            WdfRequestComplete(request, STATUS_SUCCESS);
            return;
        }
    }
#endif
    WdfRequestCompleteWithInformation(request, params->IoStatus.Status, params->IoStatus.Information);
}

_Use_decl_annotations_
VOID ObserveBluetoothRead(WDFREQUEST request, WDFIOTARGET target, PWDF_REQUEST_COMPLETION_PARAMS params, WDFCONTEXT context)
{
    UNREFERENCED_PARAMETER(target);
    auto& transfer = *static_cast<_BRB_L2CA_ACL_TRANSFER*>(context);
    static volatile LONG64 seenLengths = 0;
    static volatile LONG64 seenSpecialKeys = 0;
    const bool logging = TraceLoggingProviderEnabled(transportProvider, informationalLevel, 0);
    if ((logging || processBluetooth) && NT_SUCCESS(params->IoStatus.Status) && NT_SUCCESS(transfer.Hdr.Status)) {
        const ULONG size = transfer.BufferSize;
        if (logging && FirstObservedLength(&seenLengths, size)) {
            TraceLoggingWrite(transportProvider, "BluetoothAclRead", TraceLoggingLevel(informationalLevel),
                TraceLoggingUInt32(size, "BufferSize"),
                TraceLoggingUInt32(transfer.RemainingBufferSize, "RemainingBufferSize"));
        }
        using namespace free_magic::a1843;
        auto* packet = size ? GetReceiveBuffer(request)->data(size) : nullptr;
#ifdef FREE_MAGIC_RUNTIME
        free_magic::driver::ObserveControlReply(WdfIoTargetGetDevice(target), transfer, packet);
#endif
        if (size == keyboardReportSize + 1 || size == bluetoothBatteryReportSize + 1) {
            const auto* report = hidpInputReport(packet, size);
            if (logging && isKeyboardReport(report, size - 1)) {
                const auto flags = report[specialKeyByte];
                if (flags && FirstObservedLength(&seenSpecialKeys, flags)) {
                    TraceLoggingWrite(transportProvider, "BluetoothSpecialKeys", TraceLoggingLevel(informationalLevel),
                        TraceLoggingBoolean((flags & fnMask) != 0, "Fn"),
                        TraceLoggingBoolean((flags & ejectMask) != 0, "Eject"));
                }
            }
            BluetoothBatteryState battery{};
            if (decodeBluetoothBattery(report, size - 1, battery)) {
                if (logging) {
                    TraceLoggingWrite(transportProvider, "BluetoothBattery", TraceLoggingLevel(informationalLevel),
                        TraceLoggingUInt32(battery.percent, "Percent"),
                        TraceLoggingBoolean(battery.charging, "Charging"),
                        TraceLoggingBoolean(battery.fullyCharged, "FullyCharged"));
                }
#ifdef FREE_MAGIC_RUNTIME
                free_magic::driver::SetBluetoothBattery(target, transfer.BtAddress, battery);
#endif
            }
#ifdef FREE_MAGIC_RUNTIME
            if (report && size == keyboardReportSize + 1) {
                free_magic::driver::RewriteReport(target, packet + 1, size - 1, free_magic::Transport::bluetooth,
                                                    transfer.ChannelHandle, transfer.BtAddress);
            }
#endif
        }
    }
#ifdef FREE_MAGIC_RUNTIME
    else if (TransportDisconnected(params->IoStatus.Status) || TransportDisconnected(transfer.Hdr.Status)) {
        using namespace free_magic::a1843;
        auto* packet = GetReceiveBuffer(request)->data(keyboardReportSize + 1);
        if (packet && free_magic::driver::ReleaseTransportInput(target, transfer.ChannelHandle, packet + 1)) {
            TraceLoggingWrite(transportProvider, "BluetoothDisconnectRelease", TraceLoggingLevel(informationalLevel),
                TraceLoggingNTStatus(params->IoStatus.Status, "ReadStatus"));
            packet[0] = 0xa1;
            transfer.Hdr.Status = STATUS_SUCCESS;
            transfer.Hdr.BtStatus = BTH_ERROR_SUCCESS;
            transfer.BufferSize = keyboardReportSize + 1;
            transfer.RemainingBufferSize = 0;
            WdfRequestComplete(request, STATUS_SUCCESS);
            return;
        }
    }
#endif
    WdfRequestCompleteWithInformation(request, params->IoStatus.Status, params->IoStatus.Information);
}

_Use_decl_annotations_
VOID ObserveBluetoothChannel(WDFREQUEST request, WDFIOTARGET target, PWDF_REQUEST_COMPLETION_PARAMS params, WDFCONTEXT context)
{
    const auto& header = *static_cast<const BRB_HEADER*>(context);
    const bool incoming = header.Type == BRB_L2CA_OPEN_CHANNEL_RESPONSE ||
        header.Type == BRB_L2CA_OPEN_ENHANCED_CHANNEL_RESPONSE;
    const bool enhanced = header.Type == BRB_L2CA_OPEN_ENHANCED_CHANNEL ||
        header.Type == BRB_L2CA_OPEN_ENHANCED_CHANNEL_RESPONSE;
    const auto psm = enhanced ? static_cast<const _BRB_L2CA_OPEN_ENHANCED_CHANNEL*>(context)->Psm :
        static_cast<const _BRB_L2CA_OPEN_CHANNEL*>(context)->Psm;
#ifdef FREE_MAGIC_RUNTIME
    if (psm == PSM_HID_CONTROL && NT_SUCCESS(params->IoStatus.Status) && NT_SUCCESS(header.Status) &&
        header.BtStatus == BTH_ERROR_SUCCESS) {
        const auto channel = enhanced ? static_cast<const _BRB_L2CA_OPEN_ENHANCED_CHANNEL*>(context)->ChannelHandle :
            static_cast<const _BRB_L2CA_OPEN_CHANNEL*>(context)->ChannelHandle;
        const auto address = enhanced ? static_cast<const _BRB_L2CA_OPEN_ENHANCED_CHANNEL*>(context)->BtAddress :
            static_cast<const _BRB_L2CA_OPEN_CHANNEL*>(context)->BtAddress;
        free_magic::driver::SetBluetoothControl(WdfIoTargetGetDevice(target), {address, channel});
    }
#else
    UNREFERENCED_PARAMETER(target);
#endif
    if (incoming || psm == PSM_HID_CONTROL || psm == PSM_HID_INTERRUPT) {
        TraceLoggingWrite(transportProvider, "BluetoothHidChannelOpen", TraceLoggingLevel(informationalLevel),
            TraceLoggingUInt16(psm, "Psm"), TraceLoggingBoolean(enhanced, "Enhanced"),
            TraceLoggingBoolean(incoming, "Incoming"),
            TraceLoggingNTStatus(params->IoStatus.Status, "RequestStatus"),
            TraceLoggingNTStatus(header.Status, "BluetoothStatus"));
    }
    WdfRequestCompleteWithInformation(request, params->IoStatus.Status, params->IoStatus.Information);
}

static bool IsBluetoothChannelOpen(const BRB_HEADER& header)
{
    switch (header.Type) {
    case BRB_L2CA_OPEN_CHANNEL:
        return header.Length >= sizeof(_BRB_L2CA_OPEN_CHANNEL);
    case BRB_L2CA_OPEN_CHANNEL_RESPONSE:
        return header.Length >= sizeof(_BRB_L2CA_OPEN_CHANNEL) &&
            reinterpret_cast<const _BRB_L2CA_OPEN_CHANNEL&>(header).Response == CONNECT_RSP_RESULT_SUCCESS;
    case BRB_L2CA_OPEN_ENHANCED_CHANNEL:
        return header.Length >= sizeof(_BRB_L2CA_OPEN_ENHANCED_CHANNEL);
    case BRB_L2CA_OPEN_ENHANCED_CHANNEL_RESPONSE:
        return header.Length >= sizeof(_BRB_L2CA_OPEN_ENHANCED_CHANNEL) &&
            reinterpret_cast<const _BRB_L2CA_OPEN_ENHANCED_CHANNEL&>(header).Response == CONNECT_RSP_RESULT_SUCCESS;
    default:
        return false;
    }
}

_Use_decl_annotations_
VOID ObserveBluetoothWrite(WDFREQUEST request, WDFIOTARGET target, PWDF_REQUEST_COMPLETION_PARAMS params, WDFCONTEXT context)
{
    using namespace free_magic::a1843;
    const auto& transfer = *static_cast<const _BRB_L2CA_ACL_TRANSFER*>(context);
    const auto* buffer = GetReceiveBuffer(request);
#ifdef FREE_MAGIC_RUNTIME
    const auto status = NT_SUCCESS(params->IoStatus.Status) ? transfer.Hdr.Status : params->IoStatus.Status;
    if (buffer->stackWrite && free_magic::driver::BluetoothWriteRejected(status)) {
        free_magic::driver::RejectStackControlWrite(WdfIoTargetGetDevice(target), buffer->stackWrite);
    }
#else
    UNREFERENCED_PARAMETER(target);
#endif
    if (transfer.BufferSize == 1 && TraceLoggingProviderEnabled(transportProvider, informationalLevel, 0)) {
        const auto command = hidpPowerCommand(buffer->data(1), 1);
        if (command != HidpPower::none) {
            TraceLoggingWrite(transportProvider, "BluetoothHidPowerCommand", TraceLoggingLevel(informationalLevel),
                TraceLoggingBoolean(command == HidpPower::suspend, "Suspend"),
                TraceLoggingNTStatus(params->IoStatus.Status, "RequestStatus"),
                TraceLoggingNTStatus(transfer.Hdr.Status, "BluetoothStatus"));
        }
    }
    WdfRequestCompleteWithInformation(request, params->IoStatus.Status, params->IoStatus.Information);
}

_Use_decl_annotations_
VOID ObserveInternalRequest(WDFQUEUE queue, WDFREQUEST request, size_t outputLength, size_t inputLength, ULONG code)
{
    UNREFERENCED_PARAMETER(outputLength);
    UNREFERENCED_PARAMETER(inputLength);
    PFN_WDF_REQUEST_COMPLETION_ROUTINE completion = nullptr;
    PVOID argument = nullptr;
    unsigned long long stackWrite = 0;
    const bool logging = TraceLoggingProviderEnabled(transportProvider, informationalLevel, 0);
    if ((logging || processUsb || processBluetooth) && WdfRequestGetRequestorMode(request) == KernelMode) {
        argument = IoGetCurrentIrpStackLocation(WdfRequestWdmGetIrp(request))->Parameters.Others.Argument1;
        if ((logging || processUsb) && argument && code == IOCTL_INTERNAL_USB_SUBMIT_URB) {
            const auto* transfer = static_cast<const _URB_BULK_OR_INTERRUPT_TRANSFER*>(argument);
            if (transfer->Hdr.Length >= sizeof(*transfer) && transfer->Hdr.Function == URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER &&
                (transfer->TransferFlags & USBD_TRANSFER_DIRECTION_IN)) {
                *GetReceiveBuffer(request) = {transfer->TransferBuffer, transfer->TransferBufferMDL,
                                             transfer->TransferBufferLength};
                completion = ObserveUsbRead;
            }
        } else if ((logging || processBluetooth) && argument && code == IOCTL_INTERNAL_BTH_SUBMIT_BRB) {
            const auto& header = *static_cast<const BRB_HEADER*>(argument);
            if (header.Type == BRB_L2CA_ACL_TRANSFER && header.Length >= sizeof(_BRB_L2CA_ACL_TRANSFER)) {
                const auto* transfer = static_cast<const _BRB_L2CA_ACL_TRANSFER*>(argument);
                if (transfer->TransferFlags & ACL_TRANSFER_DIRECTION_IN) {
                    completion = ObserveBluetoothRead;
                } else {
#ifdef FREE_MAGIC_RUNTIME
                    const ReceiveBuffer buffer{transfer->Buffer, transfer->BufferMDL, transfer->BufferSize};
                    stackWrite = free_magic::driver::NoteStackControlWrite(WdfIoQueueGetDevice(queue), *transfer, buffer.data(1));
#endif
                    if (stackWrite || (logging && transfer->BufferSize == 1)) {
                        completion = ObserveBluetoothWrite;
                    }
                }
                if (completion) {
                    *GetReceiveBuffer(request) = {transfer->Buffer, transfer->BufferMDL, transfer->BufferSize, stackWrite};
                }
            } else if (IsBluetoothChannelOpen(header)) {
                completion = ObserveBluetoothChannel;
            }
#ifdef FREE_MAGIC_RUNTIME
            if (header.Type == BRB_L2CA_CLOSE_CHANNEL && header.Length >= sizeof(_BRB_L2CA_CLOSE_CHANNEL)) {
                const auto& closing = *static_cast<const _BRB_L2CA_CLOSE_CHANNEL*>(argument);
                free_magic::driver::ForgetBluetoothControl(WdfIoQueueGetDevice(queue),
                                                           {closing.BtAddress, closing.ChannelHandle});
            }
#endif
        }
    }

    const auto target = WdfDeviceGetIoTarget(WdfIoQueueGetDevice(queue));
    WdfRequestFormatRequestUsingCurrentType(request);
    WDF_REQUEST_SEND_OPTIONS options;
    WDF_REQUEST_SEND_OPTIONS_INIT(&options, completion
        ? WDF_REQUEST_SEND_OPTION_IGNORE_TARGET_STATE : WDF_REQUEST_SEND_OPTION_SEND_AND_FORGET);
    if (completion) {
        WdfRequestSetCompletionRoutine(request, completion, argument);
    }
    if (!WdfRequestSend(request, target, &options)) {
#ifdef FREE_MAGIC_RUNTIME
        if (stackWrite) free_magic::driver::RejectStackControlWrite(WdfIoQueueGetDevice(queue), stackWrite);
#endif
        WdfRequestComplete(request, WdfRequestGetStatus(request));
    }
}
#endif

extern "C" DRIVER_INITIALIZE DriverEntry;
static EVT_WDF_DRIVER_DEVICE_ADD AttachFilter;

_Use_decl_annotations_
NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING registryPath)
{
    WDF_DRIVER_CONFIG config;
    WDF_DRIVER_CONFIG_INIT(&config, AttachFilter);
#ifdef FREE_MAGIC_OBSERVE_TRANSPORT
    TraceLoggingRegister(transportProvider);
    config.EvtDriverUnload = UnregisterTransportProvider;
#endif
    const NTSTATUS status = WdfDriverCreate(driver, registryPath, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
#ifdef FREE_MAGIC_OBSERVE_TRANSPORT
    if (!NT_SUCCESS(status)) {
        TraceLoggingUnregister(transportProvider);
    }
#endif
    return status;
}

_Use_decl_annotations_
NTSTATUS AttachFilter(WDFDRIVER driver, PWDFDEVICE_INIT deviceInit)
{
    UNREFERENCED_PARAMETER(driver);
    WdfFdoInitSetFilter(deviceInit);
    WDF_OBJECT_ATTRIBUTES deviceAttributes;
#ifdef FREE_MAGIC_RUNTIME
    using namespace free_magic::driver;
    WCHAR enumerator[16]{};
    ULONG bytes = 0;
    DECLARE_CONST_UNICODE_STRING(usbEnumerator, L"USB");
    const UNICODE_STRING actualEnumerator{usbEnumerator.Length, usbEnumerator.MaximumLength, enumerator};
    const bool wired = NT_SUCCESS(WdfFdoInitQueryProperty(deviceInit, DevicePropertyEnumeratorName,
        sizeof(enumerator), enumerator, &bytes)) && bytes == sizeof(L"USB") &&
        RtlEqualUnicodeString(&actualEnumerator, &usbEnumerator, TRUE);
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&deviceAttributes, RuntimeState);
    WDF_PNPPOWER_EVENT_CALLBACKS power;
    WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&power);
    power.EvtDeviceD0Entry = StartRuntime;
    power.EvtDeviceD0Exit = ClearRuntime;
    WdfDeviceInitSetPnpPowerEventCallbacks(deviceInit, &power);
#else
    WDF_OBJECT_ATTRIBUTES_INIT(&deviceAttributes);
#endif
#ifdef FREE_MAGIC_OBSERVE_TRANSPORT
    WDF_OBJECT_ATTRIBUTES requestAttributes;
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&requestAttributes, ReceiveBuffer);
    WdfDeviceInitSetRequestAttributes(deviceInit, &requestAttributes);
#endif
    WDFDEVICE device;
    const NTSTATUS status = WdfDeviceCreate(&deviceInit, &deviceAttributes, &device);
#ifdef FREE_MAGIC_OBSERVE_TRANSPORT
    if (NT_SUCCESS(status)) {
        WDF_IO_QUEUE_CONFIG queue;
        WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queue, WdfIoQueueDispatchParallel);
        queue.PowerManaged = WdfFalse;
        queue.EvtIoInternalDeviceControl = ObserveInternalRequest;
        const NTSTATUS queueStatus = WdfIoQueueCreate(device, &queue, WDF_NO_OBJECT_ATTRIBUTES, WDF_NO_HANDLE);
        if (!NT_SUCCESS(queueStatus)) {
            TraceLoggingWrite(transportProvider, "ObservationQueueUnavailable", TraceLoggingLevel(informationalLevel),
                TraceLoggingNTStatus(queueStatus, "Status"));
        }
#ifdef FREE_MAGIC_RUNTIME
        if (NT_SUCCESS(queueStatus)) {
            const auto controlStatus = free_magic::driver::CreateControl(device, wired);
            if (!NT_SUCCESS(controlStatus)) {
                TraceLoggingWrite(transportProvider, "ControlUnavailable", TraceLoggingLevel(informationalLevel),
                    TraceLoggingNTStatus(controlStatus, "Status"));
            }
        }
#endif
    }
#endif
    return status;
}
