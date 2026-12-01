#include "sim.h"

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <cstdarg>
#include <cstdio>

#include "control.h"
#include "timing.h"

namespace sim {

uint32_t clock_ms = 0;
uint32_t start_ms = 30000;
uint32_t tick_count = 0;
uint32_t run_limit_ms = 121000;
MotorState motor;
uint8_t ir_void_mask = 0;
int tof_mm = -1;

static std::string g_log;
static uint32_t last_tof_ms = 0;
static uint8_t tof_hits = 0;

std::string &log() { return g_log; }

void logLine(const char *fmt, ...) {
  char text[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(text, sizeof(text), fmt, ap);
  va_end(ap);
  char line[600];
  snprintf(line, sizeof(line), "%u %s\n", unsigned(clock_ms), text);
  g_log += line;
}

} // namespace sim

SimSerial Serial;

namespace sim {

void tickBoundary() {
  clock_ms += 5;
  ++tick_count;

  // ToF pipeline on the simulator side, every 40 ms. Invalid and no-target
  // both publish 0 (robot.cpp:261-265), which is what the firmware sees.
  if (clock_ms - last_tof_ms >= 40) {
    last_tof_ms = clock_ms;
    if (tof_mm < 0) {
      tof_hits = 0;
      bs::controlTofSample(0, clock_ms);
    } else {
      if (tof_hits < 2) ++tof_hits;
      bs::controlTofSample(tof_hits >= 2 ? uint16_t(tof_mm) : 0, clock_ms);
    }
  }

  if (clock_ms - start_ms >= run_limit_ms) throw SimFinished{};
}

} // namespace sim

TickType_t xTaskGetTickCount() { return sim::clock_ms; }

void vTaskDelayUntil(TickType_t *, TickType_t) { sim::tickBoundary(); }

namespace bs {
TaskTiming g_controlTiming;
TaskTiming g_tofTiming;
TaskTiming g_netTiming;
} // namespace bs
