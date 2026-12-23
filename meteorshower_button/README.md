# Meteor Shower Button

A twinkling night sky on a small portrait OLED, controlled by one button. The animation starts when you let go:

| Hold time | What happens |
|---|---|
| Under 0.4 seconds | One meteor |
| 0.4 to 1.5 seconds | A shower of five meteors |
| 1.5 seconds or longer | A supernova, with screen shake and shockwaves |

## Parts

- Classic ESP32 WROOM dev board
- 64x128 SH1107 OLED module (I2C, address `0x3C`)
- Push button
- Breadboard and jumper wires

## Wiring

| Part | Part's pin | ESP32 pin |
|---|---|---|
| OLED | SDA | GPIO21 |
| OLED | SCL | GPIO22 |
| OLED | VCC | 3V3 (check your module's label) |
| OLED | GND | GND |
| Button | One leg | GPIO15 |
| Button | Other leg | GND |

The button needs no resistor because the sketch uses the ESP32's internal pull-up. Leave GPIO35 unconnected: the sketch reads it to help randomize the stars.

## Libraries

- Adafruit SH110X
- Adafruit GFX
- Wire (included with the ESP32 board package)

## Lessons learned

*Draft, to be edited by Jess.*

- **Debounce the button.** `rawState` is the instant reading. `stableState` only changes after the reading has held steady for 30 ms.
- **One button can do three jobs.** The hold time picks a tap, a shower, or a supernova.
- **If only half the OLED works, check the driver.** This is an SH1107 64x128 panel, so it needs the Adafruit SH110X library, not SSD1306.
