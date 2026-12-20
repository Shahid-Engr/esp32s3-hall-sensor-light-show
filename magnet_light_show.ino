// Magnet Light Show - Waveshare ESP32-S3-Touch-LCD-2
// Magnet NEAR -> 4 LEDs play animated patterns (chase, bounce, twins, breathe)
// Magnet AWAY -> 4 LEDs solid on
// Speaker says a sentence on every change, screen shows a live status page
// with 4 circles that mirror the real LEDs.
//
// Needs Arduino "esp32 by Espressif Systems" core 3.x
// Library (Library Manager):
//   - "GFX Library for Arduino" (by moononournation)
// The voice is recorded clips in voice_clips.h - keep that file in the
// same folder as this sketch. No speech library needed.

#include <ESP_I2S.h>
#include <Arduino_GFX_Library.h>
#include "voice_clips.h"

// ---------- LCD (built into the board, ST7789 240x320) ----------
const int LCD_BL = 1;
Arduino_DataBus *bus = new Arduino_ESP32SPI(42 /*DC*/, 45 /*CS*/, 39 /*SCK*/, 38 /*MOSI*/, 40 /*MISO*/);
Arduino_GFX *gfx = new Arduino_ST7789(bus, -1 /*RST*/, 2 /*rotation*/, true /*IPS*/, 240, 320);

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// ---------- Pins ----------
const int LED_PINS[4] = {8, 9, 2, 4};   // LED1, LED2, LED3 (old BTN1 pin), LED4 (old BTN2 pin)
const int HALL     = 12;  // Hall module DO pin
const int AMP_SD   = 17;  // MAX98357A SD pin (HIGH = on, LOW = off)
const int I2S_BCLK = 14;
const int I2S_LRC  = 15;
const int I2S_DIN  = 16;

// ---------- Settings ----------
// Your module gives HIGH when the magnet is NEAR. If it works backwards, change to LOW.
const int HALL_NEAR_LEVEL = HIGH;

// The sensor must stay changed this long (ms) before the mode switches.
const unsigned long HALL_STABLE_MS = 500;
const unsigned long PATTERN_MS = 4000;     // each light pattern runs this long
const int VOICE_VOLUME = 60;               // 0-100 % (lower it if the sound crackles)

// What the speaker says (recorded in voice_clips.h):
//   START: "Hello. System ready."
//   NEAR : "Magnet detected. Let the light show begin."
//   AWAY : "Magnet removed. Lights steady."

const int RATE  = 16000;        // same rate as the voice clips
const int CHUNK = RATE / 100;   // 10 ms of sound per write

// ---------- Screen colours ----------
const uint16_t C_BLACK = 0x0000;
const uint16_t C_WHITE = 0xFFFF;
uint16_t C_SHOW_BG, C_SHOW_BAR, C_SHOW_ACC;   // magnet near theme
uint16_t C_GLOW_BG, C_GLOW_BAR, C_GLOW_ACC;   // magnet away theme
uint16_t bgNow;                               // current background

// Screen colour of each LED circle
const uint8_t LED_RGB[4][3] = {
  {255,  60,  60},   // red
  {255, 190,   0},   // amber
  { 60, 230,  90},   // green
  { 40, 190, 255},   // cyan
};

// ---------- Audio ----------
I2SClass i2s;
int16_t buf[CHUNK * 2];        // stereo: left + right
float phase = 0;

void writeTone(int freq, int volume) {
  float step = 2 * PI * freq / RATE;
  for (int i = 0; i < CHUNK; i++) {
    int16_t v = (int16_t)(volume * sinf(phase));
    buf[2 * i] = v;       // left
    buf[2 * i + 1] = v;   // right
    phase += step;
    if (phase > 2 * PI) phase -= 2 * PI;
  }
  i2s.write((uint8_t*)buf, sizeof(buf));
}

void writeSilence() {
  memset(buf, 0, sizeof(buf));
  i2s.write((uint8_t*)buf, sizeof(buf));
}

void ampOn()  { digitalWrite(AMP_SD, HIGH); delay(5); }
void ampOff() {
  for (int i = 0; i < 3; i++) writeSilence();
  delay(20);
  digitalWrite(AMP_SD, LOW);
}

