#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

Adafruit_SH1107 display(64, 128, &Wire, -1);

#define NUM_STARS 25
#define BUTTON_PIN 15
#define MAX_METEORS 6

// ---------------- Supernova config ----------------
#define NUM_RAYS 8
#define NUM_INFALL 16
#define NUM_DEBRIS 36
#define NUM_GAS 48

#define CX 32
#define CY 64

// Timeline in ms since trigger
const unsigned long T_FLASH_START = 900;   // collapse ends, screen whites out
const unsigned long T_BLAST_START = 990;   // explosion begins
const unsigned long T_END         = 4800;  // pulsar remnant fades, effect over
const float BLAST_LEN = 4800.0f - 990.0f;

// ---------------- Stars / meteors ----------------
int starX[NUM_STARS];
int starY[NUM_STARS];
int starBrightness[NUM_STARS];
int starSpeed[NUM_STARS];

bool meteorActive[MAX_METEORS];
float meteorX[MAX_METEORS], meteorY[MAX_METEORS];
float meteorDX[MAX_METEORS], meteorDY[MAX_METEORS];

int lastRawState = HIGH;
int stableState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long pressStartTime = 0;

int showerCount = 0;
unsigned long showerNextTime = 0;
float showerDX, showerDY;
int showerEdge;

// ---------------- Supernova state ----------------
bool snActive = false;
bool snBlastInit = false;
unsigned long snStart = 0;
unsigned long snLastFrame = 0;

int ox = 0, oy = 0;      // screen-shake offset applied to everything
float shockR = -100;     // current shockwave radius (stars glint when it passes)

float infallAngle[NUM_INFALL], infallR0[NUM_INFALL], infallDelay[NUM_INFALL];
float rayAngle[NUM_RAYS];
float gasAngle[NUM_GAS], gasFrac[NUM_GAS];
float dbX[NUM_DEBRIS], dbY[NUM_DEBRIS], dbVX[NUM_DEBRIS], dbVY[NUM_DEBRIS];
int dbLife[NUM_DEBRIS];

// ---------------- Drawing helpers ----------------
float easeOut(float t) {
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  float u = 1.0f - t;
  return 1.0f - u * u * u;
}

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

void fxLine(float x0, float y0, float x1, float y1) {
  display.drawLine((int)x0 + ox, (int)y0 + oy, (int)x1 + ox, (int)y1 + oy, SH110X_WHITE);
}

void drawRing(float r, int level) {
  if (r < 1 || r > 78 || level <= 0) return;
  int steps = (int)(6.3f * r) + 8;
  for (int i = 0; i < steps; i++) {
    float a = (6.2832f * i) / steps;
    fxPixelD(CX + (int)lroundf(cosf(a) * r), CY + (int)lroundf(sinf(a) * r), level);
  }
}

// Shockwave dims (via dithering) as it spreads out
int ringLevelR(float R) {
  if (R < 24) return 4;
  if (R < 38) return 3;
  if (R < 52) return 2;
  if (R < 66) return 1;
  return 0;
}

// Bright leading edge with a fading gradient trailing behind it
void drawShock(float R) {
  if (R < 1 || R > 78) return;
  int lv = ringLevelR(R);
  drawRing(R, lv);
  drawRing(R - 1.5f, lv - 1);
  drawRing(R - 3.0f, lv - 2);
}

// ---------------- Meteors ----------------
int findFreeMeteorSlot() {
  for (int i = 0; i < MAX_METEORS; i++) {
    if (!meteorActive[i]) return i;
  }
  return -1;
}

void launchSingleMeteor() {
  int edge = random(0, 4);
  float angle;
  float sx, sy;

  if (edge == 0) { sx = random(0, 64); sy = 0; angle = random(210, 330); }
  else if (edge == 1) { sx = random(0, 64); sy = 127; angle = random(30, 150); }
  else if (edge == 2) { sx = 0; sy = random(0, 128); angle = random(-60, 60); }
  else { sx = 63; sy = random(0, 128); angle = random(120, 240); }

  int slot = findFreeMeteorSlot();
  if (slot == -1) return;

  float rad = radians(angle);
  meteorX[slot] = sx;
  meteorY[slot] = sy;
  meteorDX[slot] = cos(rad) * 3;
  meteorDY[slot] = -sin(rad) * 3;
  meteorActive[slot] = true;
}

