#pragma once
// Shared state between the harness and the firmware under test.
#include <stdint.h>
#include <string>

namespace sim {

extern uint32_t clock_ms;    // virtual clock; starts at start_ms
extern uint32_t start_ms;    // nonzero epoch (roundStart==0 disables timeout)
extern uint32_t tick_count;
extern uint32_t run_limit_ms; // stop after this much virtual time

struct MotorState {
  int8_t left = 0;
  int8_t right = 0;
  uint32_t forward_ms = 0;
};
extern MotorState motor;

extern uint8_t ir_void_mask; // bit i: sensor i reads the void
extern int tof_mm;           // < 0 = no target, else valid mm

std::string &log();
void logLine(const char *fmt, ...);

struct SimFinished {};
void tickBoundary(); // called from vTaskDelayUntil

} // namespace sim
