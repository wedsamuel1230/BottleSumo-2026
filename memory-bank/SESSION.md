# Session Log

## 2026-12-01 — 馬達輸出路徑修復與 memory bank 初始化
**Objective:** 讓 `bottlesumo_2026` 的 Start A/B 真正驅動馬達；建立專案 memory bank。

**Actions:**
- 回退當日「前感測先後退再轉向」的邊緣改動，`rules.h` 回到 HEAD table 行為；host 測試、`arduino-cli compile`、`validate-firmware.sh` 都通過。
- 使用者反映 Start A/B 仍 timeout、馬達不轉，並以 `pinMode(13,OUTPUT); digitalWrite(13,0)` 證明 PWM 低電平可驅動。
- 比較 `movement_test`（bench 實證）：PWM = GPIO10/13、DIR = GPIO11/14、`analogWrite` 1 kHz；`bottlesumo_2026` 原本用 20 kHz `ledcAttach` 且忽略 attach 回傳值。
- 改 `robot.cpp`：`writeWheel()` 改用 `analogWrite()`；移除 `ledcAttach`／`Wheel::attached`；`config.h` 移除 `PWM_HZ`。
- 依 `memory-bank-management` skill 以 `init_memory_bank.py` 初始化本專案 `memory-bank/`，填入 projectbrief／activeContext／master-plan／本 SESSION。

**Verified:** `./scripts/validate-firmware.sh` → exit 0（6 SUCCESS，clean HEAD）；`arduino-cli compile -b esp32:esp32:bottlesumo_n16r8` → 1 043 238 bytes（clean HEAD）。analogWrite 改動：`arduino-cli compile` → exit 0（1 042 810 bytes）、`./scripts/validate-firmware.sh` → exit 0（6 SUCCESS）、`git diff --check` 乾淨。實車行為**尚未**驗證。

**Decisions:**
- [DEC] 馬達輸出回到 bench 實證的 `analogWrite()`，不再用自訂 20 kHz LEDC 路徑；降低未驗證變數。
- [DEC] 以 Arduino IDE（`arduino-cli` + `esp32:esp32:bottlesumo_n16r8`）為現階段建置/燒錄路徑，PlatformIO validator 只作 CI 契約。
- [DEC] memory bank 以專案內 `memory-bank/` 為連續性來源，Agent 級 bank 只留指標。

**Lessons:**
- [P1][LESSON] `ledcAttach` 失敗是靜默的；PWM pin 會停在停車電平，狀態機照跑、120 s 後 timeout，看起來像「馬達壞了」。
- [P1][FACT] v2 線束 PWM=GPIO10/13、DIR=GPIO11/14，active-low；`movement_test` 是唯一 bench 證實會跑的组合。

**Status:** ⏳ In Progress（analogWrite 改動待建置與 bench 驗證）

---

## 2026-12-01 — 兩段式 escape + 可讀性整理
**Objective:** 按 Wed 確認的規格實作「前感測先後退再轉、後感測先前進再轉」，並整理 .h/.cpp 可讀性。

**Actions:**
- `config.h`：新增 `ESCAPE_STRAIGHT_MS=700`、`ESCAPE_ROTATE_MS=350`、`ESCAPE_ROTATE_PWM=60`，重寫邊緣註解。
- `rules.h`：分 section 重寫；新增 `edgeFrontOnly`／`edgeRearOnly`／`edgeOneRow`、`StraightMove`、`pivotDirection`、`EscapeStage`／`EscapeStep`／`escapeStep`。
- `control.cpp`：Escape 加 `escapeStraight`（entry latch）、`escapeSince`、`escapeTurn`；`tickEscape()` 三階段（直線 → pivot → 清除後續轉）。
- `robot.cpp`：`driverLevel()`／`DUTY_MAX` 命名 duty 數學；`applyWheel()` 改成 stop → wait → flip → drive；移除 dead helpers。
- `README.md`：Escape row、priority 段落、bench step 9 改為新行為。
- tests：新增 `testEscapeSequence()`（前退、後進、對面排中止、單邊、pair fallback）。

**Verified:** host rules test → all checks passed；`arduino-cli compile -b esp32:esp32:bottlesumo_n16r8` → exit 0（1 043 042 bytes）；`./scripts/validate-firmware.sh` → exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 兩段式只套用在單排（front-only／rear-only）；側對與斜角保留原 table。
- [DEC] 直線段在 Escape 進入時 latch，自身 bit 清掉仍行完；只有對面排可即時中止。
- [DEC] bit 清除後至少續轉 `max(ESCAPE_CLEAR_MS, ESCAPE_ROTATE_MS)`。