void startShowerDirection() {
  showerEdge = random(0, 4);
  float angle;
  if (showerEdge == 0) angle = random(210, 330);
  else if (showerEdge == 1) angle = random(30, 150);
  else if (showerEdge == 2) angle = random(-60, 60);
  else angle = random(120, 240);

  float rad = radians(angle);
  showerDX = cos(rad) * 3;
  showerDY = -sin(rad) * 3;
}

void launchShowerMeteor() {
  float sx, sy;
  if (showerEdge == 0) { sx = random(0, 64); sy = random(-15, 0); }
  else if (showerEdge == 1) { sx = random(0, 64); sy = random(128, 143); }
  else if (showerEdge == 2) { sx = random(-15, 0); sy = random(0, 128); }
  else { sx = random(64, 79); sy = random(0, 128); }

  int slot = findFreeMeteorSlot();
  if (slot == -1) return;

  meteorX[slot] = sx;
  meteorY[slot] = sy;
  meteorDX[slot] = showerDX;
  meteorDY[slot] = showerDY;
  meteorActive[slot] = true;
}

// ---------------- Supernova ----------------
void startSupernova() {
  snActive = true;
  snBlastInit = false;
  snStart = millis();
  snLastFrame = snStart;
  shockR = -100;

  for (int i = 0; i < NUM_INFALL; i++) {
    infallAngle[i] = random(0, 628) / 100.0f;
    infallR0[i] = random(70, 100);
    infallDelay[i] = random(0, 400);
  }
  for (int i = 0; i < NUM_RAYS; i++) rayAngle[i] = random(0, 360);
}

void initBlast() {
  for (int i = 0; i < NUM_DEBRIS; i++) {
    float a = random(0, 628) / 100.0f;
    float sp = random(25, 110);
    dbX[i] = CX + cosf(a) * random(0, 4);
    dbY[i] = CY + sinf(a) * random(0, 4);
    dbVX[i] = cosf(a) * sp;
    dbVY[i] = sinf(a) * sp;
    dbLife[i] = random(1200, 3600);
  }
  for (int i = 0; i < NUM_GAS; i++) {
    gasAngle[i] = random(0, 628) / 100.0f;
    gasFrac[i] = random(35, 100) / 100.0f;
  }
}

void updateShake(unsigned long el) {
  int a = 0;
  if (snActive) {
    if (el < T_FLASH_START) {
      float p = (float)el / (float)T_FLASH_START;
      if (p > 0.5f) a = (int)((p - 0.5f) * 5.0f);              // builds 0..2 before the blast
    } else if (el >= T_BLAST_START && el < T_BLAST_START + 700) {
      a = 3 - (int)(((el - T_BLAST_START) * 3) / 700);         // hard kick, decays 3..1
    }
  }
  ox = a ? random(-a, a + 1) : 0;
  oy = a ? random(-a, a + 1) : 0;
}

// Stage 1: the star collapses. Matter streaks inward, the core pulses faster and faster, then swells.
void drawCollapse(unsigned long el) {
  float t = (float)el;
  float p = t / (float)T_FLASH_START;

  for (int i = 0; i < NUM_INFALL; i++) {
    float span = (float)T_FLASH_START - infallDelay[i];
    float q = (t - infallDelay[i]) / span;
    if (q <= 0 || q >= 1) continue;
    float r = infallR0[i] * (1.0f - q * q);     // accelerates toward the core
    if (r < 3) continue;
    float len = 2.0f + 12.0f * q;               // streaks stretch with speed
    float c = cosf(infallAngle[i]), s = sinf(infallAngle[i]);
    fxLine(CX + c * r, CY + s * r, CX + c * (r + len), CY + s * (r + len));
  }

  float pulse = sinf(t * t * 0.00004f);         // accelerating heartbeat
  int coreR = 3 + (int)(1.5f * (pulse + 1.0f));
  if (p > 0.83f) {
    coreR += (int)((p - 0.83f) / 0.17f * 10.0f); // critical swell right before the flash
  } else {
    drawRing(14.0f * (1.0f - p) + coreR + 3, 2); // pressure halo contracting around the core
  }
  display.fillCircle(CX + ox, CY + oy, coreR, SH110X_WHITE);
}

