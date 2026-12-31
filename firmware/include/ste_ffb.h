// Stiebel Eltron FFB frame and pulse generation, see docs/protocol.md.
// No hardware dependencies.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ste_ffb {

constexpr uint32_t WAKE_US = 10820; // carrier on
constexpr uint32_t GAP_US = 8792;   // carrier off, after wake and each frame
constexpr uint32_t HALF_BIT_US = 980;
constexpr int REPEATS = 3;
constexpr size_t FRAME_LEN = 6;

// CRC-8, polynomial 0x49, initial value 0
inline uint8_t crc8(const uint8_t *data, size_t len) {
  uint8_t crc = 0;
  while (len--) {
    crc ^= *data++;
    for (int i = 0; i < 8; ++i)
      crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x49) : (uint8_t)(crc << 1);
  }
  return crc;
}

// tenths: setpoint in 0.1 C, e.g. 385 for 38.5 C. id: code of the remote.
inline void buildFrame(uint16_t tenths, const uint8_t id[3], uint8_t out[FRAME_LEN]) {
  out[0] = tenths >> 8;
  out[1] = tenths & 0xff;
  out[2] = id[0];
  out[3] = id[1];
  out[4] = id[2];
  out[5] = crc8(out, 5);
}

// Calls emit(bool carrierOn, uint32_t microseconds) for a whole transmission.
template <typename Emit>
void transmit(const uint8_t frame[FRAME_LEN], Emit emit) {
  // Manchester: 1 is off-on, 0 is on-off
  // (not named "bit": Arduino.h defines a macro bit() that would replace the calls)
  auto emitBit = [&](bool one) {
    emit(!one, HALF_BIT_US);
    emit(one, HALF_BIT_US);
  };
  emit(true, WAKE_US);
  emit(false, GAP_US);
  for (int r = 0; r < REPEATS; ++r) {
    emitBit(false); // start bit
    for (size_t i = 0; i < FRAME_LEN; ++i)
      for (int b = 0; b < 8; ++b) // LSB first
        emitBit((frame[i] >> b) & 1);
    emit(false, GAP_US);
  }
}

} // namespace ste_ffb
