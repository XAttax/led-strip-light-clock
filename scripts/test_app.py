#!/usr/bin/env python3
"""Runs the Android app's code against the real firmware, in the emulator.

  pio run -e emulated && python3 scripts/test_app.py
"""
import os
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

import emulate

APP = Path(__file__).resolve().parent.parent / "app"
TOOLS = Path.home() / ".local/share/ledclock-tools"


def main() -> int:
    with tempfile.TemporaryDirectory() as folder, emulate.Clock() as clock:
        code_file = Path(folder) / "code"
        clock.wait("network time", lambda state: not state["time"].startswith("1970"))  # before that, the digits wait

        def relay_codes():
            seen = 0
            while True:
                codes = [line.split()[-1] for line in list(clock.lines) if "pairing code" in line]
                if len(codes) > seen:
                    seen = len(codes)
                    draft = code_file.with_suffix(".new")
                    draft.write_text(codes[-1])
                    draft.rename(code_file)
                time.sleep(0.05)

        threading.Thread(target=relay_codes, daemon=True).start()
        environment = {"JAVA_HOME": str(TOOLS / "jdk"), "ANDROID_HOME": str(TOOLS / "android"), **os.environ}
        return run_tests(clock.port, code_file, environment)


def run_tests(port, code_file, environment) -> int:
    run = subprocess.run(
        ["./gradlew", "testDebugUnitTest", "--console=plain", "--info", "--tests", "*EmulatedClockTest*",
         f"-Pclock.address=127.0.0.1:{port}", f"-Pclock.codeFile={code_file}"],
        cwd=APP, env=environment, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
    )
    keep = ("touch to image", "FAILED", "PASSED", "SKIPPED", "Exception", "Error", "expected", "BUILD", "    at io.github")
    print("\n".join(line for line in run.stdout.splitlines() if any(word in line for word in keep)))
    return run.returncode


if __name__ == "__main__":
    sys.exit(main())
