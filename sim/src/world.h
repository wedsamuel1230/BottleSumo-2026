#pragma once
// 2-D world: arena, bottle, QRE sensors, ToF. Millimetres and seconds.
#include <stdint.h>

namespace sim {

struct Pose {
  double x = 0, y = 0, theta = 0; // world mm, radians (body +x forward)
};

struct WorldConfig {
  bool infinite = false;    // kinematics-only: no edges, no bottle range limit
  double north_offset = -350; // senior layout: north board shifted along x
  bool bottle = true;
  bool seam_void = false;   // joint tape reads as void (S19)
  double bottle_x = 0, bottle_y = 0, bottle_r = 55;
  double start_x = -700, start_y = 600, start_theta_deg = -40.60;
};

struct WorldState {
  Pose pose;
  uint16_t ir[4] = {700, 700, 700, 700}; // FL, FR, RL, RR raw ADC
  int tof_truth_mm = -1;   // ray distance to the bottle, -1 if no valid hit
  bool cog_outside = false;
};

extern WorldConfig world_config;
extern WorldState world;

void worldReset();
void worldStep(double dt_s, int8_t left_pct, int8_t right_pct);
bool worldContains(double x, double y);

} // namespace sim