**Lessons:**
- [P1][LESSON] 行為規格要寫在 `config.h`／`rules.h` 註解，否則「table vs 兩段」很容易再混淆。

**Status:** ⏳ In Progress

---

## 2026-12-01 — escape 研究
**Objective:** 找有效 escape 的證據與可套用改動。

**Actions:**
- 讀 Pololu BorderDetect／邊界角度法、Iron Reign、Bugdozer、Freedom251、Comet。
- 對照本地 2026 賽例：板 75×182 cm、四邊直線；現行 700 ms @70% ≈ 122 mm。
- 產出建議：直線段 300 ms、first-hit 鎖定方向、側對改弧線、前後混合專用。

**Verified:** Manual: 來源交叉比對（6 個來源）；render `STE 0 warnings`。

**Decisions:**
- [DEC] 研究結論先不改 code，等 Wed 決定套用範圍。

**Lessons:**
- [P1][LESSON] 700 ms 直線段比文獻長 3.5 倍；在 75 cm 短邊有退過對面的風險。

**Status:** ✅ Complete（研究），實作未開始

---

## 2026-12-01 — 馬達不停自轉修正（對齊 movement_test）
**Objective:** 修好「馬達 0 = 全速、255 = 停，但 firmware 停唔到」；輸出路徑跟 movement_test。

**Actions:**
- 根因：`config.h` 的 `PWM_ACTIVE_LOW` 被改成 `{false,false}`；stop 寫 0 = LOW = 全速。改回 `{true,true}`。
- 馬達輸出路徑對齊 movement_test：PWM=GPIO10/13、DIR=GPIO11/14、20 kHz `ledcAttach`/`ledcWrite`、attach 失敗轉 on/off fallback；停車只寫 PWM idle，不碰 DIR。
- 移除 `REVERSAL_OFF_MS`、`Wheel` 狀態、`setDirection()`（movement_test 無 dwell）。
- 研究決定：#2 first-hit 鎖向、#3 側對弧線已實作；#1（縮短直線）不做、#5（IMU/編碼器）不做、#4（前後混合）待議。
- tests 與 README 同步（pin table、side-pair arc、latched side）。

**Verified:** host test all passed；`arduino-cli compile` exit 0（1 043 154 bytes）；`./scripts/validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 馬達輸出以 `movement_test` 為唯一參考，不再混合 LEDC/analogWrite 兩條路。
- [DEC] 極性旗標是 safety-critical；改動要同時改註解與 bench 驗證。

**Lessons:**
- [P0][LESSON] `PWM_ACTIVE_LOW=false` 會令 stop 寫 0 → LOW → 全速，症狀就是「馬達唔識停」。

**Status:** ⏳ In Progress（未燒錄、未實車）

---

## 2026-12-01 — 現況重整與 pipeline 計劃
**Objective:** 整理全部現況（事實 vs 未證），用 pipeline 排出實作計劃。

**Actions:**
- 用 Arduino build cache 逐行 diff 22:09 燒錄的 `bottlesumo_2026`：pin mapping／極性／方向＝movement_test 工作組合，全部排除。
- movement_test 22:25 實測「this works」：`drive 0/0 · netlist pair · active-low · DIR H/L`，工作 duty=120（47%）。
- 咔咔＋唔郁＋Start timeout 收窄成兩個假說：100% duty 電流不夠（brownout/UVLO）或 firmware 動態差異。
- 計劃：S1 duty 判別實驗 → S2 修復 → S3/S4 bench → S5 收尾。

**Verified:** Manual: build cache 逐行 diff（config.h、robot.cpp 與工作樹一致）；movement_test 實測由 Wed 確認。

**Decisions:**
- [DEC] 不再在無實證下改馬達 code；改之前必須有 S1 實驗結果。
- [DEC] 咔咔聲暫歸「供電假說」，不當事實。

**Lessons:**
- [P1][LESSON] 逐行 diff build cache 可確證「燒了哪個版本」，好過靠估。

**Status:** ✅ Complete（整理與計劃），S1 未開始

---

## 2026-12-01 — S1 結果與診斷

**Objective:** 判別咔咔聲係供電定 firmware；加最小診斷。

**Actions:**
- Wed 回報：movement_test 所有方向都郁得 → 供電假說降級（未完全排除 100% duty）。
- 加 Serial 診斷（非馬達邏輯）：`change()` 印 state；Drive 印 `drive l,r`／`drive ignored`；lease 到期印 `debug lease: stop`。
- IDE compile＋validator 綠。

**Verified:** `arduino-cli compile` exit 0（1 043 370 bytes）；`validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 未見 Serial 證據前，不再改馬達輸出邏輯。

