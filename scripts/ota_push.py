#!/usr/bin/env python3
"""Sends the firmware to the clock over Wi-Fi.

Does nothing by default: it only shows what would be sent. To really send it, name the exact
version to install:

    python3 scripts/ota_push.py                    # dry run
    python3 scripts/ota_push.py --confirm 1.1.0    # uploads, then checks the clock

Speaks the clock's own HTTP protocol, or ArduinoOTA when the clock still runs version 1.0.0.
"""

import argparse
import hashlib
import hmac
import http.client
import json
import os
import secrets as rnd
import socket
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import secrets_file

ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / ".pio" / "build" / "clock" / "firmware.bin"
SLOT_SIZE = 0x140000
LEGACY_LISTEN_PORT = 45321  # fixed, so that a firewall rule can name it


def fail(message: str) -> None:
    raise SystemExit(f"error: {message}")


def md5(data: bytes) -> str:
    return hashlib.md5(data).hexdigest()


def get_json(host: str, path: str, timeout: float = 5, port: int = 80):
    connection = http.client.HTTPConnection(host, port, timeout=timeout)
    try:
        connection.request("GET", path)
        response = connection.getresponse()
        return json.loads(response.read()) if response.status == 200 else None
    except (OSError, ValueError, http.client.HTTPException):
        return None
    finally:
        connection.close()


def find_clock(hint: str, port: int = 80) -> str | None:
    """The clock gets its address from the router, so it may move: look around `hint` if needed."""
    if get_json(hint, "/api/v1/state", port=port):
        return hint
    if get_json(hint, "/clock", 10, port):
        return None  # version 1.0.0, at its fixed address
    prefix = hint.rsplit(".", 1)[0]
    if not prefix.replace(".", "").isdigit():
        return None
    hosts = [f"{prefix}.{i}" for i in range(1, 255)]
    with ThreadPoolExecutor(64) as pool:
        states = pool.map(lambda h: get_json(h, "/api/v1/state", 3, port), hosts)
        return next((h for h, s in zip(hosts, states) if s and "boot" in s), None)


# --- the clock's own protocol (1.1.0 and later) -------------------------------------------------

def push_http(host: str, image: bytes, password: str, port: int = 80) -> None:
    challenge = get_json(host, "/api/v1/firmware", port=port) or fail("the clock does not answer")
    if not challenge["ready"]:
        fail("the running firmware is still on trial: retry in a minute")
    if len(image) > challenge["maxSize"]:
        fail(f"the firmware is too big for the clock ({len(image)} > {challenge['maxSize']})")
    digest = hashlib.sha256(image).hexdigest()
    key = md5(password.encode()).encode()
    message = f"{challenge['nonce']}\n{len(image)}\n{digest}".encode()
    connection = http.client.HTTPConnection(host, port, timeout=60)
    connection.putrequest("POST", "/api/v1/firmware")
    connection.putheader("Content-Type", "application/octet-stream")
    connection.putheader("Content-Length", str(len(image)))
    connection.putheader("X-Sha256", digest)
    connection.putheader("X-Signature", hmac.new(key, message, hashlib.sha256).hexdigest())
    connection.endheaders()
    for offset in range(0, len(image), 4096):
        connection.send(image[offset:offset + 4096])
        progress(offset + 4096, len(image))
    response = connection.getresponse()
    body = response.read().decode(errors="replace")
    if response.status != 200:
        fail(f"refused by the clock: {body}")


# --- ArduinoOTA (1.0.0) -------------------------------------------------------------------------

def push_legacy(host: str, image: bytes, password: str, port: int = 3232) -> None:
    """Same exchange as Espressif's espota.py. The clock connects back to this computer."""
    with socket.socket() as listener, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as control:
        listener.bind(("0.0.0.0", LEGACY_LISTEN_PORT))
        listener.listen(1)
        listener.settimeout(20)
        control.settimeout(10)
        control.connect((host, port))
        control.send(f"0 {LEGACY_LISTEN_PORT} {len(image)} {md5(image)}\n".encode())
        reply = control.recv(64).decode(errors="replace")
        if reply.startswith("AUTH "):
            nonce, cnonce = reply.split()[1], md5(rnd.token_bytes(16))
            answer = md5(f"{md5(password.encode())}:{nonce}:{cnonce}".encode())
            control.send(f"200 {cnonce} {answer}\n".encode())
            reply = control.recv(64).decode(errors="replace")
        if reply.strip() != "OK":
            fail(f"refused by the clock: {reply!r}")
        try:
            link, _ = listener.accept()
        except socket.timeout:
            fail("the clock could not connect back to this computer (firewall?). Nothing was written.")
        with link:
            link.settimeout(20)
            tail = ""
            for offset in range(0, len(image), 1024):
                link.sendall(image[offset:offset + 1024])
                tail = (tail + link.recv(64).decode(errors="replace"))[-200:]
                progress(offset + 1024, len(image))
            link.settimeout(60)
            while "OK" not in tail:  # sent once the clock has validated the whole image
                more = link.recv(64)
                if not more:
                    fail(f"the clock rejected the firmware: {tail[-100:]!r}")
                tail += more.decode(errors="replace")


