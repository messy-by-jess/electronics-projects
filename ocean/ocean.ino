#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

Adafruit_SH1107 display(64, 128, &Wire, -1);

#define SCREEN_W 128          // landscape: setRotation(1) swaps the 64x128 panel to 128x64
#define SCREEN_H 64

#define BUTTON_PIN 15

#define MAX_BUBBLES 32
#define NUM_AMBIENT 14        // first 14 bubbles are the always-on ambient ones
#define MAX_FISH 8
#define NUM_RAYS 5
#define NUM_WEEDS 9
#define WEED_SEGS 4

// ---------------- Whale config ----------------
const float WHALE_LEN = 104.0f;                 // body length in px
const float WHALE_SPEED = 40.0f;                // px per second
const unsigned long T_APPROACH = 1500;          // rumble + sonar rings before the whale appears

// ---------------- Bubbles ----------------
float bubBase[MAX_BUBBLES], bubY[MAX_BUBBLES], bubSpd[MAX_BUBBLES], bubPhase[MAX_BUBBLES];
int bubR[MAX_BUBBLES];
bool bubActive[MAX_BUBBLES];
float bubBoost = 1.0f;

// ---------------- Fish ----------------
bool fishActive[MAX_FISH];
float fishX[MAX_FISH], fishY[MAX_FISH], fishDX[MAX_FISH], fishPhase[MAX_FISH];

int schoolCount = 0;
unsigned long schoolNextTime = 0;
int schoolDir = 1;
int schoolY = 30;

// ---------------- Button ----------------
int lastRawState = HIGH;
int stableState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long pressStartTime = 0;

// ---------------- Whale state ----------------
bool whaleActive = false;
unsigned long wStart = 0, wLast = 0;
unsigned long wTrailNext = 0, wPlumeNext = 0;
float wX = 0, wY = 32;       // wX = x of the tail tip, body extends in wDir from there
int wDir = 1;                // +1 = swimming right, -1 = swimming left
float soundR = -100;         // leading sonar ring radius (bubbles glint when it passes)
float soundCX = 0;

int ox = 0, oy = 0;          // screen-shake offset applied to everything

// ---------------- Drawing helpers ----------------
// Ordered dithering: fake brightness levels on a 1-bit display. 4 = solid, 0 = off.
bool dither(int x, int y, int level) {
  switch (level) {
    case 4: return true;
    case 3: return !((x & 1) && (y & 1));      // 75%
    case 2: return ((x + y) & 1) == 0;         // 50%
    case 1: return !(x & 1) && !(y & 1);       // 25%
    default: return false;
  }
}

void fxPixel(int x, int y) {
  display.drawPixel(x + ox, y + oy, SH110X_WHITE);
}

void fxPixelD(int x, int y, int level) {
  if (dither(x, y, level)) display.drawPixel(x + ox, y + oy, SH110X_WHITE);
}

void fxLine(float x0, float y0, float x1, float y1, uint16_t color = SH110X_WHITE) {
  display.drawLine((int)x0 + ox, (int)y0 + oy, (int)x1 + ox, (int)y1 + oy, color);
}

void drawRingAt(float cx, float cy, float r, int level) {
  if (r < 1 || r > 135 || level <= 0) return;
  int steps = (int)(6.3f * r) + 8;
  for (int i = 0; i < steps; i++) {
    float a = (6.2832f * i) / steps;
    int x = (int)lroundf(cx + cosf(a) * r);
    int y = (int)lroundf(cy + sinf(a) * r);
    if (x < -2 || x > SCREEN_W + 2 || y < -2 || y > SCREEN_H + 2) continue;
    fxPixelD(x, y, level);
  }
}

// Sonar rings dim (via dithering) as they spread out
int ringLevelR(float R) {
  if (R < 36) return 4;
  if (R < 56) return 3;
  if (R < 80) return 2;
  if (R < 104) return 1;
  return 0;
}

// ---------------- Bubbles ----------------
void respawnAmbient(int i, bool anywhere) {
  bubBase[i] = random(2, SCREEN_W - 2);
  bubY[i] = anywhere ? random(8, SCREEN_H) : random(56, 72);
  bubSpd[i] = random(30, 110) / 100.0f;
  bubPhase[i] = random(0, 628) / 100.0f;
  bubR[i] = (random(100) < 25) ? 1 : 0;
  bubActive[i] = true;
}

void spawnBubble(float x, float y, int r) {
  for (int i = NUM_AMBIENT; i < MAX_BUBBLES; i++) {
    if (!bubActive[i]) {
      bubBase[i] = x;
      bubY[i] = y;
      bubSpd[i] = random(40, 110) / 100.0f;
      bubPhase[i] = random(0, 628) / 100.0f;
      bubR[i] = r;
      bubActive[i] = true;
      return;
    }
  }
}

