#!/usr/bin/env python3
"""Runs the real firmware in an emulated ESP32 and checks startup, updates and rollbacks.

    pio run -e emulated && python3 scripts/emulate.py      all scenarios, in parallel
    python3 scripts/emulate.py --serve 8080                keep one clock running on that port

Needs Espressif's QEMU: set QEMU_ESP32, or install it in ~/.local/share/ledclock-tools/qemu.
Nothing here can reach the real clock.
"""

import argparse
import contextlib
import itertools
import json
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

import clock as client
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

    def __init__(self, faults=("", ""), start_on_app1=False, state=STATE_UNDEFINED, port=None, firmware=None, options=()):
        self.options = options
        self.port, self.ota_port = port or free_port(), free_port(socket.SOCK_DGRAM)
        self.folder = tempfile.TemporaryDirectory()
        self.image = Path(self.folder.name) / "flash.bin"
        firmware = firmware or image()
        flash = bytearray(b"\xff" * FLASH_SIZE)
        parts = {0x1000: (BUILD / "bootloader.bin").read_bytes(), 0x8000: (BUILD / "partitions.bin").read_bytes(),
                 APP0: firmware, FAULTS: b"".join(f.encode().ljust(16, b"\0") for f in faults)}
        if start_on_app1:
            parts |= {APP1: firmware, OTADATA: otadata(state)}
        for address, data in parts.items():
            flash[address:address + len(data)] = data
        self.image.write_bytes(flash)
        self.lines: list[str] = []
        self._power_on()

    def _power_on(self):
        self.process = subprocess.Popen(
            [QEMU, *self.options, "-nographic", "-machine", "esp32", "-drive", f"file={self.image},if=mtd,format=raw", "-nic",
             f"user,model=open_eth,hostfwd=tcp:127.0.0.1:{self.port}-:80,hostfwd=udp:127.0.0.1:{self.ota_port}-:3232"],
            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in iter(self.process.stdout.readline, b""):
            self.lines.append(line.decode(errors="replace").rstrip())

    def __enter__(self):
        return self

    def __exit__(self, _kind, error, _trace):
        if error:  # tells a crash of the firmware from a failed check
            marks = ("Guru", "abort()", "assert", "Backtrace", "E (")
            error.console = [line[:160] for line in self.lines if line.startswith(marks) and "opencores" not in line][-6:]
        self.process.kill()
        self.process.wait()
        self.folder.cleanup()

    def cut_power(self):
        """Pulls the plug, then plugs the clock back in."""
        self.process.kill()
        self.process.wait()
        self.lines = []
        self._power_on()

    def pair(self) -> client.Clock:
        def read_code():
            deadline = time.time() + 5
            while time.time() < deadline:
                codes = [line.split()[-1] for line in self.lines if "pairing code" in line]
                if codes:
                    return codes[-1]
                time.sleep(0.1)
            raise AssertionError("no pairing code")
        phone = client.Clock("127.0.0.1", self.port)
        phone.pair(read_code, "emulated phone")
        return phone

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


def blind():
    """firmware whose display freezes: undone"""
    return undone(("", "blind"), STATE_UNDEFINED, 4)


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


def expect_refusal(status: int, call, *arguments):
    try:
        call(*arguments)
    except client.Refused as refusal:
        assert refusal.status == status, f"expected {status}, got {refusal.status}: {refusal}"
    else:
        raise AssertionError(f"accepted: {arguments}")


def pairing():
    """only a paired phone can change the clock, and it needs the code on display"""
    with Clock() as clock:
        clock.wait("start", lambda s: True)
        stranger = client.Clock("127.0.0.1", clock.port)
        changes = [("PATCH", "/settings", {"on": False}), ("PUT", "/scenes/x", {"name": "x"}), ("DELETE", "/scenes/x", None),
                   ("PUT", "/calibration", {"order": None}), ("POST", "/calibration/light", {"led": 1}), ("POST", "/timer", {"seconds": 5}),
                   ("PATCH", "/timer", {"add": 60}), ("DELETE", "/timer", None), ("DELETE", "/pair", None)]
        for token in ("", "0" * 32):
            stranger.token = token
            for change in changes:
                expect_refusal(401, stranger.request, *change)
            try:
                with client.Live(stranger) as live:
                    live.receive()
                raise AssertionError("live view open to anyone")
            except ConnectionError as error:
                assert "4401" in str(error), error
        expect_refusal(410, stranger.request, "POST", "/pair/confirm", {"code": "0000"})
        stranger.request("POST", "/pair")
        time.sleep(0.5)
        code = [line.split()[-1] for line in clock.lines if "pairing code" in line][-1]
        wrong = f"{(int(code) + 1) % 10000:04d}"
        for expected in (403, 403, 403, 403, 410):
            expect_refusal(expected, stranger.request, "POST", "/pair/confirm", {"code": wrong})
        expect_refusal(410, stranger.request, "POST", "/pair/confirm", {"code": code})
        expect_refusal(429, stranger.request, "POST", "/pair")

        clock.cut_power()
        clock.wait("restart", lambda s: True)
        phone = clock.pair()
        assert phone.request("GET", "/state")["paired"]
        clock.lines.clear()
        other = clock.pair()
        with client.Live(phone) as forgotten, client.Live(other) as kept:
            forgotten.receive()
            phone.request("DELETE", "/pair")
            try:  # a live view that is already open ends too, at once
                deadline = time.time() + 3
                while time.time() < deadline:
                    forgotten.receive()
                raise AssertionError("a forgotten phone keeps its live view")
            except ConnectionError as error:
                assert "4401" in str(error), error
            kept.send({"brightness": 33})
            deadline = time.time() + 5
            while not (isinstance(message := kept.receive(), dict) and message["settings"]["brightness"] == 33):
                assert time.time() < deadline, "the other phone was disturbed"
        expect_refusal(401, phone.request, "PATCH", "/settings", {"on": False})
        assert clock.state()["settings"]["on"]
        return clock, "21 intrusions refused, a forgotten phone is disconnected"


def memory():
    """settings, scenes, calibration and pairing survive a power cut"""
    with Clock() as clock:
        clock.wait("start", lambda s: True)
        phone = clock.pair()
        order = [13, 12, 11, 10, 9, 8, 7, 0, 1, 2, 3, 4, 5, 6]
        phone.request("PUT", "/calibration", {"order": order})
        expect_refusal(400, phone.request, "PUT", "/calibration", {"order": [0] * 14})
        phone.request("PATCH", "/settings", {"brightness": 71, "transition": "wipe", "night": {"from": 1380}})
        for i in range(12):
            colors = [f"#{i * 20:02x}{c * 18:02x}80" for c in range(14)]
            phone.request("PUT", f"/scenes/mine-{i}", {"name": f"Scène numéro {i} ☀", "boxes": {"effect": "paint", "colors": colors}})
        expect_refusal(400, phone.request, "PUT", "/scenes/one-more", {"name": "too many"})
        expect_refusal(400, phone.request, "PUT", "/scenes/ocean", {"name": "built-in"})
        phone.request("DELETE", "/scenes/mine-3")
        phone.request("PATCH", "/settings", {"scene": "mine-7"})
        phone.request("PATCH", "/settings", {"transition": "comet"})
        before = phone.request("GET", "/state")["settings"], phone.request("GET", "/scenes")
        clock.wait("everything written to flash", lambda s: s["saved"], 20)
        for _ in range(2):
            clock.cut_power()
            clock.wait("restart", lambda s: True)
            after = phone.request("GET", "/state")
            for what, old, new in zip(("settings", "scenes"), before, (after["settings"], phone.request("GET", "/scenes"))):
                assert old == new, f"forgotten {what}: {json.dumps(old)[:300]} became {json.dumps(new)[:300]}"
            assert after["boxesMapped"] and after["paired"]
        assert before[0]["scene"]["name"] == "Scène numéro 7 ☀" and len(before[1]["saved"]) == 11
        return clock, f"{after['memory']['free'] // 1024} KB free"


def reading(image: bytes) -> str:
    """What the digits of a live image say, or None in the middle of a change."""
    shapes = {0: " ", 0x77: "0", 0x11: "1", 0x6B: "2", 0x3B: "3", 0x1D: "4", 0x3E: "5", 0x7E: "6", 0x13: "7", 0x7F: "8", 0x3F: "9"}
    text = ""
    for digit in (3, 2, 1, 0):
        shape = 0
        for segment in range(7):
            first = 4 + (digit * 63 + segment * 9) * 3
            leds = [max(image[first + i * 3:first + i * 3 + 3]) > 0 for i in range(9)]
            if any(leds) != all(leds):
                return None
            shape |= leds[0] << segment
        text += shapes.get(shape, "?")
    return text


def timer():
    """countdown: shown on the wall, paused, extended, over, and every phone is told"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        phone = clock.pair()
        for bad in ({}, {"seconds": 0}, {"seconds": -5}, {"seconds": 86400}, {"seconds": "5"}):
            expect_refusal(400, phone.request, "POST", "/timer", bad)
        for change in ({"paused": True}, {"add": 60}):
            expect_refusal(409, phone.request, "PATCH", "/timer", change)
        with client.Live(phone) as live:
            told, seen = [], []

            def follow(seconds):
                deadline = time.time() + seconds
                while time.time() < deadline:
                    message = live.receive()
                    if isinstance(message, dict):
                        told.append(message["timer"]["state"])
                    elif (text := reading(message)) and (not seen or seen[-1] != text):
                        seen.append(text)

            assert live.receive()["timer"]["state"] == "idle"
            answer = phone.request("POST", "/timer", {"seconds": 75})
            assert answer["state"] == "running" and answer["duration"] == 75 and 74 < answer["left"] <= 75, answer
            follow(2.5)
            assert " 114" in seen and " 113" in seen, seen
            for bad in ({}, {"paused": True, "add": 5}, {"add": 0}, {"paused": 1}):
                expect_refusal(400, phone.request, "PATCH", "/timer", bad)
            left = phone.request("PATCH", "/timer", {"paused": True})["left"]
            time.sleep(1.5)
            assert clock.state()["timer"]["left"] == left
            answer = phone.request("PATCH", "/timer", {"add": 60})
            assert abs(answer["left"] - left - 60) < 0.01 and answer["duration"] == 135, answer
            assert phone.request("PATCH", "/timer", {"paused": False})["state"] == "running"
            assert phone.request("DELETE", "/timer")["state"] == "idle"
            told.clear(), seen.clear()
            phone.request("POST", "/timer", {"seconds": 3})
            follow(5)
            assert [s for s in seen if s in ("   2", "   1", "0000")] == ["   2", "   1", "0000"], seen
            assert told[-1] == "done", told
            assert phone.request("PATCH", "/timer", {"add": 60})["left"] > 59
            phone.request("DELETE", "/timer")
            follow(1.5)
            assert told[-1] == "idle" and " " not in seen[-1] and seen[-1] != "0000", (told, seen)
        assert clock.starts == 1, "it restarted"
        return clock, "75 s, paused, extended, stopped, then 3 s to the end"


def hear(live, expected):
    """Waits for a message; the ones that tell about the light may come in between."""
    deadline, message = time.time() + 5, None
    while time.time() < deadline:
        if isinstance(received := live.receive(), dict):
            message = received
            if expected(message):
                return message
    raise AssertionError(f"timeout, last message: {message}")


class LivingRoom:
    """A clock in a room whose light changes."""

    def __init__(self, clock):
        self.clock, self.phone = clock, clock.pair()
        self.phone.request("PATCH", "/settings", {"night": {"enabled": False}})

    def shown(self) -> int:
        """The brightness that the settings give, once the wall has it too."""
        def settled(state):
            wall = 100 * (state["light"]["brightness"] / 255) ** (1 / 2.2)
            return abs(wall - state["settings"]["brightness"]) < 1.2
        return self.clock.wait("the wall agrees with the settings", settled, 6)["settings"]["brightness"]

    def light(self, reading, name) -> int:
        self.phone.request("PUT", "/emulated/sensor", {"reading": reading})
        self.clock.wait(f"sensor at {reading}", lambda s: abs(s["light"]["sensor"] - reading) < 25 and s["light"]["room"] == name, 15)
        return self.shown()

    def choose(self, **patch) -> int:
        self.phone.request("PATCH", "/settings", patch)
        time.sleep(0.2)
        return self.shown()


def near(value, expected):
    assert abs(value - expected) <= 1, f"{value} instead of {expected}"


def room_light():
    """automatic brightness: the clock follows the room, and so does the slider of the phone"""
    with Clock() as clock:
        clock.wait("start", lambda s: s["light"]["brightness"] > 5)
        room = LivingRoom(clock)
        lamps, dark = room.light(2600, "lit"), room.light(4095, "dark")
        assert lamps > dark * 2, (lamps, dark)
        with client.Live(room.phone) as live:
            assert hear(live, lambda m: True)["room"] == "dark"
            room.phone.request("PUT", "/emulated/sensor", {"reading": 2600})
            heard = []
            hear(live, lambda m: heard.append(m["settings"]["brightness"]) or heard[-1] >= lamps - 1)
            assert heard == sorted(heard) and len(heard) > 5, heard
        near(room.choose(autoBrightness=False), lamps)  # frozen as it is
        near(room.light(4095, "dark"), lamps)
        return clock, f"lamps on {lamps} %, off {dark} %, {len(heard)} steps in between"


def room_memory():
    """automatic brightness: each kind of light keeps the brightness chosen for it"""
    with Clock() as clock:
        hour = int(clock.wait("network time", lambda s: not s["time"].startswith("1970"), 40)["time"][11:13])
        room = LivingRoom(clock)
        room.light(2600, "lit")
        near(room.choose(brightness=45), 45)
        assert room.light(4095, "dark") < 44
        near(room.choose(brightness=12), 12)
        near(room.light(2600, "lit"), 45)
        near(room.choose(autoBrightness=False, brightness=70), 70)
        near(room.choose(autoBrightness=True), 45)
        room.choose(night={"enabled": True, "from": hour * 60, "to": (hour * 60 + 120) % 1440})
        room.light(4095, "night")
        near(room.choose(brightness=8), 8)
        near(room.choose(autoBrightness=False), 8)  # the night comes first
        near(room.choose(autoBrightness=True, night={"enabled": False}), 12)
        clock.wait("written to flash", lambda s: s["saved"], 20)
        clock.cut_power()
        clock.wait("restart", lambda s: s["light"]["brightness"] > 1)
        near(room.light(4095, "dark"), 12)
        near(room.light(2600, "lit"), 45)
        assert clock.starts == 1, "it restarted"
        return clock, "45 % lit, 12 % dark and 8 % at night, even after a power cut"


def display_cases():
    """display cases: effects, museum and wave reach the wall, and survive a power cut"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        phone = clock.pair()

        def film(seconds, **box_light):
            """The brightest channel of each box in every image."""
            images = []
            with client.Live(phone) as live:
                if box_light:
                    live.send({"boxLight": box_light})
                deadline = time.time() + seconds
                while time.time() < deadline:
                    if isinstance(message := live.receive(), bytes):
                        images.append([max(message[4 + (252 + box) * 3:][:3]) for box in range(14)])
            return images

        def moves(images):
            return [max(box) - min(box) for box in zip(*images)]

        phone.request("PATCH", "/settings", {"boxLight": {"colors": ["#ff9a3c"], "wave": False}})
        time.sleep(1)
        assert max(moves(film(2))) == 0, "the boxes should be still"
        effects = ["candle"] * 4 + ["water"] * 4 + ["storm"] * 4 + ["steady"] * 2
        change = moves(film(12, effects=effects))
        assert min(change[:8]) > 80 and min(change[8:12]) > 40 and max(change[12:]) == 0, change  # lightning is brief

        images = film(10, effects=["steady"], spotlight=3)[60:]
        turns = [box for box, _ in itertools.groupby(image.index(255) for image in images if image.count(255) == 1)]
        assert len(set(turns)) >= 2 and len(set(turns)) == len(turns), turns

        shown = film(2, colors=["#00ff00"])[-1]  # even in the shade, what the user changes can be seen
        assert shown.count(255) == 14, shown
        assert max(moves(film(3, spotlight=0)[30:])) == 0
        assert min(moves(film(4, wave=True))) > 100, "no wave"
        phone.request("PATCH", "/settings", {"boxLight": {"effects": effects, "spotlight": 20}})
        before = clock.wait("written to flash", lambda s: s["saved"], 20)["settings"]["boxLight"]
        assert before["effects"] == effects and before["spotlight"] == 20 and before["wave"], before
        clock.cut_power()
        assert clock.wait("restart", lambda s: True)["settings"]["boxLight"] == before
        assert clock.starts == 1, "it restarted"
        return clock, f"changes {change}, museum {turns}"


def bad_settings():
    """settings that crash the clock: it starts without them, and keeps its firmware"""
    with Clock(("settings", "")) as clock:
        state = clock.wait_confirmed("app0")
        assert clock.starts == 3 and "lastRollback" not in state["boot"], state["boot"]
        return clock, f"{clock.starts} starts"


def live_view():
    """live view: smooth, instant, and phones that vanish do not disturb the others"""
    with Clock() as clock:
        clock.wait_confirmed("app0")
        phone = clock.pair()
        with client.Live(phone) as live:
            assert live.receive()["settings"]["scene"]["id"] == "classic"
            for i in range(12):  # phones leaving the Wi-Fi without a goodbye
                gone = client.Live(phone)
                gone.socket.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                if i % 3 == 0:
                    gone.socket.sendall(b"\x81\xfe\x07")  # in the middle of a message
                gone.socket.close()
                live.send(b"", 9)  # what the app does to stay connected
                time.sleep(0.2)
            started, images = time.time(), 0
            while time.time() - started < 6:
                images += isinstance(live.receive(), bytes)
            assert images / 6 > 10, f"{images / 6:.0f} images per second"

            delays = []
            for i in itertools.count():  # a finger dragged on a slider
                sent = time.time()
                live.send({"brightness": i % 100, "scene": {"digits": {"effect": "paint", "colors": [f"#{i:02x}00ff"]}}})
                hear(live, lambda m: m["settings"]["brightness"] == i % 100)
                delays.append(time.time() - sent)
                if i == 100:
                    break
            for bad in ({"brightness": 200}, {"scene": "nope"}, 12):
                live.send(bad)
                hear(live, lambda m: "error" in m)
            live.send(b"{not json")
            hear(live, lambda m: m.get("error") == "invalid JSON")
        state = clock.wait("still running", lambda s: True)
        assert clock.starts == 1, "it restarted"
        return clock, (f"{images / 6:.0f} images/s, {sorted(delays)[50] * 1000:.0f} ms per change "
                       f"({max(delays) * 1000:.0f} at worst), {state['memory']['free'] // 1024} KB free")


SCENARIOS = [healthy, crash_old_bootloader, crash_recent_bootloader, vanishing_clients, frozen, offline, update_http, update_legacy,
             bad_update, refusals, blind, pairing, memory, timer, room_light, room_memory, display_cases, bad_settings, live_view]


# Crashes of QEMU, not of the firmware: version 1.1.0, stable on the real clock, has them just as often.
QEMU_CRASHES = ("Cache disabled but cached memory region accessed", "Interrupt wdt timeout")


def play(scenario):
    started, glitches = time.time(), 0
    while True:
        try:
            _clock, detail = scenario()
            passed = True
        except BaseException as error:  # noqa: BLE001  SystemExit included
            console = getattr(error, "console", [])
            if glitches < 2 and any(crash in line for line in console for crash in QEMU_CRASHES):
                glitches += 1
                continue
            where = traceback.extract_tb(error.__traceback__)[1]
            passed, detail = False, f"{type(error).__name__}: {error} (line {where.lineno}) {console}"
        if glitches:
            detail += f", played {glitches + 1} times because QEMU crashed"
        return scenario, passed, detail, time.time() - started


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
