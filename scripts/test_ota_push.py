#!/usr/bin/env python3
"""Tests ota_push.py against fake clocks that follow the firmware's side of each protocol."""

import hashlib
import hmac
import json
import os
import socket
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer

import ota_push

PASSWORD = "p@ss wörd;#1"
KEY = hashlib.md5(PASSWORD.encode()).hexdigest()
IMAGE = os.urandom(300_123)


class LegacyClock(threading.Thread):
    """Mirrors ArduinoOTAClass::_onRx and _runUpdate."""

    def __init__(self, reject=False):
        super().__init__(daemon=True)
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp.bind(("127.0.0.1", 0))
        self.port, self.received, self.reject = self.udp.getsockname()[1], b"", reject

    def run(self):
        message, peer = self.udp.recvfrom(200)
        _command, port, size, digest = message.decode().split()
        nonce = hashlib.md5(b"nonce").hexdigest()
        self.udp.sendto(f"AUTH {nonce}".encode(), peer)
        command, cnonce, answer = self.udp.recvfrom(200)[0].decode().split()
        expected = hashlib.md5(f"{KEY}:{nonce}:{cnonce}".encode()).hexdigest()
        if command != "200" or answer != expected:
            self.udp.sendto(b"Authentication Failed", peer)
            return
        self.udp.sendto(b"OK", peer)
        with socket.create_connection(("127.0.0.1", int(port))) as link:
            while len(self.received) < int(size):
                chunk = link.recv(1460)
                self.received += chunk
                link.sendall(str(len(chunk)).encode())
            good = hashlib.md5(self.received).hexdigest() == digest and not self.reject
            link.sendall(b"OK" if good else b"ERROR[8]: MD5 Check Failed\n")


class HttpClock(BaseHTTPRequestHandler):
    """Mirrors FirmwareUpdate.cpp."""

    nonce, ready, received = "00ff" * 8, True, b""

    def log_message(self, *_):
        pass

    def reply(self, status, body):
        data = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        self.reply(200, {"version": "1.1.0", "ready": self.ready, "maxSize": 0x140000, "nonce": self.nonce})

    def do_POST(self):
        size = int(self.headers["Content-Length"])
        body = self.rfile.read(size)
        message = f"{self.nonce}\n{size}\n{self.headers['X-Sha256']}".encode()
        if hmac.new(KEY.encode(), message, hashlib.sha256).hexdigest() != self.headers["X-Signature"]:
            return self.reply(400, {"error": "wrong password"})
        if hashlib.sha256(body).hexdigest() != self.headers["X-Sha256"]:
            return self.reply(400, {"error": "corrupted transfer"})
        HttpClock.received = body
        self.reply(200, {"ok": True})


class OtaPush(unittest.TestCase):
    def http_clock(self):
        server = HTTPServer(("127.0.0.1", 0), HttpClock)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return server.server_port

    def test_legacy(self):
        clock = LegacyClock()
        clock.start()
        ota_push.push_legacy("127.0.0.1", IMAGE, PASSWORD, clock.port)
        self.assertEqual(clock.received, IMAGE)

    def test_legacy_wrong_password(self):
        clock = LegacyClock()
        clock.start()
        with self.assertRaisesRegex(SystemExit, "Authentication Failed"):
            ota_push.push_legacy("127.0.0.1", IMAGE, "nope", clock.port)
        self.assertEqual(clock.received, b"")

    def test_legacy_rejected_image(self):
        clock = LegacyClock(reject=True)
        clock.start()
        with self.assertRaisesRegex(SystemExit, "rejected"):
            ota_push.push_legacy("127.0.0.1", IMAGE, PASSWORD, clock.port)

    def test_http(self):
        ota_push.push_http("127.0.0.1", IMAGE, PASSWORD, self.http_clock())
        self.assertEqual(HttpClock.received, IMAGE)

    def test_http_wrong_password(self):
        HttpClock.received = b""
        with self.assertRaisesRegex(SystemExit, "wrong password"):
            ota_push.push_http("127.0.0.1", IMAGE, "nope", self.http_clock())
        self.assertEqual(HttpClock.received, b"")

    def test_http_on_trial(self):
        HttpClock.ready = False
        self.addCleanup(setattr, HttpClock, "ready", True)
        with self.assertRaisesRegex(SystemExit, "on trial"):
            ota_push.push_http("127.0.0.1", IMAGE, PASSWORD, self.http_clock())


if __name__ == "__main__":
    unittest.main()
