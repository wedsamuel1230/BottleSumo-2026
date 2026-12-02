#include "sim.h"

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <cstdarg>
#include <cmath>
#include <cstdio>

#include "control.h"
#include "timing.h"
#include "world.h"

namespace sim {

uint32_t clock_ms = 0;
uint32_t start_ms = 30000;
uint32_t tick_count = 0;
uint32_t run_limit_ms = 121000;
MotorState motor;
int tof_mm = -1;
int tof_stop_after_ms = -1;
int tof_override = -1;
int bottle_until_ms = -1;
int dropout_every = 0;
int first_attack_truth = 0;
static int tof_publishes = 0;
uint32_t first_attack_t = 0;
int void_after_ms = -1;
int void_until_ms = -1;
uint8_t void_mask = 0;

static std::string g_log;
static uint32_t last_tof_ms = 0;
static uint8_t tof_hits = 0;
static FILE *g_trace = nullptr;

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

void traceOpen(const char *path) {
  g_trace = fopen(path, "w");
  if (!g_trace) return;
  fprintf(g_trace,
          "t_ms,state,left,right,x,y,theta_deg,ir0,ir1,ir2,ir3,edges,tof_used,tof_truth,cog_out\n");
}

void traceRow() {
  if (!g_trace) return;
  const bs::Snapshot s = bs::controlSnapshot();
  static bs::State lastState = bs::State::Init;
  if (s.state == bs::State::Attack && lastState != bs::State::Attack && first_attack_t == 0) {
    first_attack_truth = world.tof_truth_mm;
    first_attack_t = clock_ms - start_ms;
  }
  lastState = s.state;
  fprintf(g_trace, "%u,%s,%d,%d,%.3f,%.3f,%.3f,%u,%u,%u,%u,%u,%u,%d,%d\n",
          unsigned(clock_ms - start_ms), bs::stateName(s.state), int(motor.left), int(motor.right), world.pose.x, world.pose.y,
          world.pose.theta * 180.0 / M_PI, unsigned(world.ir[0]), unsigned(world.ir[1]),
          unsigned(world.ir[2]), unsigned(world.ir[3]), unsigned(s.edges),
          unsigned(s.tofMm), world.tof_truth_mm, world.cog_outside ? 1 : 0);
}

} // namespace sim

SimSerial Serial;

namespace sim {

void tickBoundary() {
  // Apply the tick's command for the next 5 ms, then advance the clock.
  worldStep(0.005, motor.left, motor.right);
  clock_ms += 5;
  ++tick_count;

  // Forced void (3+ / seam scenarios) after the scenario delay.
  const int elapsed_now = int(clock_ms - start_ms);
  if (void_after_ms >= 0 && elapsed_now >= void_after_ms &&
      (void_until_ms < 0 || elapsed_now < void_until_ms)) {
    for (uint8_t i = 0; i < 4; ++i) {
      if ((void_mask >> i) & 1u) world.ir[i] = 3200;
    }
  }

  // ToF pipeline every 40 ms; invalid and no-target both publish 0.
  if (clock_ms - last_tof_ms >= 40) {
    last_tof_ms = clock_ms;
    const int elapsed = int(clock_ms - start_ms);
    const bool stopped = tof_stop_after_ms >= 0 && elapsed >= tof_stop_after_ms;
    if (!stopped) {
      ++tof_publishes;
      const bool dropped = dropout_every > 0 && tof_publishes % dropout_every == 0;
      int mm = dropped ? -1 : (tof_override >= 0 ? tof_override : world.tof_truth_mm);
      if (bottle_until_ms >= 0 && elapsed >= bottle_until_ms) mm = -1;
      if (mm >= bs::TOF_MIN_MM && mm <= bs::TOF_MAX_MM) {
        if (tof_hits < bs::TOF_CONFIRM) ++tof_hits;
        if (tof_hits >= bs::TOF_CONFIRM) bs::controlTofSample(uint16_t(mm), clock_ms);
      } else {
        // No range: publish nothing; the last valid sample ages out.
        tof_hits = 0;
      }
    }
  }

  traceRow();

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
