# Final plan — headless BottleSumo 2026 simulator

Evidence read: `agent://SimPlanner`; `firmware/bottlesumo_2026/{config.h,control.cpp,control.h,robot.cpp,robot.h,edge.h,rules.h,bottlesumo_2026.ino,timing.h}`; `docs/competition/table-sumo-rules-2026.md`; `docs/images/competition/arena-layout.png`; `tests/bottlesumo-2026-rules-test.cpp`; `tests/arduino-stubs/Arduino.h`; STL `/Users/wed/Downloads/robot-bottlesumo.stl` (sha256 `f642cb1b8c2f359e…`, 178 MB ASCII), re-measured here.

## 0. Verdicts

- **Control kernel: confirm (b)** — link the unmodified `control.cpp`. Reject (a) for these sessions; reject (c).
- **Implementation of (b): overrule the draft's two-thread lockstep.** One host thread; `vTaskDelayUntil` *is* the tick boundary.
- **Build: overrule CMake → a 15-line `sim/Makefile`.** The root `CMakeLists.txt` is the archived ESP-IDF project; it must not be involved.
- **H1–H6: all six confirmed**, but H2/H4 timing and three geometry numbers need correction. H1 is a code fact, not a hypothesis; only its real-robot firing rate is open.
- **The single most important consequence:** after the route, if nothing is in the ToF window, the robot enters Attack and *never leaves* (0 is not `>400`); it charges straight until an edge or the 120 s timeout. Both routes from the nominal start end >600 mm from the bottle, so A/B is decided by the route-end pose, not by Search.

## 1. Code-reuse contract — (b), single-threaded

**Why overrule the threading, in one paragraph:** `control.cpp` has exactly one blocking point (`vTaskDelayUntil`, `control.cpp:758`) and one shared-data entry (`controlTofSample`). A second thread, mutex, condition variable, 2 s watchdog and cross-thread `SensorFrame`/`ActuatorFrame` buy nothing that a tick hook inside the shim does not, and they add the only real nondeterminism in the system. With a single thread, the hook advances the clock, integrates 5 ms and runs the ToF pipeline at the moment the firmware yields; every run is reproducible by construction, and no lock order exists to get wrong. Keep the draft's choice of file (b); drop its scheduler design and its frame structs.

Active-set decision: reading `/api/status` is irrelevant here; the ticket is the plan itself.

### 1.1 Interface (already declared in the firmware headers)

Sim implements the hardware side of `robot.h` (`robot.h:9-20`), only what `control.cpp` references:
`robotStop()`, `motorCommand(int8_t,int8_t,uint32_t)`, `robotReapply()`, `robotForwardMs()`, `robotForwardCm()`, `robotResetForward()`, `irRead(uint16_t[4])`, `tofHealthy()`. `robotBegin/tofBegin/tofService/tofError` are unused by `control.cpp` — do not define them.

Sim calls the public side of `control.h`: `controlBegin()`, `controlPost(const Command&)`, `controlTofSample(mm,at)`, `controlSnapshot()`, `controlTask(nullptr)`, `controlSetInhibited()`.

Flow (one process, one scenario):
```
epoch = 30000; clock = epoch;            // NOT 0 — see 1.3
prefs empty → defaults; controlBegin();
post Manual×4 (2048, high=true) then StartA/StartB;
try { controlTask(nullptr); } catch (const SimFinished&) {}   // hook throws at run end
```
Tick hook (in `vTaskDelayUntil`): apply the tick's last motor command → integrate `[T,T+5)` → `clock = T+5` → run the ToF cycle → if `ticks == limit` write artifacts and throw `SimFinished`. Sensor reads (`irRead`) evaluate the pose at the *current* clock, i.e. the start of the next tick, matching the firmware's read-at-tick-start. The ToF publishes at the boundary; the next tick sees it (≤5 ms phase, logged, irrelevant at 40 ms cadence).

### 1.2 Stub list (new, under `sim/stubs/`)

