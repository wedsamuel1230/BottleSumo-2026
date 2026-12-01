#pragma once
// Empty NVS: every run starts from compile-time defaults.
#include <stddef.h>
#include <stdint.h>

class Preferences {
 public:
  bool begin(const char *, bool = false) { return false; }
  void end() {}
  size_t getBytes(const char *, void *, size_t) { return 0; }
  size_t putBytes(const char *, const void *, size_t) { return 0; }
  uint8_t getUChar(const char *, uint8_t v = 0) { return v; }
  void putUChar(const char *, uint8_t) {}
};
