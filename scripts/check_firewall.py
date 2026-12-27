#!/usr/bin/env python3
"""Rehearses the only delicate step of the first update: the clock must connect back to this PC.

Listens on the port used by ota_push.py and answers any browser on the Wi-Fi. Does not talk to
the clock at all. From WSL, it runs under the Windows Python, like the real upload.
"""

import socket
import subprocess
import sys
import time
from pathlib import Path

import ota_push

SECONDS = 240


def listen() -> int:
    page = "<meta name=viewport content='width=device-width'><h1>Le pare-feu laisse passer. Tout est bon !</h1>"
    answer = f"HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n\r\n{page}".encode()
    with socket.socket() as listener:
        listener.bind(("0.0.0.0", ota_push.LEGACY_LISTEN_PORT))
        listener.listen(5)
        print("listening", flush=True)
        deadline = time.time() + SECONDS
        while (left := deadline - time.time()) > 0:
            listener.settimeout(left)
            try:
                link, (address, _) = listener.accept()
            except socket.timeout:
                break
            with link:
                link.settimeout(5)
                try:
                    link.recv(2048)
                    link.sendall(answer)
                except OSError:
                    continue
            if address != "127.0.0.1":
                print(f"reached from {address}: the firewall lets connections in", flush=True)
                return 0
    print("nobody connected", flush=True)
    return 1


if __name__ == "__main__":
    python = None if "--here" in sys.argv else ota_push.windows_python()
    if not python:
        sys.exit(listen())
    script = subprocess.check_output(["wslpath", "-w", str(Path(__file__).resolve())], text=True).strip()
    sys.exit(subprocess.run([python, "-B", script, "--here"], cwd="/mnt/c").returncode)
