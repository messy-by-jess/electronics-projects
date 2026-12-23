# Ocean

An underwater scene on a small OLED turned sideways, with waves, light rays, seaweed, and bubbles. One button adds sea life when you let go:

| Hold time | What happens |
|---|---|
| Under 0.4 seconds | One fish |
| 0.4 to 1.5 seconds | A school of six fish |
| 1.5 seconds or longer | A whale, with sonar rings and a rumble |

## Parts

- Classic ESP32 dev board (to confirm: the sketch doesn't name the board)
- 64x128 SH1107 OLED module (I2C, address `0x3C`)
- Push button
- Breadboard and jumper wires

## Wiring

| Part | Part's pin | ESP32 pin |
|---|---|---|
| OLED | SDA | GPIO21 (to confirm) |
| OLED | SCL | GPIO22 (to confirm) |
| OLED | VCC | 3V3 (check your module's label) |
| OLED | GND | GND |
| Button | One leg | GPIO15 |
| Button | Other leg | GND |

The sketch uses the board's default I2C pins, which are GPIO21 and GPIO22 on a classic ESP32. The button needs no resistor because the sketch uses the internal pull-up. Leave GPIO35 unconnected: the sketch reads it to help randomize the scene.

## Libraries

- Adafruit SH110X
- Adafruit GFX
- Wire (included with the ESP32 board package)

## Lessons learned

*Draft written from the code, to be edited by Jess.*

- **Rotate the screen in software.** `setRotation(3)` turns the portrait panel into a 128x64 landscape. Use `1` if it's upside down.
- **Fake shades of gray.** Each pixel is only on or off, so lighting some of them in a pattern (dithering) makes softer light rays and a shaded whale belly.
- **Reuse a fixed number of objects.** Bubbles and fish live in fixed-size arrays, and finished ones free their slot for new ones.

**My own notes:**