// Stage 2+3: explosion, shockwaves, debris, remnant pulsar.
void drawBlast(unsigned long tb, float dt) {
  float t = (float)tb;
  unsigned long now = millis();

  float R1 = 90.0f * easeOut(t / 2800.0f);
  float R2 = (t > 250.0f) ? 70.0f * easeOut((t - 250.0f) / 3000.0f) : -1.0f;
  shockR = (R1 < 80.0f) ? R1 : -100.0f;

  // Nebula: stippled gas that keeps expanding and slowly swirls behind the shockwave
  float nebR = 62.0f * easeOut(t / 3600.0f);
  int gl = t < 1200 ? 4 : t < 2000 ? 3 : t < 2800 ? 2 : t < 3500 ? 1 : 0;
  if (gl > 0) {
    for (int i = 0; i < NUM_GAS; i++) {
      if (random(100) < 15) continue;           // shimmer
      float a = gasAngle[i] + t * 0.0003f * (1.2f - gasFrac[i]);
      float r = nebR * gasFrac[i];
      fxPixelD(CX + (int)(cosf(a) * r), CY + (int)(sinf(a) * r), gl);
    }
  }

  // Twin shockwaves
  drawShock(R1);
  if (R2 > 0) drawShock(R2);

  // Tapered rays that detach from the core and fly outward
  if (t < 700) {
    float p = t / 700.0f;
    float len = 80.0f * easeOut(p);
    float inner = len * p * 0.7f;
    for (int i = 0; i < NUM_RAYS; i++) {
      float a = rayAngle[i] * 0.01745f + t * 0.0004f;
      float c = cosf(a), s = sinf(a);
      fxLine(CX + c * inner, CY + s * inner, CX + c * len, CY + s * len);
      if (p < 0.35f) fxLine(CX + c * inner + 1, CY + s * inner, CX + c * len + 1, CY + s * len);
    }
  }

  // Diffraction-spike cross flare, tall axis longer because the screen is portrait
  if (t < 1100) {
    float f = 1.0f - t / 1100.0f;
    float len = 4.0f + 90.0f * f * f;
    fxLine(CX - len, CY, CX + len, CY);
    fxLine(CX, CY - len * 1.4f, CX, CY + len * 1.4f);
    if (f > 0.5f) {
      fxLine(CX - len, CY + 1, CX + len, CY + 1);
      fxLine(CX + 1, CY - len * 1.4f, CX + 1, CY + len * 1.4f);
    }
  }

  // Debris with drag, motion trails and burn-out flicker
  float drag = 1.0f - 1.1f * dt;
  for (int i = 0; i < NUM_DEBRIS; i++) {
    if (dbLife[i] <= 0) continue;
    dbX[i] += dbVX[i] * dt;
    dbY[i] += dbVY[i] * dt;
    dbVX[i] *= drag;
    dbVY[i] *= drag;
    dbLife[i] -= (int)(dt * 1000.0f);

    int x = (int)dbX[i], y = (int)dbY[i];
    if (x < -8 || x > 72 || y < -8 || y > 136) { dbLife[i] = 0; continue; }
    if (dbLife[i] < 700 && (((now / 70) + i) & 1)) continue;

    float spd = fabsf(dbVX[i]) + fabsf(dbVY[i]);
    if (i % 6 == 0 && dbLife[i] > 1000) {
      display.fillRect(x - 1 + ox, y - 1 + oy, 2, 2, SH110X_WHITE);   // a few chunky fragments
    } else if (spd > 40) {
      fxLine(dbX[i], dbY[i], dbX[i] - dbVX[i] * 0.05f, dbY[i] - dbVY[i] * 0.05f);
    } else {
      fxPixel(x, y);
    }
  }

  // Fireball that collapses into the remnant core
  float remain = BLAST_LEN - t;
  if (t < 800) {
    float e = t / 800.0f;
    int r = 3 + (int)(37.0f * (1.0f - e) * (1.0f - e));
    display.fillCircle(CX + ox, CY + oy, r, SH110X_WHITE);
  } else {
    display.fillCircle(CX + ox, CY + oy, remain > 150 ? 2 : 1, SH110X_WHITE);
  }

  // Remnant neutron star: rotating pulsar beams
  if (t > 1000) {
    float fade = remain > 800 ? 1.0f : (remain > 0 ? remain / 800.0f : 0.0f);
    float len = 18.0f * easeOut((t - 1000.0f) / 600.0f) * fade;
    float a = t * 0.012f;
    float c = cosf(a), s = sinf(a);
    fxLine(CX - c * len, CY - s * len, CX + c * len, CY + s * len);
  }
}

