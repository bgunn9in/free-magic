"""Loopback usbredir fixture for the two A1843 interfaces used by Free Magic."""
import asyncio
import struct

from reports import altgr_reports, key_reports

VID, PID = 0x05AC, 0x026C
NEUTRAL = bytes((1, 0, 0, 0, 0, 0, 0, 0, 0, 0))
HOLD_OPTION = bytes((1, 4)) + NEUTRAL[2:]
BATTERY = bytes((0x90, 3, 61))
BATTERY_DESCRIPTOR = bytes.fromhex(
    "06 00 FF 09 14 A1 01 85 90 05 85 09 46 09 44 09 61 15 00 25 01 "
    "75 01 95 03 81 02 75 05 95 01 81 03 09 65 75 08 95 01 25 64 81 02 C0"
)
KEYBOARD_DESCRIPTOR = bytes.fromhex(
    "05 01 09 06 A1 01 85 01 05 07 19 E0 29 E7 15 00 25 01 75 01 95 08 81 02 "
    "75 08 95 01 81 03 19 00 29 FF 26 FF 00 95 06 81 00 "
    "05 0C 09 B8 25 01 75 01 95 01 81 02 06 FF 00 09 03 81 02 75 06 81 03 "
    "05 08 19 01 29 05 75 01 95 05 91 02 75 03 95 01 91 03 C0"
)
REPORTS = (BATTERY_DESCRIPTOR, KEYBOARD_DESCRIPTOR)
DEVICE = struct.pack("<BBHBBBBHHHBBBB", 18, 1, 0x0200, 0, 0, 0, 64, VID, PID, 0x0100, 1, 2, 3, 1)


def hid_descriptor(interface):
    return struct.pack("<BBHBBBH", 9, 0x21, 0x0111, 0, 1, 0x22, len(REPORTS[interface]))


CONFIG = bytes((9, 2, 59, 0, 2, 1, 0, 0x80, 50)) + b"".join(
    bytes((9, 4, i, 0, 1, 3, i, i, 0)) + hid_descriptor(i) + bytes((7, 5, 0x81 + i, 3, 16, 0, 8))
    for i in range(2)
)
assert len(CONFIG) == CONFIG[2]


