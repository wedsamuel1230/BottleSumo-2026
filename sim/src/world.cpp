#include "world.h"

#include <math.h>

#include <cmath>

#include "config.h"

namespace sim {

namespace {

// Measured from /Users/wed/Downloads/robot-bottlesumo.stl (see PLAN-REV2.md).
// Body frame: +x forward, +y left (body_x = -cad_y, body_y = cad_x).
constexpr double kWheelTrack = 189.03;
constexpr double kTofBodyX = 56.0;
constexpr double kQreX = 76.0;
constexpr double kQreY = 87.5;
constexpr double kFloorAdc = 700;
constexpr double kVoidAdc = 3200;

constexpr double kSouthHalfX = 910;
constexpr double kBoardHalfY = 750;

double deg2rad(double d) { return d * M_PI / 180.0; }

Pose toWorld(const Pose &pose, double bx, double by) {
  const double c = cos(pose.theta), s = sin(pose.theta);
  return {pose.x + bx * c - by * s, pose.y + bx * s + by * c, pose.theta};
}

bool inBoard(double x, double y, double x0) {
  return x >= x0 && x <= x0 + 2 * kSouthHalfX && y >= 0 && y <= kBoardHalfY;
}

} // namespace

WorldConfig world_config;
WorldState world;

bool worldContains(double x, double y) {
  if (world_config.infinite) return true;
  const double off = world_config.north_offset;
  const bool south = x >= -kSouthHalfX && x <= kSouthHalfX && y >= -kBoardHalfY && y <= 0;
  const bool north = inBoard(x, y, -kSouthHalfX + off);
  return south || north;
}

void worldReset() {
  world = WorldState{};
  world.pose = {world_config.start_x, world_config.start_y,
                deg2rad(world_config.start_theta_deg)};
}

void worldStep(double dt_s, int8_t left_pct, int8_t right_pct) {
  // Firmware duty mapping: int(pct) * 255 / 100 (robot.cpp setDrivePercent),
  // then wheel speed = duty/255 * FORWARD_MM_PER_S.
  const int duty_l = int(left_pct) * 255 / 100;
  const int duty_r = int(right_pct) * 255 / 100;
  const double v_l = double(duty_l) / 255.0 * double(bs::FORWARD_MM_PER_S);
  const double v_r = double(duty_r) / 255.0 * double(bs::FORWARD_MM_PER_S);
  const double v = (v_l + v_r) / 2.0;
  const double w = (v_r - v_l) / kWheelTrack;

  Pose &p = world.pose;
  if (fabs(w) < 1e-9) {
    p.x += v * cos(p.theta) * dt_s;
    p.y += v * sin(p.theta) * dt_s;
  } else {
    const double r = v / w;
    const double th0 = p.theta;
    const double th1 = th0 + w * dt_s;
    p.x += r * (sin(th1) - sin(th0));
    p.y -= r * (cos(th1) - cos(th0));
    p.theta = th1;
  }

  // QRE: inside the boards = floor, outside = void. Raw ADC only; the
  // firmware's calibration/hysteresis/debounce run in edge.h.
  const double qx[4] = {kQreX, kQreX, -kQreX, -kQreX};
  const double qy[4] = {kQreY, -kQreY, kQreY, -kQreY};
  for (int i = 0; i < 4; ++i) {
    const Pose s = toWorld(p, qx[i], qy[i]);
    const bool seam = world_config.seam_void && fabs(s.y) < 2.5;
    world.ir[i] = uint16_t((worldContains(s.x, s.y) && !seam) ? kFloorAdc : kVoidAdc);
  }

  // ToF: ray from the head along body +x against the bottle circle.
  world.tof_truth_mm = -1;
  if (world_config.bottle) {
    const Pose o = toWorld(p, kTofBodyX, 0);
    const double dx = cos(p.theta), dy = sin(p.theta);
    const double fx = world_config.bottle_x - o.x;
    const double fy = world_config.bottle_y - o.y;
    const double proj = fx * dx + fy * dy;
    const double perp2 = fx * fx + fy * fy - proj * proj;
    const double r2 = world_config.bottle_r * world_config.bottle_r;
    if (proj > 0 && perp2 <= r2) {
      const double hit = proj - sqrt(r2 - perp2);
      if (hit >= bs::TOF_MIN_MM && hit <= bs::TOF_MAX_MM) world.tof_truth_mm = int(hit);
    }
  }

  world.cog_outside = !worldContains(p.x, p.y);
}

} // namespace sim
