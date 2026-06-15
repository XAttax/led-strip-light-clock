# LED Strip Light Clock

A large, WiFi-connected **seven-segment clock built from addressable LED strips**, driven by an ESP32.
Each digit is drawn on a NeoPixel (WS2812) strip, the time is synchronised over the internet,
and the brightness adapts automatically to the ambient light in the room.

The project is written in modern, object-oriented C++ for the Arduino framework.

<p align="center">
  <img src="docs/images/05.jpg" alt="The finished LED clock mounted on a wall, showing the time with red hours and blue minutes" width="720">
</p>

## Features

- **Giant 4-digit display** — each digit is a seven-segment shape made of 9 LEDs per segment (252 LEDs total).
- **Automatic time sync** — the clock pulls the current time from an NTP server over WiFi, with configurable timezone and daylight-saving offsets.
- **Adaptive brightness** — a photoresistor measures the ambient light and a sigmoid curve maps it to a comfortable brightness, so the display is bright by day and gentle at night.
- **Night standby** — between midnight and 8 AM in a dark room, the display dims down to avoid lighting up the room.
- **Ambient "down" light** — a secondary 14-LED strip for indirect lighting, with independent, persistent per-LED colors.
- **HTTP API** — a small REST-style web server exposes the clock's state and lets you change its colors and mode remotely.
- **Over-the-air (OTA) updates** — flash new firmware over WiFi, no USB cable required (password-protected).
- **Persistent settings** — colors and counters are stored in the ESP32's non-volatile memory and survive reboots.

## Hardware

| Component            | Notes                                              |
| ------------------- | -------------------------------------------------- |
| ESP32 dev board     | WiFi + enough GPIO/RAM for the strips              |
| WS2812 / NeoPixel strips | 252 LEDs for the clock, 14 for the ambient light |
| Photoresistor (LDR) | Analog input for ambient-light sensing             |
| 5V power supply     | Sized for the number of LEDs                        |

Default pin assignment (see `config.example.h` to change it):

| Signal              | GPIO |
| ------------------- | ---- |
| Clock LED strip     | 26   |
| Ambient LED strip   | 27   |
| Photoresistor       | 34   |

## Architecture

The code is split into small, single-responsibility classes:

| File                          | Responsibility                                                        |
| ----------------------------- | --------------------------------------------------------------------- |
| `led-strip-light-clock.ino`   | Entry point — wires the objects together and runs the main loop.      |
| `StripLight` (`stripLight.*`) | Thin wrapper around `Adafruit_NeoPixel` shared by every strip.        |
| `ClockLight` (`clockLight.*`) | Renders the four seven-segment digits from the current time.          |
| `DownLight` (`downLight.*`)   | Drives the ambient strip with persistent per-LED colors.              |
| `PhotoResistor` (`photoResistor.*`) | Reads the LDR and computes a target brightness.                 |
| `PID` (`pid.*`)               | Generic PID controller (available for smoothing brightness changes).  |
| `Controller` (`controller.*`) | WiFi, NTP, the HTTP server, OTA updates, and brightness orchestration.|
| `Memory` (`memory.*`)         | Wrapper around the ESP32 `Preferences` (NVS) storage.                 |
| `config.example.h`            | All configuration: pins, colors, network, OTA. Copy to `config.h`.    |

## HTTP API

The device runs a web server on port `80`.

### `GET /clock`

Returns the current state as JSON: time, mode, displayed digits, uptime, ambient-light
reading, and the colors/brightness of both strips.

```json
{
  "status": 200,
  "version": "1.0.0",
  "time": "2026-6-15 21:42:07",
  "mode": 0,
  "value": "2142",
  "photoresistor": 1280,
  "lights": {
    "clocklight": { "brightness": 80, "colors": [ ... ] },
    "downlight":  { "brightness": 130, "colors": [ ... ] }
  }
}
```

### `PUT /clock`

Updates the display mode and the hour/minute colors. Body (JSON):

```json
{
  "mode": 0,
  "colors": {
    "hours":   [224, 41, 20],
    "minutes": [33, 150, 243]
  }
}
```

## Getting started

1. **Install the Arduino IDE** (or arduino-cli) with **ESP32 board support**.
2. **Install the required libraries:**
   - [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel)
   - [ArduinoJson](https://github.com/bblanchon/ArduinoJson)
   - `ArduinoOTA` and `Preferences` (bundled with the ESP32 core)
3. **Create your configuration:**
   ```sh
   cp config.example.h config.h
   ```
   Then edit `config.h` with your WiFi credentials, OTA password hash, timezone and pins.
   `config.h` is gitignored, so your secrets stay on your machine.
4. **Build and flash** the sketch to your ESP32 over USB. After the first flash you can use
   OTA updates over WiFi.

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