| File | Contents |
|---|---|
| `Arduino.h` | `millis`/`micros` (frozen read from `sim::clock`), `digitalRead`→LOW, `HIGH/LOW/INPUT/OUTPUT`, `portMUX_TYPE` + `portENTER/EXIT_CRITICAL` no-ops + `portMUX_INITIALIZER_UNLOCKED 0`, `Serial{printf,println,available→0,read}` appending `"<t> <text>"` to the transition log |
| `Preferences.h` | `class Preferences{begin,end; getBytes→0; putBytes→0}` (defaults every run) |
| `freertos/FreeRTOS.h` | `TickType_t`, `pdMS_TO_TICKS(x)=x`, `pdTRUE/pdFALSE`, `xTaskGetTickCount→0` |
| `freertos/queue.h` | `QueueHandle_t`, 8×`Command` ring: `xQueueCreate/xQueueSend/xQueueReceive` non-blocking |
| `freertos/task.h` | `vTaskDelayUntil(TickType_t*,TickType_t)` → `sim::tickBoundary()` |
| `src/host_shim.cpp` | clock, transition log, queue, `bs::TaskTiming g_controlTiming` definition (`timing.h:13`) |

Do **not** reuse `tests/arduino-stubs`: `Arduino.h:21` advances `millis()` when `advanceMillis`, and `FakeSerial::println/printf` increment `clockMs`; `control.cpp` logs on every `change()` (`control.cpp:121`) and every 500 ms in Route (`control.cpp:382`), so any reuse corrupts time. Its `Preferences` is also not this API.

Compile `control.cpp` with `-std=c++17 -O2 -ffp-contract=off -Wno-error`; compile `sim/**` with `-Wall -Wextra -Werror`.

### 1.3 Two harness traps the draft misses (must be in Slice 1 tests)

1. **`roundStart == 0` disables the round timeout.** `enterStartDelay` sets `m.roundStart = millis()` (`control.cpp:224`), and the timeout guard is `if (matchState() && m.roundStart && …)` (`control.cpp:748`). A virtual clock starting at 0 makes `roundStart=0` → no 120 s timeout, and `snap.roundMs` stays 0. Start the clock at a nonzero epoch (30 000 ms) and report trace time as `clock-epoch`.
2. **Firmware state is process-global.** `Machine m` (`control.cpp:113`) is not reset by `controlBegin()` (it only reloads cal/routes and sets `Idle`), and `tickRoute`'s `static uint32_t lastLog` (`control.cpp:379`) persists. **One scenario per process**; the golden/determinism tests must `exec` the binary, never call the API twice.

## 2. The six hypotheses vs the code

| # | Verdict | Evidence and exact reading |
|---|---|---|
| **H1** invalid ToF → 0 → Attack | **Confirmed; root cause** | `robot.cpp:261-265`: `valid = status==11 && 35..900`; `tofHits` reset on invalid; `tofLast = hits>=2 ? value : 0`; `mm = tofLast`; **`return true`**. `.ino:37` publishes it. `control.cpp:312` `fresh && m.tofMm <= 350` → Attack. In Attack `0 > 400` is false (`:338`) → keeps attacking. Also: a *valid* sample with `hits==1` publishes 0, so every re-acquisition injects one 0. Corollary: with nothing visible, Attack is a latched straight charge until edge/timeout. |
| **H2** Hold unreachable | **Confirmed**, sharper condition | Hold only under `!fresh` (`control.cpp:342-345`); `freshToF` (`:129`) is satisfied by *any* published sample, and invalid samples are published every ~40 ms. `:348` also overwrites `lastTargetMm` with 0 each invalid tick. Hold requires: the ToF **stops publishing entirely** for >250 ms *and* the last published value was 1–150 mm. |
| **H3** Search always advances | **Confirmed**, broader | `enterSearch` sets `advancing=true; phaseSince=now` (`:234-238`); spin only after 3 500 ms continuous advance (`:317-333`). Every Attack→Search resets it. With 0/valid flapping the period is 40–80 ms, so the spin phase is never reached. |
| **H4** Escape→Search→Attack | **Confirmed**, timing corrected | `tickEscape` ends `enterSearch("edge clear")` (`:300`); next tick `:312` attacks if `tofMm=0`. The *whole* sequence spans ≥390 ms (straight ≤700 ms, `ESCAPE_ROTATE_MS`=350); only the Search→Attack step is 5 ms. Record `escape_to_search_ms` and `search_to_attack_ms` separately. |
| **H5** Route ignores ToF | **Confirmed** | `tickRoute` (`:358-385`) reads only segment time; segment 0 is forced 100/100 regardless of the table (`:374-375`). Preemption is only `handleEdgeGuard` (`:403-413`) and the timeout (`:748`). |
| **H6** 3+ = round end | **Confirmed** | `handleEdgeGuard` → `edgeFails` → `enterRoundEnd("3+ edges")` (`:405-409`); no escape. `matchState()` (`:124-127`) includes StartDelay, Route, Search, Attack, Hold, Escape — so a 3+ bit during the 1 s start delay ends the round too. |

