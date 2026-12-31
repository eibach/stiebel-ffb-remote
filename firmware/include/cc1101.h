// Minimal CC1101 driver: 433.92 MHz OOK, transmit only.
// The chip's packet engine is not used: the carrier simply follows the GDO0 pin,
// so the caller controls the exact pulse timing. Register names as in the data sheet.
#pragma once
#include <Arduino.h>
#include <SPI.h>

class CC1101 {
public:
  CC1101(SPIClass &spi, int sck, int miso, int mosi, int cs, int gdo0)
      : spi_(spi), sck_(sck), miso_(miso), mosi_(mosi), cs_(cs), gdo0_(gdo0) {}

  // false if no CC1101 answers. offsetHz corrects the module's crystal error.
  bool begin(uint8_t paOn, int32_t offsetHz = 0) {
    digitalWrite(cs_, HIGH);
    pinMode(cs_, OUTPUT);
    spi_.begin(sck_, miso_, mosi_, -1);

    // power-on reset sequence from the data sheet
    digitalWrite(cs_, LOW);
    delayMicroseconds(10);
    digitalWrite(cs_, HIGH);
    delayMicroseconds(50);
    strobe(SRES);
    delay(2);

    version_ = readStatus(VERSION);
    if (version_ == 0x00 || version_ == 0xff)
      return false;

    // 433.92 MHz with 26 MHz crystal, about 397 Hz per step
    const uint32_t freq = 0x10B071 + (int64_t)offsetHz * 65536 / 26000000;
    const uint8_t regs[][2] = {
        {IOCFG2, 0x2E},   // GDO2: high impedance
        {IOCFG0, 0x2E},   // GDO0: high impedance, we drive it
        {PKTCTRL0, 0x32}, // asynchronous serial mode, no packet engine
        {FSCTRL1, 0x06},
        {FREQ2, (uint8_t)(freq >> 16)},
        {FREQ1, (uint8_t)(freq >> 8)},
        {FREQ0, (uint8_t)freq},
        {MDMCFG4, 0xC7}, // 4.8 kBaud (the GDO0 input is sampled at 8 times that)
        {MDMCFG3, 0x83},
        {MDMCFG2, 0x30}, // ASK/OOK, no sync word
        {MCSM0, 0x18},   // calibrate when leaving idle
        {FREND0, 0x11},  // carrier off uses PATABLE[0], carrier on PATABLE[1]
        // values recommended by TI
        {FSCAL3, 0xE9},
        {FSCAL2, 0x2A},
        {FSCAL1, 0x00},
        {FSCAL0, 0x1F},
        {TEST2, 0x81},
        {TEST1, 0x35},
        {TEST0, 0x09},
    };
    for (auto &r : regs)
      writeReg(r[0], r[1]);
    for (auto &r : regs) // read back; FSCAL and TEST may change by themselves
      if (r[0] < FSCAL3 && readReg(r[0]) != r[1])
        return false;

    select();
    spi_.transfer(PATABLE | BURST);
    spi_.transfer(0x00);
    spi_.transfer(paOn);
    deselect();

    digitalWrite(gdo0_, LOW);
    pinMode(gdo0_, OUTPUT);
    return true;
  }

  // Switches the transmitter on, carrier still off. false if the chip doesn't get ready.
  bool startTx() {
    digitalWrite(gdo0_, LOW);
    strobe(SIDLE);
    strobe(STX);
    uint32_t t0 = millis();
    while ((readStatus(MARCSTATE) & 0x1f) != MARCSTATE_TX) {
      if (millis() - t0 > 20) {
        stopTx();
        return false;
      }
    }
    return true;
  }

  void stopTx() {
    digitalWrite(gdo0_, LOW);
    strobe(SIDLE);
  }

  void carrier(bool on) { digitalWrite(gdo0_, on); }
  uint8_t version() const { return version_; }

private:
  // command strobes
  enum : uint8_t { SRES = 0x30, STX = 0x35, SIDLE = 0x36 };
  // configuration registers
  enum : uint8_t {
    IOCFG2 = 0x00, IOCFG0 = 0x02, PKTCTRL0 = 0x08, FSCTRL1 = 0x0B,
    FREQ2 = 0x0D, FREQ1 = 0x0E, FREQ0 = 0x0F,
    MDMCFG4 = 0x10, MDMCFG3 = 0x11, MDMCFG2 = 0x12, MCSM0 = 0x18, FREND0 = 0x22,
    FSCAL3 = 0x23, FSCAL2 = 0x24, FSCAL1 = 0x25, FSCAL0 = 0x26,
    TEST2 = 0x2C, TEST1 = 0x2D, TEST0 = 0x2E,
    PATABLE = 0x3E, // output power for carrier off and on
  };
  // status registers
  enum : uint8_t { VERSION = 0x31, MARCSTATE = 0x35, MARCSTATE_TX = 0x13 };
  // access bits in the header byte
  enum : uint8_t { READ = 0x80, BURST = 0x40 };

  void select() {
    spi_.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs_, LOW);
    uint32_t t0 = millis();
    while (digitalRead(miso_) && millis() - t0 < 10) { // chip ready when MISO goes low
    }
  }
  void deselect() {
    digitalWrite(cs_, HIGH);
    spi_.endTransaction();
  }
  void strobe(uint8_t cmd) {
    select();
    spi_.transfer(cmd);
    deselect();
  }
  void writeReg(uint8_t reg, uint8_t value) {
    select();
    spi_.transfer(reg);
    spi_.transfer(value);
    deselect();
  }
  uint8_t read(uint8_t header) {
    select();
    spi_.transfer(header);
    uint8_t v = spi_.transfer(0);
    deselect();
    return v;
  }
  uint8_t readReg(uint8_t reg) { return read(reg | READ); }
  uint8_t readStatus(uint8_t reg) { return read(reg | READ | BURST); }

  SPIClass &spi_;
  int sck_, miso_, mosi_, cs_, gdo0_;
  uint8_t version_ = 0;
};