void drawBubbles() {
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (!bubActive[i]) continue;

    bubY[i] -= bubSpd[i] * bubBoost;
    if (bubY[i] < 4) {
      if (i < NUM_AMBIENT) respawnAmbient(i, false);
      else bubActive[i] = false;
      continue;
    }

    float x = bubBase[i] + sinf(bubPhase[i] + bubY[i] * 0.12f) * 2.0f;
    int xi = (int)lroundf(x), yi = (int)bubY[i];

    if (bubR[i] == 0) fxPixel(xi, yi);
    else display.drawCircle(xi + ox, yi + oy, bubR[i], SH110X_WHITE);

    // Bubbles glint as the sonar ring sweeps over them
    if (soundR > 0) {
      float dx = xi - soundCX, dy = yi - wY;
      float d = sqrtf(dx * dx + dy * dy);
      if (fabsf(d - soundR) < 4.0f) {
        fxPixel(xi + 1, yi); fxPixel(xi - 1, yi);
        fxPixel(xi, yi + 1); fxPixel(xi, yi - 1);
      }
    }
  }
}

// ---------------- Scene ----------------
void drawSurface(unsigned long now) {
  float t = now * 0.003f;
  for (int x = 0; x < SCREEN_W; x++) {
    int y = 2 + (int)lroundf(sinf(x * 0.2f + t) * 1.2f);
    fxPixel(x, y);
    int y2 = 6 + (int)lroundf(sinf(x * 0.16f - t * 0.8f) * 1.0f);
    if (x & 1) fxPixel(x, y2);
  }
}

// Soft light shafts: wide, feathered edges, faint 25% dither that only brightens in the core near the surface,
// fading out with depth and shimmering slowly.
void drawRays(unsigned long now) {
  for (int i = 0; i < NUM_RAYS; i++) {
    float base = 8 + i * 26;
    float sway = sinf(now * 0.0005f + i * 1.7f) * 5.0f;
    float w = 14.0f + 3.0f * sinf(i * 2.1f);
    for (int y = 6; y < 52; y++) {
      float fade = 1.0f - (y - 6) / 46.0f;
      float shimmer = 0.85f + 0.15f * sinf(now * 0.002f + i + y * 0.15f);
      float xc = base + sway + y * 0.45f;
      int xs = (int)(xc - w * 0.5f), xe = (int)(xc + w * 0.5f);
      for (int x = xs; x <= xe; x++) {
        float d = fabsf(x - xc) / (w * 0.5f);              // 0 at centre, 1 at edge
        float inten = (1.0f - d) * fade * shimmer * 0.9f;
        int lvl = inten > 0.6f ? 2 : (inten > 0.12f ? 1 : 0);
        if (lvl) fxPixelD(x, y, lvl);
      }
    }
  }
}

void drawFloor() {
  for (int x = 0; x < SCREEN_W; x++) {
    int h = 59 + (int)lroundf(sinf(x * 0.3f) * 1.5f);
    fxPixel(x, h);
    for (int y = h + 1; y < SCREEN_H; y++) fxPixelD(x, y, 2);
  }
}

// Irregular on purpose: small clusters with big gaps, and a different length for each blade
const int weedX[NUM_WEEDS]   = {4, 11, 30, 37, 42, 72, 79, 111, 120};
const int weedN[NUM_WEEDS]   = {3, 2, 4, 2, 3, 2, 4, 3, 2};   // segments per blade
const int weedSeg[NUM_WEEDS] = {2, 2, 3, 2, 2, 3, 2, 3, 2};   // px per segment

// Short, soft kelp: a few segments with rounded joints and a gentle sway
void drawWeeds(unsigned long now) {
  for (int i = 0; i < NUM_WEEDS; i++) {
    float px = weedX[i], py = 59;
    for (int k = 1; k <= weedN[i]; k++) {
      float nx = weedX[i] + sinf(now * 0.0015f + k * 0.7f + i * 1.3f) * (k * 0.6f);
      float ny = 59 - k * weedSeg[i];
      fxLine(px, py, nx, ny);
      display.fillCircle((int)nx + ox, (int)ny + oy, 1, SH110X_WHITE);
      px = nx; py = ny;
    }
  }
}

// ---------------- Fish ----------------
void launchFish(int dir, float y, float offset, float speed) {
  for (int i = 0; i < MAX_FISH; i++) {
    if (!fishActive[i]) {
      fishActive[i] = true;
      fishX[i] = (dir > 0) ? (-7 - offset) : (SCREEN_W + 7 + offset);
      fishY[i] = y;
      fishDX[i] = dir * speed;
      fishPhase[i] = random(0, 628) / 100.0f;
      return;
    }
  }
}

