// XIAO ESP32-S3 MP3 player: PCM5102A (I2S) + microSD (SPI) + 3 buttons + volume pot
// Library: "ESP32-audioI2S" by schreibfaul1
// Tools > PSRAM must be set to "OPI PSRAM"

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Audio.h>

// ---- PCM5102A (I2S) ----
#define I2S_BCLK 1   // D0 -> BCK
#define I2S_LRC  2   // D1 -> LCK
#define I2S_DOUT 3   // D2 -> DIN

// ---- microSD (SPI) ----
#define SD_CS    4   // D3
#define SD_SCK   7   // D8
#define SD_MISO  8   // D9
#define SD_MOSI  9   // D10

// ---- Buttons (wire each between pin and GND) ----
#define BTN_PLAY 44  // D7
#define BTN_NEXT 6   // D5
#define BTN_PREV 43  // D6

// ---- Volume potentiometer (middle leg; outer legs to 3V3 and GND) ----
#define POT_PIN  5   // D4 (analog)

#define MAX_TRACKS 100

Audio audio;
String tracks[MAX_TRACKS];
int trackCount = 0;
int current = 0;
bool paused = false;

void scanTracks() {
  File root = SD.open("/");
  while (trackCount < MAX_TRACKS) {
    File f = root.openNextFile();
    if (!f) break;
    String name = String(f.name());
    if (!f.isDirectory() && name.endsWith(".mp3") && !name.startsWith(".") && !name.startsWith("._")) {
      tracks[trackCount++] = name.startsWith("/") ? name : "/" + name;
    }
    f.close();
  }
  root.close();
  Serial.printf("Found %d tracks\n", trackCount);
}

void playCurrent() {
  if (trackCount == 0) return;
  Serial.printf("Playing: %s\n", tracks[current].c_str());
  bool ok = audio.connecttoFS(SD, tracks[current].c_str());
  Serial.printf("connecttoFS returned: %s\n", ok ? "true" : "false");
  paused = false;
}

void nextTrack() { current = (current + 1) % trackCount; playCurrent(); }
void prevTrack() { current = (current - 1 + trackCount) % trackCount; playCurrent(); }

// Returns true once per press (simple debounce)
bool pressed(uint8_t pin) {
  static uint32_t last[64] = {0};
  if (digitalRead(pin) == LOW && millis() - last[pin] > 250) {
    last[pin] = millis();
    return true;
  }
  return false;
}

// Reads the pot (averaged) and returns a volume from 0 to 21
int readVolume() {
  int raw = 0;
  for (int i = 0; i < 8; i++) raw += analogRead(POT_PIN);
  return map(raw / 8, 0, 4095, 0, 21);
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_PLAY, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);
  pinMode(BTN_PREV, INPUT_PULLUP);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS)) {
    Serial.println("SD card mount failed. Check wiring / FAT32 format.");
    while (true) delay(1000);
  }
  scanTracks();

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(readVolume());
  playCurrent();
}

void loop() {
  audio.loop();

  if (pressed(BTN_PLAY)) { audio.pauseResume(); paused = !paused; }
  if (pressed(BTN_NEXT)) nextTrack();
  if (pressed(BTN_PREV)) prevTrack();

  // Volume knob: read every 50 ms, only update when it changes
  static uint32_t lastRead = 0;
  static int lastVol = -1;
  if (millis() - lastRead > 50) {
    lastRead = millis();
    int vol = readVolume();
    if (vol != lastVol) {
      audio.setVolume(vol);
      lastVol = vol;
      Serial.printf("Volume: %d\n", vol);
    }
  }
}

// Library messages (errors, bitrate, etc.)
void audio_info(const char *info) {
  Serial.print("info: ");
  Serial.println(info);
}

// Called by the library when a track finishes
void audio_eof_mp3(const char *info) {
  nextTrack();
}