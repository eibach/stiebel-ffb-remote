// Remote control for Stiebel Eltron water heaters with FFB radio receiver, for the
// LILYGO T-Embed CC1101. It only sends when the user pushes the knob (or
// types a test command over USB): never at start, never by itself.
//
// Everything is done with the knob:
//   turn           choose M1, M2 or Manual
//   push           preset: send it. Manual: adjust, then push again to send
//   hold           change the value: turn to adjust, push to accept, hold to cancel.
//                  A preset is only saved, push again to send it.
//                  Manual is sent right away.
// The values and the last preset used are kept when switched off.
// Sleeps when unused; turning or pushing wakes it, without sending.
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Preferences.h>
#include <RotaryEncoder.h>
#include <SPI.h>

#include "button.h"
#include "cc1101.h"
#include "local_config.h"
#include "panel.h"
#include "pins.h"
#include "power.h"
#include "sound.h"
#include "ste_ffb.h"

// ---- settings ----
// REMOTE_ID and MAX_TENTHS are in local_config.h, which is private to each device.
static const int MIN_TENTHS = 300; // lower end of the original remote
static const int HOT_TENTHS = 430; // shown in red above this: scald risk
static const int STEP_TENTHS = 5;
static const int DEFAULTS[3] = {350, 380, 350};   // M1, M2, Manual until changed
static const uint32_t ADJUST_TIMEOUT_MS = 20000; // then adjusting is cancelled
static const uint32_t SLEEP_AFTER_MS = 30000;    // without input; not while a computer is connected
static const int LOW_BATTERY = 15;               // percent, shown in red
static const int BEEP_VOLUME = 30;               // percent, 0 = silent
static const uint8_t PA_ON = 0x60; // 0x60 = 0 dBm, 0x84 = +5 dBm, 0xC0 = +10 dBm
static const int32_t FREQ_OFFSET_HZ = 10700; // measured on one T-Embed against an original remote
static const int KNOB_DIRECTION = -1;        // 1 or -1, whichever feels right
// ------------------

static_assert(REMOTE_ID[0] || REMOTE_ID[1] || REMOTE_ID[2], "set REMOTE_ID in local_config.h");
static_assert(MAX_TENTHS >= 380 && MAX_TENTHS <= 600 && MAX_TENTHS % STEP_TENTHS == 0,
              "MAX_TENTHS must be 380 to 600 in steps of 5");

// The display and the radio share this bus.
static Adafruit_ST7789 lcd(&SPI, PIN_LCD_CS, PIN_LCD_DC, -1);
static GFXcanvas16 canvas(320, 170);
static CC1101 radio(SPI, PIN_SCK, PIN_MISO, PIN_MOSI, PIN_RADIO_CS, PIN_RADIO_GDO0);
static RotaryEncoder knob(PIN_KNOB_A, PIN_KNOB_B, RotaryEncoder::LatchMode::TWO03);

enum { M1, M2, MANUAL, ENTRIES };
static const char *const NAMES[ENTRIES] = {"M1", "M2", "Manual"};
static const char *const STORE_KEYS[ENTRIES] = {"m1", "m2", "manual"};

static bool radioOk = false;
static long knobPos = 0;
static Preferences prefs;
static Button knobKey;
static int values[ENTRIES];
static int selected = M1;
static bool adjusting = false;
static int adjusted = 0; // value shown while adjusting
static uint32_t lastInput = 0;
static Battery battery;
static char statusText[24] = "";
static uint16_t statusColor = ST77XX_WHITE;

// interrupt handler for both contacts of the knob
static void onKnob() { knob.tick(); }

static long readKnob() {
  noInterrupts();
  long pos = knob.getPosition();
  interrupts();
  return pos;
}

static bool validSetpoint(int tenths) {
  return tenths >= MIN_TENTHS && tenths <= MAX_TENTHS && tenths % STEP_TENTHS == 0;
}

static void loadSettings() {
  prefs.begin("ste_ffb", false);
  for (int i = 0; i < ENTRIES; ++i) {
    values[i] = prefs.getInt(STORE_KEYS[i], DEFAULTS[i]);
    if (!validSetpoint(values[i]))
      values[i] = DEFAULTS[i];
  }
  selected = prefs.getInt("last", M1) == M2 ? M2 : M1;
}

// writes only changes, to spare the flash
static void save(const char *key, int value) {
  if (prefs.getInt(key, -1) != value && prefs.putInt(key, value) == 0)
    Serial.printf("storing %s failed\n", key);
}

// text centered around centerX, in the current font
static void centered(const char *text, int centerX, int baseline, uint16_t color) {
  int16_t x, y;
  uint16_t w, h;
  canvas.getTextBounds(text, 0, baseline, &x, &y, &w, &h);
  canvas.setTextColor(color);
  canvas.setCursor(centerX - w / 2 - x, baseline);
  canvas.print(text);
}

