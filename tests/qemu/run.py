"""Run the acceptance probe against the existing isolated QEMU Bluetooth fixture."""
import re
import socket
import subprocess
import sys
import time
from pathlib import Path


def fixture(command, port=33243):
    with socket.create_connection(("127.0.0.1", port), timeout=35) as channel:
        channel.sendall((command + "\n").encode())
        return channel.makefile().readline().strip()


def run(lab, mode):
    serial = lab / "qemu-desktop-serial.log"
    monitor = lab / "qmp.py"

    def qmp(*args):
        subprocess.run([sys.executable, str(monitor), *args], check=True)

    def guest(command, *, executable=r"D:\GuestQA.exe"):
        offset = serial.stat().st_size
        qmp("key", "meta_l-r")
        time.sleep(4)
        qmp("key", "ctrl-a")
        time.sleep(0.25)
        qmp("type", rf"cmd /c {executable} {command} >COM1 2>&1")
        return offset

    def expect(pattern, offset, timeout=25):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            observed = serial.read_bytes()[offset:].decode("ascii", "replace")
            match = re.search(pattern, observed)
            if match:
                print(match.group(), flush=True)
                return offset + match.end()
            if any(marker in observed for marker in ("FM_NO_FIXTURE", "FM_KEY_FAILED", "FM_ALTGR_NO_LAYOUT",
                                                     "FM_ALTGR RESULT=0", "FM_BATTERY_FAIL")):
                break
            time.sleep(0.2)
        raise RuntimeError(f"Expected {pattern}. Guest reported: {observed!r}")

    def require(command, expected, port=33243):
        actual = fixture(command, port)
        if actual != expected:
            raise RuntimeError(f"{command}: expected {expected!r}, got {actual!r}")
        print(actual, flush=True)

    def usb(command, expected):
        require(command, expected, 33245)

    def usb_ready():
        deadline = time.monotonic() + 18
        while time.monotonic() < deadline:
            if fixture("status", 33245) == "USB keyboard=1":
                return
            time.sleep(0.3)
        raise RuntimeError("Windows did not start the virtual USB keyboard")

    def test_usb():
        usb("attach", "USB attached")
        try:
            usb_ready()
            offset = guest("usb-input --slow-input")
            expect("FM_READY", offset)
            time.sleep(0.75)
            usb("keys", "USB keys sent")
            expect("FM_INPUT KEYS=1 BATTERY=61", offset, timeout=65)
        finally:
            usb("detach", "USB detached")

    if mode == "--usb":
        test_usb()
        return
    if mode == "--battery":
        usb("attach", "USB attached")
        try:
            usb_ready()
            usb("battery 61 1", "USB battery=61 flags=1")
            offset = guest(r"-NoProfile -ExecutionPolicy Bypass -File D:\BatteryQA.ps1", executable="powershell.exe")
            for percent, flags in ((10, 1), (5, 1), (100, 5)):
                offset = expect(rf"FM_BATTERY_READY {percent}\b", offset, timeout=65)
                usb(f"battery {percent} {flags}", f"USB battery={percent} flags={flags}")
            expect(r"FM_BATTERY PASS", offset, timeout=65)
        finally:
            usb("detach", "USB detached")
        return
    if mode == "--altgr":
        def check_altgr(command, expected, port):
            offset = guest(command)
            expect("FM_ALTGR_READY", offset)
            require("altgr", expected, port)
            expect("FM_ALTGR RESULT=1 CHARACTERS=0443,20BD", offset)

        require("status", "HID interrupt channel=1")
        check_altgr("altgr", "Sent altgr", 33243)
        usb("attach", "USB attached")
        try:
            usb_ready()
            check_altgr("usb-altgr", "USB altgr sent", 33245)
        finally:
            usb("detach", "USB detached")
        return
    if mode == "--dual":
        require("status", "HID interrupt channel=1")
        offset = expect("FM_SWITCH USB=0 BT=1 CONTROL=1 HELD=0", guest("switch"))
        require("hold", "Sent hold")
        offset = expect("FM_SWITCH USB=0 BT=1 CONTROL=1 HELD=1", offset)
        usb("attach", "USB attached")
        try:
            usb_ready()
            offset = expect("FM_SWITCH USB=1 BT=1 CONTROL=0 HELD=1", offset)
            require("disconnect", "Bluetooth detached")
            offset = expect("FM_SWITCH USB=1 BT=0 CONTROL=0 HELD=0", offset)
            usb("hold", "USB hold")
            offset = expect("FM_SWITCH USB=1 BT=0 CONTROL=0 HELD=1", offset)
        finally:
            usb("detach", "USB detached")
        offset = expect("FM_SWITCH USB=0 BT=0 CONTROL=0 HELD=0", offset)
        require("peer-reconnect", "Keyboard initiated both HID channels")
        expect("FM_SWITCH USB=0 BT=1 CONTROL=1 HELD=0", offset)
        test_usb()
        return

    require("status", "HID interrupt channel=1")
    offset = guest("input --slow-input")
    expect("FM_READY", offset)
    require("keys", "Sent keys")
    expect("FM_INPUT KEYS=1 BATTERY=82", offset, timeout=65)
    expect("FM_BT_QUERY=82", guest("battery-query"))
    require("accept", "OK: accept")
    expect(r"FM_CONTROLS SLEEP=1 NAME=0 RESET=0", guest("controls"))
    require("reject", "OK: reject")
    expect(r"FM_CONTROLS SLEEP=1 NAME=1117 RESET=1117", guest("controls"))
    require("silent", "OK: silent")
    expect(r"FM_CONTROLS SLEEP=1 NAME=0 RESET=121", guest("controls"))
    require("peer-reconnect", "Keyboard initiated both HID channels")
    require("accept", "OK: accept")
    expect(r"FM_CONTROLS SLEEP=1 NAME=0 RESET=0", guest("controls"))


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] not in ("--dual", "--usb", "--altgr", "--battery")):
        raise SystemExit("Usage: python tests/qemu/run.py PATH_TO_ISOLATED_QEMU_LAB [--dual|--usb|--altgr|--battery]")
    run(Path(sys.argv[1]).resolve(), sys.argv[2] if len(sys.argv) == 3 else "")