class UsbKeyboard:
    def __init__(self):
        self.writer = None
        self.attached = False
        self.endpoints = set()
        self.config = 0
        self.header = "<III"
        self.battery = BATTERY

    def send(self, kind, request, data=b""):
        self.writer.write(struct.pack(self.header, kind, len(data), request) + data)

    def topology(self):
        kinds, intervals, interfaces, sizes = ([255] * 32, [0] * 32, [0] * 32, [0] * 32)
        for ep in (0, 16):
            kinds[ep], sizes[ep] = 0, 64
        for ep in (17, 18):
            kinds[ep], intervals[ep], interfaces[ep], sizes[ep] = 3, 8, ep - 17, 16
        self.send(5, 0, bytes(kinds + intervals + interfaces) + struct.pack("<32H", *sizes))
        fields = (b"\x00\x01", b"\x03\x03", b"\x00\x01", b"\x00\x01")
        self.send(4, 0, struct.pack("<I", 2) + b"".join(field.ljust(32, b"\0") for field in fields))

    def control(self, request, kind, value, interface):
        if request == 6 and kind in (0x80, 0x81):
            descriptor, number = value >> 8, value & 0xFF
            if descriptor == 1:
                return DEVICE
            if descriptor == 2:
                return CONFIG
            if descriptor == 3 and number == 0:
                return b"\x04\x03\x09\x04"
            strings = {1: "Free Magic Lab", 2: "Virtual A1843 USB", 3: "FM-USB-LAB-01"}
            if descriptor == 3 and number in strings:
                encoded = strings[number].encode("utf-16le")
                return bytes((2 + len(encoded), 3)) + encoded
            if interface in (0, 1) and descriptor == 0x21:
                return hid_descriptor(interface)
            if interface in (0, 1) and descriptor == 0x22:
                return REPORTS[interface]
        if request == 0 and kind in (0x80, 0x81, 0x82):
            return b"\0\0"
        if request == 1 and kind == 0xA1:
            if interface == 0 and value == 0x0190:
                return self.battery
            if interface == 1 and value == 0x0101:
                return NEUTRAL
        if kind == 0x21 and request in (9, 10, 11):
            return b""
        if kind == 0xA1 and request in (2, 3):
            return bytes((int(request == 3),))
        return None

    def emit(self, data, endpoint=0x82):
        if endpoint not in self.endpoints:
            return False
        self.send(103, 0, struct.pack("<BBH", endpoint, 0, len(data)) + data)
        return True

    async def usbredir(self, reader, writer):
        if self.writer:
            writer.close()
            return
        self.writer, self.header = writer, "<III"
        try:
            capabilities = (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6)
            self.send(0, 0, struct.pack("<64sI", b"Free Magic USB keyboard lab", capabilities))
            await writer.drain()
            kind, size, _ = struct.unpack(self.header, await reader.readexactly(12))
            if kind or not 68 <= size <= 256:
                raise ValueError("Missing usbredir hello")
            advertised, = struct.unpack_from("<I", await reader.readexactly(size), 64)
            if advertised & capabilities != capabilities:
                raise ValueError("QEMU does not support the required usbredir capabilities")
            self.header = "<IIQ"
            while True:
                kind, size, request = struct.unpack(self.header, await reader.readexactly(16))
                if size > 65550:
                    raise ValueError("Overlong usbredir packet")
                body = await reader.readexactly(size)
                if kind == 100:
                    endpoint, code, direction, _, value, index, size = struct.unpack_from("<BBBBHHH", body)
                    answer = self.control(code, direction, value, index)
                    status = 4 if answer is None else 0
                    data = (answer or b"")[:size] if endpoint & 0x80 else b""
                    length = len(data) if endpoint & 0x80 else len(body[10:]) if not status else 0
                    self.send(100, request, struct.pack("<BBBBHHH", endpoint, code, direction, status, value, index, length) + data)
                elif kind in (6, 7):
                    if kind == 6:
                        self.config = body[0]
                        self.topology()
                    self.send(8, request, bytes((0, self.config)))
                elif kind in (9, 10):
                    alternate = body[1] if kind == 9 else 0
                    self.send(11, request, bytes((4 if alternate else 0, body[0], 0)))
                elif kind in (15, 16):
                    endpoint = body[0]
                    if kind == 15:
                        self.endpoints.add(endpoint)
                    else:
                        self.endpoints.discard(endpoint)
                    self.send(17, request, bytes((0, endpoint)))
                elif kind == 3:
                    self.config = 0
                    self.endpoints.clear()
                await writer.drain()
        except (asyncio.IncompleteReadError, ConnectionError):
            pass
        finally:
            self.writer = None
            self.attached = False
            self.endpoints.clear()
            self.battery = BATTERY
            writer.close()

    async def commands(self, reader, writer):
        try:
            command = (await asyncio.wait_for(reader.readline(), 3)).strip()
            reply = b"Unsupported command"
            if command == b"status":
                reply = f"USB keyboard={int(0x82 in self.endpoints)}".encode()
            elif self.writer and self.header == "<IIQ":
                if command == b"attach" and not self.attached:
                    self.topology()
                    self.send(1, 0, struct.pack("<BBBBHHH", 1, 0, 0, 0, VID, PID, 0x0100))
                    self.attached = True
                    reply = b"USB attached"
                elif command == b"detach" and self.attached:
                    self.send(2, 0)
                    self.attached = False
                    self.endpoints.clear()
                    self.battery = BATTERY
                    reply = b"USB detached"
                elif command in (b"hold", b"release") and self.emit(HOLD_OPTION if command == b"hold" else NEUTRAL):
                    reply = b"USB " + command
                elif command == b"keys" and 0x82 in self.endpoints:
                    for report in key_reports(NEUTRAL, BATTERY)[:-1]:
                        self.emit(report)
                        await asyncio.sleep(0.08)
                    reply = b"USB keys sent"
                elif command == b"altgr" and 0x82 in self.endpoints:
                    for report in altgr_reports(NEUTRAL):
                        self.emit(report)
                        await asyncio.sleep(0.08)
                    reply = b"USB altgr sent"
                elif command.startswith(b"battery "):
                    fields = command.split()[1:]
                    if len(fields) == 2 and all(field.isdigit() and len(field) <= 3 for field in fields):
                        percent, flags = map(int, fields)
                        if 0 <= percent <= 100 and 0 <= flags <= 7:
                            self.battery = bytes((0x90, flags, percent))
                            reply = f"USB battery={percent} flags={flags}".encode()
                await self.writer.drain()
            writer.write(reply + b"\n")
            await writer.drain()
        finally:
            writer.close()


async def main():
    keyboard = UsbKeyboard()
    usb = await asyncio.start_server(keyboard.usbredir, "127.0.0.1", 33244)
    commands = await asyncio.start_server(keyboard.commands, "127.0.0.1", 33245)
    async with usb, commands:
        print("Virtual A1843 USB ready", flush=True)
        await asyncio.gather(usb.serve_forever(), commands.serve_forever())


if __name__ == "__main__":
    asyncio.run(main())
