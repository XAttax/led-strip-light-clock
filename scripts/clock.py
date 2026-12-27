#!/usr/bin/env python3
"""Controls the clock from the command line. Never sends a firmware: that is ota_push.py.

    python3 scripts/clock.py pair                      type the code that the clock shows
    python3 scripts/clock.py calibrate                 tell which box is which, once
    python3 scripts/clock.py state | scenes
    python3 scripts/clock.py scene ocean
    python3 scripts/clock.py boxes warm                every box in warm white (or neutral, cold, #ff8800, off)
    python3 scripts/clock.py boxes 3 red               only the third one
    python3 scripts/clock.py boxes scene               they follow the scene
    python3 scripts/clock.py set brightness=70 transition=comet on=true
    python3 scripts/clock.py timer 12m30               countdown (also 90, 5m, 1h30m; then pause, resume, stop, +60)
    python3 scripts/clock.py watch                     live view in the terminal
"""

import argparse
import base64
import contextlib
import json
import os
import re
import socket
import struct
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

HOST = "192.168.1.22"
TOKENS = Path.home() / ".config" / "ledclock" / "tokens.json"
DIGIT_LEDS, BOXES = 252, 14
COLORS = {"warm": "#ffc98f", "neutral": "#ffe4c3", "cold": "#ffffff", "off": "#000000", "red": "#ff2010",
          "orange": "#ff8020", "yellow": "#ffd030", "green": "#20e060", "blue": "#00c2e4", "purple": "#a050ff",
          "pink": "#ff60b0"}


class Refused(Exception):
    def __init__(self, status: int, message: str):
        super().__init__(message)
        self.status = status


class Clock:
    def __init__(self, host=HOST, port=80, token=""):
        self.host, self.port, self.token = host, port, token

    def request(self, method: str, path: str, body=None, timeout=5):
        data = None if body is None else body if isinstance(body, bytes) else json.dumps(body).encode()
        request = urllib.request.Request(f"http://{self.host}:{self.port}/api/v1{path}", data, method=method)
        if self.token:
            request.add_header("Authorization", f"Bearer {self.token}")
        try:
            with urllib.request.urlopen(request, timeout=timeout) as answer:
                return json.load(answer)
        except urllib.error.HTTPError as error:
            with contextlib.suppress(ValueError):
                raise Refused(error.code, json.load(error)["error"]) from None
            raise Refused(error.code, error.reason) from None

    def pair(self, ask_code, name="PC"):
        self.request("POST", "/pair")
        self.token = self.request("POST", "/pair/confirm", {"code": ask_code(), "name": name})["token"]


