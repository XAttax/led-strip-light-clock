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
- **Display cases**: the segments form 7x2 boxes, each with an LED at the top that lights the object inside, in its own
  colour or white. Each one can have a life of its own: a candle, light under water, a storm, a rainbow.
- **Museum**: a spotlight goes from one object to the next. And on the hour, a wave of light crosses all the cases.
- **Animated scenes**: Classic, Sunset, Ocean, Aurora, Embers, Forest, Christmas, Candle, and your own. Digits and boxes
  share the same space, so light flows across the whole clock at 60 images per second.
- **Digits that change with style**: they fade, roll, flow into each other, sparkle, or let a comet redraw them.
- **Countdown**: started from the phone, shown on the wall. The phone rings, even if the app is closed.
- **Automatic time**: synchronised over NTP, with the European summer and winter time dates.
- **Adaptive brightness**: a photoresistor measures the ambient light, and the clock learns how bright you like it in each kind of light. At night, the digits turn to a very dim amber.
- **Safe by design**: the current of the digits is limited to what their wiring carries, whatever the colours.
- **Android app**: the clock redrawn on the phone, live, down to the light on the oak. Touch a digit or a case to colour it.
- **Without opening the app**: a home screen widget and a button in the quick settings, for the power, the light and the scenes.
- **Remote control**: an HTTP and WebSocket API, reserved to phones paired with a code that the clock displays.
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
| `firmware/lib/ClockCore/` | Hardware-free logic: rendering, scenes, current limiter, settings, pairing, rollback rules. Tested on the PC. |
| `firmware/src/Display.*` | Draws the digits and the boxes, in its own task. |
| `firmware/src/Model.*` | Settings, saved scenes and calibration, kept in flash. |
| `firmware/src/Api.*`, `Live.*`, `Access.*` | HTTP API, live WebSocket, paired phones. |
| `firmware/src/Timer.*` | The countdown. |
| `firmware/src/Network.*` | Wi-Fi, mDNS and the `Horloge-Setup` fallback. |
| `firmware/src/Http.*` | HTTP server, in its own task so that no client can ever freeze the display. |
| `firmware/src/FirmwareUpdate.*` | Signed updates over HTTP, plus ArduinoOTA. |
| `firmware/src/BootGuard.*` | Returns to the previous firmware when the current one misbehaves. |
| `firmware/emulator/` | Stand-ins for the hardware that QEMU does not emulate. |
| `firmware/test/` | Unit tests. |
| `app/` | Android app, in Kotlin and Compose. |
| `scripts/` | Remote control, update, emulation and build tools. |

## Controlling the clock

The API is described in [docs/protocol.md](docs/protocol.md). From the command line:

```sh
python3 scripts/clock.py pair              # type the code that the clock shows
python3 scripts/clock.py calibrate         # once: tell which box is which
python3 scripts/clock.py scene ocean
python3 scripts/clock.py set brightness=70 transition=comet
python3 scripts/clock.py timer 12m30       # or: pause, resume, stop, +60
python3 scripts/clock.py watch             # live view in the terminal
```

## Android app

For Android 14 and later. It only talks to the clock, on the home network: no account, no server, no tracking.

| Path, under `app/src/main/kotlin/.../ledclock` | Content |
| --- | --- |
| `model/` | Settings, geometry, effects and transitions: the same as in the firmware, which the tests check. No Android code. |
| `data/` | HTTP and WebSocket connection, discovery on the network, demo mode. |
| `timer/` | The notification of the countdown, and the alarm that rings at the end. |
| `quick/` | The home screen widget and the button of the quick settings. |
| `ui/TwinRenderer.kt` | Computes the light of each LED on the wood and in the cases. |
| `ui/` | Screens and controls. |

It builds with JDK 21 and the Android SDK (platform 37.2), whose path goes in `app/local.properties`:

```sh
cd app
./gradlew testDebugUnitTest      # also draws every screen in build/pictures
./gradlew assembleRelease        # build/outputs/apk/release/horloge-release.apk
```

To install it, enable *Wireless debugging* in the developer options of the phone, then:

```sh
adb pair 192.168.1.50:41234      # address and code from "Pair device with pairing code"
adb connect 192.168.1.50:37123   # address at the top of the "Wireless debugging" page
adb install -r build/outputs/apk/release/horloge-release.apk
```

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
python3 scripts/ota_push.py --confirm 2.0.0    # uploads that version and checks the result
```

### Tests

```sh
pio test -e native                                     # logic, on the PC
pio run -e emulated && python3 scripts/emulate.py      # the real firmware in an emulated ESP32
```

The second one needs [Espressif's QEMU](https://github.com/espressif/qemu/releases). It covers startup, updates,
pairing, power cuts, and recovery from crashes, freezes, network loss and vanishing clients.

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
