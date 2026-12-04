// config.h — the only file that knows the hardware.
//
// Change a pin, a speed or a route here; no other file needs an edit.
#pragma once
#include <stdint.h>

namespace bs {

constexpr char VERSION[] = "2026.1";

// ---------------------------------------------------------------------------
// Pins (ESP32-S3 DevKitC-1 N16R8, v2 board, confirmed)
// ---------------------------------------------------------------------------
constexpr uint8_t PIN_PWM[2] = {10, 13};  // left, right (movement-test harness)
constexpr uint8_t PIN_DIR[2] = {11, 14};
// Bench finding: a low PWM input with duty 0 ran the wheel at full speed, so
// the driver input is active low. Command 0 = stop, 100 = full.
constexpr bool PWM_ACTIVE_LOW[2] = {true, true};
// Gearboxes are mounted mirrored: a straight command needs opposite DIR
// levels. Flip an entry only after watching that wheel run the other way.
constexpr bool FORWARD_LEVEL[2] = {false, true};

// QRE1113 edge sensors, ADC1. Index order is fixed by the state machine:
// 0 = front-left (GP4), 1 = front-right (GP1),
// 2 = rear-left (GP5),  3 = rear-right (GP2).
constexpr uint8_t PIN_IR[4] = {4, 1, 5, 2};

constexpr uint8_t PIN_SDA = 17;
constexpr uint8_t PIN_SCL = 16;
constexpr uint8_t PIN_TOF_XSHUT = 7;   // single center head
constexpr uint8_t TOF_ADDRESS = 0x31;

constexpr uint8_t PIN_BUTTON_A = 42;   // SW2, HIGH pressed
constexpr uint8_t PIN_BUTTON_B = 41;   // SW3, HIGH pressed
constexpr uint8_t PIN_LED[2] = {48, 47};
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;

// ---------------------------------------------------------------------------
// Loop and limits
// ---------------------------------------------------------------------------
constexpr uint32_t CONTROL_MS = 5;        // IR sample and control tick
constexpr uint32_t START_DELAY_MS = 1000; // hands off after start
constexpr uint32_t ROUND_MS = 120000;     // 2-minute round limit
constexpr uint32_t ROUND_END_MS = 3000;   // RoundEnd -> Idle
constexpr uint32_t TOF_STALE_MS = 250;
constexpr uint32_t TOF_TIMEOUT_MS = 80;   // one measurement budget is 33 ms
constexpr uint32_t PWM_HZ = 20000;        // motor listing: 15-25 kHz
constexpr uint8_t PWM_BITS = 8;           // ledc / analogWrite resolution

// ---------------------------------------------------------------------------
// IR calibration
// ---------------------------------------------------------------------------
constexpr uint32_t CALIBRATION_MS = 3000;
constexpr uint16_t CAL_MIN_GAP = 300;     // floor/void separation, ADC counts
constexpr uint16_t EDGE_HYSTERESIS = 40;
constexpr uint8_t EDGE_CONFIRM_MS = 15;

// ---------------------------------------------------------------------------
// Driving (percent of full duty, -100..100)
// ---------------------------------------------------------------------------
struct Segment { int8_t left; int8_t right; uint16_t ms; };

// Runtime route table: the web editor writes these, NVS keeps them, and the
// compile-time ROUTE_A / ROUTE_B arrays are the restore defaults.
constexpr uint8_t ROUTE_MAX_SEGMENTS = 8;
struct RouteConfig {
  uint8_t count;
  Segment seg[ROUTE_MAX_SEGMENTS];
};

// Per-division opening table. Senior A is the bench-tuned route; Senior B
// keeps the 2025 numbers until its board is measured. A segment is left/right
// percent and a duration; the state machine holds it for the whole duration.
// workable senior A
// {100, 100, 2500},
// {100, 0, 500},
// {100, 100, 3500},
constexpr Segment ROUTE_A[] = {
    {98, 100, 200},
    {100, 100, 3000},
    {70, 100, 3000},
    {100, 100, 300},
};
constexpr Segment ROUTE_B[] = {
    {100, 100, 1500},
    {100, -100, 300},
    {100, 100, 3500},
};

constexpr int8_t SEARCH_SPIN = 65;
constexpr int8_t SEARCH_ADVANCE = 85; // all clear -> forward 70 %
constexpr int8_t ATTACK_SPEED = 100;

// Forward-distance estimate: millimetres per second at 100 % duty on the
// ground. 250 is the 0.25 m/s design target; measure the robot with a tape and
// change this one number.
constexpr uint16_t FORWARD_MM_PER_S = 250;

// Edge reactions, percent of full duty. Positive = forward on that wheel.
// A right turn is left wheel forward + right wheel backward; left is the
// mirror. "Slight" is a gentle forward arc: fast wheel EDGE_SLIGHT_FAST,
// inner wheel EDGE_SLIGHT_SLOW.
constexpr int8_t EDGE_FORWARD = 70;
constexpr int8_t EDGE_BACKWARD = 70;
constexpr int8_t EDGE_TURN_30 = 35;
constexpr int8_t EDGE_SLIGHT_FAST = 40;
constexpr int8_t EDGE_SLIGHT_SLOW = 20;

// A side pair lies along an edge, so spinning in place can swing the rear
// corner back onto it. Retreat in an arc instead: the outer wheel is faster.
constexpr int8_t EDGE_ARC_FAST = 55;
constexpr int8_t EDGE_ARC_SLOW = 20;

// Staged escape for a single row of sensors (see rules.h):
//   1. straight: front row backs at EDGE_BACKWARD, rear row drives at
//      EDGE_FORWARD, for ESCAPE_STRAIGHT_MS;
//   2. pivot away from the last side at ESCAPE_ROTATE_PWM, for at least
//      ESCAPE_ROTATE_MS and until the edge bits clear.
// A bit on the opposite row aborts the straight step immediately.
constexpr uint16_t ESCAPE_STRAIGHT_MS = 1000;
constexpr uint16_t ESCAPE_ROTATE_MS = 850;
constexpr int8_t ESCAPE_ROTATE_PWM = 70;

constexpr uint16_t SEARCH_SPIN_MS = 2500;    // 2025 SPIN_SEARCH_TIME
constexpr uint16_t SEARCH_ADVANCE_MS = 2000; // 2025 FOWARD_SERACH_TIME
constexpr uint16_t ESCAPE_CLEAR_MS = 40;     // edge must stay clear this long
constexpr uint16_t HOLD_MS = 500;           // stay up after a push

// ToF target window, millimetres.
constexpr uint16_t TOF_TRIGGER_MM = 200; // attack at or below this
constexpr uint16_t TOF_RELEASE_MM = 350; // keep pushing up to this
constexpr uint16_t TOF_MIN_MM = 35;
constexpr uint16_t TOF_MAX_MM = 750;
constexpr uint16_t TOF_CLOSE_MM = 150;   // lost here means the bottle moved
constexpr uint8_t TOF_CONFIRM = 3;       // samples before a target is real

// ---------------------------------------------------------------------------
// Runtime tuning
// ---------------------------------------------------------------------------
// The web page edits this block; NVS keeps it; the constants above are the
// restore defaults. Read `tuning` instead of the constants anywhere a match
// tick or a ToF sample uses one, so a save applies without a reflash.
struct Tuning {
  uint16_t escapeStraightMs = ESCAPE_STRAIGHT_MS;
  uint16_t escapeRotateMs = ESCAPE_ROTATE_MS;
  int8_t escapeRotatePwm = ESCAPE_ROTATE_PWM;
  uint16_t searchSpinMs = SEARCH_SPIN_MS;
  uint16_t searchAdvanceMs = SEARCH_ADVANCE_MS;
  uint16_t escapeClearMs = ESCAPE_CLEAR_MS;
  uint16_t holdMs = HOLD_MS;
  uint16_t tofTriggerMm = TOF_TRIGGER_MM;
  uint16_t tofReleaseMm = TOF_RELEASE_MM;
  uint16_t tofMinMm = TOF_MIN_MM;
  uint16_t tofMaxMm = TOF_MAX_MM;
  uint16_t tofCloseMm = TOF_CLOSE_MM;
  uint8_t tofConfirm = TOF_CONFIRM;
  int8_t searchSpin = SEARCH_SPIN;
  int8_t searchAdvance = SEARCH_ADVANCE;
  int8_t attackSpeed = ATTACK_SPEED;
};

struct TuningRecord {
  uint32_t magic;
  Tuning tuning;
};

constexpr Tuning TUNING_DEFAULT{};
constexpr uint32_t TUNING_MAGIC = 0x42535432; // 'BST2'

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------
constexpr uint32_t CAL_MAGIC = 0x42533632;   // 'BS62'
constexpr uint32_t ROUTE_MAGIC = 0x42535232; // 'BSR2': BSR1 stored the old 3-leg A
constexpr char NVS_NAMESPACE[] = "bottlesumo";

// Calibration is a gate: an uncalibrated robot refuses a match start on
// purpose. Flip this only for a bench session.
constexpr bool REQUIRE_CALIBRATION = true;

} // namespace bs
