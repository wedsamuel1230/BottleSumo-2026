# BottleSumo 2026 — headless simulator

Runs the **unmodified** `firmware/bottlesumo_2026/control.cpp` on a deterministic
clock against a 2-D world (75×182 cm boards, bottle on the joint line, four QRE
corners, one centre ToF). The goal is to reproduce the firmware's real decisions,
including its bugs, not to model a clean version.

## Run

```sh
make -C sim            # build
make -C sim test       # all scenarios + determinism + report + golden hashes
./sim/build/bottlesumo-sim --scenario S1 --trace sim/out/S1.csv --metrics sim/out/S1.json
open sim/out/REPORT.html
```

Scenarios: `S1 S2` route A/B on the real arena; `S3 S4` mirrored start; `S5A S5B`
open-loop kinematics; `S6` route ignores the ToF; `S7` real target closes to
≤350 mm before Attack; `S8 S9` empty ToF window still attacks; `S10` 25 % ToF
dropout flapping; `S11` ToF failure → Hold; `S12` Escape → Search → Attack;
`S13 S14 S15` staged escape commands (back / forward / arc); `S16` 3+ edges →
round end; `S17` route A overruns the arena; `S19` joint seam false escape.

## Architecture

- One host thread. `vTaskDelayUntil` is the tick boundary: integrate the last
  command over 5 ms, advance the virtual clock, run the 40 ms ToF pipeline.
- `control.cpp` is compiled as-is against `sim/stubs/` (Arduino, Preferences,
  FreeRTOS queue/task) and linked with `sim/src/{host_shim,firmware_robot,world}.cpp`.
  `robot.cpp`, `net.cpp` and the `.ino` are not linked.
- Epoch is 30 000 ms so `roundStart != 0`; with a 0-based clock the firmware's
  round timeout is silently disabled.
- One scenario per process: firmware state is process-global.

## Geometry

`geometry/robot_geometry.json` is produced by `make -C sim geometry` from
`/Users/wed/Downloads/robot-bottlesumo.stl` (ASCII, sha256 pinned). Body frame:
`+x` forward, `+y` left. Key numbers: bbox 209.03×175.00×71.97 mm, wheels
r≈35.98 mm, track 189.03 mm, QRE at body (±76, ±87.5), ToF at body (56, 0).

The CAD tessellates only two QRE modules and no casters; sensor positions and
the bit order must be confirmed on the real robot before trusting escape
conclusions.

## Findings (evidence, not opinion)

- **H1 (fixed)**: the firmware no longer publishes invalid/no-target samples, and
  Search/Attack require a value inside the ToF window. An empty arena stays in
  Search, and a real target still triggers Attack at ≤350 mm (S8/S9 vs S7).
- **H2**: Hold is reachable once the valid stream stops for >250 ms; a close
  last target enters Hold (S7/S11).
- **H3 (fixed)**: `enterSearch` no longer restarts the advance when returning
  from Attack; after a target loss the search reaches its spin phase (S10).
- **H4 (fixed)**: an escape into Search no longer re-enters Attack on an empty
  window (S12).
- **H5**: Route ignores the ToF entirely; a bottle 300 mm ahead does not
  interrupt the route (S6).
- **H6**: 3+ edge bits end the round, they do not escape (S16).
- **Staged escape** is bit-exact in the loop: front pair backs 70/70 (S13), rear
  pair drives 70/70 (S14), side pair arcs 55/20 (S15); route A overruns the
  arena at ≈7.5 s and escapes (S17).
- **Search flapping**: a 25 % ToF dropout alternates Attack (0) with Search
  (>400 mm) every 80 ms; Search restarts its 3.5 s advance each time, so the
  spin phase never runs (S10).
- **Seam risk**: with the joint tape reading as void, route A fires a false
  escape at ≈4.0 s while crossing the seam (S19) — tape reflectance must be
  measured before trusting mid-field edge events.
- The default route A (`95,100,3000`, `100,70,3000`, `100,100,300`) completes at
  7.3 s and ends near (158, −426) heading −97.7°; route B completes at 6.3 s and
  ends 627 mm from the bottle. The earlier A table drove off the table at ≈7.5 s.

## Omissions and what to measure

Not modelled: tipping, wheel slip, motor current, battery sag, opponent robots,
ToF crosstalk, tape seam reflectance. Before trusting absolute numbers, measure
on the robot: wheel radius/track and width, the four QRE optical centres and bit
order/polarity, ToF face/yaw/FoV and no-target behaviour, `V100`/coast, bottle
diameter/mass/friction, arena offset and start pose.
