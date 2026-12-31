// Draws nothing. The tests look at the firmware's state instead.
#pragma once
#include <cstdint>
struct GFXcanvas16 {
  GFXcanvas16(int, int) {}
  void setFont(const void *) {}
  void setTextColor(uint16_t) {}
  void setCursor(int, int) {}
  void print(const char *) {}
  void getTextBounds(const char *, int, int, int16_t *x, int16_t *y, uint16_t *w, uint16_t *h) {
    *x = *y = *w = *h = 0;
  }
  void fillScreen(uint16_t) {}
  void drawRect(int, int, int, int, uint16_t) {}
  void fillRect(int, int, int, int, uint16_t) {}
  void drawRoundRect(int, int, int, int, int, uint16_t) {}
  void fillRoundRect(int, int, int, int, int, uint16_t) {}
  void fillTriangle(int, int, int, int, int, int, uint16_t) {}
  uint16_t *getBuffer() { return nullptr; }
  int width() { return 0; }
  int height() { return 0; }
};
