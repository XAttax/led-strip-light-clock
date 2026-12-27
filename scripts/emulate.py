#!/usr/bin/env python3
"""Runs the real firmware in an emulated ESP32 and checks startup, updates and rollbacks.

    pio run -e emulated && python3 scripts/emulate.py      all scenarios, in parallel
    python3 scripts/emulate.py --serve 8080                keep one clock running on that port

Needs Espressif's QEMU: set QEMU_ESP32, or install it in ~/.local/share/ledclock-tools/qemu.
Nothing here can reach the real clock.
"""

import argparse
import contextlib
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import ota_push

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio" / "build" / "emulated"
QEMU = os.environ.get("QEMU_ESP32", str(Path.home() / ".local/share/ledclock-tools/qemu/qemu-esp32"))
FLASH_SIZE = 4 * 1024 * 1024
OTADATA, APP0, APP1, FAULTS = 0xE000, 0x10000, 0x150000, 0x290000
STATE_NEW, STATE_UNDEFINED = 0, 0xFFFFFFFF
PASSWORD = "emulated"


def otadata(state: int) -> bytes:
    """Selects slot app1. STATE_UNDEFINED mimics an old bootloader, unaware of rollbacks."""
    sequence = struct.pack("<I", 2)
    return sequence + b"\xff" * 20 + struct.pack("<II", state, zlib.crc32(sequence, 0xFFFFFFFF))


used_ports: set[int] = set()
port_lock = threading.Lock()


def free_port(kind=socket.SOCK_STREAM) -> int:
    with port_lock:  # the system may offer a port again before QEMU has opened it
        while True:
            with socket.socket(socket.AF_INET, kind) as s:
                s.bind(("127.0.0.1", 0))
                port = s.getsockname()[1]
            if port not in used_ports:
                used_ports.add(port)
                return port


