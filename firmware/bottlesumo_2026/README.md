# bottlesumo_2026 — Arduino + FreeRTOS rewrite

Clean rebuild of the competition firmware: the 2025 Pico behaviour, ported to
the ESP32-S3 N16R8 with ArduinoOTA, a bench web page and per-task timing
evidence. The previous 4 000-line firmware stays in `firmware/bottlesumo_arduino`
until this one passes a bench round.

## 1. Tasks and timing budget

`loop()` is empty. Three tasks run on fixed periods with `vTaskDelayUntil()`.

| Task | Core | Prio | Period | WCET budget | Work |
| --- | ---: | ---: | ---: | ---: | --- |
| `control` | 1 | 20 | 5 ms | 1.5 ms | 4×ADC, edge filter, state machine, 2×LEDC |
| `tof` | 1 | 15 | 5 ms poll | 3 ms | one 33 ms VL53L0X measurement at a time |
| `net` | 0 | 3 | 5 ms | 5 ms | HTTP, ArduinoOTA, Wi-Fi retry |
| `loop` | 0 | 1 | — | — | `delay(1000)` only |

Edge reaction worst case: 5 ms sampling + 15 ms debounce + ≤1.5 ms work =
**21.5 ms**, inside the 20–25 ms target. `/api/status` reports each task's
`maxUs` and deadline misses (`*Miss`). The numbers above are budgets until the
bench run records measured values.

OTA flash writes stall the instruction cache for tens of milliseconds. That is
why `controlSetInhibited(true)` stops the motors before the first write and
keeps them stopped for the whole upload.

Measured on 2026-11-22 after the first OTA boot, idle, 11 s uptime:
control 1 092 µs, ToF 1 486 µs, net 1 883 µs, zero deadline misses. Re-measure
during a full round before trusting the headroom.

## 2. State machine

`enum class State` in `control.h`; one function per state in `control.cpp`.

| State | Behaviour | Leaves when |
| --- | --- | --- |
| `Init` | boot only | `controlBegin()` moves to `Idle` |
| `Idle` | motors off; waits for a button or the web | start command |
| `Debug` | web remote drive, 1.5 s dead-man | `/api/debug?on=0`, button, stop |
| `StartDelay` | motors off, 1 000 ms hands-off | timer |
| `Route` | runtime per-division segment table; every leg runs its own left/right exactly as configured | table end, edge |
| `Search` | advance `SEARCH_ADVANCE_MS` ↔ spin `SEARCH_SPIN_MS` | ToF ≤ `TOF_TRIGGER_MM`, edge |
| `Attack` | forward while ToF ≤ `TOF_RELEASE_MM` | target lost/far, edge |
| `Escape` | a single row of sensors moves straight first: front row (FL, FR, FL+FR) backs at `EDGE_BACKWARD`, rear row (RL, RR, RL+RR) drives at `EDGE_FORWARD`, both for `ESCAPE_STRAIGHT_MS`; a bit on the opposite row aborts that move; then always pivots clockwise at `ESCAPE_ROTATE_PWM`; side pairs (FL+RL, FR+RR) back and arc away at `EDGE_ARC_FAST/EDGE_ARC_SLOW`; diagonals use the table; 3+ sensors stop | clear for `max(ESCAPE_CLEAR_MS, ESCAPE_ROTATE_MS)`, or the 2-minute round limit |
| `Hold` | motors off, `HOLD_MS` after a close push | timer |
| `RoundEnd` | stop; 3+ IR channels off the table, 2-minute limit, or stop command | 3 s, then `Idle` |

Priority inside one tick: OTA inhibit > 3+ stop > escape > round timeout >
the current state. Inside Escape, the straight move latched at entry runs for
`ESCAPE_STRAIGHT_MS` even after its own bits clear; a bit on the opposite row
ends it at once. The robot then pivots clockwise — always the same direction,
whichever side sees the edge — at `ESCAPE_ROTATE_PWM`, keeps pivoting while a
single row still sees the edge, and after the bits clear keeps the pivot for
`max(ESCAPE_CLEAR_MS, ESCAPE_ROTATE_MS)` before returning to `Search`. The
2-minute limit still ends the round.

