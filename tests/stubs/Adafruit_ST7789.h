#pragma once
#include "SPI.h"
#include <cstdint>
enum : uint16_t {
  ST77XX_BLACK = 0x0000,
  ST77XX_WHITE = 0xFFFF,
  ST77XX_RED = 0xF800,
  ST77XX_GREEN = 0x07E0,
  ST77XX_CYAN = 0x07FF,
  ST77XX_YELLOW = 0xFFE0,
};
struct Adafruit_ST7789 {
  Adafruit_ST7789(SPIClass *, int, int, int) {}
  void init(int, int) {}
  void setSPISpeed(int) {}
  void setRotation(int) {}
  void fillScreen(uint16_t) {}
  void enableDisplay(bool) {}
  void enableSleep(bool) {}
  void sendCommand(uint8_t, const uint8_t *, uint8_t) {}
  void drawRGBBitmap(int, int, uint16_t *, int, int) {}
};
