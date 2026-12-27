# LED Strip Light Clock

A large, WiFi-connected **seven-segment clock built from addressable LED strips**, driven by an ESP32.
Each digit is drawn on a NeoPixel (WS2812) strip, the time is synchronised over the internet,
and the brightness adapts automatically to the ambient light in the room.

The firmware is written in C++17 for the Arduino framework and built with PlatformIO.

<p align="center">
  <img src="docs/images/05.jpg" alt="The finished LED clock mounted on a wall, showing the time with red hours and blue minutes" width="720">
</p>

## Features

- **Giant 4-digit display**: each digit is a seven-segment shape made of 9 LEDs per segment (252 LEDs total).
- **Ambient boxes**: 14 more LEDs light the 7x2 shelves formed by the segments.
- **Automatic time**: synchronised over NTP, with the European summer and winter time dates.
- **Adaptive brightness**: a photoresistor measures the ambient light, and the display dims down at night.
- **Updates that undo themselves**: a firmware that crashes, freezes or never gets online is replaced by the
  previous one, without any physical access to the board.
- **Wi-Fi fallback**: when the clock cannot join the Wi-Fi, it opens its own `Horloge-Setup` network with a page
  to enter new credentials.

## Hardware

| Component            | Notes                                              |
| ------------------- | -------------------------------------------------- |
| ESP32 dev board     | WiFi + enough GPIO/RAM for the strips              |
| WS2812 / NeoPixel strips | 252 LEDs for the clock, 14 for the ambient light |
| Photoresistor (LDR) | Analog input for ambient-light sensing             |
| 5V power supply     | Sized for the number of LEDs                        |

Default pin assignment (see `firmware/include/Board.h` to change it):

| Signal              | GPIO |
| ------------------- | ---- |
| Clock LED strip     | 26   |
| Ambient LED strip   | 27   |
| Photoresistor       | 34   |

## Architecture

| Path | Content |
| --- | --- |
| `firmware/lib/ClockCore/` | Hardware-free logic: digit shapes, brightness, time zone, rollback rules. Tested on the PC. |
| `firmware/src/Display.*` | Draws the digits and the boxes. |
| `firmware/src/Network.*` | Wi-Fi, mDNS and the `Horloge-Setup` fallback. |
| `firmware/src/Http.*` | HTTP server, in its own task so that no client can ever freeze the display. |
| `firmware/src/FirmwareUpdate.*` | Signed updates over HTTP, plus ArduinoOTA. |
| `firmware/src/BootGuard.*` | Returns to the previous firmware when the current one misbehaves. |
| `firmware/emulator/` | Stand-ins for the hardware that QEMU does not emulate. |
| `firmware/test/` | Unit tests. |
| `scripts/` | Update, emulation and build tools. |

## HTTP API

| Request | Answer |
| --- | --- |
| `GET /api/v1/state` | Version, time, brightness, Wi-Fi, memory, last restart, flash layout |
| `GET /api/v1/crash` | Report of the last crash, when the flash has a `coredump` partition |
| `GET /api/v1/firmware` | Whether an update is possible, and the nonce that signs it |
| `POST /api/v1/firmware` | Installs a firmware signed with the OTA password (see `scripts/ota_push.py`) |

## Getting started

1. Open the folder in **VS Code** with the **PlatformIO** extension, or install
   [PlatformIO Core](https://docs.platformio.org/page/core/installation/index.html). It fetches the
   toolchain and the libraries, at pinned versions, on the first build.
2. Create your configuration, then fill in the Wi-Fi credentials and the passwords:
   ```sh
   cp secrets.ini.example secrets.ini
   ```
   `secrets.ini` is ignored by git. Only a hash of the OTA password is compiled into the firmware.
3. Build with `pio run -e clock`. Flash a blank board over USB with
   `esptool.py write_flash 0x1000 bootloader.bin 0x8000 partitions.bin 0x10000 firmware.bin`
   from `.pio/build/clock`.

### Updating over Wi-Fi

```sh
python3 scripts/ota_push.py                    # dry run: finds the clock, sends nothing
python3 scripts/ota_push.py --confirm 1.1.0    # uploads that version and checks the result
```

### Tests

```sh
pio test -e native                                     # logic, on the PC
pio run -e emulated && python3 scripts/emulate.py      # the real firmware in an emulated ESP32
```

The second one needs [Espressif's QEMU](https://github.com/espressif/qemu/releases). It covers startup, updates,
and recovery from crashes, freezes, network loss and vanishing clients.

## Build gallery

A look at how the clock was put together, from frame to finished product.

| | |
| --- | --- |
| ![3D-printed segment frames screwed onto the wooden backboard](docs/images/01.jpg) | ![WS2812 LED strips fitted into the segments and soldered together](docs/images/02.jpg) |
| **1. Frames** — the 3D-printed seven-segment frames are screwed onto the wooden backboard. | **2. LEDs** — WS2812 strips are fitted into each segment and soldered together. |
| ![Lighting test with two digits powered up at night](docs/images/03.jpg) | ![Lighting test of the full display showing per-segment colors](docs/images/04.jpg) |
| **3. First light** — early lighting test with the diffusers in place. | **4. Full display** — testing every segment and per-digit colors. |

<p align="center">
  <img src="docs/images/05.jpg" alt="The finished clock mounted on the wall" width="640"><br>
  <em>5. Finished — mounted on the wall and telling the time.</em>
</p>

## Credits

- 3D-printed parts: [LED Clock on Thingiverse](https://www.thingiverse.com/thing:4207524)

## License

Released under the MIT License — see `LICENSE`.