`Route` is a per-division segment table with up to 8 segments. The bench page
shows Route A only. Tap a leg to expand it; any 1–8 legs are tunable there
(left/right percent and a large time stepper at 0.1 s per click), and only one
leg is open at a time. **新增路段** appends `100,100,500`; **移除** deletes that
leg (down to one). **Save** writes NVS and the next start uses it;
**還原預設** restores the array from `config.h`. An unsaved tune shows
**未儲存** and blocks Start, so the page never claims a route the robot is not
running. **匯出設定** downloads `bottlesumo-config.json` with `kind`,
`version`, `savedAt`, `tuning`, `routeA` and `routeB`; **載入設定** validates
and applies such a file (parameters immediately, routes in an editable state).
The route
persists in NVS (`bottlesumo/route`, magic `BSR2`; BSR1 held the old 3-leg A and
is ignored), so `ROUTE_A` / `ROUTE_B` are defaults, not the live table. Edits are
accepted only in `Idle`, `Debug` or `RoundEnd`. Every leg uses its own
left/right, including the first; the default A table is `98,100,200`,
`100,100,3000`, `70,100,3000`, `100,100,300`. The page hides Division B, but
`/api/start?a=2` and the B table still exist.

The page's **前進** row accumulates the 100 %-equivalent time the robot is
commanded forward (both wheels > 0) and estimates centimetres with
`FORWARD_MM_PER_S` (default 250 mm/s). It resets on each start and on entering
Debug; `enterRoundEnd()` also prints the value to Serial. This is a commanded
estimate, not encoder odometry; measure the robot with a tape and set
`FORWARD_MM_PER_S` once. `Search` alternates advance and spin, reversing the
spin direction after each cycle.

## 3. Pins

| Signal | GPIO |
| --- | --- |
| IR FL / FR / RL / RR | 4 / 1 / 5 / 2 |
| Left PWM / DIR | 10 / 11 |
| Right PWM / DIR | 13 / 14 |
| I2C SDA / SCL | 17 / 16 |
| ToF XSHUT (center, address 0x31) | 7 |
| Button A (SW2) / Button B (SW3) | 42 / 41 |
| LEDs | 48, 47 |

`config.h` matches the bench-proven `movement_test` harness: PWM = GPIO10/13
(yellow), DIR = GPIO11/14 (orange), `PWM_ACTIVE_LOW = {true, true}` and
`FORWARD_LEVEL = {true, false}`. PWM is 20 kHz/8-bit through `ledcWrite`, with
an on/off fallback if the attach fails.

## 4. Build

Local build and flash: Arduino IDE, board `BottleSumo 2026 (ESP32-S3 N16R8)`,
FQBN `esp32:esp32:bottlesumo_n16r8`, 16 MB QIO flash, OPI PSRAM, USB CDC on
boot. The installed IDE core is esp32:esp32 **3.3.12**.

CI and pre-commit compile gate (PlatformIO, Arduino-ESP32 3.3.8):

```bash
uv run --frozen --python 3.12 platformio run -d firmware/bottlesumo_2026 -e n16r8
```

Host rules test (no hardware):

```bash
c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/bottlesumo_2026 \
    tests/bottlesumo-2026-rules-test.cpp -o /tmp/bs2026-rules && /tmp/bs2026-rules
```

## 5. First flash, then OTA

First flash over USB:

```bash
arduino-cli compile -b esp32:esp32:bottlesumo_n16r8 --output-dir /tmp/bs2026 \
  firmware/bottlesumo_2026
arduino-cli upload -p /dev/cu.usbmodem* -b esp32:esp32:bottlesumo_n16r8 \
  --input-dir /tmp/bs2026
```

Wi-Fi credentials: copy `wifi_local.h.example` to `wifi_local.h`, or run
`./scripts/make-wifi-header.sh --sketch bottlesumo_2026`. The header is
gitignored; without it the robot runs an AP only.

