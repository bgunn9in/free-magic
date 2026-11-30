#include "report_mapper.h"
#include "a1843_report.h"
#include "keyboard_output.h"
#include "usb_preview.h"
#include <array>
#include <cstdint>
#include <span>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

using namespace free_magic;

void usbPreview()
{
    std::array<unsigned char, 10> report{1, 0x94, 0, 0x68, 0x67, 0x9c, 0x6b, 0, 0, 3};
    constexpr std::array<unsigned char, 10> expected{1, 0x58, 0, 0x46, 0x2e, 0x53, 0x6b, 0x49, 0, 0};
    assert(a1843::applyUsbPreview(report.data(), 10));
    assert(report == expected);

    report = {1, 0x44, 0, 0x69, 0x6a, 0, 0, 0, 0, 0};
    assert(a1843::applyUsbPreview(report.data(), 10));
    assert((report == std::array<unsigned char, 10>{1, 0x88, 0, 0x47, 0x48, 0, 0, 0, 0, 0}));

    report = {1, 0, 0, 4, 5, 6, 7, 8, 9, 2};
    assert(a1843::applyUsbPreview(report.data(), 10));
    assert((report == std::array<unsigned char, 10>{1, 0, 0, 1, 1, 1, 1, 1, 1, 0}));

    report = {1, 0x08, 0, 1, 0x68, 0, 0, 0, 0, 2};
    const auto rollover = report;
    assert(!a1843::applyUsbPreview(report.data(), 10) && report == rollover);
    report = {1, 0x04, 1, 0x68, 0, 0, 0, 0, 0, 2};
    const auto unexpected = report;
    assert(!a1843::applyUsbPreview(report.data(), 10) && report == unexpected);
    assert(!a1843::applyUsbPreview(report.data(), 9) && report == unexpected);
    assert(!a1843::applyUsbPreview(nullptr, 10));

    report = {1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const auto released = report;
    assert(a1843::applyUsbPreview(report.data(), 10) && report == released);
}

void keyboardOutput()
{
    KeyboardOutput output;
    ReportChanges changes;
    Settings settings;
    settings.apply_modifier_preset(ModifierPreset::windows);
    settings.eject = EjectMode::print_screen;

    std::array<unsigned char, 10> report{1, 4, 0, 0x41, 0x68, 0, 0, 0, 0, 3};
    assert(output.rewrite(report.data(), report.size(), settings, changes));
    assert((report == std::array<unsigned char, 10>{1, 8, 0, 0x46, 0, 0, 0, 0, 0, 0}));
    assert(changes.count == 1 && changes.events[0].action == (Action{ActionKind::consumer, 0xcd}));

    report = {1, 4, 0, 0x41, 0x68, 0, 0, 0, 0, 1};
    settings.apply_modifier_preset(ModifierPreset::apple);
    assert(output.rewrite(report.data(), report.size(), settings, changes));
    assert(report[1] == 8 && report[3] == 0x46 && changes.count == 0);

    report = {1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(output.rewrite(report.data(), report.size(), settings, changes));
    assert((report == std::array<unsigned char, 10>{1, 0, 0, 0, 0, 0, 0, 0, 0, 0}));

    std::array<unsigned char, 11> packet{0xa1, 1, 4, 0, 0x49, 0, 0, 0, 0, 0, 1};
    assert(a1843::hidpInputReport(packet.data(), packet.size()));
    assert(output.rewrite(packet.data() + 1, packet.size() - 1, settings, changes));
    assert((packet == std::array<unsigned char, 11>{0xa1, 1, 4, 0, 0x46, 0x49, 0, 0, 0, 0, 0}));

    // The KMDF transport teardown clears KeyboardOutput before the next device session.
    output = {};
    settings.apply_modifier_preset(ModifierPreset::windows);
    report = {1, 4, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(output.rewrite(report.data(), report.size(), settings, changes));
    assert((report == std::array<unsigned char, 10>{1, 8, 0, 0, 0, 0, 0, 0, 0, 0}));
    output = {};
    packet = {0xa1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(output.rewrite(packet.data() + 1, packet.size() - 1, settings, changes));
    assert((packet == std::array<unsigned char, 11>{0xa1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
}

int main()
{
    usbPreview();
    keyboardOutput();
    constexpr Action playPause{ActionKind::consumer, 0xcd};
    Settings settings;
    ReportMapper mapper;
    ReportChanges output;

    std::array<std::uint8_t, 10> report{1, 0, 0, 0x41, 0x41, 0, 0, 0, 0, 2};
    assert(mapper.update(report, settings, output));
    assert(output.count == 1 && output.events[0].action == playPause && output.events[0].pressed);
    assert(mapper.update(report, settings, output) && output.count == 0);

    const auto original = report;
    report[3] = 1;
    assert(!mapper.update(report, settings, output) && output.count == 0);
    report = original;
    report[0] = 3;
    assert(!mapper.update(report, settings, output) && output.count == 0);
    report = original;
    report[9] = 4;
    assert(!mapper.update(report, settings, output) && output.count == 0);
    assert(!mapper.update(std::span(report).first(9), settings, output) && output.count == 0);
    assert(mapper.update(original, settings, output) && output.count == 0);

    mapper.reset(output);
    assert(output.count == 1 && output.events[0].action == playPause && !output.events[0].pressed);
    mapper.reset(output);
    assert(output.count == 0);

    settings.eject = EjectMode::print_screen;
    settings.set_modifier(Key::fn, Modifier::insert);
    report = {1, 0, 0, 0, 0, 0, 0, 0, 0, 3};
    assert(mapper.update(report, settings, output));
    assert(output.count == 2);
    assert(output.events[0].action == Action::keyboard(Key::insert) && output.events[0].pressed);
    assert(output.events[1].action == Action::keyboard(Key::print_screen) && output.events[1].pressed);

    report[9] = 0;
    assert(mapper.update(report, settings, output) && output.count == 2);
    assert(!output.events[0].pressed && !output.events[1].pressed);

    report[9] = 1;
    assert(mapper.update(report, settings, output) && output.count == 1 && output.events[0].pressed);
    report[9] = 0;
    report[3] = static_cast<std::uint8_t>(Key::f13);
    assert(mapper.update(report, settings, output) && output.count == 0);
    report[3] = 0;
    assert(mapper.update(report, settings, output) && output.count == 1);
    assert(output.events[0].action == Action::keyboard(Key::print_screen) && !output.events[0].pressed);

    settings.set_modifier(Key::fn, Modifier::fn);
    settings.fn_emoji = true;
    report[9] = 2;
    assert(mapper.update(report, settings, output) && output.count == 0);
    report[9] = 0;
    assert(mapper.update(report, settings, output) && output.count == 1);
    assert(output.events[0].action == Action::application(AppCommand::emoji_picker) && output.events[0].pressed);
    report[9] = 2;
    assert(mapper.update(report, settings, output) && output.count == 0);
    report[3] = static_cast<std::uint8_t>(Key::f8);
    assert(mapper.update(report, settings, output) && output.count == 1 && output.events[0].action == playPause);
    report[9] = 0;
    assert(mapper.update(report, settings, output) && output.count == 0);
    report[3] = 0;
    assert(mapper.update(report, settings, output) && output.count == 1 && !output.events[0].pressed);
    report[9] = 2;
    assert(mapper.update(report, settings, output) && output.count == 0);
    mapper.reset(output);
    assert(output.count == 0);

    a1843::BluetoothBatteryState battery{};
    std::array<unsigned char, 3> batteryReport{0x90, 0x03, 95};
    assert(a1843::decodeBluetoothBattery(batteryReport.data(), 3, battery));
    assert(battery.percent == 95 && battery.charging && !battery.fullyCharged);
    batteryReport = {0x90, 0x05, 100};
    assert(a1843::decodeBluetoothBattery(batteryReport.data(), 3, battery));
    assert(battery.percent == 100 && !battery.charging && battery.fullyCharged);
    batteryReport[2] = 0xff;
    assert(!a1843::decodeBluetoothBattery(batteryReport.data(), 3, battery));
    batteryReport = {1, 0, 95};
    assert(!a1843::decodeBluetoothBattery(batteryReport.data(), 3, battery));
    assert(!a1843::decodeBluetoothBattery(batteryReport.data(), 2, battery));

    std::array<unsigned char, 4> batteryPacket{0xa1, 0x90, 0x05, 100};
    assert(a1843::decodeHidpBattery(batteryPacket.data(), batteryPacket.size(), battery));
    assert(battery.percent == 100 && battery.fullyCharged);
    std::array<unsigned char, 5> wrappedBattery{0xa1, 0xf0, 0x90, 0x03, 82};
    assert(a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size(), battery));
    assert(battery.percent == 82 && battery.charging && !battery.fullyCharged);
    assert(!a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size() - 1, battery));
    wrappedBattery[4] = 101;
    assert(!a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size(), battery));
    wrappedBattery = {0xa1, 0xf1, 0x90, 0x03, 82};
    assert(!a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size(), battery));
    wrappedBattery = {0xa1, 0xf0, 0x01, 0x03, 82};
    assert(!a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size(), battery));
    wrappedBattery = {0xa2, 0xf0, 0x90, 0x03, 82};
    assert(!a1843::decodeHidpBattery(wrappedBattery.data(), wrappedBattery.size(), battery));
    assert(!a1843::decodeHidpBattery(nullptr, wrappedBattery.size(), battery));
    batteryPacket[0] = 0xa2;
    assert(!a1843::decodeHidpBattery(batteryPacket.data(), batteryPacket.size(), battery));
    assert(!a1843::hidpInputReport(batteryPacket.data(), 1));
    assert(!a1843::hidpInputReport(nullptr, 4));

    constexpr unsigned char suspend[] = {0x13};
    constexpr unsigned char resume[] = {0x14};
    constexpr unsigned char unplug[] = {0x15};
    static_assert(a1843::hidpPowerCommand(suspend, 1) == a1843::HidpPower::suspend);
    static_assert(a1843::hidpPowerCommand(resume, 1) == a1843::HidpPower::resume);
    static_assert(a1843::hidpPowerCommand(unplug, 1) == a1843::HidpPower::none);
    static_assert(a1843::hidpPowerCommand(suspend, 0) == a1843::HidpPower::none);
    static_assert(a1843::hidpPowerCommand(nullptr, 1) == a1843::HidpPower::none);

    constexpr std::array<unsigned char, 11> keyboardPacket{0xa1, 1, 0, 0, 4, 0, 0, 0, 0, 0, 3};
    const auto* hidReport = a1843::hidpInputReport(keyboardPacket.data(), 11);
    assert(a1843::isKeyboardReport(hidReport, 10) && hidReport[a1843::specialKeyByte] == 3);
    assert(!a1843::isKeyboardReport(hidReport, 9));
}
