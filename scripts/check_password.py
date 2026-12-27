#!/usr/bin/env python3
"""Tells whether the OTA password in secrets.ini is the one the clock expects.

Never writes anything to the clock. It opens the legacy ArduinoOTA handshake for an update of
size zero: the clock checks the password first, then rejects the empty update before it even
selects a flash partition (UpdateClass::begin returns early when size == 0).
"""

import argparse
import hashlib
import secrets as rnd
import socket
import sys

import secrets_file

U_FLASH, U_AUTH = 0, 200


def md5(text: str) -> str:
    return hashlib.md5(text.encode()).hexdigest()


def check(host: str, port: int, password: str, timeout: float) -> str:
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.settimeout(timeout)
        sock.connect((host, port))
        # "<command> <tcp port to call back> <size> <md5>": size 0 can never start an update.
        sock.send(f"{U_FLASH} 9 0 {md5('')}\n".encode())
        reply = sock.recv(128).decode(errors="replace")
        if not reply.startswith("AUTH "):
            return f"unexpected answer: {reply!r}"
        nonce = reply.split()[1]
        cnonce = md5(rnd.token_hex(16))
        answer = md5(f"{md5(password)}:{nonce}:{cnonce}")
        sock.send(f"{U_AUTH} {cnonce} {answer}\n".encode())
        reply = sock.recv(128).decode(errors="replace").strip()
    return "ok" if reply == "OK" else "refused" if "Failed" in reply else f"unexpected answer: {reply!r}"


def main() -> int:
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--host", default="192.168.1.22")
    args.add_argument("--port", type=int, default=3232)
    args.add_argument("--timeout", type=float, default=10)
    opts = args.parse_args()
    password = secrets_file.get("ota", "password")
    if not password:
        print("secrets.ini: [ota] password is empty")
        return 2
    try:
        result = check(opts.host, opts.port, password, opts.timeout)
    except socket.timeout:
        print("no answer from the clock")
        return 3
    print(f"password: {result}")
    return 0 if result == "ok" else 1


if __name__ == "__main__":
    sys.exit(main())