Also confirmed: `REQUIRE_CALIBRATION` (`config.h:145`) is never read in `control.cpp` (only stale binaries match); Start still runs with `"start warn"`.

**Oracle fields the simulator must log (ground truth the firmware cannot see):**
- H1/H2: `tof_truth_mm` and `tof_truth_cause ∈ {no_target, too_close(<35), too_far(>900), blocked, pipeline_failure}`. 0 means both "bottle at contact" and "nothing there"; every H1/H2 conclusion depends on this split.
- H4/S19: `edge_cause ∈ {real_boundary, seam, phantom}`.
- H5: `target_range/bearing` during Route (to prove a visible bottle was ignored).
- H6: `raw_edges` (pre-debounce) alongside `confirmed`, to distinguish a real 3+ from a debounce artefact.
- A/B: `route_aborted_by` (edge / round-end / timeout) vs `route completed`.

## 3. Geometry and sensor model

### 3.1 Re-measured from the STL — accept/correct

| Quantity | Draft | Measured here | Action |
|---|---|---|---|
| bbox | 209.03×175.00×71.97 | 209.029×175.000×71.965; z −9.1968…62.7682 | accept |
| Wheels | x=±94.5, y=0, r≈36 | ground contacts cad x=±94.514, y mean ±0.55 | accept; track 189.03 |
| Wheel radius | 36.0 by fit | `r=(62.7682+9.1968)/2=35.9825`, centre z=26.786 | accept (use 35.98) |
| Wheel width | 17 mm | 20 mm in the z<−0.5 band; not separable from side plates | **measure** |
| QRE | 4× (±87.5, ±77.3, −2.45) | only **two** dense modules, cad (−87.5, −75.8/+76.1), z≈−1.7; +x corners sparse/partial | **correct** to (±87.5, ±76.0), 7.5 mm above ground; treat as parameters |
| ToF | one head, plus "three stalks at ±55" | **one** head, cad (0,−56), top z=52.45; no ±55 geometry | **refute the three-stalk claim**; body (+56,0), 61.7 mm above ground |
| Front face | y=−87.5, x∈[−97.6,97.6] | y=−87.5 only over \|cad x\|≤90; widest ±104.5; rounded corners reach ±99.6 at y≈−80 | **correct** to 180 mm wide |
| ToF→front | 31.5 | 31.5 | accept |
| Diagonal | 272 | 272.6 | accept (<300) |

Body frame: `body_x = −cad_y` (forward), `body_y = cad_x` (left), determinant +1. ToF body `(56,0)`; QRE body `(±76, ±87.5)`; wheels body `(∓0.5, ±94.5)`.

The CAD is **incomplete**: only two QREs are fully tessellated and only two ground-contact patches exist (no casters/skids). Do not derive the support polygon from it. The repo's `3D model/v1/Bottlesumo_V1.stl` (bbox 200×70×225) is a different model — do not use it.

### 3.2 Arena and bottle

