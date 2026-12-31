// Records what the firmware does with the carrier.
#pragma once
#include "Arduino.h"
#include "SPI.h"
#include <vector>

namespace sim {
struct Pulse {
  bool on;
  uint32_t us;
};
extern std::vector<std::vector<Pulse>> transmissions;
extern bool radioFails;
} // namespace sim

class CC1101 {
public:
  CC1101(SPIClass &, int, int, int, int, int) {}
  bool begin(uint8_t, int32_t = 0) { return true; }
  uint8_t version() const { return 0x14; }
  bool startTx() {
    if (sim::radioFails)
      return false;
    sim::transmissions.emplace_back();
    return true;
  }
  void carrier(bool on) {
    endPulse();
    sim::transmissions.back().push_back({on, 0});
  }
  void stopTx() { endPulse(); }

private:
  void endPulse() {
    uint32_t now = sim::timeUs;
    if (!sim::transmissions.back().empty())
      sim::transmissions.back().back().us = now - since_;
    since_ = now;
  }
  uint32_t since_ = 0;
};
