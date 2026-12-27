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
- Digit 0 is the rightmost one (minute units). Segment order along the strip: b a f g c d e, 9 LEDs each.
- The wiring order of the 14 box LEDs is unknown until the user runs the calibration.
- The clock hangs in the living room.

## Commands

PlatformIO lives in `~/.platformio/penv/bin/pio`.

- `pio test -e native` unit tests of `firmware/lib/ClockCore`, on the PC
- `pio run -e emulated && python3 scripts/emulate.py` runs the real firmware in QEMU: startup, API, updates,
  rollbacks. **Always run it before proposing an update.** `--serve 8080` keeps an emulated clock running.
- `pio run -e clock` build the firmware
- `python3 scripts/ota_push.py` dry run of an update (`--confirm X.Y.Z` really uploads: needs approval)

Anything that can block must stay out of the main loop: it draws, and a watchdog restarts the clock when it
stalls for 15 s. That is why HTTP runs in its own task (`Http.h`) instead of Arduino's `WebServer`.