class Live:
    """A minimal WebSocket client: JSON messages come out as dict, images as bytes."""

    def __init__(self, clock: Clock, timeout=5):
        self.socket = socket.create_connection((clock.host, clock.port), timeout)
        key = base64.b64encode(os.urandom(16)).decode()
        self.socket.sendall((f"GET /api/v1/live HTTP/1.1\r\nHost: {clock.host}\r\nUpgrade: websocket\r\n"
                             f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n"
                             f"Authorization: Bearer {clock.token}\r\n\r\n").encode())
        self.buffer = b""
        while b"\r\n\r\n" not in self.buffer:
            self._fill()
        head, self.buffer = self.buffer.split(b"\r\n\r\n", 1)
        if b" 101 " not in head.split(b"\r\n")[0]:
            raise ConnectionError(head.decode(errors="replace"))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.socket.close()

    def _fill(self):
        data = self.socket.recv(4096)
        if not data:
            raise ConnectionError("closed by the clock")
        self.buffer += data

    def _take(self, size: int) -> bytes:
        while len(self.buffer) < size:
            self._fill()
        data, self.buffer = self.buffer[:size], self.buffer[size:]
        return data

    def send(self, message, opcode=1):
        data = message if isinstance(message, bytes) else json.dumps(message).encode()
        mask = os.urandom(4)
        size = bytes([0x80 | len(data)]) if len(data) < 126 else b"\xfe" + struct.pack(">H", len(data))
        self.socket.sendall(bytes([0x80 | opcode]) + size + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def receive(self):
        while True:
            head, size = self._take(2)
            size &= 0x7F
            if size == 126:
                size = struct.unpack(">H", self._take(2))[0]
            data = self._take(size)
            opcode = head & 15
            if opcode == 1:
                return json.loads(data)
            if opcode == 2:
                return data
            if opcode == 8:
                raise ConnectionError(f"closed by the clock: {int.from_bytes(data[:2], 'big')}")


def picture(image: bytes) -> str:
    """The 7 x 2 boxes and their edges, in 24-bit colours."""
    dim = (image[2] / 255) if image[2] else 0

    def led(index):
        return image[4 + index * 3:7 + index * 3]

    def paint(color, text):
        r, g, b = (int(30 + (c - 30) * (dim ** 0.4)) if any(color) else 30 for c in color)
        return f"\x1b[48;2;{r};{g};{b}m{text}\x1b[0m"

    def segment(column, name):  # the 9 LEDs of a segment of the digit that starts at this column
        first = (3 - column // 2) * 63 + "bafgcde".index(name) * 9
        return [led(first + i) for i in range(9)]

    blank = bytes(3)
    rows = []
    for level, name in enumerate("agd"):
        line = ""
        for column in range(7):
            leds = segment(column, name)[::1 if name == "g" else -1] if column % 2 == 0 else [blank] * 9
            line += "  " + "".join(paint(leds[i], " ") for i in range(9))
        rows.append(line)
        if level == 2:
            break
        left, right = ("f", "b") if level == 0 else ("e", "c")
        for step in range(4):
            line = ""
            for edge in range(8):
                digit, side = (edge, left) if edge % 2 == 0 else (edge - 1, right)
                leds = segment(digit, side)[::-1 if side in "be" else 1]
                line += paint(leds[step * 2 + 1], "  ")
                if edge < 7:
                    line += paint(led(DIGIT_LEDS + level * 7 + edge), "         ") if step in (1, 2) else " " * 9
            rows.append(line)
    return "\n".join(rows)


def calibrate(clock: Clock):
    print("Les cases sont numérotées comme on lit :\n"
          "   1  2  3  4  5  6  7\n"
          "   8  9 10 11 12 13 14\n"
          "Une seule case s'allume à la fois en blanc : tape son numéro.\n")
    order: list[int] = []
    try:
        while len(order) < BOXES:
            clock.request("POST", "/calibration/light", {"led": len(order)})
            answer = input(f"Case allumée ({len(order) + 1}/{BOXES}), ou r pour revenir en arrière : ").strip()
            if answer == "r":
                order = order[:-1]
            elif not answer.isdigit() or not 1 <= int(answer) <= BOXES:
                print("  Un numéro de 1 à 14 est attendu.")
            elif int(answer) - 1 in order:
                print("  Cette case a déjà été donnée. Tape r pour corriger la précédente.")
            else:
                order.append(int(answer) - 1)
        clock.request("PUT", "/calibration", {"order": order})
        print("C'est enregistré : le « : » apparaît dans les cases du milieu.")
    finally:
        clock.request("POST", "/calibration/light", {"led": -1})


def light_boxes(clock: Clock, values: list[str]):
    if values == ["scene"]:
        clock.request("PATCH", "/settings", {"boxLight": {"followScene": True}})
        return
    *boxes, name = values or [""]
    color = COLORS.get(name, "#" + name.lstrip("#"))
    if any(not box.isdigit() or not 1 <= int(box) <= BOXES for box in boxes):
        raise SystemExit("Un numéro de case va de 1 à 14.")
    colors = [color]
    if boxes:  # the others keep their colour
        current = clock.request("GET", "/state")["settings"]["boxLight"]["colors"]
        colors = [current[i * len(current) // BOXES] for i in range(BOXES)]
        for box in boxes:
            colors[int(box) - 1] = color
    clock.request("PATCH", "/settings", {"boxLight": {"followScene": False, "colors": colors}})


def control_timer(clock: Clock, value: str):
    if value in ("pause", "resume"):
        answer = clock.request("PATCH", "/timer", {"paused": value == "pause"})
    elif value == "stop":
        answer = clock.request("DELETE", "/timer")
    elif value.startswith("+") and value[1:].isdigit():
        answer = clock.request("PATCH", "/timer", {"add": int(value[1:])})
    else:
        parts = re.fullmatch(r"(?:(\d+)h)?(?:(\d+)m)?(\d+)?s?", value)
        if not value or not parts:
            raise SystemExit("Exemples : timer 90, timer 5m, timer 12m30, timer 1h30m, timer pause, timer +60, timer stop")
        hours, minutes, seconds = (int(part or 0) for part in parts.groups())
        answer = clock.request("POST", "/timer", {"seconds": hours * 3600 + minutes * 60 + seconds})
    print(f"{answer['state']}, reste {answer['left']:.0f} s sur {answer['duration']}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["pair", "calibrate", "state", "scenes", "scene", "boxes", "set", "timer", "watch"])
    parser.add_argument("values", nargs="*")
    parser.add_argument("--host", default=HOST)
    parser.add_argument("--port", type=int, default=80)
    options = parser.parse_args()

    tokens = json.loads(TOKENS.read_text()) if TOKENS.exists() else {}
    clock = Clock(options.host, options.port, tokens.get(f"{options.host}:{options.port}", ""))
    try:
        if options.command == "pair":
            clock.pair(lambda: input("Code affiché par l'horloge : ").strip())
            tokens[f"{options.host}:{options.port}"] = clock.token
            TOKENS.parent.mkdir(parents=True, exist_ok=True)
            TOKENS.touch(mode=0o600)
            TOKENS.write_text(json.dumps(tokens))
            print("Appairage réussi.")
        elif options.command == "calibrate":
            calibrate(clock)
        elif options.command == "state":
            print(json.dumps(clock.request("GET", "/state"), indent=2, ensure_ascii=False))
        elif options.command == "scenes":
            for group, scenes in clock.request("GET", "/scenes").items():
                for scene in scenes:
                    print(f"{group:8} {scene['id']:12} {scene['name']}")
        elif options.command == "scene":
            clock.request("PATCH", "/settings", {"scene": options.values[0]})
        elif options.command == "boxes":
            light_boxes(clock, options.values)
        elif options.command == "set":
            patch = {}
            for value in options.values:
                name, _, text = value.partition("=")
                with contextlib.suppress(ValueError):
                    text = json.loads(text)
                patch[name] = text
            clock.request("PATCH", "/settings", patch)
        elif options.command == "timer":
            control_timer(clock, options.values[0] if options.values else "")
        elif options.command == "watch":
            with Live(clock) as live, contextlib.suppress(KeyboardInterrupt):
                print("\x1b[2J")
                while True:
                    message = live.receive()
                    if isinstance(message, bytes):
                        print("\x1b[H" + picture(message), flush=True)
    except Refused as error:
        hint = " Lance d'abord : python3 scripts/clock.py pair" if error.status == 401 else ""
        print(f"Refusé par l'horloge : {error}.{hint}", file=sys.stderr)
        return 1
    except OSError as error:
        print(f"L'horloge ne répond pas ({error}).", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
