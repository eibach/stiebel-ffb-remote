#pragma once
namespace sim {
extern int highBeeps, lowBeeps;
}
namespace sound {
inline bool beep(int, int, int, int hz, int, int, int) {
  ++(hz > 1000 ? sim::highBeeps : sim::lowBeeps);
  return true;
}
} // namespace sound