// Plays one recorded clip from voice_clips.h
void playClip(const int16_t* clip, uint32_t len) {
  uint32_t pos = 0;
  while (pos < len) {
    int n = min((uint32_t)CHUNK, len - pos);
    for (int i = 0; i < n; i++) {
      int16_t v = (int16_t)((int32_t)clip[pos + i] * VOICE_VOLUME / 100);
      buf[2 * i] = v;       // left
      buf[2 * i + 1] = v;   // right
    }
    i2s.write((uint8_t*)buf, n * 2 * sizeof(int16_t));
    pos += n;
  }
}

void chime() {
  for (int t = 0; t < 120; t += 10) writeTone(880, 10000);
  for (int t = 0; t < 180; t += 10) writeTone(1320, 10000);
  for (int t = 0; t < 60; t += 10) writeSilence();
}

void speak(const int16_t* clip, uint32_t len) {
  ampOn();
  chime();
  playClip(clip, len);
  ampOff();
}

// ---------- Screen helpers ----------
void textCentered(const char* s, int y, int size, uint16_t fg, uint16_t bg) {
  int w = strlen(s) * 6 * size;
  gfx->fillRect(0, y, 240, 8 * size, bg);
  gfx->setTextSize(size);
  gfx->setTextColor(fg, bg);
  gfx->setCursor((240 - w) / 2, y);
  gfx->print(s);
}

const int CIRCLE_Y = 200;
const int CIRCLE_R = 22;
int shown[4] = {-1, -1, -1, -1};   // brightness last drawn on screen

void drawLedCircle(int i, uint8_t b) {
  int x = 30 + i * 60;
  int v = 35 + b * 220 / 255;      // never fully dark, so the circle stays visible
  uint16_t c = rgb(LED_RGB[i][0] * v / 255, LED_RGB[i][1] * v / 255, LED_RGB[i][2] * v / 255);
  gfx->fillCircle(x, CIRCLE_Y, CIRCLE_R, c);
  gfx->drawCircle(x, CIRCLE_Y, CIRCLE_R + 2, b > 128 ? C_WHITE : bgNow);
  shown[i] = b;
}

void drawLeds(const uint8_t b[4]) {
  for (int i = 0; i < 4; i++) {
    if (abs((int)b[i] - shown[i]) > 6) drawLedCircle(i, b[i]);
  }
}

void drawPage(bool away) {
  uint16_t bg  = away ? C_GLOW_BG  : C_SHOW_BG;
  uint16_t bar = away ? C_GLOW_BAR : C_SHOW_BAR;
  uint16_t acc = away ? C_GLOW_ACC : C_SHOW_ACC;
  bgNow = bg;

  gfx->fillScreen(bg);
  gfx->fillRect(0, 0, 240, 50, bar);
  textCentered("MAGNET LIGHTS", 17, 2, C_WHITE, bar);

  textCentered(away ? "STEADY GLOW" : "LIGHT SHOW", 78, 3, acc, bg);
  textCentered(away ? "Magnet away" : "Magnet near", 118, 2, C_WHITE, bg);

  gfx->drawFastHLine(30, 150, 180, acc);
  gfx->drawFastHLine(30, 250, 180, acc);

  for (int i = 0; i < 4; i++) shown[i] = -1;
  textCentered("ESP32-S3 + Hall sensor", 300, 1, acc, bg);
}

void showStatusLine(const char* s) {
  textCentered(s, 265, 2, C_WHITE, bgNow);
}

// ---------- LEDs ----------
void setLeds(const uint8_t b[4]) {
  for (int i = 0; i < 4; i++) analogWrite(LED_PINS[i], b[i]);
}

const char* PATTERN_NAMES[4] = {"~ Chase ~", "~ Bounce ~", "~ Twins ~", "~ Breathe ~"};
int lastPattern = -1;
unsigned long lastDraw = 0;

