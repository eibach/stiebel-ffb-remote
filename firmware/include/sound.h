// Short beeps on the T-Embed's speaker (I2S amplifier MAX98357).
#pragma once
#include <Arduino.h>
#include <driver/i2s.h>
#include <math.h>

namespace sound {

constexpr int RATE = 16000;
constexpr i2s_port_t PORT = I2S_NUM_1;

// Writes a tone, or silence if hz is 0. volume: 0 to 100.
inline void tone(int hz, int ms, int volume) {
  const int total = RATE * ms / 1000;
  const int fade = RATE * 5 / 1000; // soft start and end, avoids clicks
  int16_t block[128 * 2];           // left + right
  for (int n = 0; n < total;) {
    int count = 0;
    for (; count < 128 && n < total; ++count, ++n) {
      float level = min(1.0f, min(n, total - n) / (float)fade) * volume / 100.0f;
      int16_t v = hz ? (int16_t)(32767 * level * sinf(2 * (float)M_PI * hz * n / RATE)) : 0;
      block[2 * count] = block[2 * count + 1] = v;
    }
    size_t written;
    i2s_write(PORT, block, count * 4, &written, pdMS_TO_TICKS(200));
  }
}

// Plays times beeps. The amplifier is only active meanwhile.
inline bool beep(int bclk, int lrclk, int data, int hz, int ms, int times, int volume) {
  if (volume <= 0)
    return true;
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 128;
  cfg.tx_desc_auto_clear = true;
  if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK)
    return false;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = bclk;
  pins.ws_io_num = lrclk;
  pins.data_out_num = data;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  bool ok = i2s_set_pin(PORT, &pins) == ESP_OK;
  if (ok) {
    tone(0, 15, 0); // let the amplifier start
    for (int i = 0; i < times; ++i) {
      tone(hz, ms, volume);
      tone(0, 50, 0); // pause; also pushes the tone out of the buffers (32 ms)
    }
  }
  i2s_driver_uninstall(PORT);
  return ok;
}

} // namespace sound
