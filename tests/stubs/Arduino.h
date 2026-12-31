// The few Arduino functions the firmware uses, with simulated time and pins.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 3
#define constrain(x, low, high) std::min(std::max((x), (low)), (high))
#define digitalPinToInterrupt(pin) (pin)
// Exists in the real Arduino.h. It once replaced a function named bit() in the
// firmware, which then sent no data. The tests fail if that happens again.
#define bit(b) (1UL << (b))

namespace sim {
extern uint64_t timeUs;
extern int pins[64];
extern long knobPosition;
} // namespace sim

inline uint32_t millis() { return sim::timeUs / 1000; }
inline uint32_t micros() { return sim::timeUs += 1; } // time passes in busy loops
inline void delay(uint32_t ms) { sim::timeUs += ms * 1000ull; }
inline int digitalRead(int pin) { return sim::pins[pin]; }
inline void digitalWrite(int, int) {}
inline void pinMode(int, int) {}
inline void noInterrupts() {}
inline void interrupts() {}
inline void attachInterrupt(int, void (*)(), int) {}
inline void setCpuFrequencyMhz(int) {}

struct SerialStub {
  void begin(int) {}
  void setTxTimeoutMs(int) {}
  int available() { return 0; }
  int read() { return -1; }
  void println(const char *) {}
  template <class... Args> void printf(const char *, Args...) {}
};
extern SerialStub Serial;
