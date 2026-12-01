// Hardware side of robot.h for the simulator. Only the symbols control.cpp
// references are defined; the real robot.cpp is not linked.
#include "sim.h"

#include "config.h"
#include "robot.h"

namespace bs {

void robotStop() {
  sim::motor.left = 0;
  sim::motor.right = 0;
}

void motorCommand(int8_t left, int8_t right, uint32_t now) {
  (void)now;
  sim::motor.left = left;
  sim::motor.right = right;
  if (left > 0 && right > 0) sim::motor.forward_ms += 5; // 5 ms tick
}

void robotReapply() {}

uint32_t robotForwardMs() { return sim::motor.forward_ms; }

uint32_t robotForwardCm() {
  return sim::motor.forward_ms * FORWARD_MM_PER_S / 10000u;
}

void robotResetForward() { sim::motor.forward_ms = 0; }

void irRead(uint16_t out[4]) {
  for (uint8_t i = 0; i < 4; ++i) {
    out[i] = uint16_t((sim::ir_void_mask >> i) & 1u ? 3200 : 700);
  }
}

bool tofHealthy() { return true; }

} // namespace bs