static void drawBattery() {
  if (battery.percent < 0)
    return;
  uint16_t color = battery.charging                  ? ST77XX_GREEN
                   : battery.percent <= LOW_BATTERY ? ST77XX_RED
                                                    : ST77XX_WHITE;
  char buf[16];
  snprintf(buf, sizeof(buf), "%d%%", battery.percent);
  canvas.setFont(&FreeSans9pt7b);
  centered(buf, 262, 17, color);
  canvas.drawRect(286, 4, 28, 14, color);
  canvas.fillRect(314, 8, 3, 6, color);
  canvas.fillRect(288, 6, 24 * battery.percent / 100, 10, color);
}

// Draws the whole screen in memory first, so nothing flickers.
static void redraw() {
  char buf[16];
  int shown = adjusting ? adjusted : values[selected];
  uint16_t accent = adjusting ? ST77XX_YELLOW : ST77XX_WHITE;

  canvas.fillScreen(ST77XX_BLACK);
  snprintf(buf, sizeof(buf), "%d.%d C", shown / 10, shown % 10);
  canvas.setFont(&FreeSansBold24pt7b);
  centered(buf, 160, 58, shown > HOT_TENTHS ? ST77XX_RED : accent);
  if (adjusting) { // arrows: the knob changes the value now
    canvas.fillTriangle(40, 42, 58, 28, 58, 56, accent);
    canvas.fillTriangle(280, 42, 262, 28, 262, 56, accent);
  }
  canvas.setFont(&FreeSans12pt7b);
  centered(statusText, 160, 99, statusColor);

  for (int i = 0; i < ENTRIES; ++i) {
    int left = i * 107 + 2;
    bool active = i == selected;
    if (active)
      canvas.fillRoundRect(left, 116, 102, 52, 6, accent);
    else
      canvas.drawRoundRect(left, 116, 102, 52, 6, ST77XX_WHITE);
    uint16_t ink = active ? ST77XX_BLACK : ST77XX_WHITE;
    snprintf(buf, sizeof(buf), "%d.%d", values[i] / 10, values[i] % 10);
    centered(NAMES[i], left + 51, 137, ink);
    centered(buf, left + 51, 160, ink);
  }
  drawBattery();
  lcd.drawRGBBitmap(0, 0, canvas.getBuffer(), canvas.width(), canvas.height());
}

static void draw(const char *status, uint16_t color) {
  snprintf(statusText, sizeof(statusText), "%s", status);
  statusColor = color;
  redraw();
}

// shows what a push does now
static void drawHint() {
  if (adjusting)
    draw(selected == MANUAL ? "push: send" : "push: save", ST77XX_YELLOW);
  else
    draw(selected == MANUAL ? "push: adjust" : "push: send", ST77XX_WHITE);
}

// Transmits a setpoint. The heater doesn't answer, so true only means "sent".
static bool send(int tenths) {
  if (!validSetpoint(tenths))
    return false;
  uint8_t frame[ste_ffb::FRAME_LEN];
  ste_ffb::buildFrame(tenths, REMOTE_ID, frame);
  if (!radio.startTx())
    return false;
  // absolute deadlines, so delays don't add up
  uint32_t deadline = micros();
  ste_ffb::transmit(frame, [&](bool on, uint32_t us) {
    radio.carrier(on);
    deadline += us;
    while ((int32_t)(micros() - deadline) < 0) {
    }
  });
  radio.stopTx();
  // the frame is not printed: it contains the private remote ID
  Serial.printf("sent %d.%d C\n", tenths / 10, tenths % 10);
  return true;
}

// one high beep: sent, two low ones: failed
static void beep(bool ok) {
  if (!sound::beep(PIN_I2S_BCLK, PIN_I2S_LRCLK, PIN_I2S_DATA, ok ? 2000 : 400, ok ? 80 : 150,
                   ok ? 1 : 2, BEEP_VOLUME))
    Serial.println("beep failed");
}

// Sends the selected value and remembers it.
static void sendSelected() {
  draw("sending...", ST77XX_CYAN);
  bool ok = send(values[selected]);
  save(STORE_KEYS[selected], values[selected]);
  if (selected != MANUAL)
    save("last", selected);
  draw(ok ? "sent" : "send failed", ok ? ST77XX_GREEN : ST77XX_RED);
  beep(ok);
}

static void startAdjusting() {
  adjusting = true;
  adjusted = values[selected];
  drawHint();
}

static void cancelAdjusting() {
  adjusting = false;
  drawHint();
}

static void onPush() {
  if (adjusting) {
    values[selected] = adjusted;
    adjusting = false;
    if (selected == MANUAL) {
      sendSelected();
    } else {
      save(STORE_KEYS[selected], adjusted);
      draw("saved, push: send", ST77XX_GREEN);
    }
  } else if (selected == MANUAL) {
    startAdjusting();
  } else {
    sendSelected();
  }
}

static void onHold() {
  if (adjusting)
    cancelAdjusting();
  else
    startAdjusting();
}

static void onTurn(int steps) {
  if (adjusting) {
    int next = constrain(adjusted + steps * STEP_TENTHS, MIN_TENTHS, MAX_TENTHS);
    if (next == adjusted)
      return;
    adjusted = next;
  } else {
    selected = ((selected + steps) % ENTRIES + ENTRIES) % ENTRIES; // wraps around
  }
  drawHint();
}

