#pragma once
#include "Arduino.h"
#include <initializer_list>
struct Battery {
  int percent = -1;
  bool charging = false;
  bool operator!=(const Battery &o) const { return percent != o.percent || charging != o.charging; }
};
namespace sim {
extern Battery battery;
extern bool usbHost;
struct Asleep {}; // thrown, because deep sleep never returns
} // namespace sim
namespace power {
inline void begin(int, int) {}
inline Battery readBattery() { return sim::battery; }
inline void printDetails() {}
inline bool usbHostActive() { return sim::usbHost; }
inline void releasePins(std::initializer_list<int>) {}
inline void deepSleep(int, int, std::initializer_list<int>, uint32_t) { throw sim::Asleep(); }
} // namespace power