void drawSupernova(unsigned long now) {
  unsigned long el = now - snStart;
  float dt = (now - snLastFrame) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  snLastFrame = now;

  if (el >= T_END) {
    snActive = false;
    shockR = -100;
    return;
  }

  if (el < T_FLASH_START) {
    drawCollapse(el);
  } else if (el < T_BLAST_START) {
    display.fillScreen(SH110X_WHITE);
  } else {
    if (!snBlastInit) { initBlast(); snBlastInit = true; }
    drawBlast(el - T_BLAST_START, dt);
  }
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(115200);
  display.begin(0x3C, true);
  display.setRotation(0);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  randomSeed(analogRead(35));

  for (int i = 0; i < NUM_STARS; i++) {
    starX[i] = random(0, 64);
    starY[i] = random(0, 128);
    starBrightness[i] = random(0, 255);
    starSpeed[i] = random(3, 15);
  }
  for (int i = 0; i < MAX_METEORS; i++) meteorActive[i] = false;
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
          launchSingleMeteor();
        } else if (heldFor < 1500) {
          startShowerDirection();
          showerCount = 5;
          showerNextTime = now;
        } else {
          startSupernova();
        }
      }
    }
  }
  lastRawState = rawState;

  display.clearDisplay();

  updateShake(snActive ? (now - snStart) : 0);

  for (int i = 0; i < NUM_STARS; i++) {
    starBrightness[i] += starSpeed[i];
    if (starBrightness[i] > 255 || starBrightness[i] < 0) {
      starSpeed[i] = -starSpeed[i];
    }
    if (starBrightness[i] > 80) {
      display.drawPixel(starX[i] + ox, starY[i] + oy, SH110X_WHITE);
    }
    // Stars glint as the shockwave sweeps over them
    if (shockR > 0) {
      float dx = starX[i] - CX, dy = starY[i] - CY;
      float d = sqrtf(dx * dx + dy * dy);
      if (fabsf(d - shockR) < 4.0f) {
        display.drawPixel(starX[i] + ox, starY[i] + oy, SH110X_WHITE);
        display.drawPixel(starX[i] + 1 + ox, starY[i] + oy, SH110X_WHITE);
        display.drawPixel(starX[i] - 1 + ox, starY[i] + oy, SH110X_WHITE);
        display.drawPixel(starX[i] + ox, starY[i] + 1 + oy, SH110X_WHITE);
        display.drawPixel(starX[i] + ox, starY[i] - 1 + oy, SH110X_WHITE);
      }
    }
  }

  if (showerCount > 0 && now > showerNextTime) {
    launchShowerMeteor();
    showerCount--;
    showerNextTime = now + 150;
  }

  for (int m = 0; m < MAX_METEORS; m++) {
    if (meteorActive[m]) {
      for (int t = 0; t < 12; t++) {
        float tx = meteorX[m] - meteorDX[m] * t;
        float ty = meteorY[m] - meteorDY[m] * t;
        if (t < 4 || t % 2 == 0) {
          display.drawPixel(tx + ox, ty + oy, SH110X_WHITE);
        }
      }
      display.fillCircle(meteorX[m] + ox, meteorY[m] + oy, 1, SH110X_WHITE);

      meteorX[m] += meteorDX[m];
      meteorY[m] += meteorDY[m];

      if (meteorX[m] < -15 || meteorX[m] > 79 || meteorY[m] < -15 || meteorY[m] > 143) {
        meteorActive[m] = false;
      }
    }
  }

  if (snActive) drawSupernova(now);

  display.display();
  delay(30);
}