Every later flash over the LAN (ArduinoOTA, port 3232, password from
`wifi_local.h`):

```bash
arduino-cli upload -p bottlesumo.local -b esp32:esp32:bottlesumo_n16r8 \
  --input-dir /tmp/bs2026 --upload-field password=<ota password>
```

Browser upload: open `http://bottlesumo/`, choose the `.bin`, only in `Idle`.
A browser upload refuses when the robot is not in `Idle`. There is no rollback
self-test, so keep the USB cable and `esptool` available.

Verified on 2026-11-22: `arduino-cli` pushed `2026.1` over ArduinoOTA to
`192.168.128.137`; `/api/status` then reported `"version":"2026.1"`, `idle`,
ToF fresh at 655 mm and Wi-Fi RSSI −47 dBm.

## 6. IR calibration and thresholds

The old failure mode was a hardcoded voltage threshold that no longer matched
the robot. This firmware learns the two clusters instead:

1. Put the robot on the real table, all four sensors over the surface.
2. **Cal floor** on the page (3 s, motors stopped).
3. Support the robot at the same height with all four windows over the drop.
4. **Cal void** (3 s).

Polarity is detected per channel; the threshold is the midpoint and every
channel needs a 300-count gap. A weak calibration does **not** block a start —
it shows `未校準（只警告）`, as requested. A channel can be overridden by hand:
enter a 0–4095 value, pick the trigger side, press **Set**; **Auto** returns the
channel to the captured midpoint. Manual values and both envelopes persist in
NVS (`bottlesumo/cal`, magic `BS62`).

The trigger side is **not** a style choice: `低於閾值` means bit 1 when the ADC
is *below* the value, `高於閾值` means bit 1 when it is *above*. The page shows
the manual value with its side and the captured `auto` midpoint, so a bad
override is visible. A threshold that sits inside the floor's own noise band
(e.g. 80 with a floor of 85) will latch the bit: once confirmed, the 40-count
hysteresis needs the ADC to cross back by 40 counts.

Note the bit order: `bit3..0 = RR RL FR FL`, and the operator's labels are
`A0=RL, A1=FL, A2=FR, A3=RR`.

## 7. Bench page and API

Connect to the `BottleSumo` AP (password `bottlesumo`) or the home LAN. The page
shows state, round countdown, event, four IR bars with threshold, the edge
mask, forward time/distance, the ToF band, Wi-Fi link, calibration state, the
Route A editor (legs 1–2) and an advanced section for the runtime parameters,
threshold, timing and OTA.
The Debug drawer appears only while the robot is in `Debug`.

| Endpoint | Method | Effect |
| --- | --- | --- |
| `/api/status` | GET | JSON snapshot |
| `/api/start?a=1\|2` | POST | start Senior A / B |
| `/api/stop` | POST | stop the round |
| `/api/debug?on=1\|0` | POST | enter/leave remote Debug |
| `/api/debug/drive?l=&r=` | POST | −100..100, 1.5 s lease |
| `/api/calibrate?mode=floor\|void` | POST | 3 s capture |
| `/api/threshold?ch=&value=&high=` | POST | manual override; `high` is required: 0 = below is edge, 1 = above is edge |
| `/api/threshold/clear?ch=` | POST | back to automatic |
| `/api/route` | GET | current A/B route tables as JSON |
| `/api/route?div=&count=&l0=&r0=&ms0=…` | POST | replace one table; duty −100..100, time 10..10 000 ms |
| `/api/route/reset?div=A\|B` | POST | restore the compile-time defaults |
| `/api/tuning` | GET | current runtime parameters as JSON |
| `/api/tuning?escapeStraightMs=…&tofTriggerMm=…` | POST | replace all 16 parameters (see below) |
| `/api/update` | POST | browser OTA (.bin) |

### Runtime parameters

