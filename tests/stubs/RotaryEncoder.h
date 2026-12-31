#pragma once
#include "Arduino.h"
struct RotaryEncoder {
  enum class LatchMode { TWO03 };
  RotaryEncoder(int, int, LatchMode) {}
  void tick() {}
  long getPosition() { return sim::knobPosition; }
};
