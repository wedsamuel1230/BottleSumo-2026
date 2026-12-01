// rules.h — pure IR edge rules. No Arduino dependency, so the host test
// (tests/bottlesumo-2026-rules-test.cpp) can exercise them.
//
// Bit order is fixed by PIN_IR and the web page:
//   bit0 = FL (GP4 front-left)   bit1 = FR (GP1 front-right)
//   bit2 = RL (GP5 rear-left)    bit3 = RR (GP2 rear-right)
// A set bit means that sensor sees the edge (ADC on the void side of its
// threshold). Operator labels: A0 = RL, A1 = FL, A2 = FR, A3 = RR.
//
// Escape has two layers:
//   1. A single row of sensors (front only, or rear only) first moves
//      straight: the front row backs off, the rear row drives forward. That
//      move is latched when Escape starts, runs for ESCAPE_STRAIGHT_MS, and
//      ends early only when the opposite row sees the edge.
//   2. Everything else — side pairs, diagonals, 3+ stop — is the stateless
//      table. After the straight move the robot pivots away from the last
//      side at ESCAPE_ROTATE_PWM.
#pragma once
#include <stdint.h>
#include "config.h"

namespace bs {

inline uint8_t popcount8(uint8_t v) {
  uint8_t n = 0;
  while (v) {
    n = uint8_t(n + (v & 1u));
    v >>= 1;
  }
  return n;
}

// Three or more channels off the table: stop the round, do not escape.
inline bool edgeFails(uint8_t bits) { return popcount8(bits) >= 3; }

struct Reaction { int8_t left; int8_t right; };

// ---------------------------------------------------------------------------
// Stateless edge reactions (operator table, in PIN_IR bit order)
// ---------------------------------------------------------------------------
// Percent of full duty; positive drives that wheel forward. A right turn is
// left wheel forward + right wheel backward; a left turn is the mirror.
//   0b0000 clear               forward 70
//   0b0001 FL                  turn right 35
//   0b0010 FR                  turn left 35
//   0b0100 RL                  turn right 35
//   0b1000 RR                  turn left 35
//   0b0011 FL+FR               backward 70
//   0b1100 RL+RR               forward 70
//   0b0101 FL+RL (left side)   back, arc right 55/20
//   0b1010 FR+RR (right side)  back, arc left 20/55
//   0b0110 RL+FR               slight right 40/20
//   0b1001 FL+RR               slight left 20/40
//   anything with 3+ bits      stop
inline Reaction reactionFor(uint8_t bits) {
  switch (bits & 0x0F) {
    case 0x0: return {EDGE_FORWARD, EDGE_FORWARD};
    case 0x1: return {EDGE_TURN_30, -EDGE_TURN_30};        // FL
    case 0x2: return {-EDGE_TURN_30, EDGE_TURN_30};        // FR
    case 0x3: return {-EDGE_BACKWARD, -EDGE_BACKWARD};     // front pair
    case 0x4: return {EDGE_TURN_30, -EDGE_TURN_30};        // RL
    case 0x8: return {-EDGE_TURN_30, EDGE_TURN_30};        // RR
    case 0xC: return {EDGE_FORWARD, EDGE_FORWARD};         // rear pair
    case 0x5: return {-EDGE_ARC_FAST, -EDGE_ARC_SLOW};      // left side: arc right
    case 0xA: return {-EDGE_ARC_SLOW, -EDGE_ARC_FAST};      // right side: arc left
    case 0x6: return {EDGE_SLIGHT_FAST, EDGE_SLIGHT_SLOW}; // RL + FR
    case 0x9: return {EDGE_SLIGHT_SLOW, EDGE_SLIGHT_FAST}; // FL + RR
    default:  return {0, 0};                               // 3+ sensors
  }
}

// ---------------------------------------------------------------------------
// Staged escape: straight first, then pivot away
// ---------------------------------------------------------------------------
inline bool edgeFrontOnly(uint8_t bits) {
  return (bits & 0x03u) != 0 && (bits & 0x0Cu) == 0;
}
inline bool edgeRearOnly(uint8_t bits) {
  return (bits & 0x0Cu) != 0 && (bits & 0x03u) == 0;
}
inline bool edgeOneRow(uint8_t bits) {
  return edgeFrontOnly(bits) || edgeRearOnly(bits);
}

// The straight move latched at Escape entry.
enum class StraightMove : uint8_t { None, Backward, Forward };

inline StraightMove straightMoveFor(uint8_t bits) {
  if (edgeFrontOnly(bits)) return StraightMove::Backward;
  if (edgeRearOnly(bits)) return StraightMove::Forward;
  return StraightMove::None;
}

// Which way to pivot away from the edge. A left-side bit means turn right
// (+1); a right-side bit means turn left (-1). A symmetric pair keeps the
// fallback: the last direction, or the current search spin.
inline int8_t pivotDirection(uint8_t bits, int8_t fallback) {
  const bool left = (bits & 0x05u) != 0;  // FL or RL
  const bool right = (bits & 0x0Au) != 0; // FR or RR
  if (left != right) return left ? int8_t(1) : int8_t(-1);
  return fallback;
}

enum class EscapeStage : uint8_t { None, Straight, Pivot, Table };
struct EscapeStep {
  EscapeStage stage;
  Reaction cmd;
};

// One Escape tick, pure. `straight` is the move latched at Escape entry,
// `turn` is the pivot side latched at the same moment, and `elapsedMs` counts
// from that entry. Later bit changes must not flip the manoeuvre.
//   Straight — the latched front/rear move is still due
//   Pivot    — a single row still sees the edge: turn away from it
//   Table    — side pairs, diagonals and mixed rows: stateless reaction
//   None     — nothing visible and no straight move left; the caller finishes
//              the pivot-away timer and then returns to Search
inline EscapeStep escapeStep(StraightMove straight, uint8_t bits,
                             uint32_t elapsedMs, int8_t turn) {
  if (straight != StraightMove::None && elapsedMs < ESCAPE_STRAIGHT_MS) {
    // Never reverse the rear (or front) row over the far edge: a bit on the
    // opposite row ends the straight move immediately.
    const uint8_t oppositeRow = straight == StraightMove::Backward ? 0x0Cu : 0x03u;
    if ((bits & oppositeRow) == 0) {
      // Run to the end even when our own row has already cleared.
      const int8_t duty = straight == StraightMove::Backward ? -EDGE_BACKWARD
                                                             : EDGE_FORWARD;
      return {EscapeStage::Straight, {duty, duty}};
    }
  }
  if (edgeOneRow(bits)) {
    const int8_t side = turn != 0 ? turn : pivotDirection(bits, 0);
    return {EscapeStage::Pivot,
            {int8_t(side * ESCAPE_ROTATE_PWM), int8_t(-side * ESCAPE_ROTATE_PWM)}};
  }
  if (bits == 0) return {EscapeStage::None, {0, 0}};
  return {EscapeStage::Table, reactionFor(bits)};
}

} // namespace bs