void launchSingleFish() {
  int dir = random(0, 2) ? 1 : -1;
  launchFish(dir, random(12, 50), 0, 1.3f);
}

void startSchool() {
  schoolDir = random(0, 2) ? 1 : -1;
  schoolY = random(18, 46);
  schoolCount = 6;
  schoolNextTime = millis();
}

void drawFish() {
  for (int i = 0; i < MAX_FISH; i++) {
    if (!fishActive[i]) continue;

    int d = fishDX[i] > 0 ? 1 : -1;
    fishX[i] += fishDX[i];
    fishPhase[i] += 0.5f;
    if (fishX[i] < -12 || fishX[i] > SCREEN_W + 12) { fishActive[i] = false; continue; }

    int x = (int)fishX[i], y = (int)fishY[i];
    int tf = (int)lroundf(sinf(fishPhase[i]) * 1.5f);

    display.fillCircle(x + ox, y + oy, 2, SH110X_WHITE);
    display.fillCircle(x - d * 2 + ox, y + oy, 1, SH110X_WHITE);
    display.fillTriangle(x - d * 3 + ox, y + oy,
                         x - d * 6 + ox, y - 2 + tf + oy,
                         x - d * 6 + ox, y + 2 + tf + oy, SH110X_WHITE);
    display.drawPixel(x + d + ox, y - 1 + oy, SH110X_BLACK);   // eye

    if (random(100) < 4) spawnBubble(x - d * 4, y, 0);          // little bubble trail
  }
}

// ---------------- Whale ----------------
// Half-thickness of the body at t = 0 (tail) .. 1 (nose)
float whaleHalf(float t) {
  if (t < 0.25f) return 1.5f + 4.5f * (t / 0.25f);
  if (t < 0.65f) return 6.0f + 6.0f * ((t - 0.25f) / 0.4f);
  float q = (t - 0.65f) / 0.35f;
  return 12.0f * sqrtf(1.0f - 0.85f * q * q);
}

// Centreline: the whole body undulates up and down as it swims, more at the tail
float whaleCY(float t, float phase) {
  float amp = 1.0f + 5.0f * (1.0f - t);
  return wY + sinf(phase - t * 4.0f) * amp;
}

void drawWhale(float phase) {
  // Body: solid back, dithered belly (black fill under it so seaweed doesn't show through)
  for (int u = 0; u <= (int)WHALE_LEN; u++) {
    int x = (int)(wX + wDir * u);
    if (x < 0 || x > SCREEN_W - 1) continue;
    float t = u / WHALE_LEN;
    float h = whaleHalf(t);
    int cy = (int)whaleCY(t, phase);
    int top = cy - (int)h;
    int bot = cy + (int)h;
    int split = cy + (int)(h * 0.25f);
    display.drawFastVLine(x + ox, top + oy, split - top + 1, SH110X_WHITE);
    for (int y = split + 1; y <= bot; y++) {
      int lvl = (y < split + (bot - split) / 2 + 1) ? 3 : 2;
      display.drawPixel(x + ox, y + oy, dither(x, y, lvl) ? SH110X_WHITE : SH110X_BLACK);
    }
  }

  // Tail fluke with a notch, tilting as it beats
  float cyT = whaleCY(0.0f, phase);
  float lean = cosf(phase) * 3.0f;
  display.fillTriangle((int)(wX + wDir * 2) + ox, (int)cyT + oy,
                       (int)(wX - wDir * 8) + ox, (int)(cyT - 8 + lean) + oy,
                       (int)(wX - wDir * 8) + ox, (int)(cyT + 8 + lean) + oy, SH110X_WHITE);
  fxLine(wX - wDir * 8, cyT + lean, wX - wDir * 4, cyT, SH110X_BLACK);

  // Pectoral fin, waving
  float tp = 0.62f;
  float x0 = wX + wDir * tp * WHALE_LEN;
  float y0 = whaleCY(tp, phase) + whaleHalf(tp) * 0.7f;
  float flap = sinf(phase * 1.3f) * 2.0f;
  display.fillTriangle((int)(x0 + wDir * 2) + ox, (int)(y0 - 1) + oy,
                       (int)(x0 - wDir * 5) + ox, (int)(y0 + 9 + flap) + oy,
                       (int)(x0 - wDir * 9) + ox, (int)(y0 + 2) + oy, SH110X_WHITE);

  // Eye and mouth line
  float te = 0.84f, tm = 0.80f;
  fxLine(wX + wDir * WHALE_LEN, whaleCY(1.0f, phase) + 2,
         wX + wDir * tm * WHALE_LEN, whaleCY(tm, phase) + 5, SH110X_BLACK);
  display.drawPixel((int)(wX + wDir * te * WHALE_LEN) + ox,
                    (int)(whaleCY(te, phase) + 1) + oy, SH110X_BLACK);
}