class Clock:
    """An emulated clock. `faults`: misbehaviour of the firmware in (app0, app1)."""

    def __init__(self, faults=("", ""), start_on_app1=False, state=STATE_UNDEFINED, port=None):
        self.port, self.ota_port = port or free_port(), free_port(socket.SOCK_DGRAM)
        self.folder = tempfile.TemporaryDirectory()
        image = Path(self.folder.name) / "flash.bin"
        firmware = (BUILD / "firmware.bin").read_bytes()
        flash = bytearray(b"\xff" * FLASH_SIZE)
        parts = {0x1000: (BUILD / "bootloader.bin").read_bytes(), 0x8000: (BUILD / "partitions.bin").read_bytes(),
                 APP0: firmware, FAULTS: b"".join(f.encode().ljust(16, b"\0") for f in faults)}
        if start_on_app1:
            parts |= {APP1: firmware, OTADATA: otadata(state)}
        for address, data in parts.items():
            flash[address:address + len(data)] = data
        image.write_bytes(flash)
        self.lines: list[str] = []
        self.process = subprocess.Popen(
            [QEMU, "-nographic", "-machine", "esp32", "-drive", f"file={image},if=mtd,format=raw", "-nic",
             f"user,model=open_eth,hostfwd=tcp:127.0.0.1:{self.port}-:80,hostfwd=udp:127.0.0.1:{self.ota_port}-:3232"],
            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in iter(self.process.stdout.readline, b""):
            self.lines.append(line.decode(errors="replace").rstrip())

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.process.kill()
        self.process.wait()
        self.folder.cleanup()

    @property
    def starts(self) -> int:
        return sum(line.startswith("ets ") for line in self.lines)

    def state(self):
        return ota_push.get_json("127.0.0.1", "/api/v1/state", 3, self.port)

    def wait(self, what: str, condition, timeout=80):
        deadline, last = time.time() + timeout, None
        while time.time() < deadline:
            last = self.state() or last
            if last and condition(last):
                return last
            time.sleep(0.3)
        raise AssertionError(f"timeout waiting for: {what}. Last boot state: {last and last['boot']}")

    def wait_confirmed(self, slot: str):
        return self.wait(f"{slot} confirmed", lambda s: s["boot"]["slot"] == slot and s["boot"]["confirmed"])


def image() -> bytes:
    return (BUILD / "firmware.bin").read_bytes()


def healthy():
    """a healthy firmware starts, tells the time and is confirmed"""
    with Clock() as clock:
        state = clock.wait_confirmed("app0")
        assert clock.starts == 1, "it restarted"
        assert state["light"]["brightness"] > 5, state["light"]
        state = clock.wait("network time", lambda s: not s["time"].startswith("1970"), 40)
        clock.wait("20 s without a restart", lambda s: s["uptime"] >= 20, 40)
        assert clock.starts == 1, "it restarted"
        return clock, f"{state['time']}, {state['memory']['free'] // 1024} KB free"


def undone(faults, state, minimum_starts):
    with Clock(faults, True, state) as clock:
        after = clock.wait("return to app0", lambda s: s["boot"]["slot"] == "app0")
        assert clock.starts >= minimum_starts, f"only {clock.starts} starts"
        return clock, f"{clock.starts} starts, {after['boot'].get('lastRollback', 'undone by the bootloader')}"


def crash_old_bootloader():
    """crash loop, old bootloader: undone"""
    return undone(("", "crash"), STATE_UNDEFINED, 4)


def crash_recent_bootloader():
    """crash loop, recent bootloader: undone"""
    return undone(("", "crash"), STATE_NEW, 2)


def vanishing_clients():
    """clients that vanish mid-request: the clock neither freezes nor restarts"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        for i in range(30):
            with socket.create_connection(("127.0.0.1", clock.port)) as s:
                s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                s.sendall([b"GET /api/v1/state HTTP/1.1\r\nHost: x\r\n\r\n", b"GET /api", b"",
                           b"POST /wifi HTTP/1.1\r\nContent-Length: 500\r\n\r\nssid="][i % 4])
        started = time.time()
        clock.wait("an answer", lambda s: True, 30)
        delay = time.time() - started
        clock.wait("20 s more without a restart", lambda s: s["uptime"] >= 30, 40)
        assert clock.starts == 1, "it restarted"
        return clock, f"answered after {delay:.0f} s"


def frozen():
    """frozen firmware: undone"""
    return undone(("", "hang"), STATE_UNDEFINED, 4)


def offline():
    """firmware that never gets online: undone"""
    return undone(("", "offline"), STATE_UNDEFINED, 2)


def update_http():
    """update over HTTP, then a second one back to the first slot"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        ota_push.push_http("127.0.0.1", image(), PASSWORD, clock.port)
        clock.wait_confirmed("app1")
        ota_push.push_http("127.0.0.1", image(), PASSWORD, clock.port)
        clock.wait_confirmed("app0")
        return clock, f"{clock.starts} starts"


def update_legacy():
    """update over ArduinoOTA (the way version 1.0.0 is updated)"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        time.sleep(1)
        ota_push.push_legacy("127.0.0.1", image(), PASSWORD, clock.ota_port)
        clock.wait_confirmed("app1")
        return clock, f"{clock.starts} starts"


def bad_update():
    """crashing update over HTTP: undone, and the clock accepts another one"""
    with Clock(("", "crash")) as clock:
        clock.wait_confirmed("app0")
        ota_push.push_http("127.0.0.1", image(), PASSWORD, clock.port)
        clock.wait("return to app0", lambda s: s["boot"]["slot"] == "app0" and s["boot"]["resetReason"] != "power-on")
        clock.wait_confirmed("app0")
        assert ota_push.get_json("127.0.0.1", "/api/v1/firmware", port=clock.port)["ready"]
        crash = ota_push.get_json("127.0.0.1", "/api/v1/crash", port=clock.port)
        assert crash["found"], crash
        return clock, f"{clock.starts} starts, crash report: {crash['task']}"


def refusals():
    """wrong password, corrupted or oversized firmware: refused, the clock keeps running"""
    with Clock() as clock:
        clock.wait("start", lambda s: True)
        attempts = [("on trial", image(), PASSWORD)]  # not confirmed yet
        for expected, data, password in attempts + [
                ("wrong password", image(), "nope"), ("refused", b"\xe9" + os.urandom(200_000), PASSWORD),
                ("too big", bytes(0x140001), PASSWORD)]:
            if expected != "on trial":
                clock.wait_confirmed("app0")
            try:
                ota_push.push_http("127.0.0.1", data, password, clock.port)
            except SystemExit as error:
                assert expected in str(error), f"expected '{expected}', got '{error}'"
            else:
                raise AssertionError(f"accepted: {expected}")
        state = clock.wait("still running", lambda s: True)
        assert clock.starts == 1 and state["boot"]["slot"] == "app0"
        return clock, "4 refusals"


SCENARIOS = [healthy, crash_old_bootloader, crash_recent_bootloader, vanishing_clients, frozen, offline, update_http, update_legacy,
             bad_update, refusals]


def play(scenario):
    started = time.time()
    try:
        _clock, detail = scenario()
        return scenario, True, detail, time.time() - started
    except BaseException as error:  # noqa: BLE001  SystemExit included
        where = traceback.extract_tb(error.__traceback__)[1]
        return scenario, False, f"{type(error).__name__}: {error} (line {where.lineno})", time.time() - started


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", default="", help="run the scenarios whose name contains this text")
    parser.add_argument("--serve", type=int, metavar="PORT", help="keep a healthy clock running")
    options = parser.parse_args()

    if options.serve:
        with Clock(port=options.serve) as clock:
            shown = 0
            with contextlib.suppress(KeyboardInterrupt):
                while clock.process.poll() is None:
                    print("\n".join(clock.lines[shown:]), end="\n" if len(clock.lines) > shown else "", flush=True)
                    shown = len(clock.lines)
                    time.sleep(0.5)
        return 0

    selected = [s for s in SCENARIOS if options.only in s.__name__]
    ota_push.progress = lambda *_: None
    failures = 0
    with ThreadPoolExecutor(len(selected)) as pool:
        for scenario, ok, detail, seconds in pool.map(play, selected):
            failures += not ok
            print(f"{'PASS' if ok else 'FAIL'}  {scenario.__doc__}  [{detail}, {seconds:.0f} s]")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
