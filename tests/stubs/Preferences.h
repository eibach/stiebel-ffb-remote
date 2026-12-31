// Flash storage that survives a simulated restart.
#pragma once
#include <map>
#include <string>
namespace sim {
extern std::map<std::string, int> flash;
}
struct Preferences {
  void begin(const char *, bool) {}
  int getInt(const char *key, int fallback) {
    return sim::flash.count(key) ? sim::flash[key] : fallback;
  }
  size_t putInt(const char *key, int value) {
    sim::flash[key] = value;
    return sizeof(value);
  }
};
