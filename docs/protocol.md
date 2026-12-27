# Talking to the clock

Everything goes through HTTP on port 80, in JSON. The clock announces itself over mDNS as `horloge.local`,
service `_ledclock._tcp`, with its `version` and `mac` in the TXT record.

Reading is open to anyone on the home network. Changing something needs a token, given to phones that are paired:

```
Authorization: Bearer 0f1e2d3c...
```

Errors come with a 4xx status and `{"error": "what is wrong, in English"}`. A request that is refused changes nothing.

## Pairing

| Request | Body | Answer |
| --- | --- | --- |
| `POST /api/v1/pair` | | `{"expiresIn": 60}`, and the clock shows a 4-digit code. `429`: 5 wrong codes in the last minute |
| `POST /api/v1/pair/confirm` | `{"code": "0416", "name": "Pixel 8 Pro"}` | `{"token": "..."}`. `403`: wrong code. `410`: ask for a new code (expired, or 5 wrong ones) |
| `DELETE /api/v1/pair` | | Forgets the phone that sends it |

The clock remembers 8 phones. One more replaces the oldest.

## State

`GET /api/v1/state`

| Field | Meaning |
| --- | --- |
| `version`, `uptime`, `time` | Firmware, seconds since startup, local time (`1970` until the network has given it) |
| `paired` | Whether the token of this request is known |
| `settings` | See below |
| `boxesMapped` | Whether the boxes are calibrated |
| `saved` | `false` for a few seconds after a change: a power cut would lose it |
| `light` | `sensor` 0 (bright room) to 4095 (dark), `brightness` of the digits 0 to 255, `night`, `amps` drawn by the digits, `limited`: the current limiter is at work |
| `drawing` | Images drawn, milliseconds per image: average, and worst since the previous request |
| `wifi`, `memory`, `boot` | Health |

`GET /api/v1/crash` describes the last crash, if the flash has room for it (not on the original board).

## Settings

`PATCH /api/v1/settings`, with only the fields to change. Answers with all the settings.

| Field | Values |
| --- | --- |
| `on` | `true`, `false` |
| `autoBrightness` | `true`: follows the room |
| `brightness` | 0 to 100. In automatic mode, 50 leaves the curve untouched, 0 divides it by 4 and 100 multiplies it by 4 |
| `boxBrightness` | 0 to 100, relative to the digits. 0 turns the boxes off |
| `boxLight` | The boxes are display cases, each one lit by a single LED at its top. `{"followScene": false, "colors": [...]}`: a steady light, whatever the scene, in 1 colour for all of them or 14, row by row. `#000000` turns a box off. With `"followScene": true`, they show the `boxes` layer of the scene instead |
| `colon` | `off`, `steady`, `pulse`: the two middle boxes as a ":", once they are calibrated. With a light of their own, they only breathe gently; with `followScene`, they take the `colon` colour of the scene |
| `transition` | `none`, `fade`, `wipe`: how digits change |
| `night` | `{"enabled", "from", "to", "warm"}`. `from` and `to` in minutes since midnight. During these hours, when the room is dark, the digits are barely lit (in amber if `warm`) and the boxes are off |
| `scene` | The id of a scene, or a scene object, complete or not: missing fields keep their current value |

## Scenes

A scene is made of two layers, one for the digits and one for the boxes (shown only if `boxLight.followScene`):

```json
{
  "id": "ocean", "name": "Océan",
  "digits": {"effect": "waves", "colors": ["#1c5fd6", "#1e9be8", "#2fdccb", "#b8f5ea"], "speed": 45, "angle": 0},
  "boxes": {"effect": "waves", "colors": ["#0b3fa8", "#1273c4", "#1cb8b0"], "speed": 35, "angle": 0},
  "colon": "#d2fff6"
}
```

| Effect | Colours (1 to 14) |
| --- | --- |
| `paint` | Spread over the elements: digits from left to right, or boxes row by row from the top left. So on the digits, 1 colour is uniform, 2 are hours and minutes, 4 are one per digit. On the boxes, 14 are one per box |
| `gradient` | Palette laid along `angle`: 0 is left to right, 90 top to bottom. `speed` 0 keeps it still |
| `waves`, `aurora`, `embers`, `candle` | Palette, from the calmest to the brightest |
| `twinkle` | Base colours, then the colour of the sparkles |

Colours are sRGB. `speed` goes from 0 to 100, 50 being the natural pace. An empty `id` is a look that is not saved.

| Request | Effect |
| --- | --- |
| `GET /api/v1/scenes` | `{"builtIn": [...], "saved": [...]}` |
| `PUT /api/v1/scenes/{id}` | Saves a scene, 12 at most. Fields left out are taken from the current look. The id is chosen by the app: `a-z`, `0-9` and `-`, 24 characters at most |
| `DELETE /api/v1/scenes/{id}` | Deletes a saved scene |

## Calibration

The wiring order of the boxes is not documented, so the clock asks. Boxes are numbered 0 to 13, row by row from the
top left.

| Request | Effect |
| --- | --- |
| `POST /api/v1/calibration/light` `{"led": 0}` | Lights a single LED of the boxes, for 2 minutes. `-1` stops |
| `PUT /api/v1/calibration` `{"order": [...]}` | For each LED along the wire, the box it lights. `null` forgets |

## Live

`GET /api/v1/live` opens a WebSocket. It needs a token: without one, the clock closes it with code 4401.

- **Phone to clock**, text: the same JSON as `PATCH /api/v1/settings`. No answer if it is accepted, else `{"error": ...}`.
- **Clock to phone**, text: `{"settings": {...}, "boxesMapped": true}` on connection and whenever something changes, whoever
  changed it.
- **Clock to phone**, binary: its image, about 15 times per second, 802 bytes.

| Bytes | Content |
| --- | --- |
| 0 | Format: 1 |
| 1 | Calibration: 1 + the LED that is alone, else 0 |
| 2 | Brightness of the digits, as the eye sees it: `255 * level^(1/2.2)` |
| 3 | Brightness of the boxes, likewise |
| 4 to 759 | 252 LEDs of the digits along the strip, 3 bytes each: R, G, B in sRGB, regardless of the brightness |
| 760 to 801 | 14 boxes, row by row, likewise |

The strip starts with the rightmost digit. It runs through each one in a single stroke, 9 LEDs per segment:
up b, left a, down f, right g, down c, left d, up e. Next comes the digit on its left.

The app should send a WebSocket ping every 10 s: when 7 connections are open, a new one replaces the quietest.

## Firmware

| Request | Effect |
| --- | --- |
| `GET /api/v1/firmware` | `{"version", "ready", "maxSize", "nonce"}`. The nonce is valid for one minute, once |
| `POST /api/v1/firmware` | The image, with `X-Sha256` and `X-Signature` headers |

`X-Signature` is the HMAC-SHA256 of `nonce + "\n" + size + "\n" + sha256`, whose key is the MD5 of the OTA password in
hexadecimal. The password never travels. `scripts/ota_push.py` does all this, and the app does not.
