// Battery reading and deep sleep for the T-Embed CC1101.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <soc/usb_serial_jtag_struct.h>

struct Battery {
  int percent = -1; // -1: unknown
  bool charging = false;
  bool operator!=(const Battery &o) const { return percent != o.percent || charging != o.charging; }
};

namespace power {

// I2C addresses
constexpr uint8_t GAUGE = 0x55;   // BQ27220
constexpr uint8_t CHARGER = 0x6B; // BQ25896

// BQ27220 registers, 2 bytes each
constexpr uint8_t GAUGE_VOLTAGE = 0x08;         // mV
constexpr uint8_t GAUGE_CURRENT = 0x0C;         // mA, signed, positive: charging
constexpr uint8_t GAUGE_REMAINING = 0x10;       // mAh
constexpr uint8_t GAUGE_FULL_CAPACITY = 0x12;   // mAh
constexpr uint8_t GAUGE_PERCENT = 0x2C;         // state of charge
constexpr uint8_t GAUGE_DESIGN_CAPACITY = 0x3C; // mAh

// BQ25896 register, 1 byte. Bits 4 and 3 are the charging state.
constexpr uint8_t CHARGER_STATUS = 0x0B;

inline void begin(int sda, int scl) {
  Wire.begin(sda, scl, 100000);
  Wire.setTimeOut(20);
}

// value of len bytes (little endian), or -1
inline int readRegister(uint8_t device, uint8_t reg, int len) {
  Wire.beginTransmission(device);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(device, (uint8_t)len) != len)
    return -1;
  int v = Wire.read();
  if (len == 2)
    v |= Wire.read() << 8;
  return v;
}

inline Battery readBattery() {
  Battery b;
  int percent = readRegister(GAUGE, GAUGE_PERCENT, 2);
  if (percent >= 0 && percent <= 100)
    b.percent = percent;
  int status = readRegister(CHARGER, CHARGER_STATUS, 1);
  int charge = (status >> 3) & 3; // 1 = pre-charge, 2 = fast charge
  b.charging = status >= 0 && (charge == 1 || charge == 2);
  return b;
}

inline void printDetails() {
  Serial.printf("battery %d%% %d mV %d mA, %d of %d mAh (design %d), charger status 0x%02x, wake cause %d\n",
                readRegister(GAUGE, GAUGE_PERCENT, 2), readRegister(GAUGE, GAUGE_VOLTAGE, 2),
                (int16_t)readRegister(GAUGE, GAUGE_CURRENT, 2), readRegister(GAUGE, GAUGE_REMAINING, 2),
                readRegister(GAUGE, GAUGE_FULL_CAPACITY, 2), readRegister(GAUGE, GAUGE_DESIGN_CAPACITY, 2),
                readRegister(CHARGER, CHARGER_STATUS, 1), (int)esp_sleep_get_wakeup_cause());
}

// A connected computer sends a USB frame number every millisecond.
inline bool usbHostActive() {
  uint32_t before = USB_SERIAL_JTAG.fram_num.sof_frame_index;
  delay(4);
  return USB_SERIAL_JTAG.fram_num.sof_frame_index != before;
}

// Call first thing after start: takes the pins back from sleep mode.
inline void releasePins(std::initializer_list<int> pins) {
  for (int p : pins) {
    rtc_gpio_hold_dis((gpio_num_t)p);
    rtc_gpio_deinit((gpio_num_t)p);
  }
}

// Off until the button is pushed or the knob is turned. Waking is a restart.
// lowPins are kept low; all pins must be GPIO 0 to 21.
inline void deepSleep(int keyPin, int knobPin, std::initializer_list<int> lowPins, uint32_t wakeAfterMs) {
  for (int p : lowPins) {
    digitalWrite(p, LOW);
    rtc_gpio_hold_en((gpio_num_t)p);
  }
  for (int p : {keyPin, knobPin}) {
    rtc_gpio_pullup_en((gpio_num_t)p);
    rtc_gpio_pulldown_dis((gpio_num_t)p);
  }
  // the knob contact rests open or closed, so wake on the opposite level
  esp_sleep_enable_ext0_wakeup((gpio_num_t)knobPin, !digitalRead(knobPin));
  esp_sleep_enable_ext1_wakeup(1ULL << keyPin, ESP_EXT1_WAKEUP_ANY_LOW);
  if (wakeAfterMs)
    esp_sleep_enable_timer_wakeup(wakeAfterMs * 1000ULL);
  esp_deep_sleep_start();
}

} // namespace power
