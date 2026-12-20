# ESP32-S3 Magnet Light Show

An ESP32-S3 project that reacts to a magnet. A Hall sensor detects the magnet, and the board responds with LED animations, a spoken voice message and a live display.

- **Magnet near:** 4 LEDs play animated patterns (Chase, Bounce, Twins, Breathe)
- **Magnet away:** all 4 LEDs glow steady
- **Voice:** a recorded message plays through an I2S amplifier on every change
- **Display:** the built-in LCD shows the current mode, with circles that mirror the real LEDs

## Hardware

- Waveshare ESP32-S3-Touch-LCD-2 (built-in 2" ST7789 display)
- Hall effect sensor module (digital output)
- MAX98357A I2S amplifier + 4–8 Ω speaker
- 4 LEDs + 4 resistors (220–330 Ω)

## Wiring

| Part | Pin | ESP32-S3 GPIO |
|---|---|---|
| LED 1 | + (via resistor) | 8 |
| LED 2 | + (via resistor) | 9 |
| LED 3 | + (via resistor) | 2 |
| LED 4 | + (via resistor) | 4 |
| Hall sensor | DO | 12 |
| Hall sensor | VCC / GND | 3.3V / GND |
| MAX98357A | BCLK | 14 |
| MAX98357A | LRC | 15 |
| MAX98357A | DIN | 16 |
| MAX98357A | VIN / GND | 5V / GND |

All LED negative legs go to GND. The MAX98357A's SD and GAIN pins are left unconnected.

## Software

1. Install **Arduino IDE** with the **esp32 by Espressif Systems** core (version 3.x).
2. Install **GFX Library for Arduino** (by moononournation) from the Library Manager.
3. Keep `magnet_light_show.ino` and `voice_clips.h` in the same folder.
4. Under **Tools**, set **USB CDC On Boot** to **Enabled** (for Serial Monitor output).
5. Upload and open the Serial Monitor at 115200 baud.

## Settings

Change these at the top of the sketch:

| Setting | What it does |
|---|---|
| `HALL_NEAR_LEVEL` | Set to `LOW` if near and away work backwards |
| `HALL_STABLE_MS` | How long (ms) the sensor must be steady before switching |
| `PATTERN_MS` | How long each LED pattern runs |
| `VOICE_VOLUME` | Speaker volume, 0–100 |

## Tips

- Adjust the knob on the Hall module so its onboard LED turns on cleanly when the magnet is near.
- Power the amplifier from 5V for louder, clearer sound.
