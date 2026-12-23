# MP3 Player

Plays MP3 files from a microSD card. The XIAO ESP32-S3 decodes the music and sends it to a PCM5102A audio board. Three buttons control play/pause, next, and previous, and a knob sets the volume. The next track starts automatically when one ends.

## Parts

- Seeed XIAO ESP32-S3
- PCM5102A audio board (I2S)
- microSD card module (SPI) and a FAT32 microSD card
- 3 push buttons
- Potentiometer, for volume
- Breadboard and jumper wires
- Something to listen with, connected to the audio board's output

## Wiring

| Part | Part's pin | XIAO pin | GPIO |
|---|---|---|---|
| PCM5102A | BCK | D0 | 1 |
| PCM5102A | LCK | D1 | 2 |
| PCM5102A | DIN | D2 | 3 |
| microSD module | CS | D3 | 4 |
| microSD module | SCK | D8 | 7 |
| microSD module | MISO | D9 | 8 |
| microSD module | MOSI | D10 | 9 |
| Play/pause button | One leg (other leg to GND) | D7 | 44 |
| Next button | One leg (other leg to GND) | D5 | 6 |
| Previous button | One leg (other leg to GND) | D6 | 43 |
| Potentiometer | Middle leg (outer legs to 3V3 and GND) | D4 | 5 |

The sketch doesn't specify power wiring for the audio board or microSD module. Check each module's label for its voltage, and connect every GND together.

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