**Status:** ⏳ In Progress（等 S1b Serial）

---

## 2026-12-01 — Debug lease 根因

**Objective:** 解釋 `drive 100,100` 之間夾 `lease: stop`。

**Actions:**
- 根因：瀏覽器背景分頁把 120 ms `setInterval` 節流到 ~1 Hz；500 ms lease 反覆到期 → 驅動/停止 ~2 Hz 交替（咔咔、無淨位移）。
- `DRIVE_LEASE_MS` 500 → 1500 ms；加 `route seg=… cmd=… fwd=…` 500 ms 心跳。

**Verified:** `arduino-cli compile` exit 0（1 043 482 bytes）；`validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] Debug 期間頁面保持前景；lease 容忍 1 Hz 背景節流。

**Status:** ⏳ In Progress（待 Start 心跳證據）

---

## 2026-12-01 — 馬達層移植 movement_test

**Objective:** 按 Wed 要求，馬達控制邏輯與 movement_test 完全一致。

**Actions:**
- `robot.cpp` 換成 movement_test 的函數：`parkAllPins`／`attachPwm`／`writePwm`／`stopMotors`／`Drive`／`applyOutputs`；duty 0..255、`rawDuty = 255 - duty`、DIR `(forwards == FORWARD_LEVEL)`。
- `motorCommand` 只set `drive`，`robotReapply()` 每個 control tick 重寫輸出（等於 movement_test 的 `loop()`）。
- `DRIVE_LEASE_MS` 500→1500（背景分頁節流）；增加 `route seg=…` 心跳；boot 加 `reset reason`。

**Verified:** host test passed；`arduino-cli compile` exit 0（1 043 530 bytes）；validator exit 0（6 SUCCESS）；`git diff --check` clean。

**Status:** ⏳ In Progress（待完整 Serial）

---

## 2026-12-01 — lease underflow 真根因

**Objective:** 解釋 drive 與 lease stop 同時出現；直接燒錄測試。

**Actions:**
- 根因：`tickDebug(now)` 嘅 `now`（tick 開始）舊過 `m.lastDriveAt`（`handleCommands` 入面 `millis()` 更新）→ uint32 相減 underflow → lease 每個 tick 都到期 → robotStop 同 drive 以 5 ms 交替（咔咔、無位移）。改 `tickDebug` 內部用 `millis()`。
- 加 serial bench keys：`f/b/l/r/s`、`1/2` Start A/B、`x` Stop；用 `/dev/cu.usbmodem101` 直接編譯燒錄。
- 0.8 s 前進 pulse：`bench f → drive 100,100`，**冇 lease: stop**。

**Verified:** 燒錄成功；Serial 顯示 drive 後冇 lease 到期；等 Wed 確認有冇轉聲。

**Lessons:**
- [P0][LESSON] 混用 tick 開始時間同 command 時間做 unsigned 比較會 underflow；lease/timeout 一律用即時 `millis()`。

**Status:** ⏳ In Progress（待實車確認）

---

## 2026-12-01 — Start 即刻 round-end 修正

**Objective:** Start A/B 一撳就 round-end。

**Actions:**
- 根因同 lease 同一類：`handleCommands` 用 `millis()` 寫 `stateSince`/`roundStart`，但 switch／timeout 仍用 tick 開始嘅舊 `now`；`now - roundStart` underflow → StartDelay 即刻跳過、timeout 即刻觸發。
- 修法：`handleCommands()` 之後 `now = millis();` 重新讀鐘。
- Serial 實測（`/dev/cu.usbmodem101`）：`start-delay → route`，`route seg=0/3 cmd=100,100 fwd=500→3000 ms`，`seg=1 cmd=100,70`；Stop 印 `forward 3021 ms, 75 cm`。

**Verified:** Serial 實測 route 心跳與 forward 累積；host test passed；`arduino-cli compile -u` 燒錄 `/dev/cu.usbmodem101` 成功；`./scripts/validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Lessons:**
- [P0][LESSON] 同一個 tick 內「讀鐘 → 處理 command（再讀鐘寫 timestamp）→ 用舊鐘比較」係 underflow 溫床；command 後必須 refresh。

**Status:** ⏳ In Progress（待實車四向／Start B／escape）

---