- Union of two rounded rectangles: south `x∈[−910,910], y∈[−750,0]`; north `x∈[−910+off,910+off], y∈[0,750]`. The reference image shows a *slide along x of roughly 350–400 mm*, not the draft's −200; make `north_offset_x` a parameter, default −350, and grid it (−300/0/+300 or wider).
- Bottle on the joint line at `bottle_x` (parameter), upright cylinder r=55 (measure). Rules allow a **lying** bottle (`rules-2026.md` §3); add a `bottle_orientation` flag, default upright, one scenario lying.
- Fall = body CoM projection outside the union (2-D; no tip dynamics). Log `min_cog_edge_mm`. Do not use "any part outside" — with a 180 mm front overhang it would declare a fall before physics does.
- Bottle exit: report both centre-out and **base fully out** (the referee's reading), and `front_contact_continuous` for the intentional-push rule.

### 3.3 Must be measured before any number is trusted

Wheel radius/track and **wheel width** (calipers); the **four** QRE optical centres, bit order and polarity (lift each corner, read `/api/status` — the CAD has only two); ToF emitter face, yaw, FoV; `V100`, deadband, spin-up/coast (tape + 240 fps); the actual ground-contact points (paper test); bottle diameter/mass/friction; arena offset, start pose, seam reflectance. Until then the sim answers relative questions only.

### 3.4 Corrected analytic route endpoints (gate values)

`V100=250`, track=189.03, duty mapping `int(pct)*255/100` (so 70 % is **174.51** mm/s, not 175 — the draft's A numbers used 175):

| Route | End x | End y | Heading |
|---|---:|---:|---:|
| A | −750.9 | −1071.2 | −120.70° |
| B | −355.4 | −517.0 | −86.07° |

Route A crosses `y=−750` at ≈2.00 s into leg 3, i.e. **t≈8 000 ms, before route-done at 9 500 ms** (front QREs lead by ~0.35 s). Route B completes at 9 500 ms and ends 627 mm from the bottle at bearing ≈+55°, outside the beam.

## 4. Scenario matrix (S0–S19; **=minimum)

| ID | Pins | Min | Pass / fail observable |
|---|---|---|---|
| S0 smoke-idle | link sanity | ** | state `idle` 2 s; zero motor commands; `calibrated=true` |
| S1 route-a-north | baseline A | ** | exact `start-delay@0, route@1000`; **Escape/t≈7.6–8.0 s before 9 500**; if `route done@9500`, the QRE/arena model is wrong |
| S2 route-b-north | baseline B | ** | `route done@9500`; Search→Attack@9505; edge/fall ≈t=10.1 s |
| S3/S4 mirror | start sensitivity | | same as S1/S2 |
| S5 kinematics | open loop | ** | infinite arena + ToF down; route-end pose within 1 mm/0.01° of §3.4 |
| S6 bottle-at-300 | normal attack | | Attack ≤5 ms after Search; contact; no fall; `contact_face=front` |
| S7 bottle-at-500 | valid far ≠ attack | ** | no Attack while truth >350; first Attack only when truth ≤350 |
| S8 bottle-at-950 | H1 | ** | Attack on the first Search tick; `attack_without_target_ms>0` |
| S9 no-target | H1 + timeout | ** | same as S8; `hold_entries=0`; `search_spin_ticks=0`; round-end `timeout` at exactly 120 000 ms |
| S10 dropout 30 % @500 | H3 | ** | ≥5 Attack↔Search cycles; `search_advance_restarts≥5`; `search_spin_ticks=0` |
| S11 tof-failure | H2 | ** | a) last=120 → Hold exactly once then Search@+3500; b) last=500 → Search `target lost`, Hold=0 |
| S12 edge-during-attack | H4 | ** | `escape_to_search` then `search_to_attack≤5 ms`; total escape ≥390 ms |
| S13 front-row | escape table | | backwards 700 ms unless the opposite row fires; then pivot |
| S14 rear-row | escape table | | forward 700 ms; then pivot |
| S15 side-pair | arc | | 55/20 or 20/55 per `rules.h` |
| S16 three-plus | H6 | | `RoundEnd("3+ edges")`; motors 0; Idle after 3 000 ms |
| S17 route-overrun | A/B | ** | edge event during Route; `route_end.completed=false` |
| S18 determinism | harness | ** | two separate processes, byte-identical `trace.csv` + `metrics.json` |
| S19 tape-seam | false escape | | edge events at the seam; owner interprets; no pass value |

Use a **10 ms `{0,0}` route** (posted via `RouteSet`, accepted by `validRoute`) for S6–S12 so the robot is stationary in Search; segment 0 is forced 100/100 for 2 ticks (~2.5 mm lurch, log it). Define ranges from the **ToF optical origin to the bottle surface**, and log both.

**A/B protocol:** S5 first, then S1/S2 with identical seed, then the 2 starts × 3 bottle-x × 3 offsets × 2 routes grid. Report `route_end` pose, bearing/range to the bottle, whether truth ≤350 at Route exit, time to contact, falls, and `route_aborted_by`. Do not rank A/B on a single nominal layout.

## 5. Implementation slices (all files under `sim/`)

