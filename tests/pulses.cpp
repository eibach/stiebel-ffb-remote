// Prints one transmission with a made-up ID, one "level microseconds" per line.
// Usage: pulses <setpoint in tenths>
#include "local_config.h"
#include "ste_ffb.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  uint8_t frame[ste_ffb::FRAME_LEN];
  ste_ffb::buildFrame(atoi(argv[1]), REMOTE_ID, frame);
  ste_ffb::transmit(frame, [](bool on, uint32_t us) { printf("%d %u\n", on, (unsigned)us); });
}
