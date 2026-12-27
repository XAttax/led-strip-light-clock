# LED Strip Light Clock

ESP32 wall clock (252 WS2812 for four 7-segment digits + 14 single LEDs lighting the 7x2 boxes)
and its Android companion app. The user speaks French; code, comments and commits are in English.

## Hard rule: firmware updates need the user's explicit approval, every time

Never send a firmware to the clock on your own initiative. One approval = one version = one upload.

1. Build, run the tests, then present: version, what changes, binary size, risks.
2. Wait for an explicit "oui" for that version. Earlier approvals never carry over, including for a retry.
3. Upload, check the reported version and health, report back honestly.

This covers `pio run -t upload`, `espota`, `esptool`, `scripts/ota_push.py` and `POST /api/v1/firmware`.
Building, testing and emulating are free to run. Never bump a pinned library version without asking.

The OTA password lives in `secrets.ini` (gitignored). Never print it, commit it or ask for it in chat.

## Commits belong to the user

Never run `git commit`, `git push`, `git merge` or anything that rewrites history. Leave the changes in
the working tree and, when a step is complete, suggest a commit message.

The user gave free rein on the code and the HTTP API: no need to stay compatible with v1.

## Hardware facts that the code cannot tell you

- **No USB access**: the board is behind the wall panel. A firmware that cannot boot means unmounting it.
- **No spare board**: `native` tests and QEMU are the only checks before the real clock.
- 5 V / 20 A supply, split in two: digits on one branch, box LEDs on the other. The digits are
  daisy-chained from a single 5 V entry, so the digit strip is capped at 4 A (its proven peak draw).
- Partition table read from the clock: two 0x140000 app slots, a 0x170000 `spiffs` data partition, **no
  coredump partition** (so `/api/v1/crash` stays empty on the real clock). It cannot change over OTA.
- The clock gets its address by DHCP (192.168.1.22 on 2026-12-27) and announces itself as `horloge.local`.
- Digit 0 is the rightmost one (minute units). The strip runs through each digit in one stroke, 9 LEDs per segment:
  up b, left a, down f, right g, down c, left d, up e (read from the arrows in docs/images/02.jpg).
- The clock is a regular grid of 7 x 2 square boxes whose edges are the segments: see `Geometry.h`.
- The 14 boxes are **display cases for objects**. Each has a single LED at the top, that lights the inside. They are not
  pixels: no animation there unless the user asks for it (`boxLight.followScene`, `effects`, `spotlight`, `wave`).
- The user calibrated the wiring order of the box LEDs on 2026-12-27. It is stored in the clock, not in the code.
- The clock hangs in the living room. Its light sensor read, on 2026-12-27: 2600 in the evening with the lamps on, 3880 with one
  of them off, 4095 (the limit) with all of them off, 3500 to 3900 on a dull afternoon. The curve in `RoomBrightness.h` relies on it.

## Commands

PlatformIO lives in `~/.platformio/penv/bin/pio`.

- `pio test -e native` unit tests of `firmware/lib/ClockCore`, on the PC
- `pio run -e emulated && python3 scripts/emulate.py` runs the real firmware in QEMU: startup, API, updates,
  rollbacks. **Always run it before proposing an update.** `--serve 8080` keeps an emulated clock running.
- `pio run -e clock` build the firmware
- `python3 scripts/clock.py` controls the clock (pairing, scenes, calibration, live view). Its token is in `~/.config/ledclock`
- `python3 scripts/ota_push.py` dry run of an update (`--confirm X.Y.Z` really uploads: needs approval)

The Android app is in `app/`. JDK, SDK and Gradle live in `~/.local/share/ledclock-tools` (`jdk`, `android`), without sudo:
`export JAVA_HOME=~/.local/share/ledclock-tools/jdk ANDROID_HOME=~/.local/share/ledclock-tools/android`, then from `app/`:

- `./gradlew testDebugUnitTest` unit tests, and pictures of every screen in `app/build/pictures`: look at them after a UI change
- `python3 scripts/test_app.py` (from the root) the app's code against the real firmware in QEMU
- `./gradlew assembleRelease` the APK for the phone (Pixel 8 Pro, Android 17), installed with `adb install --user 0 -r` over Wi-Fi (without `--user 0`, it also lands in the private space)

After a change in `Painter.cpp`, `Scene.cpp`, `Transitions.cpp`, `CaseEffects.cpp` or `Geometry.h`, change `app/.../model/` too, and refresh
`painter.txt`, `transitions.txt` or `cases.txt` (see `app/src/test/reference/`). In Compose, never pass a reference to a local function
(`::paint`) as a callback: two of them are equal even when what they captured differs, so the first one stays. Library versions are pinned in `app/gradle/libs.versions.toml`.

The display task (`Display`), the main loop and the HTTP server are three separate tasks. A watchdog restarts the clock
when one of the first two stalls for 15 s. Take a `FlashGuard` around every flash write: the LEDs glitch otherwise.
The app and the clock talk as described in `docs/protocol.md`: keep it up to date.

QEMU itself crashes a healthy firmware now and then, whatever its version: 13 of 176 runs of 1.1.0, which is stable on the
wall, and 14 of 176 runs of 2.0.0. `emulate.py` knows the two signatures and plays the scenario again, saying so:
`Cache disabled` in `call_start_cpu1`, before any of our code, and `Interrupt wdt timeout` with both cores idle.
On the real clock, either one would be a real problem.
