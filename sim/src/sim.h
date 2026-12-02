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

extern int tof_mm;            // < 0 = no target, else valid mm (bottle truth)
extern int tof_stop_after_ms; // -1 = never; stop publishing after this delay
extern int tof_override;  // >=0: scripted ToF value (S11)
extern int bottle_until_ms;  // >=0: the target disappears at this delay
extern int dropout_every;   // >0: every Nth ToF publish is 0 (S10)
extern int first_attack_truth;
extern uint32_t first_attack_t;
extern int void_after_ms;     // -1 = never; force IR void after this delay
extern int void_until_ms;     // -1 = forever; stop forcing at this delay
extern uint8_t void_mask;     // bits forced to void when void_after passes

std::string &log();
void logLine(const char *fmt, ...);

void traceOpen(const char *path);
void traceRow();

struct SimFinished {};
void tickBoundary(); // called from vTaskDelayUntil

} // namespace sim
