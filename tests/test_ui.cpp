// Runs the real main.cpp on a PC with simulated hardware (see stubs/): turns and
// pushes the knob, then decodes the radio pulses that come out.
#include "../firmware/src/main.cpp"
#include <string>
#include <vector>

namespace sim {
uint64_t timeUs = 0;
int pins[64];
long knobPosition = 0;
std::map<std::string, int> flash;
std::vector<std::vector<Pulse>> transmissions;
bool radioFails = false;
Battery battery;
bool usbHost = true;
int highBeeps = 0, lowBeeps = 0;
} // namespace sim
SerialStub Serial;
SPIClass SPI;

static int failures = 0;

static void check(const std::string &name, bool ok) {
  failures += !ok;
  printf("%s %s\n", ok ? "ok  " : "FAIL", name.c_str());
}

// ---- actions ----
static void run(int ms) {
  for (uint32_t end = millis() + ms; millis() < end;)
    loop();
}
static bool fallsAsleepWithin(int ms) {
  try {
    run(ms);
  } catch (sim::Asleep) {
    return true;
  }
  return false;
}
static void keepPushed(int ms) {
  sim::pins[PIN_KNOB_KEY] = LOW;
  run(ms);
  sim::pins[PIN_KNOB_KEY] = HIGH;
  run(100);
}
static void push() { keepPushed(100); }
static void hold() { keepPushed(1200); }
static void turn(int steps) {
  for (int i = 0; i < abs(steps); ++i) {
    sim::knobPosition += (steps > 0 ? 1 : -1) * KNOB_DIRECTION;
    run(60);
  }
}
static void restart() {
  knobKey = Button();
  adjusting = false;
  setup();
  run(500);
}

// ---- radio ----
// Decodes one transmission by the rules in docs/protocol.md, independently of
// ste_ffb.h. Returns the setpoint in tenths, or -1 if anything is wrong.
static int decode(const std::vector<sim::Pulse> &pulses) {
  auto is = [&](size_t i, bool on, uint32_t us) {
    return pulses[i].on == on && std::abs((int)(pulses[i].us - us)) <= 5;
  };
  const size_t halfBits = 2 * (1 + 6 * 8), frames = 3;
  if (pulses.size() != 2 + frames * (halfBits + 1) || !is(0, true, 10820) || !is(1, false, 8792))
    return -1;
  uint8_t data[frames][6] = {};
  size_t p = 2;
  for (auto &frame : data) {
    for (int n = -1; n < 48; ++n, p += 2) { // n = -1 is the start bit
      bool one = pulses[p + 1].on;
      if (!is(p, !one, 980) || !is(p + 1, one, 980) || (n < 0 && one))
        return -1;
      if (n >= 0)
        frame[n / 8] |= one << (n % 8);
    }
    if (!is(p++, false, 8792))
      return -1;
  }
  if (memcmp(data[0], data[1], 6) || memcmp(data[0], data[2], 6))
    return -1;
  if (memcmp(data[0] + 2, REMOTE_ID, 3) || ste_ffb::crc8(data[0], 6) != 0)
    return -1;
  return data[0][0] << 8 | data[0][1];
}

// Compares everything sent since the last call.
static void expectSent(const std::string &name, std::vector<int> want) {
  std::vector<int> got;
  std::string text;
  for (auto &t : sim::transmissions) {
    got.push_back(decode(t));
    text += " " + std::to_string(got.back());
  }
  sim::transmissions.clear();
  check(name + " [sent:" + (text.empty() ? " nothing" : text) + "]", got == want);
}

// ---- tests ----
static void testPresets() {
  restart();
  run(3000);
  expectSent("start sends nothing", {});
  push();
  expectSent("push sends M1", {350});
  check("high beep", sim::highBeeps == 1 && sim::lowBeeps == 0);
  turn(1);
  expectSent("turning sends nothing", {});
  push();
  expectSent("push sends M2", {380});
  restart();
  push();
  expectSent("last preset is selected after a restart", {380});
}