void runLightShow() {
  unsigned long now = millis();
  int pattern = (now / PATTERN_MS) % 4;
  if (pattern != lastPattern) {
    lastPattern = pattern;
    showStatusLine(PATTERN_NAMES[pattern]);
  }

  uint8_t b[4] = {0, 0, 0, 0};
  switch (pattern) {
    case 0: {                                   // one light runs along the row
      b[(now / 120) % 4] = 255;
      break;
    }
    case 1: {                                   // light bounces back and forth
      const int seq[6] = {0, 1, 2, 3, 2, 1};
      b[seq[(now / 110) % 6]] = 255;
      break;
    }
    case 2: {                                   // 1+3 and 2+4 take turns
      bool a = (now / 250) % 2;
      b[0] = b[2] = a ? 255 : 0;
      b[1] = b[3] = a ? 0 : 255;
      break;
    }
    case 3: {                                   // soft breathing wave
      for (int i = 0; i < 4; i++) {
        float v = (sinf(now * 0.004f - i * 0.9f) + 1.0f) / 2.0f;
        b[i] = (uint8_t)(v * v * 255);
      }
      break;
    }
  }

  setLeds(b);
  if (now - lastDraw >= 40) {     // screen refresh ~25 times a second
    drawLeds(b);
    lastDraw = now;
  }
}

// ---------- Hall sensor (filtered) ----------
bool magnetAway = false;        // filtered state
bool lastRaw = false;
unsigned long changeSince = 0;
int flips = 0;
unsigned long flipWindow = 0;

bool readHallRaw() { return digitalRead(HALL) != HALL_NEAR_LEVEL; }

// Returns true only when the filtered state really changes.
bool updateHall() {
  bool raw = readHallRaw();

  // Count fast flickering, warn at most once per second
  if (raw != lastRaw) { flips++; lastRaw = raw; }
  if (millis() - flipWindow >= 1000) {
    if (flips > 4) {
      Serial.printf("Hall signal unstable (%d changes/s) - turn the knob or move the magnet closer\n", flips);
    }
    flips = 0;
    flipWindow = millis();
  }

  // Accept a new state only if it stays the same for HALL_STABLE_MS
  if (raw == magnetAway) { changeSince = 0; return false; }
  if (changeSince == 0) changeSince = millis();
  if (millis() - changeSince >= HALL_STABLE_MS) {
    magnetAway = raw;
    changeSince = 0;
    return true;
  }
  return false;
}

// ---------- Modes ----------
void enterMode(bool away, bool announce) {
  drawPage(away);
  const uint8_t allOn[4] = {255, 255, 255, 255};
  const uint8_t allOff[4] = {0, 0, 0, 0};

  if (away) {
    Serial.println("Magnet away - LEDs solid");
    setLeds(allOn);
    drawLeds(allOn);
  } else {
    Serial.println("Magnet near - light show");
    setLeds(allOff);
    drawLeds(allOff);
  }

  if (announce) {
    showStatusLine("Speaking...");
    if (away) speak(CLIP_AWAY, CLIP_AWAY_LEN);
    else      speak(CLIP_NEAR, CLIP_NEAR_LEN);
  }
  showStatusLine(away ? "All lights on" : "");
  lastPattern = -1;   // light show redraws its pattern name
}

// ---------- Main ----------
void setup() {
  Serial.begin(115200);

  C_SHOW_BG  = rgb(18, 10, 40);   C_SHOW_BAR = rgb(90, 40, 170);  C_SHOW_ACC = rgb(0, 220, 255);
  C_GLOW_BG  = rgb(40, 22, 6);    C_GLOW_BAR = rgb(200, 110, 0);  C_GLOW_ACC = rgb(255, 200, 60);

  for (int i = 0; i < 4; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    analogWrite(LED_PINS[i], 0);
  }
  pinMode(HALL, INPUT_PULLUP);
  pinMode(AMP_SD, OUTPUT);
  digitalWrite(AMP_SD, LOW);

  i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DIN);
  if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("I2S start FAILED - check amplifier pins");
  }

  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
  if (!gfx->begin()) Serial.println("LCD start FAILED");

  // Splash screen
  gfx->fillScreen(C_BLACK);
  textCentered("MAGNET", 110, 4, C_SHOW_ACC, C_BLACK);
  textCentered("LIGHTS", 150, 4, C_GLOW_ACC, C_BLACK);
  textCentered("starting...", 220, 2, C_WHITE, C_BLACK);
  speak(CLIP_START, CLIP_START_LEN);

  // Start in whatever state the magnet is in right now
  magnetAway = readHallRaw();
  lastRaw = magnetAway;
  flipWindow = millis();
  enterMode(magnetAway, true);

  Serial.println("Magnet Light Show ready");
}

void loop() {
  if (updateHall()) enterMode(magnetAway, true);
  if (!magnetAway) runLightShow();
  delay(5);
}