void updateAndDrawWhale(unsigned long now) {
  unsigned long el = now - wStart;
  float dt = (now - wLast) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  wLast = now;

  // Sonar rings (whale song) from just off-screen on the side the whale comes from
  soundCX = (wDir > 0) ? -8.0f : (SCREEN_W + 8.0f);
  soundR = -100;
  if (el < 3200) {
    for (int k = 0; k < 3; k++) {
      long age = (long)el - k * 450;
      if (age <= 0) continue;
      float r = age * 0.06f;
      if (r > 130) continue;
      int lv = ringLevelR(r);
      drawRingAt(soundCX, wY, r, lv);
      drawRingAt(soundCX, wY, r - 2.0f, lv - 1);
      if (k == 0) soundR = r;
    }
  }

  if (el < T_APPROACH) {
    // Disturbance: bubbles stir up from the floor
    if (random(100) < 35) spawnBubble(random(0, SCREEN_W), 58, random(0, 2));
    return;
  }

  wX += wDir * WHALE_SPEED * dt;
  float phase = el * 0.0018f;
  drawWhale(phase);

  // Wake bubbles off the fluke
  if (now >= wTrailNext) {
    float cyT = whaleCY(0.0f, phase);
    float bx = wX - wDir * 8;
    if (bx > 0 && bx < SCREEN_W) spawnBubble(bx, cyT, random(0, 2));
    wTrailNext = now + 110;
  }
  // Blowhole bubbles
  if (now >= wPlumeNext) {
    float tb = 0.72f;
    float bx = wX + wDir * tb * WHALE_LEN;
    float by = whaleCY(tb, phase) - whaleHalf(tb) - 1;
    if (bx > 0 && bx < SCREEN_W) { spawnBubble(bx, by, 0); spawnBubble(bx + 2, by - 2, 1); }
    wPlumeNext = now + 600;
  }

  bool gone = (wDir > 0) ? (wX - 9 > SCREEN_W) : (wX + 9 < 0);
  if (gone || el > 20000) whaleActive = false;
}

void startWhale() {
  whaleActive = true;
  wStart = millis();
  wLast = wStart;
  wDir = random(0, 2) ? 1 : -1;
  wY = 30 + random(-5, 6);
  wX = (wDir > 0) ? (-WHALE_LEN - 12) : (SCREEN_W + WHALE_LEN + 12);   // starts fully off-screen
  wTrailNext = 0;
  wPlumeNext = 0;
  soundR = -100;
}

void updateShake(unsigned long el) {
  int a = 0;
  if (whaleActive) {
    if (el < T_APPROACH) a = (int)(el * 3 / T_APPROACH);          // builds 0..2 as it nears
    else if (el < T_APPROACH + 1500) a = 1;                       // low rumble as it passes
  }
  ox = a ? random(-a, a + 1) : 0;
  oy = a ? random(-a, a + 1) : 0;
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(115200);
  display.begin(0x3C, true);
  display.setRotation(3);          // landscape, flipped 180 (surface/floor swapped). Use 1 for the other way up.
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  randomSeed(analogRead(35));

  for (int i = 0; i < MAX_BUBBLES; i++) bubActive[i] = false;
  for (int i = 0; i < NUM_AMBIENT; i++) respawnAmbient(i, true);
  for (int i = 0; i < MAX_FISH; i++) fishActive[i] = false;
}

void loop() {
  unsigned long now = millis();
  int rawState = digitalRead(BUTTON_PIN);

  if (rawState != lastRawState) {
    lastDebounceTime = now;
  }

  if ((now - lastDebounceTime) > 30) {
    if (rawState != stableState) {
      stableState = rawState;

      if (stableState == LOW) {
        pressStartTime = now;
      } else {
        unsigned long heldFor = now - pressStartTime;

        if (heldFor < 400) {
          launchSingleFish();
        } else if (heldFor < 1500) {
          startSchool();
        } else {
          startWhale();
        }
      }
    }
  }
  lastRawState = rawState;

  display.clearDisplay();

  updateShake(whaleActive ? (now - wStart) : 0);

  // Bubbles race upward while the whale is approaching
  bubBoost = (whaleActive && (now - wStart) < T_APPROACH) ? 2.5f : 1.0f;

  drawSurface(now);
  drawFloor();
  drawWeeds(now);
  drawBubbles();

  // School: one fish every 200ms, same direction, loosely clustered
  if (schoolCount > 0 && now > schoolNextTime) {
    launchFish(schoolDir, schoolY + random(-6, 7), 0, 1.0f + random(0, 30) / 100.0f);
    schoolCount--;
    schoolNextTime = now + 200;
  }
  drawFish();

  if (whaleActive) updateAndDrawWhale(now);

  display.display();
  delay(30);
}
