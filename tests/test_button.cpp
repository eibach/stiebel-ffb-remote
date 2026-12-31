// Feeds simulated pin states to the Button class and compares its events.
// In the expected text: P = PRESS, C = CLICK, H = HOLD.
#include "button.h"
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

static int bad = 0;

// seq: {pin is down, for how many milliseconds}. t: start time.
static void check(const char *name, std::vector<std::pair<bool, int>> seq, std::string want, uint32_t t = 0) {
  Button b;
  std::string got;
  for (auto &s : seq)
    for (int i = 0; i < s.second; i += 2, t += 2) {
      auto e = b.update(s.first, t);
      if (e)
        got += " PCH"[e];
    }
  bool ok = got == want;
  bad += !ok;
  printf("%s %s: got '%s' want '%s'\n", ok ? "ok  " : "FAIL", name, got.c_str(), want.c_str());
}

int main() {
  check("click", {{0, 100}, {1, 100}, {0, 100}}, "PC");
  check("hold", {{0, 100}, {1, 2000}, {0, 100}}, "PH");
  check("two clicks", {{0, 100}, {1, 100}, {0, 100}, {1, 100}, {0, 100}}, "PCPC");
  check("bouncy click", {{0, 100}, {1, 4}, {0, 4}, {1, 100}, {0, 6}, {1, 4}, {0, 100}}, "PC");
  check("bounce at hold", {{0, 100}, {1, 700}, {0, 6}, {1, 500}, {0, 100}}, "PH");
  check("noise", {{0, 100}, {1, 10}, {0, 100}}, "");
  check("held at boot", {{1, 3000}, {0, 100}, {1, 100}, {0, 100}}, "PC");
  check("never pressed", {{0, 3000}}, "");
  check("timer rollover", {{0, 100}, {1, 1000}, {0, 100}}, "PH", 0xffffff00u);
  return bad != 0;
}
