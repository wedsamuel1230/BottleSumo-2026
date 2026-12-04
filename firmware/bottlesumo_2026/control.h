// control.h — the one manager for the match: explicit states, one tick loop.
#pragma once
#include <stdint.h>
#include "config.h"

namespace bs {

enum class State : uint8_t {
  Init = 0,
  Idle,
  Debug,
  StartDelay,
  Route,
  Search,
  Attack,
  Escape,
  Hold,
  RoundEnd,
};

enum class Division : uint8_t { None = 0, A, B };

const char *stateName(State state);
const char *divisionName(Division division);

// Copy for the web layer. Written by the control task, read by the network
// task, so every field is plain data.
struct Snapshot {
  State state = State::Init;
  Division division = Division::None;
  uint32_t stateMs = 0;
  uint32_t roundMs = 0;
  uint8_t edges = 0;
  uint16_t ir[4] = {};
  uint16_t threshold[4] = {};
  uint16_t autoThreshold[4] = {};
  uint8_t manualMask = 0;
  uint8_t manualHigh = 0;
  RouteConfig routes[2] = {};
  Tuning tuning = {};    // runtime-editable match and ToF parameters
  uint32_t forwardMs = 0; // 100 %-equivalent forward time this round
  uint32_t forwardCm = 0; // estimate, FORWARD_MM_PER_S
  uint16_t tofMm = 0;
  bool tofFresh = false;
  bool calibrated = false;
  bool tofOk = false;
  int8_t calibrationProgress = -1; // 0..100 while capturing
  bool inhibited = false;
  uint16_t controlMaxUs = 0;
  uint32_t controlMisses = 0;
  char event[24] = "boot";
};

enum class CommandKind : uint8_t {
  StartA,
  StartB,
  Stop,
  DebugEnter,
  DebugExit,
  Drive, // Debug only: left/right percent, refreshed as a dead-man lease
  CalibrateFloor,
  CalibrateVoid,
  Manual,
  ClearManual,
  RouteSet,
  RouteReset,
  TuningSet,
};

struct Command {
  CommandKind kind = CommandKind::Stop;
  uint8_t channel = 0;
  uint16_t value = 0;
  bool high = true;
  int8_t left = 0;
  int8_t right = 0;
  uint8_t routeDiv = 0; // 0 = A, 1 = B
  RouteConfig route = {};
  Tuning tuning = {};
};

void controlBegin();
void controlPost(const Command &command);
void controlTofSample(uint16_t mm, uint32_t at);
Snapshot controlSnapshot();
Tuning controlTuning(); // copy of the live parameters for the ToF task
void controlSetInhibited(bool inhibited);
void controlTask(void *arg);

} // namespace bs