static void testChangingPreset() {
  hold();
  turn(3);
  expectSent("adjusting sends nothing", {});
  push();
  check("screen says saved", !strcmp(statusText, "saved, push: send"));
  expectSent("push only saves", {});
  restart();
  expectSent("restart sends nothing", {});
  push();
  expectSent("saved value survives the restart", {395});
  hold();
  turn(-5);
  hold();
  expectSent("hold cancels", {});
  push();
  expectSent("value is unchanged after cancel", {395});
  hold();
  turn(4);
  run(ADJUST_TIMEOUT_MS + 1000);
  check("adjusting times out", !adjusting);
  push();
  expectSent("value is unchanged after the timeout", {395});
}

static void testManual() {
  turn(1);
  push();
  expectSent("push on Manual starts adjusting", {});
  turn(10);
  push();
  expectSent("push sends the manual value", {400});
  hold();
  turn(2);
  push();
  expectSent("hold on Manual also adjusts, push sends", {410});
  restart();
  push();
  expectSent("restart selects the last preset, not Manual", {395});
}

static void testKnob() {
  turn(2);
  push();
  expectSent("selection wraps from Manual to M1", {350});
  turn(-1);
  push();
  push();
  expectSent("and back from M1 to Manual", {410});
  turn(1);
  sim::pins[PIN_KNOB_KEY] = LOW;
  run(300);
  sim::knobPosition += 2;
  run(100);
  sim::pins[PIN_KNOB_KEY] = HIGH;
  run(200);
  expectSent("slight turn while pushing is ignored", {350});
}

static void testLimits() {
  hold();
  turn(100);
  push();
  push();
  expectSent("stops at the upper limit", {MAX_TENTHS});
  hold();
  turn(-100);
  push();
  push();
  expectSent("stops at the lower limit", {MIN_TENTHS});
  for (int stored : {MAX_TENTHS + 5, 352, -1}) {
    sim::flash["m1"] = stored;
    restart();
    push();
    expectSent("stored " + std::to_string(stored) + " is replaced by the default", {350});
  }
  check("send() refuses values above the limit", !send(MAX_TENTHS + 5));
  expectSent("and sends nothing", {});
}

static void testRadioFailure() {
  sim::radioFails = true;
  sim::lowBeeps = 0;
  push();
  check("radio failure is shown and beeps low", !strcmp(statusText, "send failed") && sim::lowBeeps == 1);
  sim::radioFails = false;
  run(5000);
  expectSent("no automatic retry", {});
}

static void testBatteryAndSleep() {
  push();
  sim::battery.percent = 75;
  run(6000);
  check("battery update keeps the status text", battery.percent == 75 && !strcmp(statusText, "sent"));
  sim::transmissions.clear();

  check("stays awake while a computer is connected", !fallsAsleepWithin(60000));
  sim::usbHost = false;
  check("sleeps once unplugged", fallsAsleepWithin(3000));

  sim::pins[PIN_KNOB_KEY] = LOW; // still pushed after waking
  restart();
  sim::pins[PIN_KNOB_KEY] = HIGH;
  run(300);
  expectSent("the push that wakes it sends nothing", {});
  push();
  expectSent("the next one sends", {350});

  check("awake shortly before the limit", !fallsAsleepWithin(28000));
  turn(1);
  check("input restarts the timer", !fallsAsleepWithin(28000));
  check("then it sleeps", fallsAsleepWithin(5000));

  restart();
  hold();
  turn(2);
  check("sleeps when adjusting is forgotten", fallsAsleepWithin(40000));
  restart();
  push();
  expectSent("and the preset is unchanged", {350});
}

int main() {
  for (int &pin : sim::pins)
    pin = HIGH;
  testPresets();
  testChangingPreset();
  testManual();
  testKnob();
  testLimits();
  testRadioFailure();
  testBatteryAndSleep();
  printf("%d failures\n", failures);
  return failures != 0;
}
