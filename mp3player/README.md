# MP3 Player

Plays MP3 files from a microSD card. The XIAO ESP32-S3 decodes the music and sends it to a PCM5102A audio board. Three buttons control play/pause, next, and previous, and a knob sets the volume. The next track starts automatically when one ends.

## Parts

- Seeed XIAO ESP32-S3
- PCM5102A audio board (I2S)
- 3V3 microSD card module (SPI) and a FAT32 microSD card
- 3 push buttons
- Potentiometer, for volume
- LED and 1k resistor
- Battery for the XIAO's BAT pads (single-cell 3.7V lithium)
- On/off switch
- Perfboard, wire, and solder
- Something to listen with, connected to the audio board's output

## Wiring

The hole addresses (such as `H03`) match my perfboard layout. If you use a different layout, follow the From and To columns.

### Audio (PCM5102A)

| From | To | GPIO | Holes |
|---|---|---|---|
| XIAO D0 | PCM BCK | 1 | H03 to D11 |
| XIAO D1 | PCM LCK | 2 | H04 to F11 |
| XIAO D2 | PCM DIN | 3 | H05 to E11 |
| XIAO 3V3 | PCM VIN | | N05 to A11 (via P05, P01, A01) |
| XIAO GND | PCM GND | | N04 to B24 rail (via O04, O02, B02; B11 is on this line) |
| PCM SCK | GND | | C11 to B11 |
| PCM back pads FLT, DEMP, FMT | GND | | Solder pads on the module |
| PCM back pad XMT | 3V3 | | Solder pad, to VIN |

### microSD card (3V3 module)

| From | To | GPIO | Holes |
|---|---|---|---|
| XIAO D3 | SD CS | 4 | H06 to J18 |
| XIAO D10 | SD MOSI | 9 | N06 to J17 |
| XIAO D8 | SD CLK | 7 | N08 to J16 |
| XIAO D9 | SD MISO | 8 | N07 to J15 |
| 3V3 line | SD 3V3 | | A11 down column A, then row 19 to J19 |
| SD GND | GND rail | | J14 to I24 |

### Buttons and volume knob

The signal pads are on row 22.

| From | To | GPIO | Holes |
|---|---|---|---|
| XIAO D6 | Previous button pad | 43 | H09 to H22 |
| XIAO D7 | Play/pause button pad | 44 | N09 to N22 |
| XIAO D5 | Next button pad | 6 | H08 to M22 |
| XIAO D4 | Potentiometer middle leg pad | 5 | H07 to K22 |
| 3V3 line | Potentiometer outer leg pad | | L19 to L22 |
| Potentiometer other outer leg | GND rail | | Any rail hole |
| Each button's other wire | GND rail | | Any rail hole |

If the volume knob works backwards, swap the potentiometer's two outer legs.

### LED

| From | To | Holes |
|---|---|---|
| 3V3 line | LED anode, through the 1k resistor | P19 to P22 |
| LED cathode | GND rail | P24 |

The sketch doesn't control the LED. It lights whenever the 3V3 line has power.

### Power

| From | To |
|---|---|
| Battery red | Switch COM terminal |
| Switch A terminal | XIAO BAT+ pad |
| Battery black | XIAO BAT− pad |

- The GND rail is a solder bridge along row 24, from A24 to Q24.
- The XIAO 5V pin is not used.
- Check the battery's polarity before soldering. Reversing it can damage the board.

## Libraries

- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) by schreibfaul1
- SPI and SD (included with the ESP32 board package)

## Setup

1. In the Arduino IDE, set **Tools > PSRAM** to **OPI PSRAM**.
2. Format the card as FAT32.
3. Put your files in the card's top folder, not in subfolders. Names must end in lowercase `.mp3`. The sketch loads up to 100 tracks.

**Known issue:** with no MP3 files on the card, pressing Next or Previous can crash the board.

## Lessons learned

*Draft written from the code, to be edited by Jess.*

- **Call `audio.loop()` constantly.** It keeps the music playing, so the main loop avoids long delays.
- **Average the knob.** Taking eight readings and averaging them smooths out noise, and the volume only updates when the value changes.
- **Skip hidden files.** The scan ignores names that start with a dot, such as the `._` files a Mac can leave on a card.
- **Print what's happening.** Serial messages show the track count, the current track, and whether the card failed to mount.

**My own notes:**