The advanced panel edits the values that used to be compile-time only:
`ESCAPE_STRAIGHT_MS`, `ESCAPE_ROTATE_MS`, `ESCAPE_ROTATE_PWM`,
`ESCAPE_CLEAR_MS`, `SEARCH_SPIN_MS`, `SEARCH_ADVANCE_MS`, `HOLD_MS`,
`SEARCH_SPIN`, `SEARCH_ADVANCE`, `ATTACK_SPEED`, `TOF_TRIGGER_MM`,
`TOF_RELEASE_MM`, `TOF_MIN_MM`, `TOF_MAX_MM`, `TOF_CLOSE_MM` and
`TOF_CONFIRM`. The endpoint names each field in camelCase (`escapeStraightMs`,
`tofTriggerMm`, …) and requires all of them, so a partial save cannot leave a
stale value behind.

A save is range-checked (duty 0–100 %, times bounded per field) and must keep
the ToF window ordered: `tofMinMm ≤ tofTriggerMm ≤ tofReleaseMm ≤ tofMaxMm`.
Anything else returns `400` with the failing field. A valid set is applied on
the next control tick — including mid-round — and stored in NVS under `tune`
with magic `BST2`; `config.h` remains the restore default for a fresh NVS.
Escape always pivots clockwise (`ESCAPE_ROTATE_SIDE` in `rules.h`); only the
duty and duration are tunable.

Debug ignores the edge rules on purpose. The hold buttons command 100 %; the
page sends a drive heartbeat every 120 ms and stops on pointer-up, tab hide or
window blur. **行第 1 段** / **試行此段** drives leg 1's left/right for its tuned
time, with the same heartbeat, then stops. Put the robot on a stand before you
press any drive button; the motors stop 1.5 s after the last command.

## 8. Bench checklist (not yet run)

Run these in order. Each row needs eyes on the robot; the page alone does not
prove direction, angle or escape direction.

| Step | Setup | Action | Pass criterion |
| --- | --- | --- | --- |
| 1 | Robot on the real table | `POST /api/calibrate?mode=floor` | progress reaches 100, `calibrated` still 0 |
| 2 | Robot supported, four windows over the drop | `POST /api/calibrate?mode=void` | `calibrated` becomes 1, four thresholds between the clusters |
| 3 | Wheels off the ground | Debug, hold 前 / 後, then 行第 1 段 | both wheels turn the commanded way; hold stops on release, the timed run stops on its own |
| 4 | Wheels off the ground | hold 左轉 / 右轉 | robot yaws left / right, not translate |
| 5 | Wheels off the ground | leave a drive command unsent | motors stop within 1.5 s |
| 6 | Table, clear route | Start A | legs `98,100` 0.2 s → `100,100` 3 s → `70,100` 3 s → `100,100` 0.3 s, then `search`; `前進` accumulates |
| 7 | Table, bottle at 30–40 cm | Start A, let it search | `attack` at ≤350 mm, push forward |
| 8 | Bottle removed during attack | Start A | `hold` for 1.0 s, then `search` |
| 9 | One sensor over the edge | Debug off, start | `escape` reacts within 20–25 ms; a front-only bit (FL, FR or both) backs for `ESCAPE_STRAIGHT_MS` then pivots clockwise; a rear-only bit (RL, RR or both) drives forward for `ESCAPE_STRAIGHT_MS` then pivots clockwise; FL+RL or FR+RR backs and arcs away; clear for `max(ESCAPE_CLEAR_MS, ESCAPE_ROTATE_MS)`, then `search` forward |
| 10 | Three sensors over the edge | start | state `round-end`, motors stop, no escape |
| 11 | Full 120 s round | start | no deadlock; record `ctrlUs`, `netUs`, `ctrlMiss`, `netMiss` and `前進` |
| 12 | Any round end | wait 3 s | state returns to `idle` without a command |

Compilation proves the code builds for Arduino-ESP32 3.3.8 (CI) and 3.3.12
(IDE). It proves nothing about motor direction, IR polarity, ToF range or
powered safety.
