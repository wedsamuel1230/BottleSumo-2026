#pragma once
// Host stubs for the firmware's Arduino API. Time is the simulator clock; it
// only moves in sim::tickBoundary(), never inside a control tick.
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

namespace sim {
extern uint32_t clock_ms;
void logLine(const char *fmt, ...);
}

inline uint32_t millis() { return sim::clock_ms; }
inline uint32_t micros() { return sim::clock_ms * 1000u; }
inline void pinMode(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t) { return LOW; }
inline void digitalWrite(uint8_t, uint8_t) {}
inline void delay(uint32_t ms) { sim::clock_ms += ms; }

typedef uint32_t portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0u
inline void portENTER_CRITICAL(portMUX_TYPE *) {}
inline void portEXIT_CRITICAL(portMUX_TYPE *) {}

class SimSerial {
 public:
  int printf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    sim::logLine("%s", buf);
    return n;
  }
  void println(const char *text) { sim::logLine("%s", text); }
  void print(const char *text) { sim::logLine("%s", text); }
  int available() { return 0; }
  int read() { return -1; }
};
extern SimSerial Serial;