# ------------------------------------------------------------------------------------------------

def progress(done: int, total: int) -> None:
    percent = min(100, done * 100 // total)
    if percent != progress.last:
        progress.last = percent
        end = "\n" if percent == 100 else ""
        if sys.stdout.isatty():
            print(f"\ruploading {percent:3d} %", end=end, flush=True)
        elif percent % 25 == 0:
            print(f"uploading {percent} %", flush=True)


progress.last = -1


def windows_python() -> str | None:
    """From WSL, the clock cannot connect back to us, but it can reach a Windows program."""
    if "microsoft" not in os.uname().release.lower() if hasattr(os, "uname") else True:
        return None
    found = sorted(Path("/mnt/c/Users").glob("*/.platformio/penv/Scripts/python.exe"))
    return str(found[0]) if found else None


def verify(host: str, version: str) -> int:
    print("waiting for the clock to restart...", flush=True)
    time.sleep(8)
    deadline, state = time.time() + 120, None
    while time.time() < deadline:
        found = find_clock(host)
        state = get_json(found, "/api/v1/state") if found else None
        if state:
            break
        time.sleep(3)
    if not state:
        print("the clock is not back on the network. It returns to the previous firmware by itself within 5 minutes.")
        return 1
    print(f"clock at {found}: version {state['version']}, boot {json.dumps(state['boot'])}")
    if state["version"] != version:
        print(f"expected version {version}: the update did not take")
        return 1
    while time.time() < deadline and not state["boot"]["confirmed"]:
        time.sleep(5)
        state = get_json(found, "/api/v1/state") or state
    print("firmware confirmed" if state["boot"]["confirmed"] else "still on trial")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default="192.168.1.22")
    parser.add_argument("--confirm", metavar="VERSION", help="really upload this version")
    parser.add_argument("--legacy-worker", action="store_true", help=argparse.SUPPRESS)
    options = parser.parse_args()

    if not FIRMWARE.exists():
        fail("build the firmware first: pio run -e clock")
    image = FIRMWARE.read_bytes()
    version = (ROOT / "firmware" / "VERSION").read_text().strip()
    if version.encode() not in image:
        fail(f"the built firmware is not version {version}: build it again")
    if len(image) > SLOT_SIZE:
        fail("the firmware does not fit in the clock")
    password = secrets_file.get("ota", "password") or fail("secrets.ini: [ota] password is empty")

    if options.legacy_worker:
        if options.confirm != version:
            fail("version mismatch")
        push_legacy(options.host, image, password)
        return 0

    host = find_clock(options.host)
    legacy = None if host else get_json(options.host, "/clock", 10)
    if not host and not legacy:
        fail(f"no clock found around {options.host}")
    host = host or options.host
    current = legacy["version"] if legacy else get_json(host, "/api/v1/state")["version"]
    print(f"clock      {host}, version {current}, {'ArduinoOTA' if legacy else 'HTTP'}")
    print(f"firmware   version {version}, {len(image)} bytes ({len(image) * 100 // SLOT_SIZE} % of the slot)")
    print(f"sha256     {hashlib.sha256(image).hexdigest()}")

    if options.confirm is None:
        print("dry run: nothing was sent")
        return 0
    if options.confirm != version:
        fail(f"--confirm {options.confirm} does not match the built version {version}")

    if legacy and (python := windows_python()):
        script = subprocess.check_output(["wslpath", "-w", str(Path(__file__).resolve())], text=True).strip()
        worker = [python, "-B", script, "--legacy-worker", "--confirm", version, "--host", host]
        if subprocess.run(worker, cwd="/mnt/c").returncode:
            fail("the upload did not complete: the clock keeps its current firmware")
    elif legacy:
        push_legacy(host, image, password)
    else:
        push_http(host, image, password)
    return verify(host, version)


if __name__ == "__main__":
    sys.exit(main())