**Slice 1 — kernel + deterministic clock (no geometry).** `sim/Makefile`, `sim/stubs/*`, `sim/src/{host_shim,firmware_robot,main}.cpp`, `sim/include/sim/{clock,scenario}.h`, `sim/tests/{main,test_clock,test_firmware_timeline}.cpp`. Scripted IR=floor and a scripted ToF pipeline (`robot.cpp:261-265` semantics: 0,0,value…).
Gate: `make -C sim -j && make -C sim test` — asserts idle@0, route@1000, search@9500, attack@9505 for 0/300, still Search for 500, round-end exactly at 120 000 ms (epoch trap), and zero drift over 24 000 ticks. `G0`: `c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/bottlesumo_2026 tests/bottlesumo-2026-rules-test.cpp -o /tmp/bs2026-rules && /tmp/bs2026-rules`.

**Slice 2 — world, sensors, minimum matrix.** `sim/tools/extract_geometry.py` (streaming, `--stl`, writes `sim/geometry/robot_geometry.json` incl. STL sha256 and `geometry_version`), `sim/src/{geometry,world,sensors,trace,scenario}.cpp`, `sim/scenarios/*.ini`, `sim/tools/compare.py`, `sim/tests/{test_kinematics,test_geometry,test_qre,test_tof}.cpp`.
Gate: `./sim/build/bottlesumo-sim --scenario sim/scenarios/S1.ini --out sim/out/s1` → 25 000 data rows, finite metrics; S18 via two `exec`s + `cmp`; S7/S8/S9/S11/S12 pass; `G4` route table matches §3.4 within 1 mm. `make -C sim test`.

**Slice 3 — full matrix, goldens, evidence.** Remaining scenarios, `sim/golden/`, `sim/tests/test_golden.cpp` (execs the binary), `sim/tools/replay_serial.py` (parse a captured `state …` log and diff transition times), `sim/tools/summarize.py`, `sim/README.md` with the table, H1–H6 findings, omissions and the measurement checklist.
Gate: all 20 cases; `cmp` goldens; `git diff --check`; `git status --short` shows only `?? sim/…`.

Artifacts per run: `sim/out/<id>/{trace.csv, metrics.json, transitions.txt, stdout.log}`. Trace adds the oracle columns from §2 and a `truth_cause`; metrics adds `fw_sha`, `geom_sha`, `trace_sha256`, `route_aborted_by`, `attack_without_target_ms`, `search_advance_restarts`, `search_spin_ticks`, `escape_to_search_ms`, `search_to_attack_ms`, `min_cog_edge_mm`, `front_contact_continuous`, `round_end_reason`.

## 6. Risks that could invalidate a conclusion

| Risk | Why it matters | Evidence that closes it |
|---|---|---|
| ToF invalid behaviour on the real unit | H1/H2 rest on the unit publishing 0 for no-target; the driver may return status≠11 with a large range (still →0) or a different status | bottle at 950 mm and no target; read `/api/status` `tofMm/tofFresh`; capture 60 s |
| QRE positions/bit order/polarity | the CAD models only two modules; a swapped FL/FR turns Escape the wrong way | lift each corner, record `edges` + `ir[]` |
| `V100`, deadband, coast unmeasured | all route times/endpoints scale; A/B *ranking* is partly invariant, edge outcomes are not | tape 2 m ×3; 10–30 % ramp; 240 fps |
| Arena offset/start unknown | a single-layout "A beats B" claim is meaningless | run the parameter grid, label every result nominal |
| 2-D, no tip, incomplete CAD contact set | falls and escape success are approximated | high-speed video of a real edge escape; paper-test contact points |
| Bottle upright only, r/mass guessed | lying bottle is legal; push distance and exit timing change | calipers/scale; add a lying scenario |
| No opponent | ToF truth may legitimately be the opponent, not the bottle; "attack on nothing" is a lower bound | qualify every H1 statement with `truth_cause`; field log |
| Compiler/libm drift across builds | golden `cmp` is only valid for one binary | pinned `-O2 -ffp-contract=off`, single toolchain, `trace_sha256` recorded |
| `control.cpp` edited mid-run | goldens silently wrong | `fw_sha` in metrics; compile-time break on new APIs |

## 7. Stop conditions

1. `control.cpp` needs an API change to link → stop; re-scope, do not edit firmware.
2. Same seed, separate processes, different trace → fix the harness; no A/B reading.
3. S9 does not show `attack@9505` → the ToF pipeline or the link is wrong.
4. S5 misses §3.4 by >1 mm → fix kinematics/geometry before any behaviour run.
5. QRE/calliper deviation >5 % on wheel radius, track or sensor positions → update the JSON and re-run; do not interpret the old table.