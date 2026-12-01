```
FINAL PLAN — BottleSumo 2026 host simulator (branch codex/robot-sim, all work under sim/)

1. CODE-REUSE CONTRACT
======================
DECISION: keep (b) — compile unmodified control.cpp, rules.cpp (if separate TU), edge.cpp against host stubs.
Do NOT link robot.cpp, net.cpp, .ino. The sim implements robot.h in sim/robot_sim.cpp.

Interface the sim drives (from control.h / robot.h):
  controlBegin(), controlPost(...)            — scenario/teleop commands
  controlTofSample(uint16_t mm, uint32_t ms)  — the exact call the .ino makes (.ino:37 analogue)
  controlSnapshot(state) at 1 kHz             — trace capture, no feedback into control
  controlTask ticks at 5 ms via vTaskDelayUntil stub; sim clock is the only clock.
  Edge bits flow through edge.h: sim supplies RAW 12-bit QRE ADC only; calibration,
  hysteresis, debounce live in the unmodified edge.cpp. Manual calibration installed by
  posting four CommandKind::Manual (value 2048, mode high) before Start so calibrated() holds.

Minimal stub list (sim/arduino_stubs.h + .cpp):
  - vTaskDelayUntil / vTaskDelay / xTaskGetTickCount  → deterministic ms counter, integer only
  - millis(), micros(), delay()
  - FreeRTOS queue/mutex shims (only if control.cpp uses them; otherwise omit)
  - Preferences (no-op; controlBegin default config path)
  - Serial (printf to trace log)
  - Arduino types: uint8/16/32, bool, min/max/abs/constrain
Nothing else. If control.cpp pulls a symbol not on this list, add the narrowest stub, never edit firmware.

Equivalence/oracle risk:
  - Control logic is bit-identical by construction (same source). Residual risk is (i) stub
    semantics (timing macros, integer overflow widths — pin int=32-bit host int; Arduino int is
    16-bit on AVR but this target is ESP32 → 32-bit, so host matches), and (ii) the call sites in
    .ino that the sim must reproduce (ToF cadence 33 ms, 5 ms control tick, edge read points).
  - Gate: a compile-time static_assert set on tick constants, plus the kinematics oracle (below)
    that cross-checks the sim's motion model, not the firmware.

2. HYPOTHESIS VERDICTS
======================
H1 CONFIRM (must-prove). robot.cpp:261-264 sets mm=0 on invalid/no-target yet tofService()
   returns true → .ino:37 calls controlTofSample(0, now) → control.cpp:312 `fresh && tofMm<=350`
   is satisfied by 0 → Search→Attack on empty arena; tickAttack then drives 100/100 (0>400 false).
   Oracle: scenario with valid=false, mm=0 every 33 ms → trace shows MODE_ATTACK with 100/100
   commanded from the first controlTofSample, no bottle. Observable: mode transitions + motor
   command in snapshot at the tick of first zero sample.
H2 CONFIRM, contingent on H1. control.cpp:341-345 exits Attack only on !fresh. With the ToF
   healthy and reporting 0-fresh, Hold is unreachable; the robot drives 100/100 until an edge
   triggers Escape. Oracle: same scenario as H1 — attack persists > Hold timeout, no Hold entry.
H3 CONFIRM. enterSearch (control.cpp:234-238) resets advancing=true and phase clock → every
   Attack→Search re-enters a 3.5 s ADVANCE (straight line) rather than resuming the spin cycle.
   Compounding with H1/H4: Escape→Search(advance)→Attack(0 mm)→… robot tends to re-drive
   toward the same edge. Oracle: repeated Escape cycles in trace all begin with straight advance.
H4 CONFIRM. control.cpp:300 enterSearch("edge clear") → with a live zero-reading ToF, Attack
   re-entered next tick (5-10 ms). Observable: timestamp delta between ESCAPE exit and ATTACK
   entry in snapshot ≤ 2 ticks.
H5 CONFIRM. tickRoute (control.cpp:355-385) never reads tofMm — routes run blind to the bottle.
   Observable: route trace identical with and without bottle until route completes.
H6 CONFIRM as stated: handleEdgeGuard (control.cpp:403-410) treats ≥3 bits as RoundEnd. This is
   a design judgement, not a bug — sim must document it, not "fix" it. Observable: 3-sensor
   activation snapshot shows mode ROUNDED/stop, not ESCAPE.

The simulator must ORACLE H1, H2, H4 with zero-mm no-target ToF (the causal chain of the
"Attack/Search oddity"), and H3 in a scenario with repeated escapes. H5, H6 are confirmed by
code reading; sim scenarios demonstrate them incidentally.

3. GEOMETRY / SENSOR MODEL
=========================
Accept with two corrections/notes:
  - Body frame mapping body_x = -cad_y, body_y = cad_x is a pure rotation; forward +x is correct
    given CAD forward = -Y. Left-hand check: cad (0,-56) ToF → body (56, 0): ToF is at the FRONT,
    good. QRE cad (±87.5, ±77.3): with the mapping, (87.5,-77.3)→body(77.3,87.5)=front-right,
    (-87.5,-77.3)→(77.3,-87.5) front-left, (87.5,77.3)→(-77.3,87.5) rear-right, etc. Four
    corner sensors, consistent.
  - Wheel r≈36 mm at FORWARD_MM_PER_S=250@100% gives ω≈250/36≈6.94 rad/s ≈ 66.3 RPM at 100%.
    Verify against 28GP-2838 + gear data before trusting speed scaling in non-100% regimes;
    the sim uses linear % scaling (smallest adequate design) but must flag it as a risk.
  - Track 189 mm: spin-in-place rate at 50% = 0.5·250/94.5 mm/s per side ≈ 1.32 rad/s ≈ 75.8°/s.
    Spin phase 2500 ms ≈ 189° — nearly a half-turn per spin, direction alternating. This explains
    observed Search geometry; put it in the metrics artifact.

Motion model (deterministic, no physics): differential drive with per-wheel speed =
pct/100 · 250 mm/s, straight when pct equal; spin-in-place when ±; forward_kinematics integer-ms
step. Wheel slip ignored; 1 mm/0.01° analytic oracle for the kinematics-only scenario.

Edge sensor model: four QRE points at body coords above; raw ADC = f(over white/tape/seam).
Model: tape reflectance → low ADC (~300), white board → high (~2500), board SEAM along the
joint line modeled as a 5 mm white stripe (or actual measured seam width) crossing the joint.
Debounce/hysteresis handled by unmodified edge.h; sim emits ADC per sensor each tick.

ToF model: cone from body (56,0) — actually use CAD (0,-56) → body (56,0), height 52.5 mm,
±12.5° half-angle (25° FOV, VL53L0X typical — MEASURE). Ray vs bottle cylinder r=55 mm,
h=216 mm, upright on joint line. Return nearest hit mm clamped to 1200; no hit → valid=0/mm=0
(reproducing H1 faithfully — the sim must NOT "fix" the firmware quirk).
Dropout: N% of samples converted to no-target. Seed fixed per scenario.

Arena: 1820×750 mm (x along long edge 0..1820, y 0..750); joint line at x=910, senior offset
parameterized as dx in [−250,+250]; bottle center on joint line, upright, static. Robot pose =
body frame origin at ground center. White edge tape strips of competition width on perimeter
(per arena-layout.png — MEASURE tape width/position before trusting escape geometry).

MUST MEASURE ON REAL ROBOT before trusting conclusions:
  a) Edge tape ADC values (white/tape/seam) and the actual tape width/placement on our board.
  b) Real speed at 100/70/50% (linearity of pct→mm/s), spin rate at ±50%.
  c) ToF FOV half-angle and min range behaviour in mm, plus whether VL53L0X no-target truly
     yields the robot.cpp:261-264 zero/true pattern on this driver.
  d) Senior-offset actual value for the joined-board layout (or confirm announced per-round).

4. MINIMUM SCENARIO SET
=======================
Required (pass/fail observable per scenario, all as machine-checkable assertions on snapshot):
  S0  smoke: Start, 5 s idle, Stop → no crash, modes legal, 200 Hz ticks exactly.
  S1  kinematics-only (motorCommand replayed, control bypassed): analytic vs sim pose,
      |Δ|<1 mm, |Δθ|<0.01° per step and end-to-end.
  S2  Route A, empty arena, bottle absent: completes legs
      {100,100,1500},{100,70,3500},{100,100,3500} then Search; asserts H5 by ALSO running
      S3 with bottle on joint line → identical trace until route end.
  S3  Route B, empty arena: legs {100,100,1500},{100,-100,300},{100,100,3500} (the 300 ms
      −100 pivot) then Search.
  S4  No-target ToF attack bug (ORACLE for H1/H2): after route, no-target zero-fresh samples
      → within 2 ticks of first controlTofSample(0,·) mode==ATTACK, cmd==100/100, and Hold
      never entered while fresh persists; Attack persists ≥5 s. PROVES the oddity.
  S5  Escape→Search→Attack loop (ORACLE for H3/H4): S4 plus edge tape; robot escapes, and
      trace asserts (i) every enterSearch starts advancing for 3500 ms, (ii) Escape-exit→
      Attack-entry delta ≤2 ticks when ToF reads 0, (iii) net motion drifts toward same edge.
  S6  Bottle at 950 mm on joint line, ToF valid: Search→Attack on real target, Attack cmd
      100/100 while fresh&≤400, Hold entered when ToF goes stale → asserts the INTENDED
      behaviour differs from H1 (contrast case).
  S7  Determinism: run S5 twice + hash (pose@1 Hz, mode, cmd, adc, tof) → identical 32-bit
      FNV hash; also cross-platform note (only guaranteed on this host).
  S8  Tape seam during Route A: QRE over seam does NOT trigger escape mid-route (calibrated
      threshold with seam ADC above tape threshold) — or documents that it does.
Optional (keep if cheap, else cut): ToF dropout 30% (only if H1's driver behavior uncertain),
front-row/rear-row/side-pair/3+ escape variants (reduce to the 3+ case = H6 demo, plus one
front-pair case already covered by S5), route overrun (edge during route → RouteEnd vs Escape
question — actually REQUIRED if route legs can reach tape at 2.5 s×250 mm/s ≈ 625 mm+3.5 s×
175 mm/s: run S2 with realistic tape distance; if unreachable from start corner, optional).

5. IMPLEMENTATION SLICES
=========================
Slice 1 — harness + kinematics (sim/arduino_stubs.{h,cpp}, sim/robot_sim.cpp,
  sim/kinematics.{h,cpp}, sim/robot.h-shim, sim/Makefile, sim/main.cpp skeleton).
  Build:  cd sim && make            (g++ -std=c++17 -I../firmware/bottlesumo_2026
        ../firmware/bottlesumo_2026/control.cpp edge.cpp rules.cpp robot_sim.cpp arduino_stubs.cpp)
  Run:    ./bottlesumo_sim --scenario S1
  GATE: S1 analytic oracle passes (1 mm / 0.01°), S0 runs 5 s with exactly 1000 ticks/5 s.

Slice 2 — arena/bottle/sensor models + control loop + traces
  (sim/arena.{h,cpp}, sim/tof_model.{h,cpp}, sim/edge_adc.{h,cpp}, sim/trace.{h,cpp},
  sim/scenarios.cpp).
  Run: ./bottlesumo_sim --scenario S2 --trace out/routeA.jsonl
  GATE: S2, S3 traces show exact leg durations (1500/3500/3500 and 1500/300/3500 ms ±1 tick)
        and S2≡S3-prefix assert for H5 (S3 vs S2-with-bottle identical prefix).

Slice 3 — hypothesis oracles + determinism + metrics artifact
  (sim/oracle.cpp, sim/hash.cpp, out/REPORT.md generated by ./bottlesumo_sim --report).
  Run: ./bottlesumo_sim --oracle S4 S5 S6 S8 && ./bottlesumo_sim --determinism S5
  GATE: all oracles assert PASS; determinism hash identical across two runs of S5; the
        artifact out/REPORT.md contains per-scenario mode timeline, transition timestamps,
        H1-H6 verdict table, wheel-rate geometry numbers (66 RPM, 75.8°/s spin) with
        the Escape→Search→Attack loop diagram for the Attack/Search oddity write-up.

6. RISKS / UNKNOWNS
===================
  R1 pct→speed nonlinearity (sim assumes linear). Evidence: 100/70/50% measured runs on the
     real robot (slice-3 report flags which conclusions depend on it: mostly route distances).
  R2 QRE ADC model (threshold constants vs real tape/white/seam). Evidence: measure (a);
     S8 passes with measured values. Until then H-escape geometry conclusions are provisional.
  R3 ToF no-target behaviour assumed as in robot.cpp:261-264; if the real driver actually
     returns valid=false handled elsewhere, H1 collapses. Evidence: bench log of
     VL53L0X with no target showing what controlTofSample actually receives.
  R4 Stub timing semantics: vTaskDelayUntil handshake could reorder vs real RTOS (control
     frozen mid-tick is the conservative choice). Evidence: tick-count audit in S0
     (exactly N ticks per wall-ms) and code reading of .ino task loop.
  R5 Integer width / overflow differences host vs ESP32. Evidence: both 32-bit; static_assert
     sizeof(int)==4 in the harness; routes bounded < 2^31 ms.
  R6 Senior board offset changes bottle/edge geometry per round. Evidence: parameterize
     arena offset dx; conclusions stated for dx=0 with a sensitivity row in REPORT.md.
  R7 Firmware drift: sim compiles firmware at a pinned commit; any control.cpp edit invalidates
     oracles. Evidence: record firmware git hash into REPORT.md at build time.

```