// level is set before and after, so the pin never shows the wrong one
static void output(int pin, int level) {
  digitalWrite(pin, level);
  pinMode(pin, OUTPUT);
  digitalWrite(pin, level);
}

static void goToSleep(uint32_t wakeAfterMs = 0) {
  digitalWrite(PIN_LCD_BL, LOW);
  lcd.enableDisplay(false);
  lcd.enableSleep(true);
  // also cuts the power of the radio
  power::deepSleep(PIN_KNOB_KEY, PIN_KNOB_A, {PIN_PWR_EN, PIN_LCD_BL}, wakeAfterMs);
}

void setup() {
  setCpuFrequencyMhz(80); // plenty, and saves battery
  power::releasePins({PIN_KNOB_KEY, PIN_KNOB_A, PIN_PWR_EN, PIN_LCD_BL});
  output(PIN_PWR_EN, HIGH);
  // keep everything else on the shared bus quiet
  output(PIN_RADIO_CS, HIGH);
  output(PIN_LCD_CS, HIGH);
  output(PIN_SD_CS, HIGH);
  output(PIN_NRF_CS, HIGH);
  output(PIN_NRF_CE, LOW);
  // antenna path: both high = 434 MHz
  output(PIN_BAND_SW1, HIGH);
  output(PIN_BAND_SW0, HIGH);

  Serial.begin(115200);
  Serial.setTxTimeoutMs(0); // don't stall when no USB host is listening
  delay(100);               // let the radio supply settle

  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);
  lcd.init(170, 320);
  lcd.setSPISpeed(40000000);
  applyPanelSettings(lcd);
  lcd.setRotation(1);
  lcd.fillScreen(ST77XX_BLACK);

  pinMode(PIN_KNOB_KEY, INPUT_PULLUP);
  pinMode(PIN_KNOB_A, INPUT_PULLUP);
  pinMode(PIN_KNOB_B, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_KNOB_A), onKnob, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_KNOB_B), onKnob, CHANGE);
  knobPos = readKnob();

  power::begin(PIN_SDA, PIN_SCL);
  battery = power::readBattery();
  loadSettings();
  radioOk = radio.begin(PA_ON, FREQ_OFFSET_HZ);
  if (radioOk)
    drawHint();
  else
    draw("CC1101 not found", ST77XX_RED);
  output(PIN_LCD_BL, HIGH); // only now, so no old picture flashes up
  lastInput = millis();
}

// Test commands over USB serial, each followed by a newline:
//   s350   send 35.0 C
//   b      battery details
//   beep   play both beeps
//   sleep  sleep now, wakes by itself after 10 s
static void pollSerial() {
  static char line[8];
  static size_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') {
      if (len < sizeof(line) - 1)
        line[len++] = c;
      continue;
    }
    line[len] = 0;
    len = 0;
    if (!strcmp(line, "b")) {
      power::printDetails();
      continue;
    }
    if (!strcmp(line, "beep")) {
      beep(true);
      delay(500);
      beep(false);
      Serial.println("beeps played");
      continue;
    }
    if (!strcmp(line, "sleep"))
      goToSleep(10000);
    int tenths = line[0] == 's' ? atoi(line + 1) : 0;
    if (validSetpoint(tenths))
      send(tenths);
    else
      Serial.printf("use s%d to s%d in steps of %d\n", MIN_TENTHS, MAX_TENTHS, STEP_TENTHS);
  }
}

static void updateBattery() {
  static uint32_t lastRead = 0;
  if (millis() - lastRead < 5000)
    return;
  lastRead = millis();
  Battery now = power::readBattery();
  if (now != battery) {
    battery = now;
    redraw();
  }
}

static void sleepWhenIdle() {
  static uint32_t lastCheck = 0;
  if (millis() - lastInput < SLEEP_AFTER_MS || digitalRead(PIN_KNOB_KEY) == LOW || millis() - lastCheck < 1000)
    return;
  lastCheck = millis();
  if (!power::usbHostActive())
    goToSleep();
}

void loop() {
  if (!radioOk) {
    // repeated, because USB serial misses early output
    Serial.printf("CC1101 not found, version 0x%02x\n", radio.version());
    delay(2000);
    sleepWhenIdle();
    return;
  }
  pollSerial();

  Button::Event event = knobKey.update(digitalRead(PIN_KNOB_KEY) == LOW, millis());
  long pos = readKnob();
  int steps = (int)(pos - knobPos) * KNOB_DIRECTION;
  knobPos = pos;
  if (knobKey.isDown())
    steps = 0; // ignore slight turns while pushing

  if (event != Button::NONE || steps != 0)
    lastInput = millis();
  if (event == Button::CLICK)
    onPush();
  else if (event == Button::HOLD)
    onHold();
  else if (steps != 0)
    onTurn(steps);
  else if (adjusting && millis() - lastInput > ADJUST_TIMEOUT_MS)
    cancelAdjusting();
  updateBattery();
  sleepWhenIdle();
  delay(2);
}
