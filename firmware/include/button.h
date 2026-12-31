// Debounced button with click and hold. No hardware dependencies.
#pragma once
#include <stdint.h>

class Button {
public:
  explicit Button(uint32_t holdMs = 800) : holdMs_(holdMs) {}

  enum Event { NONE, PRESS, CLICK, HOLD }; // CLICK: released before the hold time

  // Call often. down: raw pin state, now: milliseconds.
  Event update(bool down, uint32_t now) {
    if (down != raw_) {
      raw_ = down;
      changed_ = now;
    }
    if (raw_ != stable_ && now - changed_ > DEBOUNCE_MS) {
      stable_ = raw_;
      if (stable_) {
        pressedAt_ = now;
        used_ = false;
        return PRESS;
      }
      if (!used_) {
        used_ = true;
        return CLICK;
      }
    }
    if (stable_ && raw_ && !used_ && now - pressedAt_ >= holdMs_) {
      used_ = true;
      return HOLD;
    }
    return NONE;
  }

  bool isDown() const { return raw_ || stable_; }

private:
  static constexpr uint32_t DEBOUNCE_MS = 25;
  uint32_t holdMs_;
  // starts as "held and used", so a button held during boot does nothing
  bool raw_ = true, stable_ = true, used_ = true;
  uint32_t changed_ = 0, pressedAt_ = 0;
};
